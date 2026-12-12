#include "VoyageSubsystem.h"
#include "VoyageMath.h"
#include "CrewMath.h"
#include "SeaPathMath.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/IConsoleManager.h"
#include "Algo/Reverse.h"
#include "Misc/App.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"

DEFINE_LOG_CATEGORY_STATIC(LogVoyage, Log, All);

namespace
{
	constexpr double EarthKm = 6371.0;
	constexpr double KmPerNm = 1.852;

	FString DataDir() { return FPaths::ProjectContentDir() / TEXT("CruiseShip/World/Data"); }

	/** Splits one CSV line; only the name field of ports.csv may be quoted. */
	void SplitCsv(const FString& Line, TArray<FString>& Out)
	{
		Out.Reset();
		FString Cur;
		bool bQuote = false;
		for (int32 i = 0; i < Line.Len(); ++i)
		{
			const TCHAR C = Line[i];
			if (C == TEXT('"'))
			{
				if (bQuote && i + 1 < Line.Len() && Line[i + 1] == TEXT('"')) { Cur.AppendChar(C); ++i; }
				else { bQuote = !bQuote; }
			}
			else if (C == TEXT(',') && !bQuote) { Out.Add(Cur); Cur.Reset(); }
			else { Cur.AppendChar(C); }
		}
		Out.Add(Cur);
	}
}

// ------------------------------------------------------------------ maths
double UVoyageSubsystem::GreatCircleKm(double Lon1, double Lat1, double Lon2, double Lat2)
{
	const double P1 = FMath::DegreesToRadians(Lat1), P2 = FMath::DegreesToRadians(Lat2);
	const double DP = P2 - P1, DL = FMath::DegreesToRadians(Lon2 - Lon1);
	const double A = FMath::Square(FMath::Sin(DP / 2)) + FMath::Cos(P1) * FMath::Cos(P2) * FMath::Square(FMath::Sin(DL / 2));
	return 2.0 * EarthKm * FMath::Asin(FMath::Min(1.0, FMath::Sqrt(A)));
}

double UVoyageSubsystem::InitialBearingDeg(double Lon1, double Lat1, double Lon2, double Lat2)
{
	const double P1 = FMath::DegreesToRadians(Lat1), P2 = FMath::DegreesToRadians(Lat2);
	const double DL = FMath::DegreesToRadians(Lon2 - Lon1);
	const double Y = FMath::Sin(DL) * FMath::Cos(P2);
	const double X = FMath::Cos(P1) * FMath::Sin(P2) - FMath::Sin(P1) * FMath::Cos(P2) * FMath::Cos(DL);
	return FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(Y, X)) + 360.0, 360.0);
}

void UVoyageSubsystem::Destination(double Lon, double Lat, double BearingDeg, double Km, double& OutLon, double& OutLat)
{
	const double D = Km / EarthKm, B = FMath::DegreesToRadians(BearingDeg);
	const double P1 = FMath::DegreesToRadians(Lat), L1 = FMath::DegreesToRadians(Lon);
	const double P2 = FMath::Asin(FMath::Sin(P1) * FMath::Cos(D) + FMath::Cos(P1) * FMath::Sin(D) * FMath::Cos(B));
	const double L2 = L1 + FMath::Atan2(FMath::Sin(B) * FMath::Sin(D) * FMath::Cos(P1), FMath::Cos(D) - FMath::Sin(P1) * FMath::Sin(P2));
	OutLat = FMath::RadiansToDegrees(P2);
	OutLon = FMath::Fmod(FMath::RadiansToDegrees(L2) + 540.0, 360.0) - 180.0;
}

void UVoyageSubsystem::SunPosition(const FDateTime& Utc, double Lon, double Lat, double& OutElevationDeg, double& OutAzimuthDeg)
{
	// NOAA general solar position (fractional-year series)
	const int32 Doy = Utc.GetDayOfYear();
	const double Hour = Utc.GetHour() + Utc.GetMinute() / 60.0 + Utc.GetSecond() / 3600.0;
	const double DaysInYear = FDateTime::IsLeapYear(Utc.GetYear()) ? 366.0 : 365.0;
	const double G = 2.0 * PI / DaysInYear * (Doy - 1 + (Hour - 12.0) / 24.0);
	const double EqTime = 229.18 * (0.000075 + 0.001868 * FMath::Cos(G) - 0.032077 * FMath::Sin(G) - 0.014615 * FMath::Cos(2 * G) - 0.040849 * FMath::Sin(2 * G));
	const double Decl = 0.006918 - 0.399912 * FMath::Cos(G) + 0.070257 * FMath::Sin(G) - 0.006758 * FMath::Cos(2 * G)
		+ 0.000907 * FMath::Sin(2 * G) - 0.002697 * FMath::Cos(3 * G) + 0.00148 * FMath::Sin(3 * G);
	const double TrueSolarMin = Hour * 60.0 + EqTime + 4.0 * Lon;
	const double Ha = FMath::DegreesToRadians(TrueSolarMin / 4.0 - 180.0);
	const double Phi = FMath::DegreesToRadians(Lat);
	const double CosZen = FMath::Clamp(FMath::Sin(Phi) * FMath::Sin(Decl) + FMath::Cos(Phi) * FMath::Cos(Decl) * FMath::Cos(Ha), -1.0, 1.0);
	const double Zen = FMath::Acos(CosZen);
	OutElevationDeg = 90.0 - FMath::RadiansToDegrees(Zen);
	// azimuth clockwise from north
	const double Az = FMath::Atan2(FMath::Sin(Ha), FMath::Cos(Ha) * FMath::Sin(Phi) - FMath::Tan(Decl) * FMath::Cos(Phi));
	OutAzimuthDeg = FMath::Fmod(FMath::RadiansToDegrees(Az) + 180.0 + 360.0, 360.0);
}

// ------------------------------------------------------------------ lifecycle
UVoyageSubsystem* UVoyageSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* W = WorldContext ? WorldContext->GetWorld() : nullptr;
	UGameInstance* GI = W ? W->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UVoyageSubsystem>() : nullptr;
}

void UVoyageSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	SkipPasses = { TEXT("northwest"), TEXT("northeast"), TEXT("bering"), TEXT("corinth"), TEXT("kiel") };
	const double T0 = FPlatformTime::Seconds();
	bLoaded = LoadData();
	if (bLoaded)
	{
		LoadSubHome();
	}
	UE_LOG(LogVoyage, Log, TEXT("Voyage data %s: %d nodes, %d edges, %d ports (%.0f ms)"), bLoaded ? TEXT("loaded") : TEXT("MISSING"),
		Nodes.Num(), Edges.Num(), Ports.Num(), (FPlatformTime::Seconds() - T0) * 1000.0);
	UtcNow = FDateTime::UtcNow();
	if (bLoaded)
	{
		LoadLocation();
	}
	RegisterCommands();
	// a voyage left at sea (or at an intermediate port call) earlier: remember it, the player resumes it from the world map (R)
	if (bLoaded)
	{
		if (const UVoyageSaveGame* S = Cast<UVoyageSaveGame>(UGameplayStatics::LoadGameFromSlot(TEXT("Voyage"), 0)))
		{
			const bool bResumable = (S->State == EVoyageState::AtSea) || (S->State == EVoyageState::Planned && S->CurrentLeg > 0);
			if (bResumable)
			{
				TArray<int32> SavedPorts = S->ItineraryPorts.Num() >= 2
					? S->ItineraryPorts
					: TArray<int32>({ S->FromPort, S->ToPort });
				bool bPortsValid = SavedPorts.Num() >= 2 && SavedPorts.Num() <= VoyageMath::kMaxItineraryPorts;
				for (int32 Pid : SavedPorts)
				{
					bPortsValid = bPortsValid && Ports.IsValidIndex(Pid);
				}
				TArray<FVoyageRoute> SavedLegs;
				double SavedTotalKm = 0.0;
				if (bPortsValid && PlanItinerary(SavedPorts, SavedLegs, SavedTotalKm) && SavedLegs.Num() > 0)
				{
					bHasSaved = true;
					const int32 LegIdx = FMath::Clamp(S->CurrentLeg, 0, SavedLegs.Num() - 1);
					double RemKm = FMath::Max(0.0, SavedLegs[LegIdx].TotalKm - S->AlongKm);
					for (int32 k = LegIdx + 1; k < SavedLegs.Num(); ++k)
					{
						RemKm += SavedLegs[k].TotalKm;
					}
					if (SavedPorts.Num() > 2)
					{
						SavedText = FString::Printf(TEXT("%s → … → %s（区間 %d/%d）  残り %.0f 海里（UTC %s）"),
							*Ports[SavedPorts[0]].Name, *Ports[SavedPorts.Last()].Name,
							LegIdx + 1, SavedLegs.Num(), RemKm / KmPerNm, *S->UtcNow.ToString(TEXT("%Y-%m-%d %H:%M")));
					}
					else
					{
						SavedText = FString::Printf(TEXT("%s → %s  残り %.0f 海里（UTC %s）"),
							*Ports[SavedPorts[0]].Name, *Ports[SavedPorts[1]].Name,
							RemKm / KmPerNm, *S->UtcNow.ToString(TEXT("%Y-%m-%d %H:%M")));
					}
				}
			}
		}
	}
}

bool UVoyageSubsystem::ResumeSavedVoyage()
{
	if (!bHasSaved || !LoadVoyage())
	{
		return false;
	}
	bHasSaved = false;
	return State == EVoyageState::AtSea || (State == EVoyageState::Planned && CurrentLeg > 0);
}

void UVoyageSubsystem::ClearSavedVoyage()
{
	bHasSaved = false;
	UGameplayStatics::DeleteGameInSlot(TEXT("Voyage"), 0);
}

void UVoyageSubsystem::Deinitialize()
{
	TripEnd(TEXT("ゲームを終了しました"));
	if (State == EVoyageState::AtSea || (State == EVoyageState::Planned && CurrentLeg > 0))
	{
		SaveVoyage();
	}
	for (IConsoleObject* C : Commands)
	{
		IConsoleManager::Get().UnregisterConsoleObject(C);
	}
	Commands.Reset();
	Super::Deinitialize();
}

TStatId UVoyageSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UVoyageSubsystem, STATGROUP_Tickables);
}

