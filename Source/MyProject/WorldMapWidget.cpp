#include "WorldMapWidget.h"
#include "Engine/Texture2D.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "VoyageWeatherSubsystem.h"
#include "VoyageTrafficSubsystem.h"
#include "VoyageMath.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Rendering/SlateRenderer.h"
#include "GameFramework/Pawn.h"
#include "ShipVoyageComponent.h"
#include "EngineUtils.h"

namespace
{
	/** Free sailing at sea (no route): the ports clicked are destinations from the ship's position. */
	bool IsFreeSail(const UVoyageSubsystem* V) { return V && V->State == EVoyageState::AtSea && V->bFreeSail; }
	const FLinearColor ColPort(1.f, 0.82f, 0.45f, 0.9f);
	const FLinearColor ColPortHot(1.f, 1.f, 1.f, 1.f);
	const FLinearColor ColFrom(0.35f, 1.f, 0.55f, 1.f);
	const FLinearColor ColVia(0.35f, 0.82f, 1.f, 1.f);
	const FLinearColor ColTo(1.f, 0.4f, 0.35f, 1.f);
	const FLinearColor ColRoute(1.f, 0.42f, 0.3f, 0.95f);
	const FLinearColor ColUpcoming(1.f, 0.72f, 0.35f, 0.72f);
	const FLinearColor ColDone(1.f, 1.f, 1.f, 0.8f);
	const FLinearColor ColText(1.f, 0.96f, 0.86f, 1.f);
	const FLinearColor ColPanel(0.02f, 0.05f, 0.09f, 0.82f);
	const FLinearColor ColNaval(0.72f, 0.62f, 1.f, 0.95f);   // Phase 20h: naval ports on the submarine's map
	const FLinearColor ColHome(0.4f, 1.f, 0.95f, 1.f);

	FSlateFontInfo Font(int32 Size, bool bBold = false) { return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size); }

	FString Hours(double H)
	{
		const int32 D = FMath::FloorToInt(H / 24.0);
		const int32 Hr = FMath::RoundToInt(H - D * 24.0);
		return D > 0 ? FString::Printf(TEXT("%d日 %d時間"), D, Hr) : FString::Printf(TEXT("%d時間"), Hr);
	}

	FString PassName(const FString& P)
	{
		static const TMap<FString, FString> N = { { TEXT("suez"), TEXT("スエズ運河") }, { TEXT("panama"), TEXT("パナマ運河") },
			{ TEXT("malacca"), TEXT("マラッカ海峡") }, { TEXT("gibraltar"), TEXT("ジブラルタル海峡") }, { TEXT("dover"), TEXT("ドーバー海峡") },
			{ TEXT("babelmandeb"), TEXT("バブ・エル・マンデブ海峡") }, { TEXT("magellan"), TEXT("マゼラン海峡") } };
		const FString* S = N.Find(P);
		return S ? *S : P;
	}

	void AppendPortChainLines(const UVoyageSubsystem* V, const TArray<int32>& PortIds, TArray<FString>& OutLines)
	{
		if (!V || PortIds.Num() == 0)
		{
			return;
		}
		FString Cur;
		int32 CountOnLine = 0;
		for (int32 i = 0; i < PortIds.Num(); ++i)
		{
			const int32 Id = PortIds[i];
			const FString Name = V->GetPorts().IsValidIndex(Id) ? V->GetPorts()[Id].Name : TEXT("?");
			if (CountOnLine == 0)
			{
				Cur = (i > 0) ? (TEXT("→ ") + Name) : Name;
			}
			else
			{
				Cur += TEXT(" → ") + Name;
			}
			++CountOnLine;
			if (CountOnLine >= 4 && i + 1 < PortIds.Num())
			{
				OutLines.Add(Cur);
				Cur.Reset();
				CountOnLine = 0;
			}
		}
		if (!Cur.IsEmpty())
		{
			OutLines.Add(Cur);
		}
	}

	TArray<FString> CollectPassages(const TArray<FVoyageRoute>& InLegs)
	{
		TArray<FString> Out;
		for (const FVoyageRoute& Leg : InLegs)
		{
			for (const FString& P : Leg.Passages)
			{
				Out.AddUnique(PassName(P));
			}
		}
		return Out;
	}
}

UVoyageSubsystem* UWorldMapWidget::Voy() const
{
	return UVoyageSubsystem::Get(this);
}

void UWorldMapWidget::SyncFromSubsystem(const UVoyageSubsystem* V)
{
	SelPorts.Reset();
	PreviewLegs.Reset();
	PreviewTotalKm = 0.0;
	if (!V)
	{
		return;
	}
	if (V->ItineraryPorts.Num() >= 2 && V->Legs.Num() == V->ItineraryPorts.Num() - 1)
	{
		SelPorts = V->ItineraryPorts;
		PreviewLegs = V->Legs;
		PreviewTotalKm = V->TotalItineraryKm();
	}
	else if (V->Route.IsValid())
	{
		SelPorts = { V->Route.FromPort, V->Route.ToPort };
		PreviewLegs = { V->Route };
		PreviewTotalKm = V->Route.TotalKm;
	}
}

bool UWorldMapWidget::MatchesActiveItinerary(const UVoyageSubsystem* V) const
{
	return V && V->State != EVoyageState::None && V->ItineraryPorts.Num() >= 2 &&
		V->Legs.Num() == V->ItineraryPorts.Num() - 1 && SelPorts == V->ItineraryPorts;
}

void UWorldMapWidget::NativeConstruct()
{
	Super::NativeConstruct();
	MapTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/CruiseShip/World/T_WorldMap.T_WorldMap"));
	MapBrush.SetResourceObject(MapTex);
	MapBrush.ImageSize = FVector2D(4096, 2048);
	MapBrush.DrawAs = ESlateBrushDrawType::Image;
	SetIsFocusable(true);
	// a user widget is SelfHitTestInvisible by default: the map has no child widgets, so without this it never got
	// the mouse (wheel zoom, clicks, drags)
	SetVisibility(ESlateVisibility::Visible);
	if (const UVoyageSubsystem* V = Voy())
	{
		if (V->ItineraryPorts.Num() >= 2 || V->Route.IsValid())
		{
			SyncFromSubsystem(V);
			FocusOn(V->Lon, V->Lat, 3.f);
		}
	}
}

void UWorldMapWidget::FocusOn(double Lon, double Lat, float NewZoom)
{
	Zoom = FMath::Clamp(NewZoom, 1.f, MaxZoom);
	Centre = FVector2D((Lon + 180.0) / 360.0, (90.0 - Lat) / 180.0);
}

bool UWorldMapWidget::SubStartLocked() const
{
	const UVoyageSubsystem* V = Voy();
	return bSubMode && V && V->State != EVoyageState::AtSea && V->GetPorts().IsValidIndex(V->SubAtPort);
}

void UWorldMapWidget::ResetToSubStart()
{
	SelPorts.Reset();
	PreviewLegs.Reset();
	PreviewTotalKm = 0.0;
	Message.Reset();
	if (const UVoyageSubsystem* V = Voy(); V && V->GetPorts().IsValidIndex(V->SubAtPort))
	{
		SelPorts.Add(V->SubAtPort);
	}
}

void UWorldMapWidget::SetSubMode(bool bSub)
{
	bSubMode = bSub;
	const UVoyageSubsystem* V = Voy();
	if (!bSub || !V || !V->GetPorts().IsValidIndex(V->SubAtPort))
	{
		return;
	}
	// a new voyage (none yet, the last one finished, or a plan that does not start where the boat lies): start here
	const bool bFresh = V->State == EVoyageState::None || (V->State == EVoyageState::Arrived && !V->HasNextLeg()) ||
		(V->State == EVoyageState::Planned && V->CurrentLeg == 0 && V->ItineraryPorts.Num() > 0 && V->ItineraryPorts[0] != V->SubAtPort);
	if (bFresh)
	{
		ResetToSubStart();
		const FVoyagePort& P = V->GetPorts()[V->SubAtPort];
		FocusOn(P.Lon, P.Lat, 3.f);
	}
}

