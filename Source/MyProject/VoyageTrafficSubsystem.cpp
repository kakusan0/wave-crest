#include "VoyageTrafficSubsystem.h"
#include "VoyageSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

UVoyageTrafficSubsystem* UVoyageTrafficSubsystem::Get(const UObject* WorldContext)
{
	if (!WorldContext)
	{
		return nullptr;
	}
	const UWorld* W = WorldContext->GetWorld();
	UGameInstance* GI = W ? W->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UVoyageTrafficSubsystem>() : nullptr;
}

void UVoyageTrafficSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Fleet.Reset();
	ActiveLanes.Reset();
	bInitializedFleet = false;
	bHasLastUtc = false;
}

void UVoyageTrafficSubsystem::Deinitialize()
{
	Fleet.Reset();
	ActiveLanes.Reset();
	bInitializedFleet = false;
	bHasLastUtc = false;
	Super::Deinitialize();
}

TStatId UVoyageTrafficSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UVoyageTrafficSubsystem, STATGROUP_Tickables);
}

void UVoyageTrafficSubsystem::EnsureFleetInitialized()
{
	if (bInitializedFleet)
	{
		return;
	}
	UGameInstance* GI = GetGameInstance();
	UVoyageSubsystem* V = GI ? GI->GetSubsystem<UVoyageSubsystem>() : nullptr;
	if (!V || !V->IsLoaded())
	{
		return;
	}
	const int32 EdgeCount = V->GetSeaEdgeCount();
	if (EdgeCount <= 0)
	{
		return;
	}

	// Deterministic pseudo-random seeding so traffic density is reproducible across runs
	FRandomStream Rng(170300);
	TArray<int32> WeightedPool;
	WeightedPool.Reserve(EdgeCount * 2);

	for (int32 e = 0; e < EdgeCount; ++e)
	{
		FVector2D A, B;
		double Km = 0.0;
		FString Passage;
		if (!V->GetSeaEdgeEndpoints(e, A, B, Km, Passage) || Km < 2.0)
		{
			continue;
		}
		// Give major straits/passages (Malacca, Suez, Gibraltar, English Channel, etc.) higher traffic weight
		const int32 Copies = Passage.IsEmpty() ? 1 : 3;
		for (int32 c = 0; c < Copies; ++c)
		{
			WeightedPool.Add(e);
		}
	}
	if (WeightedPool.Num() == 0)
	{
		return;
	}

	Fleet.Reset();
	ActiveLanes.Reset();
	Fleet.Reserve(VoyageTrafficMath::kTargetGlobalShips);
	ActiveLanes.Reserve(VoyageTrafficMath::kTargetGlobalShips);

	for (int32 i = 0; i < VoyageTrafficMath::kTargetGlobalShips; ++i)
	{
		const int32 PickedEdge = WeightedPool[Rng.RandRange(0, WeightedPool.Num() - 1)];
		TArray<FVector2D> Pts;
		if (!V->GetSeaEdgePolyline(PickedEdge, Pts) || Pts.Num() < 2)
		{
			FVector2D A, B;
			double Km = 0.0;
			FString Pass;
			if (!V->GetSeaEdgeEndpoints(PickedEdge, A, B, Km, Pass))
			{
				continue;
			}
			Pts = { A, B };
		}

		FLaneCache Lane;
		Lane.EdgeIndex = PickedEdge;
		Lane.Points = MoveTemp(Pts);
		Lane.CumKm.Reserve(Lane.Points.Num());
		double Acc = 0.0;
		Lane.CumKm.Add(0.0);
		for (int32 k = 1; k < Lane.Points.Num(); ++k)
		{
			Acc += UVoyageSubsystem::GreatCircleKm(
				Lane.Points[k - 1].X, Lane.Points[k - 1].Y,
				Lane.Points[k].X, Lane.Points[k].Y);
			Lane.CumKm.Add(Acc);
		}
		Lane.TotalKm = FMath::Max(Acc, 1.0);
		const int32 LaneSlot = ActiveLanes.Add(MoveTemp(Lane));

		// Ship class mix: ~50% Container, ~35% Tanker/Bulker, ~15% Mid-size Cruise
		const float Roll = Rng.FRand();
		const VoyageTrafficMath::EShipClass Cls =
			Roll < 0.50f ? VoyageTrafficMath::EShipClass::Container :
			Roll < 0.85f ? VoyageTrafficMath::EShipClass::Tanker :
			               VoyageTrafficMath::EShipClass::Cruise;

		VoyageTrafficMath::FAIShipState S;
		S.Id = i + 1;
		S.ShipClass = Cls;
		S.SpeedKn = VoyageTrafficMath::DefaultSpeedKn(Cls) * double(Rng.FRandRange(0.85f, 1.12f));
		S.LengthM = VoyageTrafficMath::DefaultLengthM(Cls);
		S.EdgeIdx = LaneSlot;
		S.EdgeT = double(Rng.FRand());
		S.Dir = Rng.RandRange(0, 1) == 0 ? 1 : -1;
		SampleEdge(ActiveLanes[LaneSlot], S.EdgeT, S.Dir, S.Lon, S.Lat, S.HeadingDeg);
		Fleet.Add(S);
	}
	bInitializedFleet = Fleet.Num() > 0;
}