bool UVoyageSubsystem::LoadData()
{
	TArray<FString> Lines, F;
	// nodes
	if (!FFileHelper::LoadFileToStringArray(Lines, *(DataDir() / TEXT("sea_nodes.csv"))) || Lines.Num() < 2)
	{
		return false;
	}
	Nodes.Reset(Lines.Num());
	for (int32 i = 1; i < Lines.Num(); ++i)
	{
		SplitCsv(Lines[i], F);
		if (F.Num() >= 3)
		{
			Nodes.Add(FVector2D(FCString::Atod(*F[1]), FCString::Atod(*F[2])));
		}
	}
	// edges
	if (!FFileHelper::LoadFileToStringArray(Lines, *(DataDir() / TEXT("sea_edges.csv"))))
	{
		return false;
	}
	Edges.Reset(Lines.Num());
	EdgePts.Reset(Lines.Num() * 4);
	Adj.SetNum(Nodes.Num());
	TArray<FString> Pts, XY;
	for (int32 i = 1; i < Lines.Num(); ++i)
	{
		SplitCsv(Lines[i], F);
		if (F.Num() < 5)
		{
			continue;
		}
		FEdge E;
		E.A = FCString::Atoi(*F[0]);
		E.B = FCString::Atoi(*F[1]);
		E.Km = FCString::Atof(*F[2]);
		E.Pass = F[3].IsEmpty() ? -1 : PassNames.AddUnique(F[3]);
		E.FirstPt = EdgePts.Num();
		F[4].ParseIntoArray(Pts, TEXT("|"));
		for (const FString& P : Pts)
		{
			P.ParseIntoArray(XY, TEXT(" "));
			if (XY.Num() == 2)
			{
				EdgePts.Add(FVector2D(FCString::Atod(*XY[0]), FCString::Atod(*XY[1])));
			}
		}
		E.NumPts = EdgePts.Num() - E.FirstPt;
		if (!Nodes.IsValidIndex(E.A) || !Nodes.IsValidIndex(E.B) || E.NumPts < 2)
		{
			continue;
		}
		const int32 Ei = Edges.Add(E);
		if (E.Pass < 0 || !SkipPasses.Contains(PassNames[E.Pass]))
		{
			Adj[E.A].Add({ Ei, E.B });
			Adj[E.B].Add({ Ei, E.A });
		}
	}
	// ports
	if (!FFileHelper::LoadFileToStringArray(Lines, *(DataDir() / TEXT("ports.csv"))))
	{
		return false;
	}
	Ports.Reset();
	for (int32 i = 1; i < Lines.Num(); ++i)
	{
		SplitCsv(Lines[i], F);
		if (F.Num() < 7)
		{
			continue;
		}
		FVoyagePort P;
		P.Id = Ports.Num();
		P.Name = F[1];
		P.Lon = FCString::Atod(*F[2]);
		P.Lat = FCString::Atod(*F[3]);
		P.Rank = FCString::Atoi(*F[4]);
		P.Node = FCString::Atoi(*F[5]);
		P.SnapKm = FCString::Atof(*F[6]);
		// Phase 20h: kind (8th column) naval = a naval port only, both = civilian and naval, empty = civilian
		const FString Kind = F.Num() > 7 ? F[7].TrimStartAndEnd() : FString();
		P.bNaval = Kind == TEXT("naval") || Kind == TEXT("both");
		P.bCivil = Kind != TEXT("naval");
		if (Nodes.IsValidIndex(P.Node))
		{
			Ports.Add(P);
		}
	}
	return Nodes.Num() > 0 && Edges.Num() > 0 && Ports.Num() > 0;
}

void UVoyageSubsystem::LoadSubHome()
{
	SubHomePort = FindPort(TEXT("Yokosuka"));
	SubAtPort = SubHomePort;
	if (const USubHomeSaveGame* S = Cast<USubHomeSaveGame>(UGameplayStatics::LoadGameFromSlot(TEXT("SubHome"), 0)))
	{
		const int32 H = FindPort(S->HomePort), A = FindPort(S->AtPort);
		if (IsNavalPort(H))
		{
			SubHomePort = H;
		}
		SubAtPort = Ports.IsValidIndex(A) ? A : SubHomePort;
	}
}

void UVoyageSubsystem::SaveSubHome() const
{
	if (USubHomeSaveGame* S = Cast<USubHomeSaveGame>(UGameplayStatics::CreateSaveGameObject(USubHomeSaveGame::StaticClass())))
	{
		S->HomePort = Ports.IsValidIndex(SubHomePort) ? Ports[SubHomePort].Name : FString();
		S->AtPort = Ports.IsValidIndex(SubAtPort) ? Ports[SubAtPort].Name : FString();
		UGameplayStatics::SaveGameToSlot(S, TEXT("SubHome"), 0);
	}
}

bool UVoyageSubsystem::SetSubHome(int32 Port, bool bMoveThere)
{
	if (!IsNavalPort(Port))
	{
		return false;
	}
	SubHomePort = Port;
	if (bMoveThere)
	{
		SubAtPort = Port;
	}
	SaveSubHome();
	UE_LOG(LogVoyage, Log, TEXT("Sub home port: %s%s"), *Ports[Port].Name, bMoveThere ? TEXT(" (moved there)") : TEXT(""));
	return true;
}

void UVoyageSubsystem::SetSubAtPort(int32 Port)
{
	if (Ports.IsValidIndex(Port))
	{
		SubAtPort = Port;
		SaveSubHome();
	}
}

// ---------------------------------------------------------------- v0.27: where we left off, and the jump
void UVoyageSubsystem::LoadLocation()
{
	const ULocationSaveGame* S = Cast<ULocationSaveGame>(UGameplayStatics::LoadGameFromSlot(TEXT("Location"), 0));
	if (!S)
	{
		return;
	}
	bHasLocation = true;
	bSavedInSub = S->bInSub;
	ShipAtPort = FindPort(S->ShipPort);
	bSavedFreeSail = S->bFreeSail;
	SavedLon = S->Lon;
	SavedLat = S->Lat;
	SavedHeadingDeg = S->HeadingDeg;
	// the clock: a jump moved it on; never back before the real time
	if (S->UtcNow > UtcNow)
	{
		UtcNow = S->UtcNow;
	}
	UE_LOG(LogVoyage, Log, TEXT("Location: %s, ship port %s, %s"), bSavedInSub ? TEXT("submarine") : TEXT("cruise ship"),
		Ports.IsValidIndex(ShipAtPort) ? *Ports[ShipAtPort].Name : TEXT("-"),
		bSavedFreeSail ? *FString::Printf(TEXT("free sailing at %.3f %.3f"), SavedLat, SavedLon) : TEXT("in port"));
}

void UVoyageSubsystem::SaveLocation(bool bInSub) const
{
	if (!bLoaded)
	{
		return;
	}
	if (ULocationSaveGame* S = Cast<ULocationSaveGame>(UGameplayStatics::CreateSaveGameObject(ULocationSaveGame::StaticClass())))
	{
		S->bInSub = bInSub;
		S->ShipPort = Ports.IsValidIndex(ShipAtPort) ? Ports[ShipAtPort].Name : FString();
		S->bFreeSail = bInSub && bFreeSail && State == EVoyageState::AtSea;
		S->Lon = Lon;
		S->Lat = Lat;
		S->HeadingDeg = HeadingDeg;
		S->UtcNow = UtcNow;
		UGameplayStatics::SaveGameToSlot(S, TEXT("Location"), 0);
	}
}

void UVoyageSubsystem::SetShipAtPort(int32 Port, bool bSave)
{
	if (!Ports.IsValidIndex(Port))
	{
		return;
	}
	ShipAtPort = Port;
	if (bSave)
	{
		SaveLocation(false);
	}
}

bool UVoyageSubsystem::StartFreeSailAt(double InLon, double InLat, double InHeadingDeg)
{
	if (!bLoaded || Ports.Num() == 0)
	{
		return false;
	}
	// the nearest port is the "off X" of free sailing
	int32 Best = 0;
	double BestKm = TNumericLimits<double>::Max();
	for (int32 i = 0; i < Ports.Num(); ++i)
	{
		const double Km = GreatCircleKm(InLon, InLat, Ports[i].Lon, Ports[i].Lat);
		if (Km < BestKm)
		{
			BestKm = Km;
			Best = i;
		}
	}
	Route = FVoyageRoute();
	Route.FromPort = Best;
	Legs.Reset();
	ItineraryPorts.Reset();
	CurrentLeg = 0;
	AlongKm = 0.0;
	HeadingDeg = FMath::Fmod(InHeadingDeg + 720.0, 360.0);
	Lon = InLon;
	Lat = InLat;
	UtcDeparted = UtcNow;
	Warp = 1.f;
	State = EVoyageState::AtSea;
	bFreeSail = true;
	bHasSeaMark = false;
	ResetLegTelemetry();
	return true;
}

bool UVoyageSubsystem::NearestSeaPoint(double InLon, double InLat, double MaxKm, double& OutLon, double& OutLat) const
{
	double BestKm = MaxKm;
	bool bFound = false;
	for (const FVector2D& N : Nodes)
	{
		const double Km = GreatCircleKm(InLon, InLat, N.X, N.Y);
		if (Km < BestKm)
		{
			BestKm = Km;
			OutLon = N.X;
			OutLat = N.Y;
			bFound = true;
		}
	}
	return bFound;
}

bool UVoyageSubsystem::CurrentLonLat(bool bSub, double& OutLon, double& OutLat) const
{
	if (State == EVoyageState::AtSea || State == EVoyageState::Arrived)
	{
		OutLon = Lon;
		OutLat = Lat;
		return true;
	}
	const int32 P = bSub ? SubAtPort : ShipAtPort;
	if (Ports.IsValidIndex(P))
	{
		OutLon = Ports[P].Lon;
		OutLat = Ports[P].Lat;
		return true;
	}
	return false;
}