// ---- v0.26: the land as vector shapes (SourceArt/Tools/phase16/build_land_vec.py -> land_50m.bin)
namespace
{
	struct FLandPoly
	{
		float MinLon = 0, MinLat = 0, MaxLon = 0, MaxLat = 0;
		int32 FirstV = 0, NumV = 0, FirstT = 0, NumT = 0;
		TArray<int32> Rings;
	};
	struct FLandData
	{
		bool bTried = false;
		TArray<FVector2f> V;
		TArray<int32> I;
		TArray<FLandPoly> P;
	};
	FLandData& Land()
	{
		static FLandData D;
		if (D.bTried)
		{
			return D;
		}
		D.bTried = true;
		TArray<uint8> B;
		const FString Path = FPaths::ProjectContentDir() / TEXT("CruiseShip/World/Data/land_50m.bin");
		if (!FFileHelper::LoadFileToArray(B, *Path) || B.Num() < 8 || FMemory::Memcmp(B.GetData(), "LND1", 4) != 0)
		{
			UE_LOG(LogTemp, Warning, TEXT("WorldMap: no land_50m.bin (%s)"), *Path);
			return D;
		}
		int64 O = 4;
		auto Rd = [&](void* Dst, int64 N) { if (O + N > B.Num()) { return false; } FMemory::Memcpy(Dst, B.GetData() + O, N); O += N; return true; };
		int32 NP = 0;
		Rd(&NP, 4);
		for (int32 k = 0; k < NP; ++k)
		{
			FLandPoly Q;
			float Box[4];
			int32 H[3];
			if (!Rd(Box, 16) || !Rd(H, 12)) { break; }
			Q.MinLon = Box[0]; Q.MinLat = Box[1]; Q.MaxLon = Box[2]; Q.MaxLat = Box[3];
			Q.Rings.SetNumUninitialized(H[2]);
			if (!Rd(Q.Rings.GetData(), 4 * int64(H[2]))) { break; }
			Q.FirstV = D.V.Num(); Q.NumV = H[0];
			D.V.AddUninitialized(H[0]);
			if (!Rd(D.V.GetData() + Q.FirstV, 8 * int64(H[0]))) { break; }
			Q.FirstT = D.I.Num(); Q.NumT = H[1];
			D.I.AddUninitialized(3 * H[1]);
			if (!Rd(D.I.GetData() + Q.FirstT, 12 * int64(H[1]))) { break; }
			D.P.Add(MoveTemp(Q));
		}
		UE_LOG(LogTemp, Log, TEXT("WorldMap: land %d polygons, %d vertices"), D.P.Num(), D.V.Num());
		return D;
	}
}

void UWorldMapWidget::DrawLand(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo) const
{
	const FLandData& D = Land();
	if (D.P.Num() == 0)
	{
		return;
	}
	const FVector2D Size = Geo.GetLocalSize();
	const double MapW = Size.X * Zoom, MapH = MapW * 0.5;
	const FVector2D Origin(Size.X * 0.5 - Centre.X * MapW, Size.Y * 0.5 - Centre.Y * MapH);
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("GenericWhiteBox");
	const FSlateResourceHandle Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*White);
	const FSlateRenderTransform& RT = Geo.GetAccumulatedRenderTransform();
	const FColor Fill(196, 186, 160, 255);
	const FLinearColor Coast(0.30f, 0.25f, 0.17f, 1.f);
	const float CoastW = Zoom >= 10.f ? 1.6f : 1.1f;
	TArray<FSlateVertex> Verts;
	TArray<SlateIndex> Idx;
	auto Flush = [&]()
	{
		if (Idx.Num())
		{
			FSlateDrawElement::MakeCustomVerts(Out, Layer, Handle, Verts, Idx, nullptr, 0, 0);
		}
		Verts.Reset();
		Idx.Reset();
	};
	TArray<FVector2D> Line;
	for (int32 k = -1; k <= 1; ++k)
	{
		const double Ox = Origin.X + k * MapW;
		for (const FLandPoly& Q : D.P)
		{
			const double X0 = Ox + (Q.MinLon + 180.0) / 360.0 * MapW, X1 = Ox + (Q.MaxLon + 180.0) / 360.0 * MapW;
			const double Y0 = Origin.Y + (90.0 - Q.MaxLat) / 180.0 * MapH, Y1 = Origin.Y + (90.0 - Q.MinLat) / 180.0 * MapH;
			if (X1 < 0.0 || X0 > Size.X || Y1 < 0.0 || Y0 > Size.Y || ((X1 - X0) < 0.6 && (Y1 - Y0) < 0.6))
			{
				continue;
			}
			if (Verts.Num() + Q.NumV > 60000)
			{
				Flush();
			}
			const int32 Base = Verts.Num();
			for (int32 i = 0; i < Q.NumV; ++i)
			{
				const FVector2f& LL = D.V[Q.FirstV + i];
				const FVector2f Local(float(Ox + (LL.X + 180.0) / 360.0 * MapW), float(Origin.Y + (90.0 - LL.Y) / 180.0 * MapH));
				Verts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(RT, Local, FVector2f(0.5f, 0.5f), Fill));
			}
			for (int32 t = 0; t < 3 * Q.NumT; ++t)
			{
				Idx.Add(SlateIndex(Base + D.I[Q.FirstT + t]));
			}
			// coastline (each ring closed)
			int32 R0 = Q.FirstV;
			for (int32 RN : Q.Rings)
			{
				Line.Reset(RN + 1);
				for (int32 i = 0; i <= RN; ++i)
				{
					const FVector2f& LL = D.V[R0 + (i % RN)];
					Line.Add(FVector2D(Ox + (LL.X + 180.0) / 360.0 * MapW, Origin.Y + (90.0 - LL.Y) / 180.0 * MapH));
				}
				FSlateDrawElement::MakeLines(Out, Layer + 1, Geo.ToPaintGeometry(), Line, ESlateDrawEffect::None, Coast, true, CoastW);
				R0 += RN;
			}
		}
	}
	Flush();
}

void UWorldMapWidget::DrawGrid(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo) const
{
	const FVector2D Size = Geo.GetLocalSize();
	const double Step = Zoom < 4.f ? 10.0 : Zoom < 12.f ? 5.0 : Zoom < 30.f ? 1.0 : 0.5;
	const FVector2D TL = LocalToLonLat(FVector2D(0, 0), Size), BR = LocalToLonLat(Size, Size);
	const FLinearColor C(0.75f, 0.85f, 1.f, 0.16f), CT(0.80f, 0.88f, 1.f, 0.65f);
	auto Fmt = [](double Val, const TCHAR* Pos, const TCHAR* Neg)
	{
		const double A = FMath::Abs(Val);
		return A == FMath::RoundToDouble(A) ? FString::Printf(TEXT("%.0f°%s"), A, Val >= 0 ? Pos : Neg) : FString::Printf(TEXT("%.1f°%s"), A, Val >= 0 ? Pos : Neg);
	};
	for (double Lon = FMath::FloorToDouble(TL.X / Step) * Step; Lon <= BR.X; Lon += Step)
	{
		const double X = Size.X * 0.5 + ((Lon + 180.0) / 360.0 - Centre.X) * Size.X * Zoom;
		FSlateDrawElement::MakeLines(Out, Layer, Geo.ToPaintGeometry(), TArray<FVector2D>{ FVector2D(X, 0), FVector2D(X, Size.Y) }, ESlateDrawEffect::None, C, true, 1.f);
		const double Wrapped = FMath::Fmod(Lon + 540.0, 360.0) - 180.0;
		FSlateDrawElement::MakeText(Out, Layer, Geo.ToPaintGeometry(FVector2f(90, 18), FSlateLayoutTransform(FVector2f(X + 3.0, Size.Y - 22.0))),
			Fmt(Wrapped, TEXT("E"), TEXT("W")), Font(10), ESlateDrawEffect::None, CT);
	}
	for (double Lat = FMath::FloorToDouble(BR.Y / Step) * Step; Lat <= TL.Y; Lat += Step)
	{
		if (Lat < -89.9 || Lat > 89.9) { continue; }
		const double Y = LonLatToLocal(FVector2D(0.0, Lat), Size).Y;
		FSlateDrawElement::MakeLines(Out, Layer, Geo.ToPaintGeometry(), TArray<FVector2D>{ FVector2D(0, Y), FVector2D(Size.X, Y) }, ESlateDrawEffect::None, C, true, 1.f);
		FSlateDrawElement::MakeText(Out, Layer, Geo.ToPaintGeometry(FVector2f(90, 18), FSlateLayoutTransform(FVector2f(4.0, Y - 17.0))),
			Fmt(Lat, TEXT("N"), TEXT("S")), Font(10), ESlateDrawEffect::None, CT);
	}
}

