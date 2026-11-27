#include "WorldMapWidget.h"
#include "Engine/Texture2D.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "VoyageWeatherSubsystem.h"

namespace
{
	const FLinearColor ColPort(1.f, 0.82f, 0.45f, 0.9f);
	const FLinearColor ColPortHot(1.f, 1.f, 1.f, 1.f);
	const FLinearColor ColFrom(0.35f, 1.f, 0.55f, 1.f);
	const FLinearColor ColTo(1.f, 0.4f, 0.35f, 1.f);
	const FLinearColor ColRoute(1.f, 0.42f, 0.3f, 0.95f);
	const FLinearColor ColDone(1.f, 1.f, 1.f, 0.8f);
	const FLinearColor ColText(1.f, 0.96f, 0.86f, 1.f);
	const FLinearColor ColPanel(0.02f, 0.05f, 0.09f, 0.82f);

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
}

UVoyageSubsystem* UWorldMapWidget::Voy() const
{
	return UVoyageSubsystem::Get(this);
}

void UWorldMapWidget::NativeConstruct()
{
	Super::NativeConstruct();
	MapTex = LoadObject<UTexture2D>(nullptr, TEXT("/Game/CruiseShip/World/T_WorldMap.T_WorldMap"));
	MapBrush.SetResourceObject(MapTex);
	MapBrush.ImageSize = FVector2D(4096, 2048);
	MapBrush.DrawAs = ESlateBrushDrawType::Image;
	SetIsFocusable(true);
	if (const UVoyageSubsystem* V = Voy())
	{
		if (V->Route.IsValid())
		{
			SelFrom = V->Route.FromPort;
			SelTo = V->Route.ToPort;
			Preview = V->Route;
			FocusOn(V->Lon, V->Lat, 3.f);
		}
	}
}

void UWorldMapWidget::FocusOn(double Lon, double Lat, float NewZoom)
{
	Zoom = FMath::Clamp(NewZoom, 1.f, 40.f);
	Centre = FVector2D((Lon + 180.0) / 360.0, (90.0 - Lat) / 180.0);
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
		const double D = FVector2D::DistSquared(LonLatToLocal(FVector2D(P.Lon, P.Lat), Size), Local);
		if (D < BestD)
		{
			BestD = D;
			Best = P.Id;
		}
	}
	return Best;
}