double UVoyageSubsystem::JumpKmToPort(bool bSub, int32 Port) const
{
	if (!Ports.IsValidIndex(Port))
	{
		return 0.0;
	}
	if (State == EVoyageState::AtSea)
	{
		TArray<int32> OutPorts;
		TArray<FVoyageRoute> OutLegs;
		double Km = 0.0;
		if (PlanFromSea({ Port }, OutPorts, OutLegs, Km) && Km > 0.0)
		{
			return Km;
		}
	}
	else
	{
		const int32 From = bSub ? SubAtPort : ShipAtPort;
		FVoyageRoute R;
		if (Ports.IsValidIndex(From) && From != Port && PlanRoute(From, Port, R) && R.TotalKm > 0.0)
		{
			return R.TotalKm;
		}
		if (From == Port)
		{
			return 0.0;
		}
	}
	double FLon = 0.0, FLat = 0.0;
	return CurrentLonLat(bSub, FLon, FLat) ? GreatCircleKm(FLon, FLat, Ports[Port].Lon, Ports[Port].Lat) * 1.25 : 0.0;
}

double UVoyageSubsystem::JumpKmToPoint(bool bSub, double InLon, double InLat) const
{
	double FLon = 0.0, FLat = 0.0;
	// no lanes to a point at sea: the great circle with a little for the way round the land
	return CurrentLonLat(bSub, FLon, FLat) ? GreatCircleKm(FLon, FLat, InLon, InLat) * 1.25 : 0.0;
}

bool UVoyageSubsystem::JumpToPort(bool bSub, int32 Port, double& OutHours)
{
	if (!bLoaded || !Ports.IsValidIndex(Port))
	{
		return false;
	}
	const double Km = JumpKmToPort(bSub, Port);
	OutHours = Km / (FMath::Max(CruiseKn, 1.0) * KmPerNm);
	Route = FVoyageRoute();
	Legs.Reset();
	ItineraryPorts.Reset();
	CurrentLeg = 0;
	AlongKm = 0.0;
	bFreeSail = false;
	Warp = 1.f;
	State = EVoyageState::None;
	ClearSavedVoyage();
	UtcNow += FTimespan::FromHours(OutHours);
	Lon = Ports[Port].Lon;
	Lat = Ports[Port].Lat;
	if (bSub)
	{
		SetSubAtPort(Port);
	}
	else
	{
		ShipAtPort = Port;
	}
	SaveLocation(bSub);
	UE_LOG(LogVoyage, Log, TEXT("Jump: %s to %s, %.0f km, clock +%.1f h -> UTC %s"), bSub ? TEXT("submarine") : TEXT("cruise ship"),
		*Ports[Port].Name, Km, OutHours, *UtcNow.ToString(TEXT("%Y-%m-%d %H:%M")));
	return true;
}

bool UVoyageSubsystem::JumpToPoint(double InLon, double InLat, double& OutHours)
{
	const double Km = JumpKmToPoint(true, InLon, InLat);
	OutHours = Km / (FMath::Max(CruiseKn, 1.0) * KmPerNm);
	const double Hdg = HeadingDeg;
	ClearSavedVoyage();
	UtcNow += FTimespan::FromHours(OutHours);
	if (!StartFreeSailAt(InLon, InLat, Hdg))
	{
		return false;
	}
	SaveLocation(true);
	UE_LOG(LogVoyage, Log, TEXT("Jump: submarine to sea %.3f %.3f, %.0f km, clock +%.1f h"), InLat, InLon, Km, OutHours);
	return true;
}

int32 UVoyageSubsystem::FindPort(const FString& Name) const
{
	for (const FVoyagePort& P : Ports)
	{
		if (P.Name.Equals(Name, ESearchCase::IgnoreCase))
		{
			return P.Id;
		}
	}
	for (const FVoyagePort& P : Ports)
	{
		if (P.Name.StartsWith(Name, ESearchCase::IgnoreCase))
		{
			return P.Id;
		}
	}
	return INDEX_NONE;
}

// ------------------------------------------------------------------ planning
bool UVoyageSubsystem::PlanRoute(int32 FromPort, int32 ToPort, FVoyageRoute& Out) const
{
	Out = FVoyageRoute();
	if (!bLoaded || !Ports.IsValidIndex(FromPort) || !Ports.IsValidIndex(ToPort) || FromPort == ToPort)
	{
		return false;
	}
	const FVoyagePort& PA = Ports[FromPort];
	const FVoyagePort& PB = Ports[ToPort];
	const int32 S = PA.Node, T = PB.Node;
	const FVector2D TL = Nodes[T];
	auto H = [&](int32 N) { return GreatCircleKm(Nodes[N].X, Nodes[N].Y, TL.X, TL.Y); };

	TArray<double> G;
	G.Init(TNumericLimits<double>::Max(), Nodes.Num());
	TArray<int32> PrevNode, PrevEdge;
	PrevNode.Init(-1, Nodes.Num());
	PrevEdge.Init(-1, Nodes.Num());
	struct FQ { double F; int32 N; bool operator<(const FQ& O) const { return F < O.F; } };
	TArray<FQ> Heap;
	G[S] = 0.0;
	Heap.HeapPush({ H(S), S });
	bool bFound = (S == T);
	while (Heap.Num() && !bFound)
	{
		FQ Top;
		Heap.HeapPop(Top);
		if (Top.N == T)
		{
			bFound = true;
			break;
		}
		if (Top.F - H(Top.N) > G[Top.N] + 1e-6)
		{
			continue;
		}
		for (const TPair<int32, int32>& L : Adj[Top.N])
		{
			const double NG = G[Top.N] + Edges[L.Key].Km;
			if (NG < G[L.Value])
			{
				G[L.Value] = NG;
				PrevNode[L.Value] = Top.N;
				PrevEdge[L.Value] = L.Key;
				Heap.HeapPush({ NG + H(L.Value), L.Value });
			}
		}
	}
	if (!bFound)
	{
		return false;
	}
	// walk back, then lay the edges' points out from the departure port
	TArray<TPair<int32, bool>> Path;   // edge, reversed
	for (int32 N = T; N != S; N = PrevNode[N])
	{
		const int32 Ei = PrevEdge[N];
		Path.Add({ Ei, Edges[Ei].A == N });   // edge stored A->B; we arrive at N: reversed if N is A
	}
	Algo::Reverse(Path);
	Out.FromPort = FromPort;
	Out.ToPort = ToPort;
	Out.Points.Add(FVector2D(PA.Lon, PA.Lat));
	for (const TPair<int32, bool>& P : Path)
	{
		const FEdge& E = Edges[P.Key];
		for (int32 k = 0; k < E.NumPts; ++k)
		{
			const FVector2D Pt = EdgePts[E.FirstPt + (P.Value ? E.NumPts - 1 - k : k)];
			if (Out.Points.Num() == 0 || !Out.Points.Last().Equals(Pt, 1e-6))
			{
				Out.Points.Add(Pt);
			}
		}
		if (E.Pass >= 0)
		{
			Out.Passages.AddUnique(PassNames[E.Pass]);
		}
	}
	Out.Points.Add(FVector2D(PB.Lon, PB.Lat));
	Out.CumKm.SetNum(Out.Points.Num());
	Out.CumKm[0] = 0.0;
	for (int32 i = 1; i < Out.Points.Num(); ++i)
	{
		Out.CumKm[i] = Out.CumKm[i - 1] + GreatCircleKm(Out.Points[i - 1].X, Out.Points[i - 1].Y, Out.Points[i].X, Out.Points[i].Y);
	}
	Out.TotalKm = Out.CumKm.Last();
	return true;
}

void UVoyageSubsystem::ResetLegTelemetry()
{
	LegMaxWindKn = 0.0;
	LegMaxWaveM = 0.0;
	bLegHadStorm = false;
	bLegHadFog = false;
	LegComfortSum = 0.0;
	LegComfortWeight = 0.0;
	PlannedLegHours = Route.IsValid() ? (Route.TotalKm / (FMath::Max(CruiseKn, 1.0) * KmPerNm)) : 0.0;
}

bool UVoyageSubsystem::PlanItinerary(const TArray<int32>& PortIndices, TArray<FVoyageRoute>& OutLegs, double& OutTotalKm) const
{
	OutLegs.Reset();
	OutTotalKm = 0.0;
	if (!bLoaded || PortIndices.Num() < 2 || PortIndices.Num() > VoyageMath::kMaxItineraryPorts)
	{
		return false;
	}
	OutLegs.Reserve(PortIndices.Num() - 1);
	for (int32 i = 0; i + 1 < PortIndices.Num(); ++i)
	{
		const int32 A = PortIndices[i];
		const int32 B = PortIndices[i + 1];
		if (A == B)
		{
			OutLegs.Reset();
			OutTotalKm = 0.0;
			return false;
		}
		FVoyageRoute Leg;
		if (!PlanRoute(A, B, Leg))
		{
			OutLegs.Reset();
			OutTotalKm = 0.0;
			return false;
		}
		OutTotalKm += Leg.TotalKm;
		OutLegs.Add(MoveTemp(Leg));
	}
	return true;
}

bool UVoyageSubsystem::SetItinerary(const TArray<int32>& PortIndices)
{
	TArray<FVoyageRoute> NewLegs;
	double TotalKm = 0.0;
	if (!PlanItinerary(PortIndices, NewLegs, TotalKm) || NewLegs.Num() == 0)
	{
		return false;
	}
	ItineraryPorts = PortIndices;
	Legs = MoveTemp(NewLegs);
	CurrentLeg = 0;
	Route = Legs[0];
	State = EVoyageState::Planned;
	bFreeSail = false;
	if (bHasSaved)
	{
		ClearSavedVoyage();   // a new voyage replaces the one left at sea
	}
	AlongKm = 0.0;
	Lon = Route.Points[0].X;
	Lat = Route.Points[0].Y;
	HeadingDeg = InitialBearingDeg(Lon, Lat, Route.Points[1].X, Route.Points[1].Y);
	UtcNow = FMath::Max(UtcNow, FDateTime::UtcNow());   // v0.27: the clock never runs back (a jump moved it on)
	Warp = 1.f;
	SavedFuelPct = 100.f;
	ResetLegTelemetry();
	{
		FString Chain;
		for (int32 P : ItineraryPorts) { Chain += (Chain.IsEmpty() ? TEXT("") : TEXT(" → ")) + (Ports.IsValidIndex(P) ? Ports[P].Name : FString(TEXT("?"))); }
		double Km = 0.0;
		for (const FVoyageRoute& L : Legs) { Km += L.TotalKm; }
		TripBegin(FString::Printf(TEXT("航海：%s（%d 区間・%.0f km）。港を出ると始まります"), *Chain, Legs.Num(), Km));
	}
	return true;
}