void UVoyageTrafficSubsystem::SampleEdge(
	const FLaneCache& Lane, double EdgeT, int8 Dir,
	double& OutLon, double& OutLat, double& OutHeadingDeg) const
{
	if (Lane.Points.Num() < 2 || Lane.CumKm.Num() != Lane.Points.Num())
	{
		OutLon = 0.0;
		OutLat = 0.0;
		OutHeadingDeg = 0.0;
		return;
	}
	const double DistKm = FMath::Clamp(EdgeT, 0.0, 1.0) * Lane.TotalKm;
	int32 Seg = 0;
	while (Seg + 1 < Lane.CumKm.Num() - 1 && Lane.CumKm[Seg + 1] < DistKm)
	{
		++Seg;
	}
	const double SegStart = Lane.CumKm[Seg];
	const double SegLen = FMath::Max(1e-6, Lane.CumKm[Seg + 1] - SegStart);
	const double Alpha = FMath::Clamp((DistKm - SegStart) / SegLen, 0.0, 1.0);
	const FVector2D& P0 = Lane.Points[Seg];
	const FVector2D& P1 = Lane.Points[Seg + 1];
	const double DLon = VoyageTrafficMath::WrapLonDeltaDeg(P1.X - P0.X);
	double Lon = P0.X + DLon * Alpha;
	if (Lon > 180.0) { Lon -= 360.0; }
	if (Lon < -180.0) { Lon += 360.0; }
	OutLon = Lon;
	OutLat = FMath::Lerp(P0.Y, P1.Y, Alpha);
	const double FwdBearing = UVoyageSubsystem::InitialBearingDeg(P0.X, P0.Y, P1.X, P1.Y);
	OutHeadingDeg = (Dir >= 0) ? FwdBearing : VoyageTrafficMath::NormalizeDeg360(FwdBearing + 180.0);
}