void UWorldMapWidget::DrawSetCourse(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const UVoyageSubsystem* V) const
{
	if (!V)
	{
		return;
	}
	const FVector2D Size = Geo.GetLocalSize();
	const FLinearColor ColCourse(0.45f, 1.f, 0.35f, 1.f);
	auto Dashed = [&](const FVector2D& A, const FVector2D& B, const FLinearColor& Col, float W)
	{
		const double Len = (B - A).Size();
		if (Len < 2.0 || Len > 20000.0)
		{
			return;
		}
		const FVector2D D = (B - A) / Len;
		for (double T = 0.0; T < Len; T += 14.0)
		{
			FSlateDrawElement::MakeLines(Out, Layer, Geo.ToPaintGeometry(), TArray<FVector2D>{ A + D * T, A + D * FMath::Min(T + 8.0, Len) }, ESlateDrawEffect::None, Col, true, W);
		}
	};
	auto Cross = [&](const FVector2D& P, const FLinearColor& Col)
	{
		FSlateDrawElement::MakeLines(Out, Layer + 1, Geo.ToPaintGeometry(), TArray<FVector2D>{ P + FVector2D(-7, -7), P + FVector2D(7, 7) }, ESlateDrawEffect::None, Col, true, 2.5f);
		FSlateDrawElement::MakeLines(Out, Layer + 1, Geo.ToPaintGeometry(), TArray<FVector2D>{ P + FVector2D(-7, 7), P + FVector2D(7, -7) }, ESlateDrawEffect::None, Col, true, 2.5f);
	};
	const FVector2D Own = LonLatToLocal(FVector2D(V->Lon, V->Lat), Size);
	// a point picked but not set yet: faint
	if (bPendingMark && IsFreeSail(V))
	{
		const FVector2D P = LonLatToLocal(FVector2D(PendingLon, PendingLat), Size);
		Dashed(Own, P, FLinearColor(1.f, 1.f, 1.f, 0.55f), 1.5f);
		Cross(P, FLinearColor(1.f, 1.f, 1.f, 0.8f));
	}
	double Deg = 0.0, Km = 0.0, ALon = 0.0, ALat = 0.0;
	if (!V->CourseToSteer(Deg, Km, ALon, ALat))
	{
		return;
	}
	// the predicted track: along the set course to the point steered for (the route ahead, or the point at sea)
	const FVector2D Aim = LonLatToLocal(FVector2D(ALon, ALat), Size);
	if ((Aim - Own).Size() > 6.0)
	{
		Dashed(Own, Aim, ColCourse, 3.f);
	}
	else
	{
		// zoomed out, the aim point is under the boat: an arrow on the set course instead
		const FVector2D Dir(FMath::Sin(FMath::DegreesToRadians(Deg)), -FMath::Cos(FMath::DegreesToRadians(Deg)));
		Dashed(Own + Dir * 20.0, Own + Dir * 70.0, ColCourse, 3.f);
	}
	if (V->bFreeSail && V->bHasSeaMark)
	{
		// v0.31.1: the rest of the way round the land, waypoint to waypoint, to the set point
		int32 Idx = 0;
		const TArray<FVector2D>& Way = V->GetMarkPath(Idx);
		FVector2D Prev = Aim;
		for (int32 K = Idx + 1; K < Way.Num(); ++K)
		{
			const FVector2D P = LonLatToLocal(Way[K], Size);
			Dashed(Prev, P, ColCourse, 3.f);
			Prev = P;
		}
		for (int32 K = Idx; K < Way.Num() - 1; ++K)
		{
			const FVector2D P = LonLatToLocal(Way[K], Size);
			FSlateDrawElement::MakeLines(Out, Layer + 1, Geo.ToPaintGeometry(), TArray<FVector2D>{ P + FVector2D(-4, 0), P + FVector2D(0, -4), P + FVector2D(4, 0), P + FVector2D(0, 4), P + FVector2D(-4, 0) },
				ESlateDrawEffect::None, ColCourse, true, 2.f);
		}
		Cross(LonLatToLocal(FVector2D(V->MarkLon, V->MarkLat), Size), ColCourse);
	}
	const FString Name = V->CourseTargetName();
	const FString Tag = FString::Printf(TEXT("設定針路 %03.0f°  %s まで %.0f km"), Deg, *Name, Km);
	FSlateDrawElement::MakeText(Out, Layer + 1, Geo.ToPaintGeometry(FVector2f(420, 24), FSlateLayoutTransform(FVector2f(Own + FVector2D(-40.0, 42.0)))),
		Tag, FCoreStyle::GetDefaultFontStyle("Bold", 12), ESlateDrawEffect::None, ColCourse);
}

bool UWorldMapWidget::OwnPosition(const UVoyageSubsystem* V, double& Lon, double& Lat, double& HeadingDeg) const
{
	if (!V)
	{
		return false;
	}
	bool bKnown = false;
	if (V->State == EVoyageState::AtSea || V->State == EVoyageState::Planned || V->State == EVoyageState::Arrived)
	{
		Lon = V->Lon;
		Lat = V->Lat;
		bKnown = true;
	}
	else if (bSubMode && V->GetPorts().IsValidIndex(V->SubAtPort))
	{
		Lon = V->GetPorts()[V->SubAtPort].Lon;
		Lat = V->GetPorts()[V->SubAtPort].Lat;
		bKnown = true;
	}
	else if (V->ItineraryPorts.Num() > 0 && V->GetPorts().IsValidIndex(V->ItineraryPorts.Last()))
	{
		const FVoyagePort& P = V->GetPorts()[V->ItineraryPorts.Last()];
		Lon = P.Lon;
		Lat = P.Lat;
		bKnown = true;
	}
	if (!bKnown)
	{
		return false;
	}
	// the heading: the boat itself (at sea the voyage takes it from the boat's yaw every frame)
	HeadingDeg = V->HeadingDeg;
	if (V->State != EVoyageState::AtSea)
	{
		if (const APawn* P = GetOwningPlayerPawn())
		{
			HeadingDeg = P->GetActorRotation().Yaw;
		}
	}
	HeadingDeg = FMath::Fmod(HeadingDeg + 720.0, 360.0);
	return true;
}

// view mapping: the map is 2:1; at Zoom 1 its width fills the widget
FVector2D UWorldMapWidget::LonLatToLocal(const FVector2D& LL, const FVector2D& Size) const
{
	const double MapW = Size.X * Zoom, MapH = MapW * 0.5;
	const FVector2D N((LL.X + 180.0) / 360.0, (90.0 - LL.Y) / 180.0);
	// the map wraps east-west: use the copy nearest the view centre
	const double Dx = N.X - Centre.X - FMath::RoundToDouble(N.X - Centre.X);
	return FVector2D(Size.X * 0.5 + Dx * MapW, Size.Y * 0.5 + (N.Y - Centre.Y) * MapH);
}

FVector2D UWorldMapWidget::LocalToLonLat(const FVector2D& P, const FVector2D& Size) const
{
	const double MapW = Size.X * Zoom, MapH = MapW * 0.5;
	const FVector2D N(Centre.X + (P.X - Size.X * 0.5) / MapW, Centre.Y + (P.Y - Size.Y * 0.5) / MapH);
	return FVector2D(N.X * 360.0 - 180.0, 90.0 - N.Y * 180.0);
}

int32 UWorldMapWidget::PortAt(const FVector2D& Local, const FVector2D& Size) const
{
	const UVoyageSubsystem* V = Voy();
	if (!V)
	{
		return INDEX_NONE;
	}
	int32 Best = INDEX_NONE;
	double BestD = 12.0 * 12.0;
	for (const FVoyagePort& P : V->GetPorts())
	{
		if (!ShowsPort(P))
		{
			continue;
		}
		const double D = FVector2D::DistSquared(LonLatToLocal(FVector2D(P.Lon, P.Lat), Size), Local);
		if (D < BestD)
		{
			BestD = D;
			Best = P.Id;
		}
	}
	return Best;
}

bool UWorldMapWidget::UpdatePreview()
{
	PreviewLegs.Reset();
	PreviewTotalKm = 0.0;
	Message.Reset();
	if (const UVoyageSubsystem* V = Voy(); IsFreeSail(V))
	{
		TArray<int32> Ports;
		if (SelPorts.Num() == 0)
		{
			return true;
		}
		if (!V->PlanFromSea(SelPorts, Ports, PreviewLegs, PreviewTotalKm))
		{
			PreviewLegs.Reset();
			PreviewTotalKm = 0.0;
			Message = TEXT("いまの位置からの航路が見つかりません");
			return false;
		}
		return true;
	}
	if (SelPorts.Num() < 2)
	{
		return true;
	}
	if (UVoyageSubsystem* V = Voy())
	{
		if (!V->PlanItinerary(SelPorts, PreviewLegs, PreviewTotalKm) || PreviewLegs.Num() != SelPorts.Num() - 1)
		{
			PreviewLegs.Reset();
			PreviewTotalKm = 0.0;
			Message = TEXT("この区間を結ぶ航路が見つかりません");
			return false;
		}
		return true;
	}
	return false;
}

// ------------------------------------------------------------------ input
FReply UWorldMapWidget::NativeOnMouseButtonDown(const FGeometry& Geo, const FPointerEvent& E)
{
	if (E.GetEffectingButton() == EKeys::LeftMouseButton || E.GetEffectingButton() == EKeys::RightMouseButton)
	{
		bDragging = true;
		bDragMoved = false;
		DragStart = Geo.AbsoluteToLocal(E.GetScreenSpacePosition());
		CentreAtDrag = Centre;
		return FReply::Handled().CaptureMouse(TakeWidget());
	}
	return FReply::Unhandled();
}