bool UVoyageSubsystem::StartFreeSail(int32 Port, double YawDeg, double OffsetKm)
{
	if (!bLoaded || !Ports.IsValidIndex(Port))
	{
		return false;
	}
	Route = FVoyageRoute();
	Route.FromPort = Port;
	Legs.Reset();
	ItineraryPorts.Reset();
	CurrentLeg = 0;
	AlongKm = 0.0;
	HeadingDeg = FMath::Fmod(YawDeg + 360.0, 360.0);
	Destination(Ports[Port].Lon, Ports[Port].Lat, HeadingDeg, OffsetKm, Lon, Lat);
	UtcNow = FMath::Max(UtcNow, FDateTime::UtcNow());   // v0.27: the clock never runs back (a jump moved it on)
	UtcDeparted = UtcNow;
	Warp = 1.f;
	State = EVoyageState::AtSea;
	bFreeSail = true;
	bHasSeaMark = false;
	ResetLegTelemetry();
	return true;
}

bool UVoyageSubsystem::PlanFromSea(const TArray<int32>& Dest, TArray<int32>& OutPorts, TArray<FVoyageRoute>& OutLegs, double& OutTotalKm) const
{
	OutPorts.Reset();
	OutLegs.Reset();
	OutTotalKm = 0.0;
	if (!bLoaded || Dest.Num() < 1 || Dest.Num() + 1 > VoyageMath::kMaxItineraryPorts || !Ports.IsValidIndex(Dest[0]))
	{
		return false;
	}
	// start ports to try: the few nearest to the ship (the route network joins ports, not points at sea)
	TArray<TPair<double, int32>> Near;
	for (int32 i = 0; i < Ports.Num(); ++i)
	{
		if (i != Dest[0])
		{
			Near.Add(TPair<double, int32>(GreatCircleKm(Lon, Lat, Ports[i].Lon, Ports[i].Lat), i));
		}
	}
	Near.Sort([](const TPair<double, int32>& A, const TPair<double, int32>& B) { return A.Key < B.Key; });
	double Best = 1e18;
	for (int32 c = 0; c < FMath::Min(4, Near.Num()); ++c)
	{
		TArray<int32> P = { Near[c].Value };
		P.Append(Dest);
		TArray<FVoyageRoute> L;
		double T = 0.0;
		if (!PlanItinerary(P, L, T) || L.Num() == 0)
		{
			continue;
		}
		// join the first leg where the way from the ship plus the rest of the leg is shortest
		const FVoyageRoute& R = L[0];
		int32 BestI = 0;
		double BestCost = 1e18;
		for (int32 i = 0; i < R.Points.Num(); ++i)
		{
			const double Cost = GreatCircleKm(Lon, Lat, R.Points[i].X, R.Points[i].Y) + (R.TotalKm - R.CumKm[i]);
			if (Cost < BestCost)
			{
				BestCost = Cost;
				BestI = i;
			}
		}
		const double Total = BestCost + (T - R.TotalKm);
		if (Total >= Best)
		{
			continue;
		}
		Best = Total;
		FVoyageRoute First = R;
		First.Points.Reset();
		First.Points.Add(FVector2D(Lon, Lat));
		for (int32 i = BestI; i < R.Points.Num(); ++i)
		{
			if (i < R.Points.Num() - 1 && GreatCircleKm(Lon, Lat, R.Points[i].X, R.Points[i].Y) < 0.05)
			{
				continue;   // the ship is on this point already
			}
			First.Points.Add(R.Points[i]);
		}
		if (First.Points.Num() < 2)
		{
			First.Points.Add(R.Points.Last());
		}
		First.CumKm.SetNum(First.Points.Num());
		First.CumKm[0] = 0.0;
		for (int32 i = 1; i < First.Points.Num(); ++i)
		{
			First.CumKm[i] = First.CumKm[i - 1] + GreatCircleKm(First.Points[i - 1].X, First.Points[i - 1].Y, First.Points[i].X, First.Points[i].Y);
		}
		First.TotalKm = First.CumKm.Last();
		L[0] = First;
		OutPorts = P;
		OutLegs = L;
		OutTotalKm = 0.0;
		for (const FVoyageRoute& Leg : OutLegs)
		{
			OutTotalKm += Leg.TotalKm;
		}
	}
	return OutLegs.Num() > 0;
}

bool UVoyageSubsystem::SetItineraryFromSea(const TArray<int32>& Dest)
{
	TArray<int32> P;
	TArray<FVoyageRoute> L;
	double T = 0.0;
	if (State != EVoyageState::AtSea || !PlanFromSea(Dest, P, L, T))
	{
		return false;
	}
	ItineraryPorts = P;
	Legs = MoveTemp(L);
	CurrentLeg = 0;
	Route = Legs[0];
	AlongKm = 0.0;
	bFreeSail = false;
	bHasSeaMark = false;
	UtcDeparted = UtcNow;
	Warp = 1.f;
	SavedFuelPct = 100.f;
	ResetLegTelemetry();
	UE_LOG(LogVoyage, Log, TEXT("Voyage: from the sea to %s (%d legs, %.0f km)"), *Ports[Dest.Last()].Name, Legs.Num(), T);
	{
		FString Chain;
		for (int32 Pi : ItineraryPorts) { Chain += (Chain.IsEmpty() ? TEXT("") : TEXT(" → ")) + (Ports.IsValidIndex(Pi) ? Ports[Pi].Name : FString(TEXT("?"))); }
		TripBegin(FString::Printf(TEXT("いまの位置から港へ：%s（%d 区間・%.0f km）"), *Chain, Legs.Num(), T));
	}
	return true;
}

bool UVoyageSubsystem::SetVoyage(int32 FromPort, int32 ToPort)
{
	return SetItinerary({ FromPort, ToPort });
}

bool UVoyageSubsystem::HasNextLeg() const
{
	return Legs.Num() > 0 && CurrentLeg >= 0 && CurrentLeg + 1 < Legs.Num();
}

bool UVoyageSubsystem::AdvanceToNextLeg()
{
	if (!HasNextLeg())
	{
		return false;
	}
	++CurrentLeg;
	Route = Legs[CurrentLeg];
	State = EVoyageState::Planned;
	AlongKm = 0.0;
	Lon = Route.Points[0].X;
	Lat = Route.Points[0].Y;
	HeadingDeg = InitialBearingDeg(Lon, Lat, Route.Points[1].X, Route.Points[1].Y);
	Warp = 1.f;
	ResetLegTelemetry();
	return true;
}

double UVoyageSubsystem::TotalItineraryKm() const
{
	if (Legs.Num() == 0)
	{
		return Route.TotalKm;
	}
	double Sum = 0.0;
	for (const FVoyageRoute& L : Legs)
	{
		Sum += L.TotalKm;
	}
	return Sum;
}

double UVoyageSubsystem::ItineraryRemainingKm() const
{
	if (Legs.Num() == 0)
	{
		return RemainingKm();
	}
	double Rem = RemainingKm();
	for (int32 k = FMath::Max(0, CurrentLeg + 1); k < Legs.Num(); ++k)
	{
		Rem += Legs[k].TotalKm;
	}
	return Rem;
}

bool UVoyageSubsystem::GetSeaEdgeEndpoints(int32 EdgeIndex, FVector2D& OutLonLatA, FVector2D& OutLonLatB, double& OutKm, FString& OutPassage) const
{
	if (!Edges.IsValidIndex(EdgeIndex))
	{
		return false;
	}
	const FEdge& E = Edges[EdgeIndex];
	if (!Nodes.IsValidIndex(E.A) || !Nodes.IsValidIndex(E.B))
	{
		return false;
	}
	OutLonLatA = Nodes[E.A];
	OutLonLatB = Nodes[E.B];
	OutKm = double(E.Km);
	OutPassage = (E.Pass >= 0 && PassNames.IsValidIndex(E.Pass)) ? PassNames[E.Pass] : FString();
	return true;
}

bool UVoyageSubsystem::GetSeaEdgePolyline(int32 EdgeIndex, TArray<FVector2D>& OutLonLatPts) const
{
	OutLonLatPts.Reset();
	if (!Edges.IsValidIndex(EdgeIndex))
	{
		return false;
	}
	const FEdge& E = Edges[EdgeIndex];
	if (E.NumPts < 2 || E.FirstPt < 0 || E.FirstPt + E.NumPts > EdgePts.Num())
	{
		return false;
	}
	OutLonLatPts.Reserve(E.NumPts);
	for (int32 k = 0; k < E.NumPts; ++k)
	{
		OutLonLatPts.Add(EdgePts[E.FirstPt + k]);
	}
	return OutLonLatPts.Num() >= 2;
}

void UVoyageSubsystem::Depart()
{
	if (State == EVoyageState::Planned)
	{
		State = EVoyageState::AtSea;
		UtcDeparted = UtcNow;
		ResetLegTelemetry();
	}
}

// ------------------------------------------------------------------ sailing
namespace
{
	// the land of the world map (SourceArt/Tools/phase16/build_land_vec.py -> land_50m.bin), for the way to the set point
	const SeaPathMath::FLandPolys& SeaPathLand()
	{
		static SeaPathMath::FLandPolys L;
		static bool bTried = false;
		if (bTried)
		{
			return L;
		}
		bTried = true;
		TArray<uint8> B;
		const FString Path = FPaths::ProjectContentDir() / TEXT("CruiseShip/World/Data/land_50m.bin");
		if (!FFileHelper::LoadFileToArray(B, *Path) || B.Num() < 8 || FMemory::Memcmp(B.GetData(), "LND1", 4) != 0)
		{
			UE_LOG(LogVoyage, Warning, TEXT("Voyage: no land_50m.bin for the way to the set point (%s)"), *Path);
			return L;
		}
		int64 O = 4;
		auto Rd = [&](void* Dst, int64 N) { if (O + N > B.Num()) { return false; } FMemory::Memcpy(Dst, B.GetData() + O, N); O += N; return true; };
		int32 NP = 0;
		Rd(&NP, 4);
		for (int32 k = 0; k < NP; ++k)
		{
			float Box[4];
			int32 H[3];
			if (!Rd(Box, 16) || !Rd(H, 12) || H[0] < 0 || H[1] < 0 || H[2] < 0) { break; }
			SeaPathMath::FLandPolys::FPoly Q{ Box[0], Box[1], Box[2], Box[3], int32_t(L.V.size() / 2), {} };
			Q.Rings.resize(H[2]);
			if (!Rd(Q.Rings.data(), 4 * int64(H[2]))) { break; }
			const size_t V0 = L.V.size();
			L.V.resize(V0 + 2 * size_t(H[0]));
			if (!Rd(L.V.data() + V0, 8 * int64(H[0]))) { break; }
			O += 12 * int64(H[1]);   // the triangles are for drawing only
			L.P.push_back(MoveTemp(Q));
		}
		UE_LOG(LogVoyage, Log, TEXT("Voyage: land for the sea way: %d polygons, %d vertices"), int32(L.P.size()), int32(L.V.size() / 2));
		return L;
	}
}