void UVoyageTrafficSubsystem::Tick(float DeltaTime)
{
	EnsureFleetInitialized();
	if (!bInitializedFleet || DeltaTime <= 0.f)
	{
		return;
	}
	UGameInstance* GI = GetGameInstance();
	const UVoyageSubsystem* V = GI ? GI->GetSubsystem<UVoyageSubsystem>() : nullptr;
	double SimHours = double(DeltaTime) / 3600.0;
	if (V && V->State == EVoyageState::AtSea)
	{
		if (bHasLastUtc)
		{
			const double UtcDiffH = (V->UtcNow - LastUtc).GetTotalHours();
			if (UtcDiffH >= 0.0 && UtcDiffH <= 48.0)
			{
				SimHours = UtcDiffH;
			}
		}
		LastUtc = V->UtcNow;
		bHasLastUtc = true;
	}
	else
	{
		bHasLastUtc = false;
	}
	UpdateLocalTraffic(V, FMath::Max(SimHours, 0.0));
	if (SimHours <= 0.0)
	{
		return;
	}

	for (VoyageTrafficMath::FAIShipState& S : Fleet)
	{
		if (!ActiveLanes.IsValidIndex(S.EdgeIdx))
		{
			continue;
		}
		const FLaneCache& Lane = ActiveLanes[S.EdgeIdx];
		const double StepKm = S.SpeedKn * VoyageTrafficMath::kKmPerNm * SimHours;
		const double StepT = StepKm / FMath::Max(Lane.TotalKm, 1.0);
		S.EdgeT += double(S.Dir) * StepT;
		while (S.EdgeT > 1.0 || S.EdgeT < 0.0)
		{
			if (S.EdgeT > 1.0)
			{
				S.EdgeT = 2.0 - S.EdgeT;
				S.Dir = -1;
			}
			else if (S.EdgeT < 0.0)
			{
				S.EdgeT = -S.EdgeT;
				S.Dir = 1;
			}
		}
		SampleEdge(Lane, S.EdgeT, S.Dir, S.Lon, S.Lat, S.HeadingDeg);
	}
}

void UVoyageTrafficSubsystem::GetNearbyShips(
	double PlayerLon,
	double PlayerLat,
	double PlayerHeadingDeg,
	double PlayerSpeedKn,
	double VisibilityM,
	double SunElevDeg,
	TArray<VoyageTrafficMath::FNearbyShip>& OutShips) const
{
	OutShips.Reset();
	const double LookoutKm = VoyageTrafficMath::ComputeLookoutRangeKm(VisibilityM, SunElevDeg);

	TArray<const VoyageTrafficMath::FAIShipState*> All;
	All.Reserve(Fleet.Num() + LocalShips.Num());
	for (const VoyageTrafficMath::FAIShipState& S : Fleet)
	{
		All.Add(&S);
	}
	for (const FLocalShip& L : LocalShips)
	{
		if (L.bActive)
		{
			All.Add(&L.S);
		}
	}
	for (const VoyageTrafficMath::FAIShipState* SP : All)
	{
		const VoyageTrafficMath::FAIShipState& S = *SP;
		if (SunkIds.Contains(S.Id))
		{
			continue;
		}
		double EastKm = 0.0;
		double NorthKm = 0.0;
		VoyageTrafficMath::ProjectLocalKm(PlayerLon, PlayerLat, S.Lon, S.Lat, EastKm, NorthKm);
		const double RangeKm = FMath::Sqrt(EastKm * EastKm + NorthKm * NorthKm);
		if (RangeKm > VoyageTrafficMath::kSpawnRadiusKm)
		{
			continue;
		}
		VoyageTrafficMath::FNearbyShip Nb;
		Nb.Id = S.Id;
		Nb.ShipClass = S.ShipClass;
		Nb.RelEastKm = EastKm;
		Nb.RelNorthKm = NorthKm;
		Nb.RangeKm = RangeKm;
		Nb.BearingDeg = VoyageTrafficMath::ComputeBearingDeg(EastKm, NorthKm);
		Nb.HeadingDeg = S.HeadingDeg;
		Nb.SpeedKn = S.SpeedKn;
		Nb.LengthM = S.LengthM;
		VoyageTrafficMath::ComputeCpaTcpa(
			EastKm, NorthKm, PlayerHeadingDeg, PlayerSpeedKn,
			S.HeadingDeg, S.SpeedKn, Nb.CpaKm, Nb.TcpaMin);
		Nb.bVisibleByLookout = (LookoutKm > 0.0 && RangeKm <= LookoutKm);
		OutShips.Add(Nb);
	}

	OutShips.Sort([](const VoyageTrafficMath::FNearbyShip& A, const VoyageTrafficMath::FNearbyShip& B)
	{
		return A.RangeKm < B.RangeKm;
	});
	if (OutShips.Num() > VoyageTrafficMath::kMaxVisible3DShips)
	{
		OutShips.SetNum(VoyageTrafficMath::kMaxVisible3DShips);
	}
}

