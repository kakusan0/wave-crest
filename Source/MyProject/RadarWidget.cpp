#include "RadarWidget.h"
#include "VoyageSubsystem.h"
#include "VoyageTrafficSubsystem.h"
#include "VoyageWeatherSubsystem.h"
#include "ShipVoyageComponent.h"
#include "ShipWalkComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

namespace
{
	const FLinearColor ColRadarBg(0.01f, 0.06f, 0.04f, 0.82f);
	const FLinearColor ColRadarRing(0.15f, 0.65f, 0.35f, 0.55f);
	const FLinearColor ColRadarHdg(0.45f, 1.0f, 0.65f, 0.85f);
	const FLinearColor ColRadarBlip(0.35f, 1.0f, 0.45f, 0.98f);
	const FLinearColor ColRadarWarn(1.0f, 0.35f, 0.2f, 1.0f);
	const FLinearColor ColRadarText(0.75f, 1.0f, 0.82f, 0.95f);

	void DrawCircle(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo,
		const FVector2D& Centre, float Radius, const FLinearColor& Color, float Thickness, int32 Segs = 48)
	{
		TArray<FVector2D> Pts;
		Pts.Reserve(Segs + 1);
		for (int32 i = 0; i <= Segs; ++i)
		{
			const float Ang = (float(i) / float(Segs)) * 2.f * PI;
			Pts.Add(Centre + FVector2D(FMath::Cos(Ang) * Radius, FMath::Sin(Ang) * Radius));
		}
		FSlateDrawElement::MakeLines(Out, Layer, Geo.ToPaintGeometry(), Pts, ESlateDrawEffect::None, Color, true, Thickness);
	}
}

TSharedRef<SWidget> URadarWidget::RebuildWidget()
{
	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}
	if (!WidgetTree->RootWidget)
	{
		WidgetTree->RootWidget = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	}
	return Super::RebuildWidget();
}

void URadarWidget::Toggle()
{
	SetRadarVisible(!bRadarVisible);
}