int32 UVoyageSubsystem::PlanMarkPath()
{
	using namespace SeaPathMath;
	MarkPath.Reset();
	MarkPathIdx = 0;
	MarkCheckKm = 0.0;
	const FLandPolys& Land = SeaPathLand();
	if (Land.P.empty())
	{
		MarkGrid.Reset();
		MarkGridClear.Reset();
		MarkPath.Add(FVector2D(MarkLon, MarkLat));
		return 3;
	}
	const double T0 = FPlatformTime::Seconds();
	std::vector<FLL> Way;
	FLL To;
	TSharedPtr<FGrid> G = MakeShared<FGrid>();
	const EPathResult R = PlanSeaPath(Land, { Lon, Lat }, { MarkLon, MarkLat }, Way, To, *G);
	if (R == EPathResult::NoWay || Way.empty())
	{
		MarkGrid.Reset();
		MarkGridClear.Reset();
		MarkPath.Add(FVector2D(MarkLon, MarkLat));
		UE_LOG(LogVoyage, Warning, TEXT("Voyage: no way by sea to the set point found, straight"));
		return 3;
	}
	MarkGrid = G;
	MarkGridClear = MakeShared<FGrid>(Dilate(*G));
	if (R == EPathResult::MarkOnLand)
	{
		MarkLon = To.Lon;
		MarkLat = To.Lat;
	}
	for (const FLL& P : Way)
	{
		MarkPath.Add(FVector2D(P.Lon, P.Lat));
	}
	double Km = 0.0;
	FVector2D Prev(Lon, Lat);
	for (const FVector2D& P : MarkPath)
	{
		Km += GreatCircleKm(Prev.X, Prev.Y, P.X, P.Y);
		Prev = P;
	}
	UE_LOG(LogVoyage, Log, TEXT("Voyage: way to the set point: %s, %d waypoints, %.1f km (straight %.1f km), grid %dx%d, %.0f ms"),
		R == EPathResult::Direct ? TEXT("straight") : (R == EPathResult::AroundLand ? TEXT("round the land") : TEXT("point on land, moved to the water")),
		MarkPath.Num(), Km, GreatCircleKm(Lon, Lat, MarkLon, MarkLat), G->NX, G->NY, (FPlatformTime::Seconds() - T0) * 1000.0);
	return R == EPathResult::Direct ? 0 : (R == EPathResult::AroundLand ? 1 : 2);
}

bool UVoyageSubsystem::MarkLineClear(double FromLon, double FromLat, const FVector2D& To) const
{
	if (!MarkGrid.IsValid() || !MarkGrid->Valid() || !MarkGridClear.IsValid())
	{
		return true;
	}
	const SeaPathMath::FGrid& G = *MarkGridClear;
	const double Ref = G.Lon0 + 0.5 * G.NX * G.DLon;
	const SeaPathMath::FLL A{ SeaPathMath::LonNear(FromLon, Ref), FromLat }, B{ SeaPathMath::LonNear(To.X, Ref), To.Y };
	// the vessel close inshore (the 1:50m coast, the margin of a cell) and the set point by the shore: their ends are not looked at
	const bool bLast = MarkPath.Num() > 0 && To.Equals(MarkPath.Last());
	return G.Inside(A.Lon, A.Lat) && SeaPathMath::ClearLine(G, A, B, 1.5, bLast ? 1.5 : 0.0);
}

void UVoyageSubsystem::UpdateMarkPath(double SailedKm)
{
	if (!bFreeSail || !bHasSeaMark || MarkPath.Num() == 0)
	{
		return;
	}
	// on to the next waypoint: close to this one, or the one after it in clear sight
	for (int32 Guard = 0; Guard < 8 && MarkPathIdx < MarkPath.Num() - 1; ++Guard)
	{
		const FVector2D& W = MarkPath[MarkPathIdx];
		if (GreatCircleKm(Lon, Lat, W.X, W.Y) < 1.5 || MarkLineClear(Lon, Lat, MarkPath[MarkPathIdx + 1]))
		{
			++MarkPathIdx;
			continue;
		}
		break;
	}
	// every 2 km sailed: the land in the way (pushed off by a task, an evasion) -> plan again from here
	MarkCheckKm += SailedKm;
	if (MarkCheckKm >= 2.0)
	{
		MarkCheckKm = 0.0;
		if (MarkGrid.IsValid() && !MarkLineClear(Lon, Lat, MarkPath[MarkPathIdx]))
		{
			UE_LOG(LogVoyage, Log, TEXT("Voyage: land between the vessel and the next waypoint, planning the way to the set point again"));
			PlanMarkPath();
			TripLog(FString::Printf(TEXT("次の変針点との間に陸があるので道筋を引き直しました（変針点 %d、残り %.1f km）"), MarkPath.Num() - 1, MarkRemainingKm()));
			TripMarkIdx = MarkPathIdx;
		}
	}
}

bool UVoyageSubsystem::SetSeaMark(double InLon, double InLat)
{
	if (State != EVoyageState::AtSea || !bFreeSail)
	{
		return false;
	}
	MarkLon = FMath::Wrap(InLon, -180.0, 180.0);
	MarkLat = FMath::Clamp(InLat, -85.0, 85.0);
	bHasSeaMark = true;
	UE_LOG(LogVoyage, Log, TEXT("Voyage: sea mark %.4f, %.4f (%.1f km, bearing %.0f)"), MarkLat, MarkLon,
		GreatCircleKm(Lon, Lat, MarkLon, MarkLat), InitialBearingDeg(Lon, Lat, MarkLon, MarkLat));
	SeaMarkResult = PlanMarkPath();
	{
		static const TCHAR* How[4] = { TEXT("まっすぐ"), TEXT("陸を避けて回る"), TEXT("陸の上だったのでそばの海に"), TEXT("海の道が見つからずまっすぐ") };
		TripBegin(FString::Printf(TEXT("設定地点 %.4f°N %.4f°E（%s・道のり %.1f km・まっすぐなら %.1f km）"), MarkLat, MarkLon,
			How[FMath::Clamp(SeaMarkResult, 0, 3)], MarkRemainingKm(), GreatCircleKm(Lon, Lat, MarkLon, MarkLat)));
		for (int32 I = 0; I < MarkPath.Num(); ++I)
		{
			TripLog(FString::Printf(TEXT("  %s %d：%.4f°N %.4f°E"), I + 1 == MarkPath.Num() ? TEXT("設定地点") : TEXT("変針点"), I + 1, MarkPath[I].Y, MarkPath[I].X));
		}
	}
	return true;
}

bool UVoyageSubsystem::CourseToSteer(double& OutDeg, double& OutKm, double& OutAimLon, double& OutAimLat) const
{
	if (State != EVoyageState::AtSea)
	{
		return false;
	}
	if (!bFreeSail && Route.IsValid())
	{
		double B = 0.0;
		PointAlongRoute(CrewMath::CourseAimAlongKm(float(AlongKm), float(Route.TotalKm)), OutAimLon, OutAimLat, B);
		// right on the aim point (the end of the leg): the route's own bearing there
		OutDeg = GreatCircleKm(Lon, Lat, OutAimLon, OutAimLat) < 0.2 ? B : InitialBearingDeg(Lon, Lat, OutAimLon, OutAimLat);
		OutDeg = FMath::Fmod(OutDeg + 360.0, 360.0);
		OutKm = RemainingKm();
		return true;
	}
	if (bFreeSail && bHasSeaMark)
	{
		// the next waypoint of the way round the land (the point itself on the last leg)
		const int32 I = MarkPath.IsValidIndex(MarkPathIdx) ? MarkPathIdx : INDEX_NONE;
		OutAimLon = I != INDEX_NONE ? MarkPath[I].X : MarkLon;
		OutAimLat = I != INDEX_NONE ? MarkPath[I].Y : MarkLat;
		OutDeg = FMath::Fmod(InitialBearingDeg(Lon, Lat, OutAimLon, OutAimLat) + 360.0, 360.0);
		OutKm = GreatCircleKm(Lon, Lat, OutAimLon, OutAimLat);
		for (int32 K = FMath::Max(0, I) + 1; I != INDEX_NONE && K < MarkPath.Num(); ++K)
		{
			OutKm += GreatCircleKm(MarkPath[K - 1].X, MarkPath[K - 1].Y, MarkPath[K].X, MarkPath[K].Y);
		}
		return true;
	}
	return false;
}

FString UVoyageSubsystem::CourseTargetName() const
{
	if (State != EVoyageState::AtSea)
	{
		return FString();
	}
	if (!bFreeSail && Route.IsValid() && Ports.IsValidIndex(Route.ToPort))
	{
		return Ports[Route.ToPort].Name;
	}
	return bFreeSail && bHasSeaMark ? FString(TEXT("設定地点")) : FString();
}

void UVoyageSubsystem::PointAlongRoute(double Km, double& OutLon, double& OutLat, double& OutBearing) const
{
	const TArray<double>& C = Route.CumKm;
	Km = FMath::Clamp(Km, 0.0, Route.TotalKm);
	int32 i = Algo::UpperBound(C, Km) - 1;
	i = FMath::Clamp(i, 0, C.Num() - 2);
	const FVector2D A = Route.Points[i], B = Route.Points[i + 1];
	OutBearing = InitialBearingDeg(A.X, A.Y, B.X, B.Y);
	Destination(A.X, A.Y, OutBearing, Km - C[i], OutLon, OutLat);
}