FReply UWorldMapWidget::NativeOnMouseButtonUp(const FGeometry& Geo, const FPointerEvent& E)
{
	if (!bDragging)
	{
		return FReply::Unhandled();
	}
	bDragging = false;
	const FVector2D L = Geo.AbsoluteToLocal(E.GetScreenSpacePosition());
	if (!bDragMoved)
	{
		const UVoyageSubsystem* V = Voy();
		const bool bLocked = V && (V->State == EVoyageState::AtSea) && !IsFreeSail(V);
		if (!bLocked)
		{
			if (E.GetEffectingButton() == EKeys::RightMouseButton)
			{
				if (E.IsShiftDown())
				{
					SelPorts.Reset();
					PreviewLegs.Reset();
					PreviewTotalKm = 0.0;
					Message.Reset();
					if (SubStartLocked())
					{
						ResetToSubStart();
					}
				}
				else if (SelPorts.Num() > (SubStartLocked() ? 1 : 0))
				{
					SelPorts.Pop();
					UpdatePreview();
				}
			}
			else if (E.GetEffectingButton() == EKeys::LeftMouseButton)
			{
				const int32 P = PortAt(L, Geo.GetLocalSize());
				if (P == INDEX_NONE && bSubMode && IsFreeSail(V))
				{
					// v0.31: a point at sea to sail to (straight there; Enter to set it)
					const FVector2D LL = LocalToLonLat(L, Geo.GetLocalSize());
					bPendingMark = true;
					PendingLon = LL.X;
					PendingLat = LL.Y;
					SelPorts.Reset();
					PreviewLegs.Reset();
					PreviewTotalKm = 0.0;
					Message = FString::Printf(TEXT("この地点（%.0f km）を設定地点にするなら Enter。設定針路は陸を避けて向かいます（Del で消す）"),
						UVoyageSubsystem::GreatCircleKm(V->Lon, V->Lat, PendingLon, PendingLat));
				}
				else if (P != INDEX_NONE)
				{
					bPendingMark = false;
				}
				if (P != INDEX_NONE && SelPorts.Num() == 0 && SubStartLocked())
				{
					ResetToSubStart();
				}
				if (P != INDEX_NONE)
				{
					if (SelPorts.Num() > 0 && SelPorts.Last() == P)
					{
						// ignore consecutive duplicate click on the same port
					}
					else if (SelPorts.Num() >= VoyageMath::kMaxItineraryPorts)
					{
						Message = FString::Printf(TEXT("最大 %d 港まで選択できます（右クリック／BackSpace で 1 港戻す）"), VoyageMath::kMaxItineraryPorts);
					}
					else
					{
						SelPorts.Add(P);
						if ((SelPorts.Num() >= 2 || IsFreeSail(V)) && !UpdatePreview())
						{
							SelPorts.Pop();
							UpdatePreview();
							const FString PortName = (V && V->GetPorts().IsValidIndex(P)) ? V->GetPorts()[P].Name : TEXT("選択した港");
							Message = FString::Printf(TEXT("「%s」への航路が見つかりません"), *PortName);
						}
					}
				}
			}
		}
	}
	return FReply::Handled().ReleaseMouseCapture();
}

FReply UWorldMapWidget::NativeOnMouseMove(const FGeometry& Geo, const FPointerEvent& E)
{
	const FVector2D L = Geo.AbsoluteToLocal(E.GetScreenSpacePosition());
	LastSize = Geo.GetLocalSize();
	if (bDragging)
	{
		const FVector2D D = L - DragStart;
		if (D.SizeSquared() > 16.0)
		{
			bDragMoved = true;
		}
		const double MapW = LastSize.X * Zoom;
		Centre = CentreAtDrag - FVector2D(D.X / MapW, D.Y / (MapW * 0.5));
		Centre.Y = FMath::Clamp(Centre.Y, 0.0, 1.0);
		Centre.X = FMath::Fmod(Centre.X + 1.0, 1.0);
		return FReply::Handled();
	}
	Hover = PortAt(L, LastSize);
	LastMouse = L;
	return FReply::Handled();
}

FReply UWorldMapWidget::NativeOnMouseWheel(const FGeometry& Geo, const FPointerEvent& E)
{
	// zoom about the cursor: keep the lon / lat under it in place
	const FVector2D L = Geo.AbsoluteToLocal(E.GetScreenSpacePosition());
	const FVector2D Size = Geo.GetLocalSize();
	const FVector2D Before = LocalToLonLat(L, Size);
	Zoom = FMath::Clamp(Zoom * (E.GetWheelDelta() > 0 ? 1.25f : 0.8f), 1.f, MaxZoom);
	const FVector2D After = LocalToLonLat(L, Size);
	Centre.X -= (After.X - Before.X) / 360.0;
	Centre.Y += (After.Y - Before.Y) / 180.0;
	Centre.Y = FMath::Clamp(Centre.Y, 0.0, 1.0);
	return FReply::Handled();
}