void UWorldMapWidget::UpdatePreview()
{
	Preview = FVoyageRoute();
	Message.Reset();
	if (UVoyageSubsystem* V = Voy(); V && SelFrom != INDEX_NONE && SelTo != INDEX_NONE)
	{
		if (!V->PlanRoute(SelFrom, SelTo, Preview))
		{
			Message = TEXT("この 2 港を結ぶ航路が見つかりません");
		}
	}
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
		const bool bLocked = V && (V->State == EVoyageState::AtSea);
		const int32 P = PortAt(L, Geo.GetLocalSize());
		if (E.GetEffectingButton() == EKeys::RightMouseButton)
		{
			if (!bLocked) { SelFrom = SelTo = INDEX_NONE; Preview = FVoyageRoute(); Message.Reset(); }
		}
		else if (P != INDEX_NONE && !bLocked)
		{
			if (SelFrom == INDEX_NONE || (SelFrom != INDEX_NONE && SelTo != INDEX_NONE))
			{
				SelFrom = P;
				SelTo = INDEX_NONE;
				Preview = FVoyageRoute();
			}
			else if (P != SelFrom)
			{
				SelTo = P;
				UpdatePreview();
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
	return FReply::Handled();
}

FReply UWorldMapWidget::NativeOnMouseWheel(const FGeometry& Geo, const FPointerEvent& E)
{
	// zoom about the cursor: keep the lon / lat under it in place
	const FVector2D L = Geo.AbsoluteToLocal(E.GetScreenSpacePosition());
	const FVector2D Size = Geo.GetLocalSize();
	const FVector2D Before = LocalToLonLat(L, Size);
	Zoom = FMath::Clamp(Zoom * (E.GetWheelDelta() > 0 ? 1.25f : 0.8f), 1.f, 40.f);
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
	if (K == EKeys::O || K == EKeys::Escape)
	{
		OnClose.ExecuteIfBound();
		return FReply::Handled();
	}
	if ((K == EKeys::Enter || K == EKeys::SpaceBar) && V && Preview.IsValid() && V->State != EVoyageState::AtSea)
	{
		if (V->SetVoyage(SelFrom, SelTo))
		{
			Message = FString::Printf(TEXT("航海を決めました：%s → %s（港の出入りは今後の版で）"), *V->GetPorts()[SelFrom].Name, *V->GetPorts()[SelTo].Name);
			FocusOn(V->Lon, V->Lat, 4.f);
		}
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
			SelFrom = V->Route.FromPort;
			SelTo = V->Route.ToPort;
			Preview = V->Route;
			FocusOn(V->Lon, V->Lat, 4.f);
			Message = TEXT("航海を再開しました。地図を閉じると外洋に出ます");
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
	if (MapTex)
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
	const int32 L = Layer + 2;
	if (!V || !V->IsLoaded())
	{
		FSlateDrawElement::MakeText(Out, L, Geo.ToPaintGeometry(FVector2f(800, 40), FSlateLayoutTransform(FVector2f(40, 40))),
			TEXT("航路のデータが読み込めませんでした（Content/CruiseShip/World/Data）"), Font(18), ESlateDrawEffect::None, ColText);
		return L;
	}

	// route preview / current route, with the part already sailed in white
	const FVoyageRoute& R = (V->State != EVoyageState::None && V->Route.IsValid() && SelFrom == V->Route.FromPort && SelTo == V->Route.ToPort) ? V->Route : Preview;
	if (R.IsValid())
	{
		DrawPolyline(Out, L, Geo, R.Points, ColRoute, 2.5f);
		if (&R == &V->Route && V->AlongKm > 0.0)
		{
			const int32 Done = FMath::Clamp(int32(Algo::UpperBound(R.CumKm, V->AlongKm)) - 1, 0, R.Points.Num() - 1);
			TArray<FVector2D> Sailed;
			Sailed.Append(R.Points.GetData(), Done + 1);
			Sailed.Add(FVector2D(V->Lon, V->Lat));
			DrawPolyline(Out, L + 1, Geo, Sailed, ColDone, 3.f);
		}
	}

	// ports (dots get bigger as you zoom in); names of the selected / hovered ones and, when zoomed in, of all big ports
	const float Dot = FMath::Clamp(2.f + Zoom * 0.4f, 3.f, 8.f);
	for (const FVoyagePort& P : V->GetPorts())
	{
		const FVector2D Pt = LonLatToLocal(FVector2D(P.Lon, P.Lat), Size);
		if (Pt.X < -20 || Pt.Y < -20 || Pt.X > Size.X + 20 || Pt.Y > Size.Y + 20)
		{
			continue;
		}
		const bool bFrom = P.Id == SelFrom, bTo = P.Id == SelTo, bHot = P.Id == Hover;
		const FLinearColor C = bFrom ? ColFrom : bTo ? ColTo : bHot ? ColPortHot : ColPort;
		const float S = (bFrom || bTo || bHot) ? Dot * 1.8f : Dot;
		FSlateDrawElement::MakeBox(Out, L + 2, Geo.ToPaintGeometry(FVector2f(S, S), FSlateLayoutTransform(FVector2f(Pt - FVector2D(S, S) * 0.5))), White,
			ESlateDrawEffect::None, C);
		if (bFrom || bTo || bHot || (Zoom >= 6.f && P.Rank <= 4) || Zoom >= 12.f)
		{
			FSlateDrawElement::MakeText(Out, L + 3, Geo.ToPaintGeometry(FVector2f(300, 24), FSlateLayoutTransform(FVector2f(Pt + FVector2D(S, -10)))),
				P.Name, Font(bHot || bFrom || bTo ? 13 : 10, bFrom || bTo), ESlateDrawEffect::None, C);
		}
	}

	// the ship
	if (V->State == EVoyageState::Planned || V->State == EVoyageState::AtSea || V->State == EVoyageState::Arrived)
	{
		const FVector2D Pt = LonLatToLocal(FVector2D(V->Lon, V->Lat), Size);
		const FVector2D Dir(FMath::Sin(FMath::DegreesToRadians(V->HeadingDeg)), -FMath::Cos(FMath::DegreesToRadians(V->HeadingDeg)));
		const FVector2D Side(-Dir.Y, Dir.X);
		const TArray<FVector2D> Tri = { Pt + Dir * 14.0, Pt - Dir * 8.0 + Side * 7.0, Pt - Dir * 4.0, Pt - Dir * 8.0 - Side * 7.0, Pt + Dir * 14.0 };
		FSlateDrawElement::MakeLines(Out, L + 4, Geo.ToPaintGeometry(), Tri, ESlateDrawEffect::None, FLinearColor::White, true, 3.f);
	}

	// info panel
	TArray<FString> Lines;
	Lines.Add(TEXT("世界の航海"));
	if (V->State == EVoyageState::AtSea || V->State == EVoyageState::Arrived)
	{
		double El, Az;
		V->GetSun(El, Az);
		const FVoyagePort& F = V->GetPorts()[V->Route.FromPort];
		const FVoyagePort& T = V->GetPorts()[V->Route.ToPort];
		Lines.Add(FString::Printf(TEXT("%s → %s"), *F.Name, *T.Name));
		Lines.Add(FString::Printf(TEXT("位置  %.2f°%s  %.2f°%s   針路 %03.0f°"), FMath::Abs(V->Lat), V->Lat >= 0 ? TEXT("N") : TEXT("S"),
			FMath::Abs(V->Lon), V->Lon >= 0 ? TEXT("E") : TEXT("W"), V->HeadingDeg));
		Lines.Add(FString::Printf(TEXT("残り %.0f 海里（%.0f km）  到着まで %s（%.0f kn）"), V->RemainingKm() / 1.852, V->RemainingKm(), *Hours(V->EtaHours()), V->CruiseKn));
		Lines.Add(FString::Printf(TEXT("日時（UTC） %s   太陽の高さ %.0f°"), *V->UtcNow.ToString(TEXT("%Y-%m-%d %H:%M")), El));
		Lines.Add(FString::Printf(TEXT("早送り ×%.0f   （1：×1  2：×10  3：×100  4：×1000）"), V->GetWarp()));
		if (const UVoyageWeatherSubsystem* WS = UVoyageWeatherSubsystem::Get(this))
		{
			Lines.Add(TEXT("天気  ") + WS->Describe());
		}
	}
	else if (R.IsValid())
	{
		const FVoyagePort& F = V->GetPorts()[R.FromPort];
		const FVoyagePort& T = V->GetPorts()[R.ToPort];
		Lines.Add(FString::Printf(TEXT("%s → %s"), *F.Name, *T.Name));
		Lines.Add(FString::Printf(TEXT("距離 %.0f 海里（%.0f km）"), R.TotalKm / 1.852, R.TotalKm));
		Lines.Add(FString::Printf(TEXT("所要 %s（%.0f kn）"), *Hours(R.TotalKm / (V->CruiseKn * 1.852)), V->CruiseKn));
		if (R.Passages.Num())
		{
			TArray<FString> N;
			for (const FString& P : R.Passages) { N.Add(PassName(P)); }
			Lines.Add(TEXT("経由 ") + FString::Join(N, TEXT("・")));
		}
		const bool bSet = V->State == EVoyageState::Planned && V->Route.FromPort == R.FromPort && V->Route.ToPort == R.ToPort;
		Lines.Add(bSet ? TEXT("この航海に決まっています") : TEXT("Enter：この航海に決める"));
		if (bSet)
		{
			if (const UVoyageWeatherSubsystem* WS = UVoyageWeatherSubsystem::Get(this))
			{
				Lines.Add(TEXT("いまの天気  ") + WS->Describe());
			}
		}
	}
	else if (SelFrom != INDEX_NONE)
	{
		Lines.Add(FString::Printf(TEXT("出発：%s"), *V->GetPorts()[SelFrom].Name));
		Lines.Add(TEXT("到着する港をクリック"));
	}
	else
	{
		Lines.Add(TEXT("出発する港をクリック"));
	}
	if (V->HasSavedVoyage() && V->State != EVoyageState::AtSea)
	{
		Lines.Add(TEXT("保存した航海：") + V->SavedVoyageText() + TEXT("   R：再開"));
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
	const FString Help = TEXT("クリック：港を選ぶ（出発→到着）  右クリック：選び直す  ホイール：拡大  ドラッグ：移動  Home：現在地  O／Esc：閉じる");
	FSlateDrawElement::MakeBox(Out, L + 5, Geo.ToPaintGeometry(FVector2f(Size.X, 58), FSlateLayoutTransform(FVector2f(0, Size.Y - 58))), White,
		ESlateDrawEffect::None, ColPanel);
	FSlateDrawElement::MakeText(Out, L + 6, Geo.ToPaintGeometry(FVector2f(Size.X - 40, 24), FSlateLayoutTransform(FVector2f(24, Size.Y - 52))),
		Help, Font(12), ESlateDrawEffect::None, ColText);
	FSlateDrawElement::MakeText(Out, L + 6, Geo.ToPaintGeometry(FVector2f(Size.X - 40, 20), FSlateLayoutTransform(FVector2f(24, Size.Y - 26))),
		TEXT("航路網：Eurostat SeaRoute（EUPL-1.2）  地図・港：Natural Earth  天気：Open-Meteo.com（CC BY 4.0）"), Font(10), ESlateDrawEffect::None, FLinearColor(0.7f, 0.75f, 0.8f, 0.9f));
	return L + 6;
}