bool UVoyageSubsystem::AdvanceAlongRoute(double Hours)
{
	if (State != EVoyageState::AtSea || !Route.IsValid())
	{
		return false;
	}
	AlongKm = FMath::Min(Route.TotalKm, AlongKm + CruiseKn * KmPerNm * Hours);
	PointAlongRoute(AlongKm, Lon, Lat, HeadingDeg);
	UtcNow += FTimespan::FromHours(Hours);
	if (AlongKm >= Route.TotalKm - 1e-3)
	{
		State = EVoyageState::Arrived;
		return true;
	}
	return false;
}

double UVoyageSubsystem::MarkRemainingKm() const
{
	if (!bFreeSail || !bHasSeaMark || !MarkPath.IsValidIndex(MarkPathIdx))
	{
		return -1.0;
	}
	double Km = GreatCircleKm(Lon, Lat, MarkPath[MarkPathIdx].X, MarkPath[MarkPathIdx].Y);
	for (int32 K = MarkPathIdx + 1; K < MarkPath.Num(); ++K)
	{
		Km += GreatCircleKm(MarkPath[K - 1].X, MarkPath[K - 1].Y, MarkPath[K].X, MarkPath[K].Y);
	}
	return Km;
}

bool UVoyageSubsystem::AdvanceAlongMark(double Hours)
{
	if (State != EVoyageState::AtSea || !bFreeSail || !bHasSeaMark || !MarkPath.IsValidIndex(MarkPathIdx))
	{
		return true;
	}
	// the cruise speed along the waypoints, but no closer to the point than the warp's stop
	double Km = FMath::Min(CruiseKn * KmPerNm * Hours, FMath::Max(0.0, MarkRemainingKm() - MarkSkipStopKm));
	UtcNow += FTimespan::FromHours(Hours);
	while (Km > 1e-6 && MarkPath.IsValidIndex(MarkPathIdx))
	{
		const FVector2D& W = MarkPath[MarkPathIdx];
		const double ToW = GreatCircleKm(Lon, Lat, W.X, W.Y);
		HeadingDeg = FMath::Fmod(InitialBearingDeg(Lon, Lat, W.X, W.Y) + 360.0, 360.0);
		if (Km < ToW)
		{
			Destination(Lon, Lat, HeadingDeg, Km, Lon, Lat);
			break;
		}
		Lon = W.X;
		Lat = W.Y;
		Km -= ToW;
		if (MarkPathIdx < MarkPath.Num() - 1)
		{
			++MarkPathIdx;
		}
		else
		{
			break;
		}
	}
	if (MarkPath.IsValidIndex(MarkPathIdx))
	{
		const FVector2D& W = MarkPath[MarkPathIdx];
		HeadingDeg = FMath::Fmod(InitialBearingDeg(Lon, Lat, W.X, W.Y) + 360.0, 360.0);
	}
	MarkCheckKm = 0.0;
	return MarkRemainingKm() <= MarkSkipStopKm + 0.05;
}

void UVoyageSubsystem::IntegrateLive(float GameSeconds, float SpeedKn, float YawDeg)
{
	if (State != EVoyageState::AtSea)
	{
		return;
	}
	const double Km = SpeedKn * KmPerNm * GameSeconds / 3600.0;
	HeadingDeg = FMath::Fmod(double(YawDeg) + 360.0, 360.0);
	Destination(Lon, Lat, HeadingDeg, Km, Lon, Lat);
	UtcNow += FTimespan::FromSeconds(GameSeconds);
	UpdateMarkPath(Km);
	// progress along the route: the ship's distance made good projected on the route's current leg
	if (Route.IsValid())
	{
		double L, La, B;
		PointAlongRoute(AlongKm, L, La, B);
		const double Ahead = Km * FMath::Cos(FMath::DegreesToRadians(HeadingDeg - B));
		AlongKm = FMath::Clamp(AlongKm + Ahead, 0.0, Route.TotalKm);
	}
}

void UVoyageSubsystem::SetWarp(float NewWarp)
{
	Warp = FMath::Clamp(NewWarp, 1.f, 1000.f);
}

void UVoyageSubsystem::Tick(float DeltaTime)
{
	TripWatch();
	// keep the voyage safe: every minute of real time at sea (the save also happens on quitting)
	AutoSaveTimer -= FApp::GetDeltaTime();
	if (State == EVoyageState::AtSea && !bFreeSail && AutoSaveTimer <= 0.0)
	{
		AutoSaveTimer = 60.0;
		SaveVoyage();
	}
	if (State == EVoyageState::AtSea && bFreeSail)
	{
		if (!bHasSeaMark || MarkPath.Num() == 0)
		{
			Warp = 1.f;   // no route to skip along
		}
		else if (Warp >= SkipThreshold && AdvanceAlongMark(double(DeltaTime) * Warp / 3600.0))
		{
			// v0.31.2: along the way round the land to the point at sea; back to x1 close to it
			Warp = 1.f;
			UE_LOG(LogVoyage, Log, TEXT("Voyage: near the set point (%.1f km), warp back to x1. %s"), MarkRemainingKm(), *StatusString());
		}
	}
	else if (State == EVoyageState::AtSea && Warp >= SkipThreshold)
	{
		// Skip mode: the voyage runs on by itself at the cruise speed; back to x1 near the arrival port
		const bool bArrived = AdvanceAlongRoute(double(DeltaTime) * Warp / 3600.0);
		if (bArrived || RemainingKm() < ApproachKm)
		{
			Warp = 1.f;
			UE_LOG(LogVoyage, Log, TEXT("Voyage: approaching %s, warp back to x1. %s"), *Ports[Route.ToPort].Name, *StatusString());
		}
	}
}

double UVoyageSubsystem::NearestLandKm(double MaxKm) const
{
	using namespace SeaPathMath;
	const double DLat = MaxKm / 111.2, DLon = MaxKm / (111.2 * FMath::Max(0.1, FMath::Cos(FMath::DegreesToRadians(Lat))));
	const int N = 48;
	const FGrid G = Rasterise(SeaPathLand(), Lon - DLon, Lat - DLat, Lon + DLon, Lat + DLat, N, N);
	double Best = MaxKm + 1.0;
	for (int J = 0; J < N; ++J)
	{
		for (int I = 0; I < N; ++I)
		{
			if (G.Land[size_t(J) * N + I])
			{
				const FLL C = G.Centre(I, J);
				Best = FMath::Min(Best, GreatCircleKm(Lon, Lat, C.Lon, C.Lat));
			}
		}
	}
	return Best;
}

// ------------------------------------------------------------------ the log of a voyage (v0.32)
FString UVoyageSubsystem::TripPositionLine() const
{
	FString L = FString::Printf(TEXT("位置 %.4f°%s %.4f°%s  針路 %03.0f°"), FMath::Abs(Lat), Lat >= 0 ? TEXT("N") : TEXT("S"),
		FMath::Abs(Lon), Lon >= 0 ? TEXT("E") : TEXT("W"), HeadingDeg);
	double Deg = 0.0, Km = 0.0, ALon = 0.0, ALat = 0.0;
	if (CourseToSteer(Deg, Km, ALon, ALat))
	{
		L += FString::Printf(TEXT("  設定針路 %03.0f°"), Deg);
		if (bFreeSail && bHasSeaMark && MarkPath.Num() > 1)
		{
			L += FString::Printf(TEXT("（変針点 %d/%d へ）"), FMath::Min(MarkPathIdx + 1, MarkPath.Num()), MarkPath.Num());
		}
		L += FString::Printf(TEXT("  残り %.1f km"), Km);
	}
	else if (State == EVoyageState::Planned)
	{
		L += TEXT("  （港の中・出港前）");
	}
	L += FString::Printf(TEXT("  早送り ×%.0f"), Warp);
	if (!TripVessel.IsEmpty())
	{
		L += TEXT("  | ") + TripVessel;
	}
	return L;
}

void UVoyageSubsystem::TripBegin(const FString& What)
{
	if (IsTripLogging())
	{
		TripEnd(TEXT("新しい目的地を設定したので、この記録を終えます"));
	}
	const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("VoyageLogs"));
	IFileManager& FM = IFileManager::Get();
	FM.MakeDirectory(*Dir, true);
	// keep the last 50 logs
	TArray<FString> Old;
	FM.FindFiles(Old, *(Dir / TEXT("voyage_*.txt")), true, false);
	Old.Sort();
	for (int32 I = 0; I + 49 < Old.Num(); ++I)
	{
		FM.Delete(*(Dir / Old[I]));
	}
	const FDateTime Now = FDateTime::Now();
	TripPath = Dir / FString::Printf(TEXT("voyage_%s.txt"), *Now.ToString(TEXT("%Y%m%d_%H%M%S")));
	LastTripPath = TripPath;
	const FString Head = FString::Printf(TEXT("WAVE CREST 航海の記録\r\n始め %s（このパソコンの時刻）  航海の時刻（UTC）%s\r\n目的地：%s\r\n\r\n"),
		*Now.ToString(TEXT("%Y-%m-%d %H:%M:%S")), *UtcNow.ToString(TEXT("%Y-%m-%d %H:%M")), *What);
	FFileHelper::SaveStringToFile(Head, *TripPath, FFileHelper::EEncodingOptions::ForceUTF8);
	TripLog(TEXT("目的地を設定  ") + TripPositionLine());
	TripSampleT = FPlatformTime::Seconds();
	TripSampleLon = Lon;
	TripSampleLat = Lat;
	TripState = State;
	TripLeg = CurrentLeg;
	TripMarkIdx = MarkPathIdx;
	TripWarp = Warp;
	bTripMark = bFreeSail && bHasSeaMark;
	TripMarkLon = MarkLon;
	TripMarkLat = MarkLat;
	UE_LOG(LogVoyage, Log, TEXT("Voyage: trip log %s"), *TripPath);
}