// ------------------------------------------------------------------ local traffic on the player's route
bool UVoyageTrafficSubsystem::SampleRoute(const FVoyageRoute& R, double Km, double& OutLon, double& OutLat, double& OutBearingDeg)
{
	const int32 N = R.Points.Num();
	if (N < 2 || R.CumKm.Num() != N)
	{
		return false;
	}
	const double D = FMath::Clamp(Km, 0.0, R.CumKm.Last());
	int32 Lo = 0;
	int32 Hi = N - 1;
	while (Hi - Lo > 1)
	{
		const int32 Mid = (Lo + Hi) / 2;
		if (R.CumKm[Mid] <= D) { Lo = Mid; } else { Hi = Mid; }
	}
	const FVector2D& P0 = R.Points[Lo];
	const FVector2D& P1 = R.Points[Hi];
	const double SegLen = FMath::Max(1e-6, R.CumKm[Hi] - R.CumKm[Lo]);
	const double A = FMath::Clamp((D - R.CumKm[Lo]) / SegLen, 0.0, 1.0);
	double Lon = P0.X + VoyageTrafficMath::WrapLonDeltaDeg(P1.X - P0.X) * A;
	if (Lon > 180.0) { Lon -= 360.0; }
	if (Lon < -180.0) { Lon += 360.0; }
	OutLon = Lon;
	OutLat = FMath::Lerp(P0.Y, P1.Y, A);
	OutBearingDeg = UVoyageSubsystem::InitialBearingDeg(P0.X, P0.Y, P1.X, P1.Y);
	return true;
}

void UVoyageTrafficSubsystem::SampleLocalShip(FLocalShip& L, const UVoyageSubsystem* V, double MaxTurnDeg) const
{
	double Lon = 0.0, Lat = 0.0, Brg = 0.0;
	if (!SampleRoute(V->Route, L.RouteKm, Lon, Lat, Brg))
	{
		L.bActive = false;
		return;
	}
	// offset to the side of the lane: right of the route direction = bearing + 90
	const double R = FMath::DegreesToRadians(Brg);
	const double EastKm = L.OffsetKm * FMath::Cos(R);
	const double NorthKm = -L.OffsetKm * FMath::Sin(R);
	constexpr double KmPerDegLat = 111.195;
	const double CosLat = FMath::Max(0.05, FMath::Cos(FMath::DegreesToRadians(Lat)));
	L.S.Lat = Lat + NorthKm / KmPerDegLat;
	L.S.Lon = Lon + EastKm / (KmPerDegLat * CosLat);
	const double Target = VoyageTrafficMath::NormalizeDeg360(L.S.Dir >= 0 ? Brg : Brg + 180.0);
	if (MaxTurnDeg < 0.0)
	{
		L.S.HeadingDeg = Target;
	}
	else
	{
		// turn smoothly at the route's corners instead of snapping
		const double Delta = FMath::UnwindDegrees(Target - L.S.HeadingDeg);
		L.S.HeadingDeg = VoyageTrafficMath::NormalizeDeg360(L.S.HeadingDeg + FMath::Clamp(Delta, -MaxTurnDeg, MaxTurnDeg));
	}
}

