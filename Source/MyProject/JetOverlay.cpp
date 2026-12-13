#include "JetOverlay.h"
#include "JetRings.h"
#include "GameFramework/PlayerController.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

TSharedRef<SWidget> UJetOverlay::RebuildWidget()
{
	if (!WidgetTree) WidgetTree = NewObject<UWidgetTree>(this);
	if (!WidgetTree->RootWidget) WidgetTree->RootWidget = WidgetTree->ConstructWidget<UCanvasPanel>();
	return Super::RebuildWidget();
}

int32 UJetOverlay::NativePaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& Cull,
	FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const
{
	Layer = Super::NativePaint(Args,Geo,Cull,Out,Layer,Style,bParentEnabled);
	if (!bShowHelmet && !ShowCourse) return Layer;
	const FVector2D Size = Geo.GetLocalSize();
	const float Scale = FMath::Min(Size.X/1280.,Size.Y/720.);
	const FLinearColor Mint(.32f,1.f,.75f,.98f);
	auto Print = [&](float X,double Y,const FString& Text,int32 Pt)
	{
		auto Font = FCoreStyle::GetDefaultFontStyle("Bold",FMath::Max(10,FMath::RoundToInt(Pt*Scale)));
		Font.OutlineSettings.OutlineSize = 1;
		Font.OutlineSettings.OutlineColor = FLinearColor(.005f,.03f,.04f,.85f);
		const FVector2D Origin(Size.X*.5+X*Scale,Size.Y*Y);
		FSlateDrawElement::MakeText(Out,Layer+1,Geo.ToPaintGeometry(FVector2f(220,48),FSlateLayoutTransform(FVector2f(Origin))),
			Text,Font,ESlateDrawEffect::None,Mint);
	};
	if (ShowCourse)
	{
		const bool Finished = GateIndex == FJetRings::Count;
		Print(-125,.075,FString::Printf(TEXT("%s  %d/%d    %03d PTS"),
			Finished ? TEXT("FINISH") : TEXT("RINGS"),GateIndex,FJetRings::Count,CourseScore),16);
		auto* PC = GetOwningPlayer();
		if (!Finished && PC)
		{
			int32 Width, HeightPx;
			PC->GetViewportSize(Width,HeightPx);
			TArray<FVector2D> Arc;
			auto Flush = [&]()
			{
				if (Arc.Num()>1)
				{
					FSlateDrawElement::MakeLines(Out,Layer+1,Geo.ToPaintGeometry(),Arc,ESlateDrawEffect::None,FLinearColor(.01f,.04f,.09f,.76f),true,6.f);
					FSlateDrawElement::MakeLines(Out,Layer+2,Geo.ToPaintGeometry(),Arc,ESlateDrawEffect::None,FLinearColor(1.f,.63f,.09f),true,3.f);
				}
				Arc.Reset();
			};
			for (int32 I=0; Width>0 && HeightPx>0 && I<=96; ++I)
			{
				const float A = 2.f*PI*I/96.f;
				const FVector P = Gate + (Across*FMath::Cos(A)+FVector::UpVector*FMath::Sin(A))*(FJetRings::Radius*100.f);
				FVector2D Pixel;
				if (P.Z>0 && PC->ProjectWorldLocationToScreen(P,Pixel,true) &&
					FMath::Abs(Pixel.X)<Width*5 && FMath::Abs(Pixel.Y)<HeightPx*5)
					Arc.Emplace(Pixel.X*Size.X/Width,Pixel.Y*Size.Y/HeightPx);
				else Flush();
			}
			Flush();
		}
	}
	if (!bShowHelmet) return Layer+2;
	Print(-45,.245,FString::Printf(TEXT("HDG  %03d"),FMath::RoundToInt(Heading)%360),14);
	Print(-309,.355,FString::Printf(TEXT("%.0f KN"),Speed),18);
	Print(224,.355,FString::Printf(TEXT("%.0f M"),Height),18);
	Print(224,.399,FString::Printf(TEXT("%+.1f M/S"),FMath::Abs(Vertical)<.05f ? 0.f : Vertical),12);
	return Layer+2;
}