void UVoyageSubsystem::TripLog(const FString& Line)
{
	if (!IsTripLogging())
	{
		return;
	}
	const FString S = FString::Printf(TEXT("[%s | UTC %s] %s\r\n"), *FDateTime::Now().ToString(TEXT("%H:%M:%S")),
		*UtcNow.ToString(TEXT("%m/%d %H:%M")), *Line);
	FFileHelper::SaveStringToFile(S, *TripPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
}

void UVoyageSubsystem::TripEnd(const FString& Why)
{
	if (!IsTripLogging())
	{
		return;
	}
	TripLog(TripPositionLine());
	TripLog(TEXT("記録の終わり：") + Why);
	UE_LOG(LogVoyage, Log, TEXT("Voyage: trip log closed (%s): %s"), *Why, *TripPath);
	TripPath.Reset();
}

void UVoyageSubsystem::TripWatch()
{
	if (!IsTripLogging())
	{
		return;
	}
	if (State != TripState)
	{
		const EVoyageState Was = TripState;
		TripState = State;
		if (State == EVoyageState::AtSea && Was == EVoyageState::Planned)
		{
			TripLog(TEXT("出港・外洋へ  ") + TripPositionLine());
		}
		else if (State == EVoyageState::Arrived)
		{
			const FString To = Ports.IsValidIndex(Route.ToPort) ? Ports[Route.ToPort].Name : FString(TEXT("?"));
			if (HasNextLeg())
			{
				TripLog(FString::Printf(TEXT("寄港地 %s に到着（区間 %d/%d）"), *To, CurrentLeg + 1, Legs.Num()));
			}
			else
			{
				TripEnd(FString::Printf(TEXT("%s に到着（航海の終わり）"), *To));
				return;
			}
		}
		else if (State == EVoyageState::None)
		{
			TripEnd(TEXT("航海がなくなりました（港へ移動・取りやめ）"));
			return;
		}
	}
	if (CurrentLeg != TripLeg)
	{
		TripLeg = CurrentLeg;
		TripLog(FString::Printf(TEXT("次の区間へ（区間 %d/%d）"), CurrentLeg + 1, FMath::Max(1, Legs.Num())));
	}
	const bool bMark = bFreeSail && bHasSeaMark;
	if (bTripMark && !bMark)
	{
		const bool bReached = GreatCircleKm(Lon, Lat, TripMarkLon, TripMarkLat) < 2.0;
		TripEnd(bReached ? TEXT("設定地点に到着") : TEXT("設定地点がなくなりました（消した・港の航路にした）"));
		return;
	}
	if (bMark && MarkPathIdx != TripMarkIdx)
	{
		TripLog(FString::Printf(TEXT("変針点 %d を過ぎて次へ  "), FMath::Max(1, MarkPathIdx)) + TripPositionLine());
		TripMarkIdx = MarkPathIdx;
	}
	if (!FMath::IsNearlyEqual(Warp, TripWarp))
	{
		TripLog(FString::Printf(TEXT("世界地図の早送り ×%.0f → ×%.0f"), TripWarp, Warp));
		TripWarp = Warp;
	}
	// a position line every 30 s of real time, or every 10 km
	const double NowS = FPlatformTime::Seconds();
	if (NowS - TripSampleT >= 30.0 || GreatCircleKm(Lon, Lat, TripSampleLon, TripSampleLat) >= 10.0)
	{
		TripSampleT = NowS;
		TripSampleLon = Lon;
		TripSampleLat = Lat;
		TripLog(TripPositionLine());
	}
}

void UVoyageSubsystem::GetSun(double& OutElevationDeg, double& OutAzimuthDeg) const
{
	SunPosition(UtcNow, Lon, Lat, OutElevationDeg, OutAzimuthDeg);
}

FString UVoyageSubsystem::StatusString() const
{
	double El, Az;
	GetSun(El, Az);
	const TCHAR* St = State == EVoyageState::None ? TEXT("none") : State == EVoyageState::Planned ? TEXT("planned") : State == EVoyageState::AtSea ? TEXT("at sea") : TEXT("arrived");
	const FString Leg = (Route.IsValid() && Ports.IsValidIndex(Route.FromPort) && Ports.IsValidIndex(Route.ToPort))
		? FString::Printf(TEXT("%s -> %s"), *Ports[Route.FromPort].Name, *Ports[Route.ToPort].Name)
		: TEXT("-");
	const FString Multi = Legs.Num() > 1
		? FString::Printf(TEXT(" (leg %d/%d, total left %.1f nm)"), CurrentLeg + 1, Legs.Num(), ItineraryRemainingKm() / KmPerNm)
		: FString();
	return FString::Printf(TEXT("[%s] %s%s  pos %.4f, %.4f  hdg %03.0f  %.1f / %.1f km (%.1f nm left, ETA %.1f h at %.0f kn)  UTC %s  sun el %.1f az %.0f  warp x%.0f"),
		St, *Leg, *Multi, Lat, Lon, HeadingDeg, AlongKm, Route.TotalKm, RemainingKm() / KmPerNm, EtaHours(), CruiseKn,
		*UtcNow.ToString(TEXT("%Y-%m-%d %H:%M")), El, Az, Warp);
}

// ------------------------------------------------------------------ save
bool UVoyageSubsystem::SaveVoyage(const FString& Slot)
{
	if (bFreeSail)
	{
		return false;   // free sailing is not kept (a voyage left in the save stays)
	}
	UVoyageSaveGame* S = Cast<UVoyageSaveGame>(UGameplayStatics::CreateSaveGameObject(UVoyageSaveGame::StaticClass()));
	S->State = State;
	S->FromPort = Route.FromPort;
	S->ToPort = Route.ToPort;
	S->Lon = Lon;
	S->Lat = Lat;
	S->HeadingDeg = HeadingDeg;
	S->AlongKm = AlongKm;
	S->UtcNow = UtcNow;
	S->UtcDeparted = UtcDeparted;
	S->CruiseKn = CruiseKn;
	S->ItineraryPorts = ItineraryPorts;
	S->CurrentLeg = CurrentLeg;
	S->PlannedLegHours = PlannedLegHours;
	S->LegMaxWindKn = LegMaxWindKn;
	S->LegMaxWaveM = LegMaxWaveM;
	S->bLegHadStorm = bLegHadStorm;
	S->bLegHadFog = bLegHadFog;
	S->LegComfortSum = LegComfortSum;
	S->LegComfortWeight = LegComfortWeight;
	S->SavedFuelPct = SavedFuelPct;
	return UGameplayStatics::SaveGameToSlot(S, Slot, 0);
}

bool UVoyageSubsystem::LoadVoyage(const FString& Slot)
{
	const UVoyageSaveGame* S = Cast<UVoyageSaveGame>(UGameplayStatics::LoadGameFromSlot(Slot, 0));
	if (!S)
	{
		return false;
	}
	if (S->State != EVoyageState::None)
	{
		if (S->ItineraryPorts.Num() >= 2)
		{
			if (!SetItinerary(S->ItineraryPorts))
			{
				return false;
			}
			CurrentLeg = FMath::Clamp(S->CurrentLeg, 0, Legs.Num() - 1);
			Route = Legs[CurrentLeg];
		}
		else if (!SetVoyage(S->FromPort, S->ToPort))
		{
			return false;
		}
	}
	State = S->State;
	bFreeSail = false;
	Lon = S->Lon;
	Lat = S->Lat;
	HeadingDeg = S->HeadingDeg;
	AlongKm = S->AlongKm;
	UtcNow = S->UtcNow;
	UtcDeparted = S->UtcDeparted;
	CruiseKn = S->CruiseKn;
	Warp = 1.f;
	PlannedLegHours = S->PlannedLegHours > 0.0
		? S->PlannedLegHours
		: (Route.IsValid() ? Route.TotalKm / (FMath::Max(CruiseKn, 1.0) * KmPerNm) : 0.0);
	LegMaxWindKn = S->LegMaxWindKn;
	LegMaxWaveM = S->LegMaxWaveM;
	bLegHadStorm = S->bLegHadStorm;
	bLegHadFog = S->bLegHadFog;
	LegComfortSum = S->LegComfortSum;
	LegComfortWeight = S->LegComfortWeight;
	SavedFuelPct = FMath::Clamp(S->SavedFuelPct, 0.f, 100.f);
	return true;
}

// ------------------------------------------------------------------ console
void UVoyageSubsystem::RegisterCommands()
{
	IConsoleManager& CM = IConsoleManager::Get();
	auto Add = [&](const TCHAR* Name, const TCHAR* Help, TFunction<void(const TArray<FString>&)> Fn)
	{
		if (!CM.FindConsoleObject(Name))
		{
			Commands.Add(CM.RegisterConsoleCommand(Name, Help, FConsoleCommandWithArgsDelegate::CreateLambda(Fn), ECVF_Default));
		}
	};
	Add(TEXT("Voyage.Ports"), TEXT("List ports (optional name filter)"), [this](const TArray<FString>& A)
	{
		int32 N = 0;
		for (const FVoyagePort& P : Ports)
		{
			if (A.Num() == 0 || P.Name.Contains(A[0]))
			{
				UE_LOG(LogVoyage, Log, TEXT("  %3d %-24s %8.3f %8.3f rank %d"), P.Id, *P.Name, P.Lat, P.Lon, P.Rank);
				++N;
			}
		}
		UE_LOG(LogVoyage, Log, TEXT("Voyage.Ports: %d"), N);
	});
	Add(TEXT("Voyage.Mark"), TEXT("Voyage.Mark <lat> <lon> | clear: set the point at sea of free sailing (the submarine's map click + Enter)"), [this](const TArray<FString>& A)
	{
		if (A.Num() >= 1 && A[0].Equals(TEXT("clear"), ESearchCase::IgnoreCase))
		{
			ClearSeaMark();
			UE_LOG(LogVoyage, Log, TEXT("Voyage.Mark: cleared"));
			return;
		}
		if (A.Num() >= 3 && A[0].Equals(TEXT("rel"), ESearchCase::IgnoreCase))
		{
			// Voyage.Mark rel <km> <bearing>: a point that far from where the vessel is now
			double MLon = 0.0, MLat = 0.0;
			Destination(Lon, Lat, FCString::Atod(*A[2]), FCString::Atod(*A[1]), MLon, MLat);
			const bool bRelOk = SetSeaMark(MLon, MLat);
			UE_LOG(LogVoyage, Log, TEXT("Voyage.Mark rel %s km %s deg: %s"), *A[1], *A[2], bRelOk ? TEXT("ok") : TEXT("refused (only while sailing free)"));
			return;
		}
		if (A.Num() < 2)
		{
			UE_LOG(LogVoyage, Warning, TEXT("usage: Voyage.Mark <lat> <lon> | rel <km> <bearing> | clear"));
			return;
		}
		const bool bOk = SetSeaMark(FCString::Atod(*A[1]), FCString::Atod(*A[0]));
		UE_LOG(LogVoyage, Log, TEXT("Voyage.Mark %s %s: %s"), *A[0], *A[1], bOk ? TEXT("ok") : TEXT("refused (only while sailing free)"));
	});
	Add(TEXT("Voyage.Plan"), TEXT("Voyage.Plan <port1> <port2> [port3..port7]: plan and set the voyage (2..7 ports)"), [this](const TArray<FString>& A)
	{
		if (A.Num() < 2 || A.Num() > VoyageMath::kMaxItineraryPorts)
		{
			UE_LOG(LogVoyage, Warning, TEXT("usage: Voyage.Plan <from> <to> [via...] (2..%d ports)"), VoyageMath::kMaxItineraryPorts);
			return;
		}
		TArray<int32> Ids;
		Ids.Reserve(A.Num());
		for (const FString& Arg : A)
		{
			Ids.Add(FindPort(Arg.Replace(TEXT("_"), TEXT(" "))));
		}
		const double T0 = FPlatformTime::Seconds();
		const bool bOk = SetItinerary(Ids);
		UE_LOG(LogVoyage, Log, TEXT("Voyage.Plan (%d ports): %s (%.1f ms) %d legs, total %.1f km"), A.Num(), bOk ? TEXT("ok") : TEXT("FAILED"),
			(FPlatformTime::Seconds() - T0) * 1000.0, Legs.Num(), TotalItineraryKm());
		if (bOk) { UE_LOG(LogVoyage, Log, TEXT("%s"), *StatusString()); }
	});
	// development: run a console command a few seconds later (-ExecCmds all run on the first frame; a test needs e.g. the
	// submarine to exist before the voyage departs). Voyage.Later 8 Voyage.Skip 37.4
	Add(TEXT("Voyage.Later"), TEXT("Voyage.Later <seconds> <command...>: run a console command after a delay (development)"), [this](const TArray<FString>& A)
	{
		if (A.Num() < 2)
		{
			return;
		}
		const float Delay = FCString::Atof(*A[0]);
		FString Cmd;
		for (int32 I = 1; I < A.Num(); ++I)
		{
			Cmd += (I > 1 ? TEXT(" ") : TEXT("")) + A[I];
		}
		TWeakObjectPtr<UVoyageSubsystem> Self(this);
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Self, Cmd](float) -> bool
		{
			if (UVoyageSubsystem* S = Self.Get())
			{
				if (UGameInstance* GI = S->GetGameInstance())
				{
					if (UWorld* W = GI->GetWorld())
					{
						UE_LOG(LogVoyage, Log, TEXT("Voyage.Later: %s"), *Cmd);
						GEngine->Exec(W, *Cmd);
					}
				}
			}
			return false;
		}), Delay);
	});
	Add(TEXT("Voyage.Depart"), TEXT("Leave port"), [this](const TArray<FString>&) { Depart(); UE_LOG(LogVoyage, Log, TEXT("%s"), *StatusString()); });
	Add(TEXT("Voyage.FromSea"), TEXT("Voyage.FromSea <port> [port...]: while free sailing, a voyage from the ship's position"), [this](const TArray<FString>& A)
	{
		TArray<int32> Dest;
		for (const FString& N : A)
		{
			const int32 P = FindPort(N);
			if (P != INDEX_NONE)
			{
				Dest.Add(P);
			}
		}
		const bool bOk = bFreeSail && SetItineraryFromSea(Dest);
		UE_LOG(LogVoyage, Log, TEXT("Voyage.FromSea %s: %s"), bOk ? TEXT("ok") : TEXT("failed (free sailing? ports?)"), *StatusString());
	});
	Add(TEXT("Voyage.Warp"), TEXT("Voyage.Warp <x>: time warp (>= 10 advances along the route by itself)"), [this](const TArray<FString>& A)
	{
		SetWarp(A.Num() ? FCString::Atof(*A[0]) : 1.f);
		UE_LOG(LogVoyage, Log, TEXT("%s"), *StatusString());
	});
	Add(TEXT("Voyage.Skip"), TEXT("Voyage.Skip <hours>: advance the voyage along the route at once"), [this](const TArray<FString>& A)
	{
		AdvanceAlongRoute(A.Num() ? FCString::Atod(*A[0]) : 1.0);
		UE_LOG(LogVoyage, Log, TEXT("%s"), *StatusString());
	});
	Add(TEXT("Voyage.Fuel"), TEXT("Voyage.Fuel <pct>: set the open-sea fuel (development; tests the 15% / 0% warnings)"), [this](const TArray<FString>& A)
	{
		PendingFuelPct = FMath::Clamp(A.Num() ? FCString::Atof(*A[0]) : 100.f, 0.f, 100.f);
		UE_LOG(LogVoyage, Log, TEXT("Voyage.Fuel -> %.1f%%"), PendingFuelPct);
	});
	Add(TEXT("Voyage.TripLog"), TEXT("Print the path of the voyage's log (航海の記録)"), [this](const TArray<FString>&)
	{
		UE_LOG(LogVoyage, Log, TEXT("Voyage: trip log open=%d %s (last %s)"), IsTripLogging() ? 1 : 0, *TripPath, *LastTripPath);
	});
	Add(TEXT("Voyage.Status"), TEXT("Print the voyage state"), [this](const TArray<FString>&) { UE_LOG(LogVoyage, Log, TEXT("%s"), *StatusString()); });
	Add(TEXT("Voyage.Save"), TEXT("Save the voyage"), [this](const TArray<FString>&) { UE_LOG(LogVoyage, Log, TEXT("Voyage.Save %d"), SaveVoyage() ? 1 : 0); });
	Add(TEXT("Voyage.Load"), TEXT("Load the voyage"), [this](const TArray<FString>&)
	{
		UE_LOG(LogVoyage, Log, TEXT("Voyage.Load %d %s"), LoadVoyage() ? 1 : 0, *StatusString());
	});
	Add(TEXT("Voyage.SelfTest"), TEXT("Check the maths, multi-leg itinerary, sea-lane graph API, and a few routes"), [this](const TArray<FString>&)
	{
		// Tokyo -> London great circle ~9,560 km; bearing ~ 330
		UE_LOG(LogVoyage, Log, TEXT("SelfTest gc Tokyo-London %.0f km (expect ~9560), bearing %.1f (expect ~336)"),
			GreatCircleKm(139.69, 35.69, -0.13, 51.51), InitialBearingDeg(139.69, 35.69, -0.13, 51.51));
		double L, La;
		Destination(0.0, 0.0, 90.0, 111.195, L, La);
		UE_LOG(LogVoyage, Log, TEXT("SelfTest dest 1 deg east of 0,0: %.4f, %.4f (expect 1, 0)"), L, La);
		double El, Az;
		SunPosition(FDateTime(2026, 6, 21, 3, 0, 0), 139.69, 35.69, El, Az);   // Tokyo, noon JST at the solstice
		UE_LOG(LogVoyage, Log, TEXT("SelfTest sun Tokyo 2026-06-21 12:00 JST el %.1f (expect ~77) az %.0f (expect ~195: 20 min past solar noon)"), El, Az);
		SunPosition(FDateTime(2026, 12, 21, 12, 0, 0), -0.13, 51.51, El, Az);
		UE_LOG(LogVoyage, Log, TEXT("SelfTest sun London 2026-12-21 12:00 UTC el %.1f (expect ~15) az %.0f (expect ~180)"), El, Az);
		const TCHAR* Pairs[][2] = { { TEXT("Yokohama"), TEXT("Busan") }, { TEXT("Yokohama"), TEXT("Honolulu") }, { TEXT("Southampton"), TEXT("New York") },
			{ TEXT("Miami"), TEXT("Los Angeles") }, { TEXT("Rotterdam"), TEXT("Shanghai") }, { TEXT("Piraeus"), TEXT("Venice") } };
		for (const auto& P : Pairs)
		{
			FVoyageRoute R;
			const double T0 = FPlatformTime::Seconds();
			const bool bOk = PlanRoute(FindPort(P[0]), FindPort(P[1]), R);
			UE_LOG(LogVoyage, Log, TEXT("SelfTest route %s -> %s: %s %.1f km %d pts [%s] %.1f ms"), P[0], P[1], bOk ? TEXT("ok") : TEXT("FAIL"), R.TotalKm,
				R.Points.Num(), *FString::Join(R.Passages, TEXT(",")), (FPlatformTime::Seconds() - T0) * 1000.0);
		}
		// Phase 17: multi-leg itinerary & sea-lane graph read-only API check
		TArray<FVoyageRoute> MultiLegs;
		double MultiKm = 0.0;
		const TArray<int32> MultiIds = { FindPort(TEXT("Yokohama")), FindPort(TEXT("Busan")), FindPort(TEXT("Shanghai")) };
		const bool bMultiOk = PlanItinerary(MultiIds, MultiLegs, MultiKm);
		const double SumKm = (MultiLegs.Num() == 2) ? (MultiLegs[0].TotalKm + MultiLegs[1].TotalKm) : -1.0;
		UE_LOG(LogVoyage, Log, TEXT("SelfTest multi-leg Yokohama->Busan->Shanghai: %s legs=%d total=%.1f km sum=%.1f km"),
			bMultiOk ? TEXT("ok") : TEXT("FAIL"), MultiLegs.Num(), MultiKm, SumKm);
		FVector2D EdgeA, EdgeB;
		double EdgeKm = 0.0;
		FString EdgePass;
		TArray<FVector2D> EdgePoly;
		const bool bEpOk = GetSeaEdgeEndpoints(0, EdgeA, EdgeB, EdgeKm, EdgePass);
		const bool bPolyOk = GetSeaEdgePolyline(0, EdgePoly);
		UE_LOG(LogVoyage, Log, TEXT("SelfTest graph API: nodes=%d edges=%d ports=%d edge0_ep=%d (%.1f km) edge0_poly=%d (%d pts)"),
			GetSeaNodeCount(), GetSeaEdgeCount(), GetPortCount(), bEpOk ? 1 : 0, EdgeKm, bPolyOk ? 1 : 0, EdgePoly.Num());
	});
}