FReply UWorldMapWidget::NativeOnKeyDown(const FGeometry& Geo, const FKeyEvent& E)
{
	const FKey K = E.GetKey();
	UVoyageSubsystem* V = Voy();
	// zoom from the keyboard too (+ / - / PageUp / PageDown), about the middle of the map
	// (on a Japanese keyboard the "; +" key arrives as Semicolon, not Equals)
	const bool bIn = K == EKeys::Add || K == EKeys::Equals || K == EKeys::Semicolon || K == EKeys::PageUp;
	const bool bOut = K == EKeys::Subtract || K == EKeys::Hyphen || K == EKeys::PageDown;
	if (bIn || bOut)
	{
		Zoom = FMath::Clamp(Zoom * (bIn ? 1.25f : 0.8f), 1.f, MaxZoom);
		return FReply::Handled();
	}
	if (K == EKeys::O || K == EKeys::Escape)
	{
		OnClose.ExecuteIfBound();
		return FReply::Handled();
	}
	if (K == EKeys::J)
	{
		OnJumpKey(V);
		return FReply::Handled();
	}
	if (K == EKeys::H && bSubMode && V)
	{
		// Phase 20h: make a naval port the home port (the one under the cursor, else the last one chosen)
		int32 Port = (Hover != INDEX_NONE && V->IsNavalPort(Hover)) ? Hover : INDEX_NONE;
		for (int32 i = SelPorts.Num() - 1; Port == INDEX_NONE && i >= 0; --i)
		{
			Port = V->IsNavalPort(SelPorts[i]) ? SelPorts[i] : INDEX_NONE;
		}
		if (Port == INDEX_NONE)
		{
			Message = TEXT("母港にできるのは軍港（紫の点）だけです。軍港にカーソルを合わせて H");
		}
		else
		{
			// still lying at the old home with no voyage made yet: the boat moves to the new home port
			const bool bMove = V->State == EVoyageState::None && V->SubAtPort == V->SubHomePort;
			V->SetSubHome(Port, bMove);
			if (bMove)
			{
				ResetToSubStart();
			}
			Message = FString::Printf(TEXT("母港を %s にしました%s"), *V->GetPorts()[Port].Name,
				bMove ? TEXT("（潜水艦も移りました）") : TEXT("（いまの港から航海して戻れます）"));
		}
		return FReply::Handled();
	}
	if (K == EKeys::BackSpace && (!V || V->State != EVoyageState::AtSea || IsFreeSail(V)) && SelPorts.Num() > (SubStartLocked() ? 1 : 0))
	{
		SelPorts.Pop();
		UpdatePreview();
		return FReply::Handled();
	}
	if (K == EKeys::Delete && (!V || V->State != EVoyageState::AtSea || IsFreeSail(V)) && SelPorts.Num() > 0)
	{
		SelPorts.Reset();
		PreviewLegs.Reset();
		PreviewTotalKm = 0.0;
		Message.Reset();
		if (SubStartLocked())
		{
			ResetToSubStart();
		}
		return FReply::Handled();
	}
	if ((K == EKeys::Enter || K == EKeys::SpaceBar) && IsFreeSail(V) && bPendingMark && SelPorts.Num() == 0)
	{
		if (V->SetSeaMark(PendingLon, PendingLat))
		{
			double Deg = 0.0, Km = 0.0, ALon = 0.0, ALat = 0.0;
			V->CourseToSteer(Deg, Km, ALon, ALat);
			int32 Idx = 0;
			const int32 Turns = FMath::Max(0, V->GetMarkPath(Idx).Num() - 1);
			const TCHAR* How = V->SeaMarkResult == 1 ? TEXT("陸を避けて回ります（変針点 %d）") : V->SeaMarkResult == 2 ? TEXT("陸の上だったので、そばの海にしました")
				: V->SeaMarkResult == 3 ? TEXT("海の道が見つからず、まっすぐです") : TEXT("まっすぐ行けます");
			Message = FString::Printf(TEXT("設定地点を決めました：設定針路 %03.0f°・%.0f km。%s（地図を閉じると操舵員が設定針路をとります）"), Deg, Km,
				*(V->SeaMarkResult == 1 ? FString::Printf(TEXT("陸を避けて回ります（変針点 %d）"), Turns) : FString(How)));
		}
		bPendingMark = false;
		return FReply::Handled();
	}
	if (K == EKeys::Delete && IsFreeSail(V) && SelPorts.Num() == 0 && (V->bHasSeaMark || bPendingMark))
	{
		V->ClearSeaMark();
		bPendingMark = false;
		Message = TEXT("設定地点を消しました");
		return FReply::Handled();
	}
	if ((K == EKeys::Enter || K == EKeys::SpaceBar) && IsFreeSail(V) && SelPorts.Num() >= 1)
	{
		if (V->SetItineraryFromSea(SelPorts))
		{
			const FString ToName = V->GetPorts().IsValidIndex(SelPorts.Last()) ? V->GetPorts()[SelPorts.Last()].Name : TEXT("");
			Message = FString::Printf(TEXT("いまの位置から %s へ向かう航海に決めました（地図を閉じると航路に沿って進めます）"), *ToName);
			SyncFromSubsystem(V);
		}
		else
		{
			Message = TEXT("いまの位置からの航路が見つかりません");
		}
		return FReply::Handled();
	}
	if ((K == EKeys::Enter || K == EKeys::SpaceBar) && V && V->State != EVoyageState::AtSea &&
		SelPorts.Num() >= 2 && PreviewLegs.Num() == SelPorts.Num() - 1)
	{
		if (V->SetItinerary(SelPorts))
		{
			const FString FromName = V->GetPorts().IsValidIndex(SelPorts[0]) ? V->GetPorts()[SelPorts[0]].Name : TEXT("");
			const FString ToName = V->GetPorts().IsValidIndex(SelPorts.Last()) ? V->GetPorts()[SelPorts.Last()].Name : TEXT("");
			if (PreviewLegs.Num() > 1)
			{
				Message = FString::Printf(TEXT("航海を決めました：%s → … → %s（全 %d 区間）"), *FromName, *ToName, PreviewLegs.Num());
			}
			else
			{
				Message = FString::Printf(TEXT("航海を決めました：%s → %s"), *FromName, *ToName);
			}
			FocusOn(V->Lon, V->Lat, 4.f);
		}
		return FReply::Handled();
	}
	if (IsFreeSail(V) && !V->bHasSeaMark && (K == EKeys::Two || K == EKeys::Three || K == EKeys::Four))
	{
		Message = TEXT("自由航行では、設定地点（海をクリックして Enter）か行き先の港を決めると早送りできます");
		return FReply::Handled();
	}
	if (V && V->State == EVoyageState::Planned && (K == EKeys::Two || K == EKeys::Three || K == EKeys::Four))
	{
		Message = TEXT("早送りは港を出てから使えます（港から 2 km 出ると外洋に出ます）");
		return FReply::Handled();
	}
	if (IsFreeSail(V) && V->bHasSeaMark && (K == EKeys::Two || K == EKeys::Three || K == EKeys::Four))
	{
		V->SetWarp(K == EKeys::Two ? 10.f : K == EKeys::Three ? 100.f : 1000.f);
		Message = FString::Printf(TEXT("早送り ×%.0f：陸を避けた道筋に沿って設定地点の %.0f km 手前まで進みます（1 で等速）"), V->GetWarp(), V->MarkSkipStopKm);
		return FReply::Handled();
	}
	if (V && V->State == EVoyageState::AtSea)
	{
		const float W = K == EKeys::One ? 1.f : K == EKeys::Two ? 10.f : K == EKeys::Three ? 100.f : K == EKeys::Four ? 1000.f : 0.f;
		if (W > 0.f)
		{
			V->SetWarp(W);
			return FReply::Handled();
		}
	}
	if (K == EKeys::R && V && V->HasSavedVoyage() && V->State != EVoyageState::AtSea)
	{
		if (V->ResumeSavedVoyage())
		{
			SyncFromSubsystem(V);
			FocusOn(V->Lon, V->Lat, 4.f);
			Message = (V->State == EVoyageState::AtSea)
				? TEXT("航海を再開しました。地図を閉じると外洋に出ます")
				: TEXT("保存した寄港地から再開します。地図を閉じて出港してください");
		}
		return FReply::Handled();
	}
	if (K == EKeys::Home && V)
	{
		FocusOn(V->State == EVoyageState::None ? 140.0 : V->Lon, V->State == EVoyageState::None ? 30.0 : V->Lat, V->State == EVoyageState::None ? 1.f : 4.f);
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(Geo, E);
}

// ---------------------------------------------------------------- v0.27: J = move to a port (or, the submarine, a point at sea)
void UWorldMapWidget::OnJumpKey(UVoyageSubsystem* V)
{
	if (!V)
	{
		return;
	}
	// the target: the port under the cursor, else the last port chosen, else (submarine) the sea under the cursor
	int32 Port = Hover;
	if (Port == INDEX_NONE && SelPorts.Num() > 0)
	{
		Port = SelPorts.Last();
	}
	bool bSea = false;
	double SLon = 0.0, SLat = 0.0;
	if (Port == INDEX_NONE)
	{
		if (!bSubMode || LastMouse.X < 0.0)
		{
			Message = TEXT("移動先の港にマウスを合わせて J を押してください");
			return;
		}
		const FVector2D LL = LocalToLonLat(LastMouse, LastSize);
		if (!V->NearestSeaPoint(LL.X, LL.Y, 150.0, SLon, SLat))
		{
			Message = TEXT("そこは陸か、航路から遠すぎます（海の上で J を押してください）");
			return;
		}
		bSea = true;
	}
	const double Now = FPlatformTime::Seconds();
	const bool bSame = bSea ? (bJumpSea && FMath::Abs(SLon - JumpLon) < 1e-6 && FMath::Abs(SLat - JumpLat) < 1e-6) : (!bJumpSea && Port == JumpPort);
	if (!bSame || Now - JumpAskedAt > 8.0)
	{
		// first J: show the estimate and ask again
		JumpPort = bSea ? INDEX_NONE : Port;
		bJumpSea = bSea;
		JumpLon = SLon;
		JumpLat = SLat;
		JumpAskedAt = Now;
		const double Km = bSea ? V->JumpKmToPoint(true, SLon, SLat) : V->JumpKmToPort(bSubMode, Port);
		const double Hours = Km / (FMath::Max(V->CruiseKn, 1.0) * 1.852);
		const int32 D = FMath::FloorToInt(Hours / 24.0), H = FMath::RoundToInt(Hours - D * 24.0);
		const FString Name = bSea
			? FString::Printf(TEXT("外洋 %.2f°%s %.2f°%s"), FMath::Abs(SLat), SLat >= 0 ? TEXT("N") : TEXT("S"), FMath::Abs(SLon), SLon >= 0 ? TEXT("E") : TEXT("W"))
			: V->GetPorts()[Port].Name;
		Message = FString::Printf(TEXT("J をもう一度：%s へ移動（約 %.0f 海里・%s分、時計を進めます。いまの航海は終わります）"), *Name, Km / 1.852,
			D > 0 ? *FString::Printf(TEXT("%d 日 %d 時間"), D, H) : *FString::Printf(TEXT("%d 時間"), H));
		return;
	}
	JumpAskedAt = -100.0;
	UShipVoyageComponent* VC = nullptr;
	for (TActorIterator<AActor> It(GetWorld()); It && !VC; ++It)
	{
		VC = It->FindComponentByClass<UShipVoyageComponent>();
	}
	FString Why;
	const bool bOk = VC && (bSea ? VC->JumpToSea(SLon, SLat, Why) : VC->JumpToPort(Port, Why));
	if (!bOk)
	{
		Message = Why.IsEmpty() ? FString(TEXT("移動できませんでした")) : Why;
		return;
	}
	SelPorts.Reset();
	PreviewLegs.Reset();
	PreviewTotalKm = 0.0;
	OnClose.ExecuteIfBound();
}

// ------------------------------------------------------------------ drawing
void UWorldMapWidget::DrawPolyline(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const TArray<FVector2D>& LL,
	const FLinearColor& Color, float Thickness, int32 First, int32 Last) const
{
	const FVector2D Size = Geo.GetLocalSize();
	if (Last < 0)
	{
		Last = LL.Num() - 1;
	}
	if (Last - First < 1)
	{
		return;
	}
	// unwrap the longitudes so a line across the date line stays continuous, then draw it and its copies one map-width away
	const double MapW = Size.X * Zoom;
	TArray<FVector2D> Pts;
	FVector2D P0 = LonLatToLocal(LL[First], Size);
	Pts.Add(P0);
	double Lon = LL[First].X;
	for (int32 i = First + 1; i <= Last; ++i)
	{
		double D = LL[i].X - LL[i - 1].X;
		D -= 360.0 * FMath::RoundToDouble(D / 360.0);
		Lon += D;
		const FVector2D Q = LonLatToLocal(FVector2D(LL[First].X, LL[i].Y), Size);
		Pts.Add(FVector2D(P0.X + (Lon - LL[First].X) / 360.0 * MapW, Q.Y));
	}
	for (int32 k = -1; k <= 1; ++k)
	{
		TArray<FVector2D> Shifted = Pts;
		for (FVector2D& P : Shifted)
		{
			P.X += k * MapW;
		}
		FSlateDrawElement::MakeLines(Out, Layer, Geo.ToPaintGeometry(), Shifted, ESlateDrawEffect::None, Color, true, Thickness);
	}
}

int32 UWorldMapWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& Cull, FSlateWindowElementList& Out,
	int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const
{
	const FVector2D Size = Geo.GetLocalSize();
	const UVoyageSubsystem* V = Voy();
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("GenericWhiteBox");

	// background (the sea colour beyond the poles) and the map, drawn three times across so panning wraps
	FSlateDrawElement::MakeBox(Out, Layer, Geo.ToPaintGeometry(), White, ESlateDrawEffect::None, FLinearColor(0.012f, 0.03f, 0.06f, 1.f));
	const double MapW = Size.X * Zoom, MapH = MapW * 0.5;
	const FVector2D Origin(Size.X * 0.5 - Centre.X * MapW, Size.Y * 0.5 - Centre.Y * MapH);
	if (Zoom >= 2.f)
	{
		// zoomed in: plain sea under the vector land (the 4096 px texture would show blurred port dots and coasts)
		FSlateDrawElement::MakeBox(Out, Layer + 1, Geo.ToPaintGeometry(), White, ESlateDrawEffect::None, FLinearColor(FColor(17, 48, 80)));
	}
	else if (MapTex)
	{
		for (int32 k = -1; k <= 1; ++k)
		{
			const FVector2D O = Origin + FVector2D(k * MapW, 0.0);
			if (O.X > Size.X || O.X + MapW < 0)
			{
				continue;
			}
			FSlateDrawElement::MakeBox(Out, Layer + 1, Geo.ToPaintGeometry(FVector2f(MapW, MapH), FSlateLayoutTransform(FVector2f(O))), &MapBrush);
		}
	}
	// zoomed in, the 4096 px texture blurs: draw the land as shapes on top (sharp at any zoom) and a lat / lon grid
	if (Zoom >= 2.f)
	{
		DrawLand(Out, Layer + 2, Geo);
	}
	if (Zoom >= 1.5f)
	{
		DrawGrid(Out, Layer + 4, Geo);
	}
	const int32 L = Layer + 5;
	if (!V || !V->IsLoaded())
	{
		FSlateDrawElement::MakeText(Out, L, Geo.ToPaintGeometry(FVector2f(800, 40), FSlateLayoutTransform(FVector2f(40, 40))),
			TEXT("航路のデータが読み込めませんでした（Content/CruiseShip/World/Data）"), Font(18), ESlateDrawEffect::None, ColText);
		return L;
	}

	// route preview / active multi-leg itinerary, with completed/active/upcoming states
	const bool bShowActive = (V->State == EVoyageState::AtSea && !IsFreeSail(V)) || MatchesActiveItinerary(V);
	const TArray<int32>& DisplayPorts = bShowActive ? V->ItineraryPorts : SelPorts;
	const TArray<FVoyageRoute>& DisplayLegs = bShowActive ? V->Legs : PreviewLegs;
	const bool bTrackProgress = bShowActive && (V->State == EVoyageState::AtSea || V->State == EVoyageState::Arrived ||
		(V->State == EVoyageState::Planned && V->CurrentLeg > 0));

	for (int32 LegIdx = 0; LegIdx < DisplayLegs.Num(); ++LegIdx)
	{
		const FVoyageRoute& Leg = DisplayLegs[LegIdx];
		if (!Leg.IsValid())
		{
			continue;
		}
		if (bTrackProgress)
		{
			if (LegIdx < V->CurrentLeg || (V->State == EVoyageState::Arrived && LegIdx == V->CurrentLeg))
			{
				DrawPolyline(Out, L + 1, Geo, Leg.Points, ColDone, 3.f);
			}
			else if (LegIdx == V->CurrentLeg)
			{
				DrawPolyline(Out, L, Geo, Leg.Points, ColRoute, 2.5f);
				if (V->AlongKm > 0.0 && Leg.CumKm.Num() == Leg.Points.Num())
				{
					const int32 Done = FMath::Clamp(int32(Algo::UpperBound(Leg.CumKm, V->AlongKm)) - 1, 0, Leg.Points.Num() - 1);
					TArray<FVector2D> Sailed;
					Sailed.Append(Leg.Points.GetData(), Done + 1);
					Sailed.Add(FVector2D(V->Lon, V->Lat));
					DrawPolyline(Out, L + 1, Geo, Sailed, ColDone, 3.f);
				}
			}
			else
			{
				DrawPolyline(Out, L, Geo, Leg.Points, ColUpcoming, 2.2f);
			}
		}
		else
		{
			DrawPolyline(Out, L, Geo, Leg.Points, ColRoute, 2.5f);
		}
	}

	// ports (dots get bigger as you zoom in); numbered waypoint markers [1]..[7] for selected ports
	TMap<int32, TArray<int32>> PortStops;
	for (int32 i = 0; i < DisplayPorts.Num(); ++i)
	{
		PortStops.FindOrAdd(DisplayPorts[i]).Add(i + 1);
	}
	const float Dot = FMath::Clamp(2.f + Zoom * 0.4f, 3.f, 8.f);
	for (const FVoyagePort& P : V->GetPorts())
	{
		const FVector2D Pt = LonLatToLocal(FVector2D(P.Lon, P.Lat), Size);
		if (Pt.X < -20 || Pt.Y < -20 || Pt.X > Size.X + 20 || Pt.Y > Size.Y + 20 || !ShowsPort(P))
		{
			continue;
		}
		const TArray<int32>* Stops = PortStops.Find(P.Id);
		const bool bSelected = (Stops && Stops->Num() > 0);
		const bool bHot = (P.Id == Hover);
		const bool bNavalHere = bSubMode && P.bNaval;
		const bool bHome = bSubMode && P.Id == V->SubHomePort;
		const bool bAt = bSubMode && P.Id == V->SubAtPort && V->State != EVoyageState::AtSea;
		FLinearColor C = bHot ? ColPortHot : bHome ? ColHome : bNavalHere ? ColNaval : ColPort;
		if (bNavalHere)
		{
			// a naval port: a larger dark-edged square under the dot
			const float R = Dot * 2.2f;
			FSlateDrawElement::MakeBox(Out, L + 2, Geo.ToPaintGeometry(FVector2f(R, R), FSlateLayoutTransform(FVector2f(Pt - FVector2D(R, R) * 0.5))), White,
				ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.75f));
		}
		if (bSelected)
		{
			const bool bStart = (*Stops)[0] == 1;
			const bool bEnd = (DisplayPorts.Num() >= 2) && (Stops->Last() == DisplayPorts.Num());
			C = bStart ? ColFrom : bEnd ? ColTo : ColVia;
		}
		const float S = bSelected ? Dot * 2.0f : bHot ? Dot * 1.8f : Dot;
		FSlateDrawElement::MakeBox(Out, L + 2, Geo.ToPaintGeometry(FVector2f(S, S), FSlateLayoutTransform(FVector2f(Pt - FVector2D(S, S) * 0.5))), White,
			ESlateDrawEffect::None, C);
		const FString Tag = bHome && bAt ? TEXT("母港・現在地 ") : bHome ? TEXT("母港 ") : bAt ? TEXT("現在地 ") : TEXT("");
		if (bSelected)
		{
			TArray<FString> Nums;
			Nums.Reserve(Stops->Num());
			for (int32 St : *Stops) { Nums.Add(FString::FromInt(St)); }
			const FString Label = FString::Printf(TEXT("[%s] %s%s"), *FString::Join(Nums, TEXT(",")), *Tag, *P.Name);
			FSlateDrawElement::MakeText(Out, L + 3, Geo.ToPaintGeometry(FVector2f(360, 24), FSlateLayoutTransform(FVector2f(Pt + FVector2D(S * 0.7f + 3.f, -10.f)))),
				Label, Font(13, true), ESlateDrawEffect::None, C);
		}
		else if (bHot || !Tag.IsEmpty() || (bNavalHere && Zoom >= 2.5f) || (Zoom >= 6.f && P.Rank <= 4) || Zoom >= 12.f)
		{
			FSlateDrawElement::MakeText(Out, L + 3, Geo.ToPaintGeometry(FVector2f(300, 24), FSlateLayoutTransform(FVector2f(Pt + FVector2D(S, -10)))),
				Tag + P.Name, Font(bHot || !Tag.IsEmpty() ? 13 : 10, !Tag.IsEmpty()), ESlateDrawEffect::None, C);
		}
	}

	// nearby AI ships (Phase 17: radar-range contacts within 30 km, shown even in dense fog)
	if (V->State == EVoyageState::AtSea)
	{
		const UVoyageTrafficSubsystem* Traffic = UVoyageTrafficSubsystem::Get(this);
		if (Traffic)
		{
			double SunEl = 30.0, SunAz = 180.0;
			V->GetSun(SunEl, SunAz);
			double VisM = 20000.0;
			if (const UVoyageWeatherSubsystem* WS = UVoyageWeatherSubsystem::Get(this))
			{
				if (WS->Now.bValid)
				{
					VisM = double(WS->Now.VisibilityM);
				}
			}
			TArray<VoyageTrafficMath::FNearbyShip> NearbyShips;
			Traffic->GetNearbyShips(V->Lon, V->Lat, V->HeadingDeg, V->CruiseKn, VisM, SunEl, NearbyShips);
			const double CosLat = FMath::Max(0.1, FMath::Cos(FMath::DegreesToRadians(V->Lat)));
			const FLinearColor ColAIShip(0.35f, 1.f, 0.55f, 0.95f);
			for (const VoyageTrafficMath::FNearbyShip& S : NearbyShips)
			{
				const double ShipLat = V->Lat + (S.RelNorthKm / VoyageTrafficMath::kEarthRadiusKm) * (180.0 / PI);
				const double ShipLon = V->Lon + (S.RelEastKm / (VoyageTrafficMath::kEarthRadiusKm * CosLat)) * (180.0 / PI);
				const FVector2D Pt = LonLatToLocal(FVector2D(ShipLon, ShipLat), Size);
				if (Pt.X < -20 || Pt.Y < -20 || Pt.X > Size.X + 20 || Pt.Y > Size.Y + 20)
				{
					continue;
				}
				FSlateDrawElement::MakeBox(Out, L + 3,
					Geo.ToPaintGeometry(FVector2f(6.f, 6.f), FSlateLayoutTransform(FVector2f(Pt - FVector2D(3.f, 3.f)))),
					White, ESlateDrawEffect::None, ColAIShip);
				const FVector2D Dir(FMath::Sin(FMath::DegreesToRadians(S.HeadingDeg)), -FMath::Cos(FMath::DegreesToRadians(S.HeadingDeg)));
				FSlateDrawElement::MakeLines(Out, L + 3, Geo.ToPaintGeometry(),
					{ Pt, Pt + Dir * 10.0 }, ESlateDrawEffect::None, ColAIShip, true, 1.5f);
			}
		}
	}

	DrawSetCourse(Out, L + 4, Geo, V);

	// where we are and which way we are heading (v0.26: in port too, with a heading line and the position)
	double OwnLon = 0.0, OwnLat = 0.0, OwnHdg = 0.0;
	if (OwnPosition(V, OwnLon, OwnLat, OwnHdg))
	{
		const FVector2D Pt = LonLatToLocal(FVector2D(OwnLon, OwnLat), Size);
		const FVector2D Dir(FMath::Sin(FMath::DegreesToRadians(OwnHdg)), -FMath::Cos(FMath::DegreesToRadians(OwnHdg)));
		const FVector2D Side(-Dir.Y, Dir.X);
		const FLinearColor ColOwn(0.35f, 1.f, 0.55f, 1.f);
		// heading line, dashed, ~110 px ahead
		for (int32 i = 0; i < 6; ++i)
		{
			const double A = 20.0 + i * 16.0;
			FSlateDrawElement::MakeLines(Out, L + 4, Geo.ToPaintGeometry(), TArray<FVector2D>{ Pt + Dir * A, Pt + Dir * (A + 9.0) }, ESlateDrawEffect::None, ColOwn, true, 2.f);
		}
		// a ring round the boat and the arrow
		TArray<FVector2D> Ring;
		for (int32 i = 0; i <= 24; ++i)
		{
			const double R = FMath::DegreesToRadians(i * 15.0);
			Ring.Add(Pt + FVector2D(FMath::Cos(R), FMath::Sin(R)) * 17.0);
		}
		FSlateDrawElement::MakeLines(Out, L + 4, Geo.ToPaintGeometry(), Ring, ESlateDrawEffect::None, FLinearColor(ColOwn.R, ColOwn.G, ColOwn.B, 0.6f), true, 1.5f);
		const TArray<FVector2D> Tri = { Pt + Dir * 14.0, Pt - Dir * 8.0 + Side * 7.0, Pt - Dir * 4.0, Pt - Dir * 8.0 - Side * 7.0, Pt + Dir * 14.0 };
		FSlateDrawElement::MakeLines(Out, L + 5, Geo.ToPaintGeometry(), Tri, ESlateDrawEffect::None, FLinearColor::White, true, 3.f);
		const FString Tag = FString::Printf(TEXT("現在地  %.2f°%s %.2f°%s  針路 %03.0f°"),
			FMath::Abs(OwnLat), OwnLat >= 0 ? TEXT("N") : TEXT("S"), FMath::Abs(OwnLon), OwnLon >= 0 ? TEXT("E") : TEXT("W"), OwnHdg);
		FSlateDrawElement::MakeText(Out, L + 5, Geo.ToPaintGeometry(FVector2f(420, 24), FSlateLayoutTransform(FVector2f(Pt + FVector2D(-40.0, 24.0)))),
			Tag, Font(12, true), ESlateDrawEffect::None, ColOwn);
	}

	// info panel
	const double SpeedKmh = FMath::Max(V->CruiseKn, 1.0) * 1.852;
	TArray<FString> Lines;
	Lines.Add(bSubMode ? TEXT("世界の航海（潜水艦）") : TEXT("世界の航海"));
	if (bSubMode)
	{
		const FString Home = V->GetPorts().IsValidIndex(V->SubHomePort) ? V->GetPorts()[V->SubHomePort].Name : TEXT("―");
		const FString At = V->State == EVoyageState::AtSea ? FString(TEXT("航海中"))
			: V->GetPorts().IsValidIndex(V->SubAtPort) ? V->GetPorts()[V->SubAtPort].Name : FString(TEXT("―"));
		Lines.Add(FString::Printf(TEXT("母港：%s   現在地：%s   （紫の点＝軍港）"), *Home, *At));
	}
	if (IsFreeSail(V))
	{
		const FString Off = V->GetPorts().IsValidIndex(V->Route.FromPort) ? V->GetPorts()[V->Route.FromPort].Name : TEXT("");
		Lines.Add(V->bHasSeaMark ? FString::Printf(TEXT("自由航行（%s の沖・設定地点へ）"), *Off) : FString::Printf(TEXT("自由航行（%s の沖・行き先なし）"), *Off));
		Lines.Add(FString::Printf(TEXT("位置  %.2f°%s  %.2f°%s   針路 %03.0f°"), FMath::Abs(V->Lat), V->Lat >= 0 ? TEXT("N") : TEXT("S"),
			FMath::Abs(V->Lon), V->Lon >= 0 ? TEXT("E") : TEXT("W"), V->HeadingDeg));
		if (V->bHasSeaMark && V->MarkRemainingKm() >= 0.0)
		{
			const double MKm = V->MarkRemainingKm();
			Lines.Add(FString::Printf(TEXT("設定地点まで %.0f km  %.0f kn で %.1f 時間   早送り ×%.0f（1：×1  2：×10  3：×100  4：×1000）"),
				MKm, V->CruiseKn, MKm / FMath::Max(1.0, V->CruiseKn * 1.852), V->GetWarp()));
		}
		if (SelPorts.Num() > 0 && PreviewLegs.Num() > 0)
		{
			AppendPortChainLines(V, SelPorts, Lines);
			Lines.Add(FString::Printf(TEXT("いまの位置から %.0f 海里（%.0f km）  所要 %s（%.0f kn）"),
				PreviewTotalKm / 1.852, PreviewTotalKm, *Hours(PreviewTotalKm / SpeedKmh), V->CruiseKn));
			Lines.Add(TEXT("Enter：この航海に決める（右クリック／BackSpace で 1 港戻す）"));
		}
		else
		{
			Lines.Add(TEXT("行き先の港をクリックして Enter（いまの位置から航路を引きます・最大 6 港）"));
			Lines.Add(TEXT("海をクリックして Enter：その地点を設定地点に（Del で消す）"));
		}
		if (const UVoyageWeatherSubsystem* WS = UVoyageWeatherSubsystem::Get(this))
		{
			Lines.Add(TEXT("天気  ") + WS->Describe());
		}
	}
	else if (V->State == EVoyageState::AtSea || V->State == EVoyageState::Arrived)
	{
		double El, Az;
		V->GetSun(El, Az);
		const FString FromName = V->GetPorts().IsValidIndex(V->Route.FromPort) ? V->GetPorts()[V->Route.FromPort].Name : TEXT("?");
		const FString ToName = V->GetPorts().IsValidIndex(V->Route.ToPort) ? V->GetPorts()[V->Route.ToPort].Name : TEXT("?");
		if (V->Legs.Num() > 1)
		{
			Lines.Add(FString::Printf(TEXT("区間 %d/%d：%s → %s"), V->CurrentLeg + 1, V->Legs.Num(), *FromName, *ToName));
			AppendPortChainLines(V, V->ItineraryPorts, Lines);
		}
		else
		{
			Lines.Add(FString::Printf(TEXT("%s → %s"), *FromName, *ToName));
		}
		Lines.Add(FString::Printf(TEXT("位置  %.2f°%s  %.2f°%s   針路 %03.0f°"), FMath::Abs(V->Lat), V->Lat >= 0 ? TEXT("N") : TEXT("S"),
			FMath::Abs(V->Lon), V->Lon >= 0 ? TEXT("E") : TEXT("W"), V->HeadingDeg));
		if (V->Legs.Num() > 1)
		{
			Lines.Add(FString::Printf(TEXT("この区間 残り %.0f 海里（%.0f km）  到着まで %s（%.0f kn）"),
				V->RemainingKm() / 1.852, V->RemainingKm(), *Hours(V->EtaHours()), V->CruiseKn));
			const double RemAllKm = V->ItineraryRemainingKm();
			Lines.Add(FString::Printf(TEXT("全行程 残り %.0f 海里（%.0f km）  全到着まで %s"),
				RemAllKm / 1.852, RemAllKm, *Hours(RemAllKm / SpeedKmh)));
		}
		else
		{
			Lines.Add(FString::Printf(TEXT("残り %.0f 海里（%.0f km）  到着まで %s（%.0f kn）"), V->RemainingKm() / 1.852, V->RemainingKm(), *Hours(V->EtaHours()), V->CruiseKn));
		}
		Lines.Add(FString::Printf(TEXT("日時（UTC） %s   太陽の高さ %.0f°"), *V->UtcNow.ToString(TEXT("%Y-%m-%d %H:%M")), El));
		Lines.Add(FString::Printf(TEXT("早送り ×%.0f   （1：×1  2：×10  3：×100  4：×1000）"), V->GetWarp()));
		const double RemFuelEst = VoyageMath::EstimateLegFuelPct(V->RemainingKm(), V->CruiseKn);
		if (!bSubMode)   // the nuclear submarine needs no fuel (Phase 20f)
		{
			Lines.Add(FString::Printf(TEXT("燃料 残 %.0f%%   この区間 残り予想消費 %.0f%%%s"),
				V->SavedFuelPct, RemFuelEst,
				RemFuelEst > double(V->SavedFuelPct) ? TEXT("（⚠ 寄港補給・減速推奨）") : TEXT("")));
		}
		if (const UVoyageWeatherSubsystem* WS = UVoyageWeatherSubsystem::Get(this))
		{
			Lines.Add(TEXT("天気  ") + WS->Describe());
		}
	}
	else if (DisplayLegs.Num() > 0)
	{
		AppendPortChainLines(V, DisplayPorts, Lines);
		const double TotalKm = bShowActive ? V->TotalItineraryKm() : PreviewTotalKm;
		if (DisplayLegs.Num() > 1)
		{
			Lines.Add(FString::Printf(TEXT("全 %d 区間（寄港 %d 港）  合計 %.0f 海里（%.0f km）"),
				DisplayLegs.Num(), FMath::Max(0, DisplayPorts.Num() - 2), TotalKm / 1.852, TotalKm));
		}
		else
		{
			Lines.Add(FString::Printf(TEXT("距離 %.0f 海里（%.0f km）"), TotalKm / 1.852, TotalKm));
		}
		Lines.Add(FString::Printf(TEXT("合計所要 %s（%.0f kn）"), *Hours(TotalKm / SpeedKmh), V->CruiseKn));
		double MaxLegFuelPct = 0.0;
		double TotalFuelPct = 0.0;
		for (const FVoyageRoute& Leg : DisplayLegs)
		{
			const double LegFuel = VoyageMath::EstimateLegFuelPct(Leg.TotalKm, V->CruiseKn);
			MaxLegFuelPct = FMath::Max(MaxLegFuelPct, LegFuel);
			TotalFuelPct += LegFuel;
		}
		if (bSubMode)
		{
		}
		else if (DisplayLegs.Num() > 1)
		{
			Lines.Add(FString::Printf(TEXT("予想燃料：最長区間 %.0f%%（寄港地で満タン補給・全区間計 %.0f%%）%s"),
				MaxLegFuelPct, TotalFuelPct,
				MaxLegFuelPct > 95.0 ? TEXT(" ⚠ 寄港追加推奨") : TEXT("")));
		}
		else
		{
			Lines.Add(FString::Printf(TEXT("予想燃料消費：約 %.0f%%%s"),
				MaxLegFuelPct,
				MaxLegFuelPct > 95.0 ? TEXT("（⚠ 無寄港では不足の可能性・寄港地を追加推奨）") : TEXT("")));
		}
		const TArray<FString> Passages = CollectPassages(DisplayLegs);
		if (Passages.Num())
		{
			Lines.Add(TEXT("経由 ") + FString::Join(Passages, TEXT("・")));
		}
		const bool bSet = (V->State == EVoyageState::Planned) && MatchesActiveItinerary(V);
		if (bSet)
		{
			if (V->Legs.Num() > 1 && V->CurrentLeg > 0)
			{
				Lines.Add(FString::Printf(TEXT("寄港中（次：区間 %d/%d 出港待ち）"), V->CurrentLeg + 1, V->Legs.Num()));
			}
			else
			{
				Lines.Add(TEXT("この航海に決まっています"));
			}
			if (const UVoyageWeatherSubsystem* WS = UVoyageWeatherSubsystem::Get(this))
			{
				Lines.Add(TEXT("いまの天気  ") + WS->Describe());
			}
		}
		else
		{
			const int32 RemSlots = VoyageMath::kMaxItineraryPorts - DisplayPorts.Num();
			Lines.Add(RemSlots > 0
				? FString::Printf(TEXT("Enter：この航海に決める  （あと %d 港追加可）"), RemSlots)
				: TEXT("Enter：この航海に決める  （上限 7 港）"));
		}
	}
	else if (SelPorts.Num() == 1 && V->GetPorts().IsValidIndex(SelPorts[0]))
	{
		Lines.Add(FString::Printf(TEXT("出発：%s%s"), *V->GetPorts()[SelPorts[0]].Name, SubStartLocked() ? TEXT("（いま停泊している港）") : TEXT("")));
		Lines.Add(bSubMode ? TEXT("行き先の港をクリック（軍港にも民間の港にも行けます・最大 7 港）") : TEXT("次の寄港地・到着港をクリック（最大 7 港）"));
	}
	else
	{
		Lines.Add(TEXT("出発する港をクリック（連続クリックで最大 7 港）"));
	}
	if (V->HasSavedVoyage() && V->State != EVoyageState::AtSea)
	{
		Lines.Add(TEXT("保存した航海：") + V->SavedVoyageText() + TEXT("   R：再開"));
	}
	if (V && V->IsTripLogging())
	{
		Lines.Add(TEXT("航海の記録：") + V->GetTripPath());   // v0.32
	}
	if (!Message.IsEmpty())
	{
		Lines.Add(Message);
	}
	const float LineH = 26.f, PanelH = 24.f + LineH * Lines.Num();
	float PanelW = 420.f;
	const TSharedRef<FSlateFontMeasure> FM = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	for (int32 i = 0; i < Lines.Num(); ++i)
	{
		PanelW = FMath::Max(PanelW, float(FM->Measure(Lines[i], Font(i == 0 ? 17 : 13, i == 0)).X) + 32.f);
	}
	FSlateDrawElement::MakeBox(Out, L + 5, Geo.ToPaintGeometry(FVector2f(PanelW, PanelH), FSlateLayoutTransform(FVector2f(24, 24))), White,
		ESlateDrawEffect::None, ColPanel);
	for (int32 i = 0; i < Lines.Num(); ++i)
	{
		FSlateDrawElement::MakeText(Out, L + 6, Geo.ToPaintGeometry(FVector2f(PanelW - 24, LineH), FSlateLayoutTransform(FVector2f(36, 34 + i * LineH))),
			Lines[i], Font(i == 0 ? 17 : 13, i == 0), ESlateDrawEffect::None, i == 0 ? FLinearColor(1.f, 0.85f, 0.5f) : ColText);
	}

	// key help and attribution
	const FString Help = bSubMode
		? TEXT("左クリック：港を追加（最大7港）  右クリック／BackSpace：1港戻す  Del：やり直す  Enter：決定  J：港・海へ移動  H：軍港を母港にする  ホイール・＋／−：拡大・縮小  ドラッグ：移動  Home：現在地  O／Esc：閉じる")
		: TEXT("左クリック：港を追加（最大7港）  右クリック／BackSpace：1港戻す  Del：全解除  Enter：決定  J：港へ移動  ホイール・＋／−：拡大・縮小  ドラッグ：移動  Home：現在地  O／Esc：閉じる");
	FSlateDrawElement::MakeBox(Out, L + 5, Geo.ToPaintGeometry(FVector2f(Size.X, 58), FSlateLayoutTransform(FVector2f(0, Size.Y - 58))), White,
		ESlateDrawEffect::None, ColPanel);
	FSlateDrawElement::MakeText(Out, L + 6, Geo.ToPaintGeometry(FVector2f(Size.X - 40, 24), FSlateLayoutTransform(FVector2f(24, Size.Y - 52))),
		Help, Font(12), ESlateDrawEffect::None, ColText);
	FSlateDrawElement::MakeText(Out, L + 6, Geo.ToPaintGeometry(FVector2f(Size.X - 40, 20), FSlateLayoutTransform(FVector2f(24, Size.Y - 26))),
		TEXT("航路網：Eurostat SeaRoute（EUPL-1.2）  地図・港：Natural Earth  天気：Open-Meteo.com（CC BY 4.0）"), Font(10), ESlateDrawEffect::None, FLinearColor(0.7f, 0.75f, 0.8f, 0.9f));
	return L + 6;
}