void URadarWidget::SetRadarVisible(bool bInVisible)
{
	bRadarVisible = bInVisible;
	SetVisibility(bRadarVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

FSlateFontInfo URadarWidget::MakeFont(int32 Size, bool bBold) const
{
	FSlateFontInfo F = FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
	F.OutlineSettings.OutlineSize = 1;
	return F;
}

int32 URadarWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& Cull,
	FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const
{
	if (!bRadarVisible)
	{
		return Layer;
	}
	const UVoyageSubsystem* V = UVoyageSubsystem::Get(this);
	const UVoyageTrafficSubsystem* Traffic = UVoyageTrafficSubsystem::Get(this);
	if (!V || V->State != EVoyageState::AtSea || !Traffic)
	{
		return Layer;
	}
	// open sea only: not in the departure harbour, not while coming in to the berth, and not while walking indoors
	if (const UShipVoyageComponent* VC = Voyage.Get())
	{
		if (VC->Stage != EVoyageStage::OpenSea)
		{
			return Layer;
		}
		if (const AActor* Ship = VC->GetOwner())
		{
			if (const UShipWalkComponent* Walk = Ship->FindComponentByClass<UShipWalkComponent>(); Walk && Walk->bWalking)
			{
				return Layer;
			}
		}
	}

	const FVector2D Size = Geo.GetLocalSize();
	const float ScopeR = 96.f;
	// left edge, above the speed panel (which takes the bottom ~250 px) and below the weather lines at the top left
	const FVector2D Centre(ScopeR + 42.f, Size.Y - ScopeR - 312.f);
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("GenericWhiteBox");
	const float RangeLimKm = FMath::Clamp(MaxRangeKm, 1.f, float(VoyageTrafficMath::kSpawnRadiusKm));

	// Background panel
	const FVector2D BoxPos = Centre - FVector2D(ScopeR + 12.f, ScopeR + 26.f);
	const FVector2D BoxSize(2.f * ScopeR + 24.f, 2.f * ScopeR + 72.f);
	FSlateDrawElement::MakeBox(Out, Layer, Geo.ToPaintGeometry(FVector2f(BoxSize), FSlateLayoutTransform(FVector2f(BoxPos))),
		White, ESlateDrawEffect::None, ColRadarBg);

	// Concentric range rings (10, 20, 30 km) and N/E crosshairs
	DrawCircle(Out, Layer + 1, Geo, Centre, ScopeR, ColRadarRing, 1.5f);
	DrawCircle(Out, Layer + 1, Geo, Centre, ScopeR * (2.f / 3.f), ColRadarRing, 1.f);
	DrawCircle(Out, Layer + 1, Geo, Centre, ScopeR * (1.f / 3.f), ColRadarRing, 1.f);
	FSlateDrawElement::MakeLines(Out, Layer + 1, Geo.ToPaintGeometry(),
		{ Centre - FVector2D(ScopeR, 0.f), Centre + FVector2D(ScopeR, 0.f) }, ESlateDrawEffect::None, ColRadarRing, true, 1.f);
	FSlateDrawElement::MakeLines(Out, Layer + 1, Geo.ToPaintGeometry(),
		{ Centre - FVector2D(0.f, ScopeR), Centre + FVector2D(0.f, ScopeR) }, ESlateDrawEffect::None, ColRadarRing, true, 1.f);

	// Own-ship heading vector (north-up PPI: +East = +X, +North = -Y)
	const float OwnRad = FMath::DegreesToRadians(float(V->HeadingDeg));
	const FVector2D OwnDir(FMath::Sin(OwnRad), -FMath::Cos(OwnRad));
	FSlateDrawElement::MakeLines(Out, Layer + 2, Geo.ToPaintGeometry(),
		{ Centre, Centre + OwnDir * ScopeR }, ESlateDrawEffect::None, ColRadarHdg, true, 1.5f);

	// Query nearby AI ships (radar detects even at 0 m fog visibility)
	double SunElev = 30.0;
	double SunAz = 180.0;
	V->GetSun(SunElev, SunAz);
	double VisibilityM = 20000.0;
	if (const UVoyageWeatherSubsystem* WS = UVoyageWeatherSubsystem::Get(this))
	{
		if (WS->Now.bValid)
		{
			VisibilityM = double(WS->Now.VisibilityM);
		}
	}

	TArray<VoyageTrafficMath::FNearbyShip> Nearby;
	Traffic->GetNearbyShips(V->Lon, V->Lat, V->HeadingDeg, V->CruiseKn, VisibilityM, SunElev, Nearby);

	const VoyageTrafficMath::FNearbyShip* Closest = nullptr;
	for (const VoyageTrafficMath::FNearbyShip& S : Nearby)
	{
		if (S.RangeKm > double(RangeLimKm))
		{
			continue;
		}
		if (!Closest || S.RangeKm < Closest->RangeKm)
		{
			Closest = &S;
		}
		const float Scale = ScopeR / RangeLimKm;
		const FVector2D Offset(float(S.RelEastKm) * Scale, -float(S.RelNorthKm) * Scale);
		const FVector2D Clamped = Offset.Size() > ScopeR ? Offset.GetSafeNormal() * ScopeR : Offset;
		const FVector2D Pt = Centre + Clamped;

		const bool bCloseCpa = (S.CpaKm < 2.0 && S.TcpaMin > 0.0 && S.TcpaMin < 30.0);
		const FLinearColor Col = bCloseCpa ? ColRadarWarn : ColRadarBlip;
		FSlateDrawElement::MakeBox(Out, Layer + 3,
			Geo.ToPaintGeometry(FVector2f(6.f, 6.f), FSlateLayoutTransform(FVector2f(Pt - FVector2D(3.f, 3.f)))),
			White, ESlateDrawEffect::None, Col);

		// Target course/speed vector
		const float TrgRad = FMath::DegreesToRadians(float(S.HeadingDeg));
		const FVector2D TrgDir(FMath::Sin(TrgRad), -FMath::Cos(TrgRad));
		const float VecLen = FMath::Clamp(float(S.SpeedKn) * 0.8f, 6.f, 18.f);
		FSlateDrawElement::MakeLines(Out, Layer + 3, Geo.ToPaintGeometry(),
			{ Pt, Pt + TrgDir * VecLen }, ESlateDrawEffect::None, Col, true, 1.5f);
	}

	// Header and closest target CPA/TCPA readout
	const FString Header = FString::Printf(TEXT("RADAR  %.0f km  (%d 隻)"), RangeLimKm, Nearby.Num());
	FSlateDrawElement::MakeText(Out, Layer + 4,
		Geo.ToPaintGeometry(FVector2f(220.f, 20.f), FSlateLayoutTransform(FVector2f(BoxPos + FVector2D(8.f, 4.f)))),
		Header, MakeFont(11, true), ESlateDrawEffect::None, ColRadarText);

	const FString Readout = Closest
		? FString::Printf(TEXT("最近 %.1f km  %03.0f°\nCPA %.1f km / %.0f 分"),
			Closest->RangeKm, Closest->BearingDeg, Closest->CpaKm, Closest->TcpaMin)
		: TEXT("周囲 30 km に他船なし");
	FSlateDrawElement::MakeText(Out, Layer + 4,
		Geo.ToPaintGeometry(FVector2f(220.f, 38.f), FSlateLayoutTransform(FVector2f(Centre.X - ScopeR, Centre.Y + ScopeR + 6.f))),
		Readout, MakeFont(10, false), ESlateDrawEffect::None, ColRadarText);

	return Layer + 4;
}