bool UVoyageTrafficSubsystem::PlaceLocalShip(FLocalShip& L, const UVoyageSubsystem* V, bool bInitial)
{
	const double Total = V->Route.TotalKm;
	// first fill: anywhere within ~25 km ahead or behind; later: appear ahead (beyond 14 km) and come into view
	double D = bInitial ? double(LocalRng.FRandRange(-24.f, 28.f)) : double(LocalRng.FRandRange(14.f, 28.f));
	if (bInitial && FMath::Abs(D) < 3.0)
	{
		D = D < 0.0 ? D - 3.0 : D + 3.0;
	}
	const double Km = V->AlongKm + D;
	// not in the port approaches (the harbour scene takes over there) and only on this leg's route
	if (Km < 6.0 || Km > Total - 6.0)
	{
		L.bActive = false;
		return false;
	}
	const bool bSame = LocalRng.FRand() < 0.5f;
	const float Roll = LocalRng.FRand();
	const VoyageTrafficMath::EShipClass Cls =
		Roll < 0.50f ? VoyageTrafficMath::EShipClass::Container :
		Roll < 0.85f ? VoyageTrafficMath::EShipClass::Tanker :
		               VoyageTrafficMath::EShipClass::Cruise;
	L.S = VoyageTrafficMath::FAIShipState();
	L.S.Id = NextLocalId++;
	L.S.ShipClass = Cls;
	L.S.LengthM = VoyageTrafficMath::DefaultLengthM(Cls);
	// same-direction ships are a little slower than a cruise ship at 18 kn, so they are overtaken
	L.S.SpeedKn = bSame
		? FMath::Min(VoyageTrafficMath::DefaultSpeedKn(Cls), 16.0) * double(LocalRng.FRandRange(0.78f, 0.95f))
		: VoyageTrafficMath::DefaultSpeedKn(Cls) * double(LocalRng.FRandRange(0.9f, 1.1f));
	L.S.Dir = bSame ? 1 : -1;
	L.OffsetKm = (bSame ? 1.0 : -1.0) * double(LocalRng.FRandRange(1.2f, 4.0f));
	L.RouteKm = Km;
	L.bActive = true;
	SampleLocalShip(L, V, -1.0);
	return L.bActive;
}

void UVoyageTrafficSubsystem::UpdateLocalTraffic(const UVoyageSubsystem* V, double SimHours)
{
	if (!V || V->State != EVoyageState::AtSea || !V->Route.IsValid())
	{
		LocalShips.Reset();
		LocalRouteKey.Reset();
		return;
	}
	const FString Key = FString::Printf(TEXT("%d:%d:%.3f"), V->Route.FromPort, V->Route.ToPort, V->Route.TotalKm);
	if (Key != LocalRouteKey)
	{
		// new leg (or new voyage): fill the neighbourhood afresh
		LocalRouteKey = Key;
		LocalShips.SetNum(kLocalShipCount);
		for (FLocalShip& L : LocalShips)
		{
			PlaceLocalShip(L, V, true);
		}
	}
	const double MaxTurnDeg = FMath::Max(0.5, 20.0 * SimHours * 60.0);   // about 20 degrees a minute
	int32 Respawns = 0;
	for (FLocalShip& L : LocalShips)
	{
		if (!L.bActive)
		{
			if (Respawns < 2 && PlaceLocalShip(L, V, false))
			{
				++Respawns;
			}
			continue;
		}
		L.RouteKm += double(L.S.Dir) * L.S.SpeedKn * VoyageTrafficMath::kKmPerNm * SimHours;
		SampleLocalShip(L, V, MaxTurnDeg);
		const double Behind = V->AlongKm - L.RouteKm;
		const bool bGone = !L.bActive || Behind > VoyageTrafficMath::kSpawnRadiusKm
			|| L.RouteKm - V->AlongKm > VoyageTrafficMath::kSpawnRadiusKm + 4.0
			|| L.RouteKm < 0.0 || L.RouteKm > V->Route.TotalKm;
		if (bGone && Respawns < 2)
		{
			PlaceLocalShip(L, V, false);
			++Respawns;
		}
	}
}
