#include "SubmarinePawn.h"
#include "SubEscort.h"
#include "SubmarineMath.h"
#include "CrewMath.h"
#include "CrewAISubsystem.h"
#include "SubWeapons.h"
#include "VoyageTrafficSubsystem.h"
#include "VoyageSubsystem.h"
#include "SeaStateDirector.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "CollisionQueryParams.h"
#include "OceanFFTSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Camera/CameraComponent.h"
#include "Camera/CameraActor.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/AudioComponent.h"
#include "TimerManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"
#include "UObject/UObjectIterator.h"
#include "HAL/IConsoleManager.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "EngineUtils.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Kismet/GameplayStatics.h"
#include "WaterBodyActor.h"
#include "WaterBodyComponent.h"
#include "WaterBodyTypes.h"

namespace
{
	const TCHAR* MeshDir = TEXT("/Game/CruiseShip/Meshes/Submarine/");

	UStaticMesh* SubMesh(const TCHAR* Name)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("%s%s.%s"), MeshDir, Name, Name));
	}

	// mount points from SourceArt/Submarine/Submarine_sockets.json (Unreal cm, hull frame)
	const FVector SailPlanesAt(2300.f, 0.f, 980.f);
	const FVector FinRootsAt[4] = { {-4650.f, 202.9f, 202.9f}, {-4650.f, 202.9f, -202.9f}, {-4650.f, -202.9f, -202.9f}, {-4650.f, -202.9f, 202.9f} };
	const FVector PumpJetAt(-5580.f, 0.f, 0.f);
	const FVector RotorAt(-5760.f, 0.f, 0.f);
	const FVector TubeDoorsAt[4] = { {4370.f, 511.8f, -140.f}, {4370.f, 511.8f, 80.f}, {4370.f, -511.8f, -140.f}, {4370.f, -511.8f, 80.f} };
	const FVector SailTopEye(2400.f, 0.f, 1420.f);
}

// ---------------------------------------------------------------------------------------------- HUD

TSharedRef<SWidget> USubmarineHudWidget::RebuildWidget()
{
	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Root;

		auto MakeText = [&](int32 Size, const FLinearColor& Color, ETextJustify::Type Justify = ETextJustify::Left)
		{
			UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			FSlateFontInfo F = T->GetFont();
			F.Size = Size;
			T->SetFont(F);
			T->SetJustification(Justify);
			T->SetShadowOffset(FVector2D(1.f, 1.f));
			T->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.75f));
			T->SetColorAndOpacity(FSlateColor(Color));
			return T;
		};

		// Helper: dark frosted-glass card with a 4 px colored accent bar on left (or right)
		auto MakeCard = [&](float MinWidth, const FLinearColor& BgColor, const FLinearColor& AccentColor, bool bAccentRight, TObjectPtr<UBorder>* OutAccent, UVerticalBox*& OutBody)
		{
			UBorder* Outer = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Outer->SetBrushColor(BgColor);
			Outer->SetPadding(FMargin(0.f));

			USizeBox* SB = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			if (MinWidth > 0.f) { SB->SetMinDesiredWidth(MinWidth); }
			Outer->SetContent(SB);

			UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			SB->SetContent(Row);

			UBorder* Bar = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Bar->SetBrushColor(AccentColor);
			USizeBox* BarSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			BarSize->SetWidthOverride(4.f);
			Bar->SetContent(BarSize);
			if (OutAccent) { *OutAccent = Bar; }

			UBorder* Inner = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Inner->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.f));
			Inner->SetPadding(FMargin(14.f, 10.f, 14.f, 10.f));
			OutBody = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			Inner->SetContent(OutBody);

			if (!bAccentRight)
			{
				if (UHorizontalBoxSlot* BS = Row->AddChildToHorizontalBox(Bar)) { BS->SetVerticalAlignment(VAlign_Fill); }
				if (UHorizontalBoxSlot* IS = Row->AddChildToHorizontalBox(Inner)) { IS->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); }
			}
			else
			{
				if (UHorizontalBoxSlot* IS = Row->AddChildToHorizontalBox(Inner)) { IS->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); }
				if (UHorizontalBoxSlot* BS = Row->AddChildToHorizontalBox(Bar)) { BS->SetVerticalAlignment(VAlign_Fill); }
			}
			return Outer;
		};

		const FLinearColor GlassBg(0.02f, 0.06f, 0.11f, 0.78f);
		const FLinearColor Cyan(0.32f, 0.88f, 0.96f, 1.f);
		const FLinearColor SoftWhite(0.90f, 0.95f, 0.99f, 1.f);
		const FLinearColor Muted(0.62f, 0.76f, 0.86f, 1.f);

		// ---- Bottom-left stack: Sonar card above Helm card (never overlap)
		UVerticalBox* LeftStack = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UCanvasPanelSlot* LS = Root->AddChildToCanvas(LeftStack);
		LS->SetAnchors(FAnchors(0.f, 1.f));
		LS->SetAlignment(FVector2D(0.f, 1.f));
		LS->SetPosition(FVector2D(24.f, -24.f));
		LS->SetAutoSize(true);

		// 1) Sonar & contacts card
		UVerticalBox* SonarBody = nullptr;
		UBorder* SonarCard = MakeCard(420.f, FLinearColor(0.02f, 0.06f, 0.11f, 0.72f), FLinearColor(0.20f, 0.78f, 0.78f, 0.95f), false, &SonarAccent, SonarBody);
		if (UVerticalBoxSlot* SS = LeftStack->AddChildToVerticalBox(SonarCard)) { SS->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f)); }
		SonarHeaderText = MakeText(12, Cyan);
		if (UVerticalBoxSlot* HS = SonarBody->AddChildToVerticalBox(SonarHeaderText)) { HS->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f)); }
		ContactTexts.Reset();
		for (int32 I = 0; I < 4; ++I)
		{
			UTextBlock* CT = MakeText(13, SoftWhite);
			if (UVerticalBoxSlot* CS = SonarBody->AddChildToVerticalBox(CT)) { CS->SetPadding(FMargin(0.f, 1.f, 0.f, 1.f)); }
			ContactTexts.Add(CT);
		}

		// 2) Helm & hull card
		UVerticalBox* HelmBody = nullptr;
		UBorder* HelmCard = MakeCard(420.f, GlassBg, Cyan, false, &HelmAccent, HelmBody);
		LeftStack->AddChildToVerticalBox(HelmCard);

		// Header row: vessel name + hull %
		UHorizontalBox* HelmHead = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		if (UVerticalBoxSlot* HHS = HelmBody->AddChildToVerticalBox(HelmHead)) { HHS->SetPadding(FMargin(0.f, 0.f, 0.f, 2.f)); }
		UTextBlock* VesselLbl = MakeText(11, Muted);
		VesselLbl->SetText(FText::FromString(TEXT("SSN-01 アビス")));
		if (UHorizontalBoxSlot* VS = HelmHead->AddChildToHorizontalBox(VesselLbl)) { VS->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); }
		HullText = MakeText(12, FLinearColor(0.45f, 0.95f, 0.65f, 1.f), ETextJustify::Right);
		HelmHead->AddChildToHorizontalBox(HullText);

		// Speed + engine order row
		UHorizontalBox* SpeedRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		if (UVerticalBoxSlot* SRS = HelmBody->AddChildToVerticalBox(SpeedRow)) { SRS->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f)); }
		SpeedText = MakeText(26, FLinearColor(0.55f, 0.96f, 0.90f, 1.f));
		if (UHorizontalBoxSlot* SpS = SpeedRow->AddChildToHorizontalBox(SpeedText)) { SpS->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f)); SpS->SetVerticalAlignment(VAlign_Bottom); }
		OrderText = MakeText(15, FLinearColor(0.98f, 0.84f, 0.42f, 1.f));
		if (UHorizontalBoxSlot* OS = SpeedRow->AddChildToHorizontalBox(OrderText)) { OS->SetVerticalAlignment(VAlign_Bottom); OS->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f)); }

		// Nav & depth rows
		NavText = MakeText(13, SoftWhite);
		if (UVerticalBoxSlot* NS = HelmBody->AddChildToVerticalBox(NavText)) { NS->SetPadding(FMargin(0.f, 1.f, 0.f, 1.f)); }
		DepthText = MakeText(13, SoftWhite);
		if (UVerticalBoxSlot* DS = HelmBody->AddChildToVerticalBox(DepthText)) { DS->SetPadding(FMargin(0.f, 1.f, 0.f, 5.f)); }
		// v0.31: the set course (設定針路) to the world map's destination
		CourseText = MakeText(13, FLinearColor(0.55f, 1.f, 0.55f, 1.f));
		if (UVerticalBoxSlot* CRS = HelmBody->AddChildToVerticalBox(CourseText)) { CRS->SetPadding(FMargin(0.f, 0.f, 0.f, 5.f)); }
		CourseText->SetVisibility(ESlateVisibility::Collapsed);

		// Hull integrity progress bar
		USizeBox* BarWrap = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		BarWrap->SetHeightOverride(5.f);
		HullBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
		HullBar->SetPercent(1.f);
		HullBar->SetFillColorAndOpacity(FLinearColor(0.30f, 0.88f, 0.58f, 1.f));
		BarWrap->SetContent(HullBar);
		if (UVerticalBoxSlot* HBS = HelmBody->AddChildToVerticalBox(BarWrap)) { HBS->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f)); }

		// Tubes & kills row
		TubeText = MakeText(12, Muted);
		HelmBody->AddChildToVerticalBox(TubeText);

		// ---- Top-centre: Weapon in flight / Enemy torpedo alert card
		WeaponCard = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		WeaponCard->SetBrushColor(FLinearColor(0.03f, 0.08f, 0.15f, 0.84f));
		WeaponCard->SetPadding(FMargin(18.f, 8.f, 18.f, 8.f));
		UCanvasPanelSlot* WS = Root->AddChildToCanvas(WeaponCard);
		WS->SetAnchors(FAnchors(0.5f, 0.f));
		WS->SetAlignment(FVector2D(0.5f, 0.f));
		WS->SetPosition(FVector2D(0.f, 56.f));
		WS->SetAutoSize(true);
		WeaponText = MakeText(17, FLinearColor(1.f, 0.84f, 0.38f, 1.f), ETextJustify::Center);
		WeaponCard->SetContent(WeaponText);
		WeaponCard->SetVisibility(ESlateVisibility::Collapsed);

		// ---- Target screen-space marker
		MarkText = MakeText(15, FLinearColor(1.f, 0.84f, 0.38f, 1.f), ETextJustify::Center);
		MarkSlot = Root->AddChildToCanvas(MarkText);
		MarkSlot->SetAnchors(FAnchors(0.f, 0.f));
		MarkSlot->SetAlignment(FVector2D(0.5f, 1.f));
		MarkSlot->SetAutoSize(true);
		MarkText->SetVisibility(ESlateVisibility::Collapsed);

		// ---- v0.31: where the set course leads on the sea
		CourseMarkText = MakeText(14, FLinearColor(0.55f, 1.f, 0.55f, 1.f), ETextJustify::Center);
		CourseMarkSlot = Root->AddChildToCanvas(CourseMarkText);
		CourseMarkSlot->SetAnchors(FAnchors(0.f, 0.f));
		CourseMarkSlot->SetAlignment(FVector2D(0.5f, 1.f));
		CourseMarkSlot->SetAutoSize(true);
		CourseMarkText->SetVisibility(ESlateVisibility::Collapsed);

		// ---- Bottom-right: Crew intercom card (fixed max width so it never overlaps bottom-left)
		UVerticalBox* CrewBody = nullptr;
		CrewCard = MakeCard(460.f, FLinearColor(0.02f, 0.06f, 0.11f, 0.74f), FLinearColor(0.35f, 0.68f, 0.98f, 0.95f), false, nullptr, CrewBody);
		UCanvasPanelSlot* CS = Root->AddChildToCanvas(CrewCard);
		CS->SetAnchors(FAnchors(1.f, 1.f));
		CS->SetAlignment(FVector2D(1.f, 1.f));
		CS->SetPosition(FVector2D(-24.f, -24.f));
		CS->SetAutoSize(true);
		UTextBlock* CrewHead = MakeText(11, Muted);
		CrewHead->SetText(FText::FromString(TEXT("艦内通話  [Q: 音声号令 / F1: 操作ガイド]")));
		if (UVerticalBoxSlot* CHS = CrewBody->AddChildToVerticalBox(CrewHead)) { CHS->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f)); }
		CrewText = MakeText(13, FLinearColor(0.84f, 0.93f, 1.f, 1.f));
		CrewText->SetAutoWrapText(true);
		CrewText->SetWrapTextAt(440.f);
		CrewBody->AddChildToVerticalBox(CrewText);

		// ---- Top-right: Command mode & task badge
		UVerticalBox* ModeBody = nullptr;
		UBorder* ModeCard = MakeCard(240.f, GlassBg, Cyan, true, &ModeAccent, ModeBody);
		UCanvasPanelSlot* MS = Root->AddChildToCanvas(ModeCard);
		MS->SetAnchors(FAnchors(1.f, 0.f));
		MS->SetAlignment(FVector2D(1.f, 0.f));
		MS->SetPosition(FVector2D(-24.f, 24.f));
		MS->SetAutoSize(true);
		ModeText = MakeText(14, Cyan, ETextJustify::Right);
		ModeBody->AddChildToVerticalBox(ModeText);

		// ---- Bottom-centre: Transient toast notification
		ToastCard = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		ToastCard->SetBrushColor(FLinearColor(0.03f, 0.09f, 0.16f, 0.86f));
		ToastCard->SetPadding(FMargin(16.f, 7.f, 16.f, 7.f));
		UCanvasPanelSlot* TS = Root->AddChildToCanvas(ToastCard);
		TS->SetAnchors(FAnchors(0.5f, 1.f));
		TS->SetAlignment(FVector2D(0.5f, 1.f));
		TS->SetPosition(FVector2D(0.f, -24.f));
		TS->SetAutoSize(true);
		ToastText = MakeText(14, FLinearColor(0.95f, 0.98f, 1.f, 1.f), ETextJustify::Center);
		ToastCard->SetContent(ToastText);
		ToastCard->SetVisibility(ESlateVisibility::Collapsed);
	}
	return Super::RebuildWidget();
}

void USubmarineHudWidget::SetHelm(const FString& SpeedStr, const FString& OrderStr, const FString& NavLine, const FString& DepthLine,
	const FString& WeaponStatus, float HullPct, int32 HitsTaken, bool bAlert)
{
	if (SpeedText) { SpeedText->SetText(FText::FromString(SpeedStr)); }
	if (OrderText) { OrderText->SetText(FText::FromString(OrderStr)); }
	if (NavText) { NavText->SetText(FText::FromString(NavLine)); }
	if (DepthText)
	{
		DepthText->SetText(FText::FromString(DepthLine));
		DepthText->SetColorAndOpacity(FSlateColor(bAlert ? FLinearColor(1.f, 0.42f, 0.35f, 1.f) : FLinearColor(0.90f, 0.95f, 0.99f, 1.f)));
	}
	if (TubeText) { TubeText->SetText(FText::FromString(WeaponStatus)); }
	const float Frac = FMath::Clamp(HullPct / 100.f, 0.f, 1.f);
	const FLinearColor HullCol = HullPct < 40.f ? FLinearColor(0.98f, 0.32f, 0.28f, 1.f)
		: (HullPct < 70.f ? FLinearColor(0.98f, 0.78f, 0.25f, 1.f) : FLinearColor(0.32f, 0.90f, 0.60f, 1.f));
	if (HullBar)
	{
		HullBar->SetPercent(Frac);
		HullBar->SetFillColorAndOpacity(HullCol);
	}
	if (HullText)
	{
		FString H = FString::Printf(TEXT("船体 %.0f%%"), HullPct);
		if (HitsTaken > 0) { H += FString::Printf(TEXT(" (損傷 %d)"), HitsTaken); }
		if (HullPct < 50.f) { H += TEXT(" 浸水"); }
		HullText->SetText(FText::FromString(H));
		HullText->SetColorAndOpacity(FSlateColor(HullCol));
	}
	if (HelmAccent)
	{
		HelmAccent->SetBrushColor((bAlert || HullPct < 50.f) ? FLinearColor(0.98f, 0.35f, 0.28f, 1.f) : FLinearColor(0.32f, 0.88f, 0.96f, 1.f));
	}
}

void USubmarineHudWidget::SetSonar(const FString& Header, bool bActive, const TArray<FString>& Lines, int32 SelectedIdx)
{
	if (SonarHeaderText)
	{
		SonarHeaderText->SetText(FText::FromString(Header));
		SonarHeaderText->SetColorAndOpacity(FSlateColor(bActive ? FLinearColor(1.f, 0.82f, 0.32f, 1.f) : FLinearColor(0.32f, 0.88f, 0.96f, 1.f)));
	}
	if (SonarAccent)
	{
		SonarAccent->SetBrushColor(bActive ? FLinearColor(1.f, 0.78f, 0.24f, 1.f) : FLinearColor(0.20f, 0.78f, 0.78f, 0.95f));
	}
	for (int32 I = 0; I < ContactTexts.Num(); ++I)
	{
		UTextBlock* T = ContactTexts[I];
		if (!T) { continue; }
		if (Lines.IsValidIndex(I))
		{
			T->SetVisibility(ESlateVisibility::HitTestInvisible);
			T->SetText(FText::FromString(Lines[I]));
			const bool bSel = (I == SelectedIdx);
			T->SetColorAndOpacity(FSlateColor(bSel ? FLinearColor(1.f, 0.88f, 0.42f, 1.f) : FLinearColor(0.80f, 0.90f, 0.96f, 1.f)));
		}
		else if (I == 0 && Lines.Num() == 0)
		{
			T->SetVisibility(ESlateVisibility::HitTestInvisible);
			T->SetText(FText::FromString(TEXT("（探知なし）")));
			T->SetColorAndOpacity(FSlateColor(FLinearColor(0.55f, 0.65f, 0.74f, 1.f)));
		}
		else
		{
			T->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
}

void USubmarineHudWidget::SetToast(const FString& Text)
{
	if (!ToastCard || !ToastText) { return; }
	if (Text.IsEmpty())
	{
		ToastCard->SetVisibility(ESlateVisibility::Collapsed);
	}
	else
	{
		ToastText->SetText(FText::FromString(Text));
		ToastCard->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}

void USubmarineHudWidget::SetCrewLog(const FString& Text)
{
	if (!CrewCard || !CrewText) { return; }
	if (Text.IsEmpty())
	{
		CrewCard->SetVisibility(ESlateVisibility::Collapsed);
	}
	else
	{
		CrewText->SetText(FText::FromString(Text));
		CrewCard->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}

void USubmarineHudWidget::SetModeLine(const FString& Text, bool bCaptain)
{
	const FLinearColor Col = bCaptain ? FLinearColor(1.f, 0.74f, 0.30f, 1.f) : FLinearColor(0.42f, 0.92f, 0.88f, 1.f);
	if (ModeText)
	{
		ModeText->SetText(FText::FromString(Text));
		ModeText->SetColorAndOpacity(FSlateColor(Col));
	}
	if (ModeAccent)
	{
		ModeAccent->SetBrushColor(Col);
	}
}

void USubmarineHudWidget::SetWeaponLine(const FString& Line, bool bDanger)
{
	if (!WeaponCard || !WeaponText) { return; }
	if (Line.IsEmpty())
	{
		WeaponCard->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	WeaponText->SetText(FText::FromString(Line));
	WeaponText->SetColorAndOpacity(FSlateColor(bDanger ? FLinearColor(1.f, 0.92f, 0.92f, 1.f) : FLinearColor(1.f, 0.84f, 0.38f, 1.f)));
	WeaponCard->SetBrushColor(bDanger ? FLinearColor(0.42f, 0.05f, 0.06f, 0.90f) : FLinearColor(0.03f, 0.08f, 0.15f, 0.84f));
	WeaponCard->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void USubmarineHudWidget::SetCourseLine(const FString& Text, bool bKept)
{
	if (!CourseText)
	{
		return;
	}
	CourseText->SetVisibility(Text.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	CourseText->SetText(FText::FromString(Text));
	CourseText->SetColorAndOpacity(FSlateColor(bKept ? FLinearColor(0.55f, 1.f, 0.55f, 1.f) : FLinearColor(0.75f, 0.85f, 0.62f, 1.f)));
}

void USubmarineHudWidget::SetCourseMarker(bool bShow, const FVector2D& Pos, const FString& Label)
{
	if (!CourseMarkText || !CourseMarkSlot)
	{
		return;
	}
	CourseMarkText->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (bShow)
	{
		CourseMarkSlot->SetPosition(Pos);
		CourseMarkText->SetText(FText::FromString(Label));
	}
}

void USubmarineHudWidget::SetMarker(bool bShow, const FVector2D& Pos, const FString& Label)
{
	if (!MarkText || !MarkSlot)
	{
		return;
	}
	MarkText->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (bShow)
	{
		MarkSlot->SetPosition(Pos);
		MarkText->SetText(FText::FromString(Label));
	}
}

// ---------------------------------------------------------------------------------------------- pawn

ASubmarinePawn::ASubmarinePawn()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoPossessAI = EAutoPossessAI::Disabled;
	Hull = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Hull"));
	RootComponent = Hull;
	Hull->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Hull->SetMobility(EComponentMobility::Movable);
	Arm = CreateDefaultSubobject<USpringArmComponent>(TEXT("Arm"));
	Arm->SetupAttachment(Hull);
	Arm->TargetArmLength = 17000.f;
	Arm->SetRelativeLocation(FVector(-1000.f, 0.f, 800.f));
	Arm->SetRelativeRotation(FRotator(-12.f, 0.f, 0.f));
	Arm->bDoCollisionTest = false;
	Arm->bInheritPitch = false;
	Arm->bInheritRoll = false;
	Arm->bEnableCameraLag = true;
	Arm->CameraLagSpeed = 4.f;
	ChaseCam = CreateDefaultSubobject<UCameraComponent>(TEXT("ChaseCam"));
	ChaseCam->SetupAttachment(Arm);
	ChaseCam->SetFieldOfView(70.f);
	SailCam = CreateDefaultSubobject<UCameraComponent>(TEXT("SailCam"));
	SailCam->SetupAttachment(Hull);
	SailCam->SetRelativeLocation(SailTopEye);
	SailCam->SetFieldOfView(80.f);
	SailCam->SetAutoActivate(false);
	NightFill = CreateDefaultSubobject<UPointLightComponent>(TEXT("NightFill"));
	NightFill->SetupAttachment(RootComponent);
	NightFill->SetUsingAbsoluteLocation(true);   // placed straight above the boat each frame (not swung by the pitch)
	NightFill->SetIntensityUnits(ELightUnits::Candelas);
	NightFill->SetIntensity(0.f);
	NightFill->SetAttenuationRadius(9000.f);
	NightFill->SetLightColor(FLinearColor(0.55f, 0.75f, 1.f));
	NightFill->SetCastShadows(false);
	NightFill->SetVisibility(false);
}

void ASubmarinePawn::BeginPlay()
{
	Super::BeginPlay();
	HeadingDeg = GetActorRotation().Yaw;
	// Phase 21c: the local AI crew starts with the boat (llama-server, stopped with the game)
	StartCrewAI();
	// the Water plugin's own underwater post process knows nothing of the FFT sea; M_PP_Underwater does the work
	if (IConsoleVariable* CV = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Water.EnableUnderwaterPostProcess")))
	{
		SavedWaterUnderwaterPP = CV->GetInt();
		CV->Set(0, ECVF_SetByCode);
	}
	BuildParts();
	for (TActorIterator<AWaterBody> It(GetWorld()); It; ++It)
	{
		if (UWaterBodyComponent* C = It->GetWaterBodyComponent())
		{
			Water = C;
			if (It->GetWaterBodyType() == EWaterBodyType::Ocean)
			{
				break;
			}
		}
	}
	FVector P = GetActorLocation();
	P.Z = WaterZAt(P) - SurfacedAxisDepthCm;
	SetActorLocation(P);
	// Phase 20 look: the bow wave's spray (the cruise ship's bow-spray system, driven by speed)
	if (UNiagaraSystem* Sys = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/CruiseShip/FX/NS_BowSpray.NS_BowSpray")))
	{
		BowSpray = UNiagaraFunctionLibrary::SpawnSystemAttached(Sys, Hull, NAME_None, FVector(5200.f, 0.f, SurfacedAxisDepthCm),
			FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, false);
		if (BowSpray)
		{
			BowSpray->SetUsingAbsoluteScale(true);
			BowSpray->SetWorldScale3D(FVector(0.45f));
			BowSpray->SetVariableFloat(TEXT("Intensity"), 0.f);
			BowSpray->SetVariableFloat(TEXT("Plunge"), 0.f);
		}
		// deck wash: four points down each side of the casing and two at the sail's foot
		static const FVector WashAt[] = {
			FVector(3200.f, -430.f, 520.f), FVector(1000.f, -460.f, 520.f), FVector(-1200.f, -450.f, 520.f), FVector(-3400.f, -400.f, 500.f),
			FVector(3200.f, 430.f, 520.f), FVector(1000.f, 460.f, 520.f), FVector(-1200.f, 450.f, 520.f), FVector(-3400.f, 400.f, 500.f),
			FVector(2000.f, -260.f, 700.f), FVector(2000.f, 260.f, 700.f) };
		for (const FVector& At : WashAt)
		{
			UNiagaraComponent* W = UNiagaraFunctionLibrary::SpawnSystemAttached(Sys, Hull, NAME_None, At,
				FRotator(0.f, At.Y > 0.f ? 90.f : -90.f, 0.f), EAttachLocation::KeepRelativeOffset, false);
			if (W)
			{
				W->SetUsingAbsoluteScale(true);
				W->SetWorldScale3D(FVector(0.18f));
				W->SetVariableFloat(TEXT("Intensity"), 0.f);
				W->SetVariableFloat(TEXT("Plunge"), 0.f);
				DeckWash.Add(W);
			}
		}
	}
}

void ASubmarinePawn::BuildParts()
{
	Hull->SetStaticMesh(SubMesh(TEXT("SM_Sub_Hull")));
	auto Part = [this](const TCHAR* Mesh, const FVector& At, const FRotator& Rot)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetStaticMesh(SubMesh(Mesh));
		C->SetMobility(EComponentMobility::Movable);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetupAttachment(Hull);
		C->SetRelativeLocationAndRotation(At, Rot);
		C->RegisterComponent();
		return C;
	};
	SailPlanes = Part(TEXT("SM_Sub_SailPlanes"), SailPlanesAt, FRotator::ZeroRotator);
	for (const FVector& At : FinRootsAt)
	{
		// span outward from the hull axis, chord along the hull
		const FVector Out = FVector(0.f, At.Y, At.Z).GetSafeNormal();
		Fins.Add(Part(TEXT("SM_Sub_Fin"), At, FRotationMatrix::MakeFromZX(Out, FVector::ForwardVector).Rotator()));
	}
	Part(TEXT("SM_Sub_PumpJet"), PumpJetAt, FRotator::ZeroRotator);
	Rotor = Part(TEXT("SM_Sub_Rotor"), RotorAt, FRotator::ZeroRotator);
	for (const FVector& At : TubeDoorsAt)
	{
		TubeDoors.Add(Part(TEXT("SM_Sub_TubeDoor"), At, FRotator(0.f, At.Y > 0.f ? 8.f : -8.f, 0.f)));
	}
	for (int32 K = 0; K < 12; ++K)
	{
		Hatches.Add(Part(TEXT("SM_Sub_VLSHatch"), FVector(2800.f + 230.f * (K / 2), (K % 2) ? -120.f : 120.f, 545.f), FRotator::ZeroRotator));
	}
}

float ASubmarinePawn::WaterZAt(const FVector& P) const
{
	const float Base = Water.IsValid() ? float(Water->GetComponentLocation().Z) : 0.f;
	if (const UOceanFFTSubsystem* Fft = UOceanFFTSubsystem::Get(this))
	{
		if (Fft->IsActive())
		{
			return Fft->SurfaceZ(P, 20000.f);
		}
	}
	return Base;
}

void ASubmarinePawn::Float(float Dt)
{
	using namespace SubmarineMath;
	const bool bSurfaced = DepthM < 8.f;
	SpeedMs = StepSpeed(SpeedMs, TargetSpeedMs(Order, bSurfaced) * DamageSpeedScale(HullIntegrity), Dt);
	SteerToHeld(Dt);
	RudderDeg = StepRudder(RudderDeg, RudderOrderDeg, Dt);
	const float PrevHeading = HeadingDeg;
	HeadingDeg = FRotator::NormalizeAxis(HeadingDeg + YawRateDegS(SpeedMs, RudderDeg) * Dt);

	// 20c: depth from the planes (dive angle along the boat's way) and the tanks, kept off the sea floor
	{
		// the keel stays 2 m off the floor (under the bow, the middle and the stern): the planesmen level off above it
		const float MaxDepth = SeabedDepthM - SurfacedAxisDepthCm / 100.f - HullRadiusM - 2.f;
		const float Reach = FMath::Min(DepthOrderM, FMath::Max(MaxDepth, 0.f));
		const float Ballast = BallastRateMs(DepthM, Reach, bEmergencyBlow);
		DivePitchDeg = StepDivePitch(DivePitchDeg, bEmergencyBlow ? -MaxDivePitchDeg : CommandDivePitchDeg(DepthM, Reach, SpeedMs), SpeedMs, Dt);
		const float Rate = DepthRateMs(SpeedMs, DivePitchDeg, Ballast);
		float NewDepth = DepthM + Rate * Dt;
		if (Rate > 0.f && NewDepth > MaxDepth)
		{
			NewDepth = FMath::Max(DepthM, FMath::Max(MaxDepth, 0.f));
			const float GroundDmg = GroundingDamagePct(Rate);
			if (GroundDmg > 0.f && GroundingCooldown <= 0.f)
			{
				ApplyHullDamage(GroundDmg, TEXT("海底への急降下衝突"), false, true);
				GroundingCooldown = 4.f;
			}
			else if (FloorWarnCooldown <= 0.f && DepthOrderM > NewDepth + 1.f)
			{
				CrewSay(TEXT("潜舵員"), FString::Printf(TEXT("海底が近い：ここの水深は %.0f m。これより深くは潜れない（外洋へ出る）"), SeabedDepthM));
				FloorWarnCooldown = 8.f;
			}
		}
		NewDepth = FMath::Clamp(NewDepth, 0.f, CrushDepthM);
		if (NewDepth > TestDepthM && DepthM <= TestDepthM)
		{
			CrewSay(TEXT("潜舵員"), *FString::Printf(TEXT("試験深度 %.0f m を超えた（圧壊深度 %.0f m）"), TestDepthM, CrushDepthM));
		}
		if (NewDepth >= CrushDepthM && DepthWarnCooldown <= 0.f)
		{
			CrewSay(TEXT("潜舵員"), TEXT("圧壊深度。これ以上は潜れません"));
			DepthWarnCooldown = 6.f;
		}
		if (bEmergencyBlow && NewDepth <= 0.f)
		{
			bEmergencyBlow = false;
			CrewSay(TEXT("潜舵員"), TEXT("緊急浮上、浮上した"));
			ReportedDepthOrderM = DepthOrderM;
			bDepthReported = true;
		}
		DepthM = NewDepth;
		FloorWarnCooldown = FMath::Max(0.f, FloorWarnCooldown - Dt);
		DepthWarnCooldown = FMath::Max(0.f, DepthWarnCooldown - Dt);
		PressureWarnCooldown = FMath::Max(0.f, PressureWarnCooldown - Dt);
		GroundingCooldown = FMath::Max(0.f, GroundingCooldown - Dt);
		ShipCollisionCooldown = FMath::Max(0.f, ShipCollisionCooldown - Dt);
		const float PressRate = PressureDamageRatePctS(DepthM);
		if (PressRate > 0.f)
		{
			ApplyHullDamage(PressRate * Dt, TEXT("水圧損傷"), true, false);
			if (PressureWarnCooldown <= 0.f && HullIntegrity < 99.5f)
			{
				CrewSay(TEXT("潜舵員"), FString::Printf(TEXT("水圧で船体が軋んでいます！試験深度超過（深度 %.0f m、船体 %.0f%%）"), DepthM, HullIntegrity));
				Say(FString::Printf(TEXT("水圧損傷！深度 %.0f m（船体 %.0f%%、F：浅く）"), DepthM, HullIntegrity));
				UE_LOG(LogTemp, Log, TEXT("SubHit: pressure damage at %.0f m (rate %.2f%%/s) -> hull %.0f%%"), DepthM, PressRate, HullIntegrity);
				PressureWarnCooldown = 5.f;
			}
		}
	}

	const FRotator YawOnly(0.f, HeadingDeg, 0.f);
	const FVector Fwd = YawOnly.Vector();
	const FVector Right = FRotationMatrix(YawOnly).GetUnitAxis(EAxis::Y);
	FVector P = GetActorLocation() + Fwd * (SpeedMs * 100.f * Dt);
	// quays, land and ships stop the hull: a move (or turn) that brings any part of the outline closer to something is refused
	{
		HullClearance(GetActorLocation(), PrevHeading, HullClearanceNow);
		HullClearance(P, HeadingDeg, HullClearanceNext);
		bool bBlocked = false;
		for (int32 K = 0; K < HullClearanceNext.Num(); ++K)
		{
			if (HullClearanceNext[K] < 1.f && HullClearanceNext[K] < HullClearanceNow[K] - KINDA_SMALL_NUMBER)
			{
				bBlocked = true;
				break;
			}
		}
		if (bBlocked)
		{
			P = GetActorLocation();
			HeadingDeg = PrevHeading;
			const float ImpactKn = FMath::Abs(SpeedMs) / KnToMs;
			if (FMath::Abs(SpeedMs) > 0.5f && ContactCooldown <= 0.f)
			{
				const float CollDmg = CollisionDamagePct(ImpactKn);
				if (CollDmg > 0.f)
				{
					ApplyHullDamage(CollDmg, TEXT("障害物との高速衝突"), false, true);
				}
				else
				{
					CrewSay(TEXT("副長"), FString::Printf(TEXT("接触！　%.1f kn で岸壁・陸・船に当たって止まった（号令を逆にして離れる）"), ImpactKn));
				}
				ContactCooldown = 3.f;
			}
			SpeedMs = 0.f;
		}
		ContactCooldown = FMath::Max(0.f, ContactCooldown - Dt);
	}
	// shallow-depth collision with surface ships (draft / screws at periscope or surface depth, < 22 m; 5 Hz scan)
	ShipCollisionScanT -= Dt;
	if (DepthM < ShipStrikeDepthM && ShipCollisionCooldown <= 0.f && ShipCollisionScanT <= 0.f)
	{
		ShipCollisionScanT = 0.2f;
		TArray<AActor*> Ships;
		SubWeapons::GatherTargets(GetWorld(), Ships);
		for (AActor* Ship : Ships)
		{
			if (!Ship || Ship->IsHidden())
			{
				continue;
			}
			FVector Origin, Extent;
			Ship->GetActorBounds(false, Origin, Extent);
			const float HitR = FMath::Clamp(FMath::Min(Extent.X, Extent.Y) + 2000.f, 2200.f, 5500.f);
			if (FVector::Dist2D(P, Origin) < HitR)
			{
				const float RelKn = FMath::Abs(SpeedMs / KnToMs) + 6.f;
				ApplyHullDamage(ShipCollisionDamagePct(RelKn), TEXT("水上艦との衝突"), false, true);
				SpeedMs *= 0.3f;
				ShipCollisionCooldown = 4.f;
				break;
			}
		}
	}
	// float on the waves: heave from the middle, pitch / roll from the ends and sides (smoothed, a heavy hull)
	const float Mid = WaterZAt(P);
	const float Bow = WaterZAt(P + Fwd * 4000.f), Stern = WaterZAt(P - Fwd * 4000.f);
	const float Stb = WaterZAt(P + Right * 500.f), Port = WaterZAt(P - Right * 500.f);
	// the waves move the boat less the deeper it goes
	const float WaveW = WaveInfluence(DepthM);
	const float TargetPitch = WaveW * WaveFollow * SurfacePitchDeg(Bow, Stern, 8000.f);
	const float TargetRoll = WaveW * WaveFollow * 0.6f * SurfacePitchDeg(Port, Stb, 1000.f);
	PitchDeg = FMath::FInterpTo(PitchDeg, TargetPitch, Dt, 1.2f);
	RollDeg = FMath::FInterpTo(RollDeg, TargetRoll, Dt, 1.0f);
	const float MeanSea = Water.IsValid() ? float(Water->GetComponentLocation().Z) : Mid;
	const float SeaZ = MeanSea + ((Mid + Bow + Stern) / 3.f - MeanSea) * WaveW;
	const float TargetZ = SeaZ - SurfacedAxisDepthCm - DepthM * 100.f;
	P.Z = FMath::FInterpTo(GetActorLocation().Z, TargetZ, Dt, 1.5f);
	SetActorLocationAndRotation(P, FRotator(PitchDeg - DivePitchDeg, HeadingDeg, RollDeg));
	// the floor under the bow, the middle and the stern (the shallowest counts)
	SeabedDepthM = FMath::Min3(FloorDepthM(P + Fwd * 5000.f, MeanSea), FloorDepthM(P, MeanSea), FloorDepthM(P - Fwd * 5000.f, MeanSea));

	// Phase 20 look: the boat's own wake in the sea's foam map (behind the pump-jet, and the bow wave peeling off
	// both sides of the bow), and the bow spray, all growing with speed
	const float K = FMath::Clamp(FMath::Abs(SpeedMs / KnToMs) / MaxSurfacedKn, 0.f, 1.f);
	if (BowSpray)
	{
		BowSpray->SetVariableFloat(TEXT("Intensity"), bSurfaced ? K * K * 0.6f : 0.f);
	}
	UpdateDeckWash(Dt, P, Fwd, Right);
	WakeTimer -= Dt;
	if (WakeTimer <= 0.f)
	{
		WakeTimer = 0.1f;
		const FVector SternP = P - Fwd * 5300.f;
		if (bHaveWake && bSurfaced && K > 0.05f)
		{
			ASeaStateDirector::AddFoam(this, LastStern, SternP, 300.f + 500.f * K, 0.2f + 0.6f * K);
			const FVector BowP = P + Fwd * 4800.f;
			for (const float Side : { -1.f, 1.f })
			{
				ASeaStateDirector::AddFoam(this, BowP + Right * (Side * 380.f), BowP - Fwd * 2200.f + Right * (Side * (700.f + 500.f * K)),
					120.f + 220.f * K, 0.55f * K);
			}
		}
		LastStern = SternP;
		bHaveWake = true;
	}
}

void ASubmarinePawn::AddIgnoredWaterBodies(FCollisionQueryParams& Q) const
{
	if (CachedWaterBodies.Num() == 0 && GetWorld())
	{
		for (TActorIterator<AWaterBody> It(GetWorld()); It; ++It)
		{
			CachedWaterBodies.Add(*It);
		}
	}
	for (const TWeakObjectPtr<AActor>& W : CachedWaterBodies)
	{
		if (const AActor* A = W.Get())
		{
			Q.AddIgnoredActor(A);
		}
	}
}

void ASubmarinePawn::HullClearance(const FVector& Loc, float Heading, TArray<float>& Out) const
{
	// the outline at two heights (deck edge and below the waterline), traced out from the centreline. Complex traces: the
	// sea floor's simple collision reaches above the water.
	static const FVector2D Probes[] = { { 5600.f, 0.f }, { 3800.f, 430.f }, { 3800.f, -430.f }, { 0.f, 580.f }, { 0.f, -580.f },
		{ -3200.f, 480.f }, { -3200.f, -480.f }, { -5600.f, 0.f } };
	static const float Heights[] = { 150.f, -400.f };
	const FRotator Yaw(0.f, Heading, 0.f);
	const FVector Fwd = Yaw.Vector();
	const FVector Right = FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(SubHull), true, this);
	AddIgnoredWaterBodies(Q);   // the sea itself has collision
	Out.Reset();
	for (const float H : Heights)
	{
		for (const FVector2D& Pr : Probes)
		{
			// from the centreline (a little inside the probe's station) out to the outline
			const FVector From = Loc + Fwd * (Pr.X * 0.6f) + FVector(0.f, 0.f, H);
			const FVector To = Loc + Fwd * Pr.X + Right * Pr.Y + FVector(0.f, 0.f, H);
			float Frac = 1.f;
			FCollisionQueryParams QQ = Q;
			for (int32 Try = 0; Try < 4; ++Try)
			{
				FHitResult Hit;
				if (!GetWorld()->LineTraceSingleByChannel(Hit, From, To, ECC_WorldStatic, QQ))
				{
					break;
				}
				const AActor* A = Hit.GetActor();
				if (A && (A->IsHidden() || A->IsA<ASubWeaponActor>() || A->IsA<APawn>()))
				{
					QQ.AddIgnoredActor(A);   // the hidden cruise ship and harbour, our own weapons
					continue;
				}
				Frac = Hit.Time;
				break;
			}
			Out.Add(Frac);
		}
	}
}

void ASubmarinePawn::AnimateParts(float Dt)
{
	// the pump-jet rotor turns with the shaft, the X-stern fins follow the rudder
	RotorAngle = FMath::Fmod(RotorAngle + SpeedMs * 60.f * Dt, 360.f);
	if (Rotor)
	{
		Rotor->SetRelativeRotation(FRotator(0.f, 0.f, RotorAngle));
	}
	for (int32 K = 0; K < Fins.Num(); ++K)
	{
		if (UStaticMeshComponent* F = Fins[K])
		{
			const FVector At = FinRootsAt[K];
			const FVector Out = FVector(0.f, At.Y, At.Z).GetSafeNormal();
			const FQuat Base = FRotationMatrix::MakeFromZX(Out, FVector::ForwardVector).ToQuat();
			// upper fins turn one way, lower fins the other, so all four push the stern the same way
			const float Sign = At.Z > 0.f ? 1.f : -1.f;
			F->SetRelativeRotation(Base * FQuat(FVector::UpVector, FMath::DegreesToRadians(-Sign * RudderDeg * 0.8f)));
		}
	}
	if (bSailView && SailCam)
	{
		// 20c: below the surface the sail-top view becomes the periscope: its head stays just above the water while the
		// masts reach (down to 24 m); deeper, the view stays on the sail top, under the water
		SailCam->SetRelativeLocation(SailTopEye);
		if (DepthM >= SubmarineMath::SubmergedFromM && DepthM <= 24.f)
		{
			FVector Eye = SailCam->GetComponentLocation();
			Eye.Z = WaterZAt(Eye) + 150.f;
			SailCam->SetWorldLocation(Eye);
		}
		float ForcedPitch = 0.f;
		if (TestLookPitch(ForcedPitch))
		{
			LookPitch = ForcedPitch;
		}
		SailCam->SetWorldRotation(FRotator(LookPitch, HeadingDeg + LookYaw, 0.f));
	}
	if (SailPlanes)
	{
		// the sail planes show the dive angle being asked for (bow down = planes' leading edge down)
		SailPlanes->SetRelativeRotation(FRotator(-FMath::Clamp(SubmarineMath::CommandDivePitchDeg(DepthM, DepthOrderM, SpeedMs) * 1.6f, -25.f, 25.f), 0.f, 0.f));
	}
}

void ASubmarinePawn::UpdateHud()
{
	if (!Hud)
	{
		return;
	}
	using namespace SubmarineMath;
	const float Kn = SpeedMs / KnToMs;
	const FString SpeedStr = FString::Printf(TEXT("%.1f kn"), Kn);
	const FString Warp = TimeWarp > 1.f
		? (WarpPause.IsEmpty() ? FString::Printf(TEXT("  早送り ×%.0f"), TimeWarp) : FString::Printf(TEXT("  早送り ×%.0f（停止中：%s）"), TimeWarp, *WarpPause))
		: FString();
	const FString OrderStr = FString::Printf(TEXT("%s  (最大 %.0f kn)%s"), UTF8_TO_TCHAR(OrderNameUtf8(Order)),
		DepthM < SubmergedFromM ? MaxSurfacedKn : MaxSubmergedKn, *Warp);
	const float Hdg = FMath::Fmod(HeadingDeg + 360.f, 360.f);
	const FString Rudder = FMath::Abs(RudderDeg) < 0.5f ? FString(TEXT("中央"))
		: FString::Printf(TEXT("%s %.0f°"), RudderDeg < 0.f ? TEXT("取舵") : TEXT("面舵"), FMath::Abs(RudderDeg));
	const FString Hold = bHeadingHold ? FString::Printf(TEXT("  [保針 %03.0f°]"), HoldHeadingDeg) : FString();
	const FString NavLine = FString::Printf(TEXT("針路 %03.0f°   舵 %s%s"), Hdg, *Rudder, *Hold);

	const TCHAR* State = bEmergencyBlow ? TEXT("緊急浮上") : (DepthM < 0.5f ? TEXT("浮上") : (DepthM < SubmergedFromM ? TEXT("潜航中") : (DepthM <= 24.f ? TEXT("潜望鏡") : TEXT("潜航"))));
	const FString Floor = SeabedDepthM < 5000.f ? FString::Printf(TEXT("海底 %.0f m"), FMath::Max(0.f, SeabedDepthM - DepthM - SurfacedAxisDepthCm / 100.f - HullRadiusM)) : FString(TEXT("海底 深い"));
	const FString Pitch = DivePitchDeg > 0.5f ? FString::Printf(TEXT("  ↓%.0f°"), DivePitchDeg) : (DivePitchDeg < -0.5f ? FString::Printf(TEXT("  ↑%.0f°"), -DivePitchDeg) : FString());
	const bool bDepthAlert = DepthM > TestDepthM || bEmergencyBlow;
	const FString Layer = bPatrolSea ? FString::Printf(TEXT("  変温層 %.0f m%s"), LayerDepthM, DepthM > LayerDepthM ? TEXT("（下）") : TEXT("")) : FString();
	const FString DepthLine = FString::Printf(TEXT("深度 %.0f m (%s)  目標 %.0f m%s   %s%s%s"),
		DepthM + SurfacedAxisDepthCm / 100.f, State, DepthOrderM, *Pitch, *Floor, *Layer,
		DepthM > TestDepthM ? TEXT("  ！試験深度超え") : TEXT(""));

	// Tube dots (● loaded / ○ reloading)
	FString TubeDots;
	int32 Loaded = 0;
	for (int32 K = 0; K < 4; ++K)
	{
		const bool bReady = TubeReload[K] <= 0.f && DrainT[K] <= 0.f;
		if (bReady) { ++Loaded; }
		TubeDots += bReady ? TEXT("● ") : TEXT("○ ");
	}
	FString WeaponStatus = FString::Printf(TEXT("発射管 %s(%d/4)   [1:魚雷 2:ミサイル 3:デコイ 4:機雷]"), *TubeDots, Loaded);
	if (const UVoyageTrafficSubsystem* Traffic = UVoyageTrafficSubsystem::Get(this); Traffic && Traffic->NumSunk() > 0)
	{
		WeaponStatus += FString::Printf(TEXT("   撃沈 %d"), Traffic->NumSunk());
	}
	Hud->SetHelm(SpeedStr, OrderStr, NavLine, DepthLine, WeaponStatus, HullIntegrity, HitsTaken, bDepthAlert);
	{
		// v0.31: 「設定針路 123°  Busan まで 45 km  右へ 12°  [保持]」
		float CDeg = 0.f, CKm = -1.f;
		FString CName;
		FString CLine;
		if (SetCourseNow(CDeg, CKm, CName))
		{
			const float Off = CrewMath::HeadingErrorDeg(Hdg, CDeg, 0);
			const FString Dist = CKm < 0.f ? FString() : FString::Printf(TEXT("  %s まで %s"), *CName, *(CKm < 10.f ? FString::Printf(TEXT("%.1f km"), CKm) : FString::Printf(TEXT("%.0f km"), CKm)));
			const FString Side = FMath::Abs(Off) < 1.f ? FString(TEXT("  針路上")) : FString::Printf(TEXT("  %s %.0f°"), Off > 0.f ? TEXT("右へ") : TEXT("左へ"), FMath::Abs(Off));
			CLine = FString::Printf(TEXT("設定針路 %03.0f°%s%s  %s"), CDeg, *Dist, *Side,
				bKeepSetCourse || CrewTask == CrewMath::ETask::GoToPort ? TEXT("[保持中]") : TEXT("[「設定針路に戻せ」で保持]"));
		}
		Hud->SetCourseLine(CLine, bKeepSetCourse || CrewTask == CrewMath::ETask::GoToPort);
	}

	// Sonar & contacts card
	const bool bTowed = SpeedMs / KnToMs <= 12.f;
	const FString SonarHeader = FString::Printf(TEXT("SONAR  %s %.0f km   %s"),
		bTowed ? TEXT("曳航") : TEXT("艦首・側面"), bTowed ? TowedArrayRangeKm : PassiveRangeKm,
		PingTimer > 0.f ? *FString::Printf(TEXT("アクティブ %.0f秒"), PingTimer)
			: (bListening ? TEXT("聴音中 [L:外す / Tab:選択]") : TEXT("パッシブ [P:発信 / L:聴音 / Tab:選択]")));
	TArray<FString> ContactLines;
	int32 SelectedIdx = INDEX_NONE;
	for (const TWeakObjectPtr<AActor>& C : Contacts)
	{
		if (!C.IsValid() || ContactLines.Num() >= 4)
		{
			continue;
		}
		if (C == Selected)
		{
			SelectedIdx = ContactLines.Num();
		}
		const FVector D = C->GetActorLocation() - GetActorLocation();
		const float Brg = FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)) + 360.f, 360.f);
		ContactLines.Add(FString::Printf(TEXT("%s %s   方位 %03.0f°   %s   %+.0f dB%s"),
			C == Selected ? TEXT("▶") : TEXT("  "), *ContactLabel(C.Get()), Brg, PingTimer > 0.f ? *RangeText(D.Size2D(), true) : *PassiveRangeText(C.Get()),
			SonarExcess.FindRef(C.Get()), bListening && C == Selected ? TEXT("  ♪") : TEXT("")));
	}
	Hud->SetSonar(SonarHeader, PingTimer > 0.f, ContactLines, SelectedIdx);

	// Toast notification (bottom centre)
	Hud->SetToast(MsgTimer > 0.f ? Msg : FString());

	// Crew log (bottom right)
	Hud->SetCrewLog(CrewLogText());

	// Command mode & task badge (top right)
	{
		FString Mode = bCaptainMode ? FString(TEXT("艦長モード（AI 指揮）")) : FString(TEXT("副長モード"));
		const FString Task = CrewTaskText();
		if (!Task.IsEmpty())
		{
			Mode += TEXT("\n任務：") + Task;
		}
		if (bCaptainMode && CaptainPauseT > 0.f)
		{
			Mode += FString::Printf(TEXT("\n手動優先（あと %.0f 秒）"), CaptainPauseT);
		}
		if (!MissionIntent.IsEmpty())
		{
			Mode += TEXT("\n方針：") + MissionIntent + (bCaptainMode && !TacticalCaptainActive() ? TEXT("（AI なし：決まりで指揮）") : TEXT(""));
		}
		if (HasProposal())
		{
			Mode += FString::Printf(TEXT("\n提案の返事待ち %.0f 秒（よし、やれ／却下）"), ProposalT);
		}
		Hud->SetModeLine(Mode + TEXT("\nK：モード切替"), bCaptainMode);
	}

	// 20i: warn on top centre when an enemy ASW torpedo is closing in
	{
		float BestDist = 400000.f;
		float BestBrg = 0.f;
		for (TActorIterator<ASubWeaponActor> It(GetWorld()); It; ++It)
		{
			if (It->IsEnemy())
			{
				const FVector D = It->GetActorLocation() - GetActorLocation();
				const float Dist = float(D.Size());
				if (Dist < BestDist)
				{
					BestDist = Dist;
					BestBrg = FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)) + 360.f, 360.f);
				}
			}
		}
		if (BestDist < 400000.f)
		{
			Hud->SetWeaponLine(FString::Printf(TEXT("！敵魚雷接近！ 方位 %03.0f°  距離 %.0f m （3：デコイ／深く潜って回避）"), BestBrg, BestDist / 100.f), true);
		}
	}
}

void ASubmarinePawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (RecentFireTimer > 0.f) { RecentFireTimer = FMath::Max(0.f, RecentFireTimer - DeltaSeconds); }
	const float Dt = FMath::Min(DeltaSeconds, 0.1f);
	Float(Dt);
	UpdateCrewReports(Dt);
	UpdateCaptain(Dt);
	UpdateTactical(Dt);
	UpdateCrewTask(Dt);
	UpdateSetCourse(Dt);
	AnimateParts(Dt);
	UpdateHullWetness(Dt);
	UpdateOrbit(Dt);
	if (SnapCameraFrames > 0 && Arm && --SnapCameraFrames == 0)
	{
		Arm->bEnableCameraLag = true;
	}
	UpdateBoatUnderwater();
	UpdateWeapons(Dt);
	UpdateListening(FMath::Min(Dt, 0.1f));
	UpdateEscortPatrols(Dt);
	UpdateTimeWarp();
	if (PendingTube != INDEX_NONE && (PendingT -= Dt) <= 0.f)
	{
		AdvanceTubeDrill();
	}
	if (PendingTube == INDEX_NONE && TubeQueue.Num() > 0)
	{
		// the next waiting shot takes the next free tube (a target that has sunk or gone: the shot runs straight)
		const FTubeShot Next = TubeQueue[0];
		TubeQueue.RemoveAt(0);
		StartTubeDrill(Next);
	}
	TraceForTest(DeltaSeconds);
	UpdateFollowCam(DeltaSeconds);
	UpdateTargetMarker();
	UpdateGuideLine();
	UpdateCourseLine();
	HudTimer -= DeltaSeconds;
	if (HudTimer <= 0.f)
	{
		HudTimer = 0.1f;
		UpdateHud();
	}
}

// ---------------------------------------------------------------------------------------------- input

void ASubmarinePawn::BuildInput()
{
	if (Mapping)
	{
		return;
	}
	auto Make = [this](const TCHAR* Name, EInputActionValueType Type)
	{
		UInputAction* A = NewObject<UInputAction>(this, Name);
		A->ValueType = Type;
		return A;
	};
	OrderUpAction = Make(TEXT("IA_SubOrderUp"), EInputActionValueType::Boolean);
	OrderDownAction = Make(TEXT("IA_SubOrderDown"), EInputActionValueType::Boolean);
	RudderAction = Make(TEXT("IA_SubRudder"), EInputActionValueType::Axis1D);
	RudderCentreAction = Make(TEXT("IA_SubRudderCentre"), EInputActionValueType::Boolean);
	CameraAction = Make(TEXT("IA_SubCamera"), EInputActionValueType::Boolean);
	LookAction = Make(TEXT("IA_SubLook"), EInputActionValueType::Axis2D);
	TorpedoAction = Make(TEXT("IA_SubTorpedo"), EInputActionValueType::Boolean);
	MissileAction = Make(TEXT("IA_SubMissile"), EInputActionValueType::Boolean);
	DecoyAction = Make(TEXT("IA_SubDecoy"), EInputActionValueType::Boolean);
	MineAction = Make(TEXT("IA_SubMine"), EInputActionValueType::Boolean);
	NextTargetAction = Make(TEXT("IA_SubNextTarget"), EInputActionValueType::Boolean);
	PingAction = Make(TEXT("IA_SubPing"), EInputActionValueType::Boolean);
	WarpAction = Make(TEXT("IA_SubWarp"), EInputActionValueType::Boolean);
	ListenAction = Make(TEXT("IA_SubListen"), EInputActionValueType::Boolean);
	FollowAction = Make(TEXT("IA_SubFollow"), EInputActionValueType::Boolean);
	GuideAction = Make(TEXT("IA_SubGuide"), EInputActionValueType::Boolean);
	OrbitAction = Make(TEXT("IA_SubOrbit"), EInputActionValueType::Boolean);
	DeeperAction = Make(TEXT("IA_SubDeeper"), EInputActionValueType::Boolean);
	ShallowerAction = Make(TEXT("IA_SubShallower"), EInputActionValueType::Boolean);
	BlowAction = Make(TEXT("IA_SubBlow"), EInputActionValueType::Boolean);
	TalkAction = Make(TEXT("IA_SubTalk"), EInputActionValueType::Boolean);
	ModeAction = Make(TEXT("IA_SubCaptainMode"), EInputActionValueType::Boolean);
	Mapping = NewObject<UInputMappingContext>(this, TEXT("IMC_Submarine"));
	Mapping->MapKey(OrderUpAction, EKeys::W);
	Mapping->MapKey(OrderDownAction, EKeys::S);
	Mapping->MapKey(RudderAction, EKeys::D);
	FEnhancedActionKeyMapping& Left = Mapping->MapKey(RudderAction, EKeys::A);
	Left.Modifiers.Add(NewObject<UInputModifierNegate>(Mapping));
	Mapping->MapKey(RudderCentreAction, EKeys::X);
	Mapping->MapKey(CameraAction, EKeys::C);
	Mapping->MapKey(LookAction, EKeys::Mouse2D);
	Mapping->MapKey(TorpedoAction, EKeys::One);
	Mapping->MapKey(MissileAction, EKeys::Two);
	Mapping->MapKey(DecoyAction, EKeys::Three);
	Mapping->MapKey(MineAction, EKeys::Four);
	Mapping->MapKey(NextTargetAction, EKeys::Tab);
	Mapping->MapKey(PingAction, EKeys::P);
	Mapping->MapKey(WarpAction, EKeys::Nine);
	Mapping->MapKey(ListenAction, EKeys::L);
	Mapping->MapKey(FollowAction, EKeys::G);
	Mapping->MapKey(GuideAction, EKeys::N);
	Mapping->MapKey(OrbitAction, EKeys::MiddleMouseButton);
	Mapping->MapKey(DeeperAction, EKeys::R);
	Mapping->MapKey(ShallowerAction, EKeys::F);
	Mapping->MapKey(BlowAction, EKeys::Z);
	Mapping->MapKey(TalkAction, EKeys::Q);
	Mapping->MapKey(ModeAction, EKeys::K);
}

void ASubmarinePawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	BuildInput();
	if (UEnhancedInputComponent* EI = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		EI->BindAction(OrderUpAction, ETriggerEvent::Started, this, &ASubmarinePawn::OnOrderUp);
		EI->BindAction(OrderDownAction, ETriggerEvent::Started, this, &ASubmarinePawn::OnOrderDown);
		EI->BindAction(RudderAction, ETriggerEvent::Triggered, this, &ASubmarinePawn::OnRudder);
		EI->BindAction(RudderAction, ETriggerEvent::Completed, this, &ASubmarinePawn::OnRudder);
		EI->BindAction(RudderCentreAction, ETriggerEvent::Started, this, &ASubmarinePawn::OnRudderCentre);
		EI->BindAction(CameraAction, ETriggerEvent::Started, this, &ASubmarinePawn::OnCamera);
		EI->BindAction(LookAction, ETriggerEvent::Triggered, this, &ASubmarinePawn::OnLook);
		EI->BindAction(TorpedoAction, ETriggerEvent::Started, this, &ASubmarinePawn::OnTorpedo);
		EI->BindAction(MissileAction, ETriggerEvent::Started, this, &ASubmarinePawn::OnMissile);
		EI->BindAction(DecoyAction, ETriggerEvent::Started, this, &ASubmarinePawn::OnDecoy);
		EI->BindAction(MineAction, ETriggerEvent::Started, this, &ASubmarinePawn::OnMine);
		EI->BindAction(NextTargetAction, ETriggerEvent::Started, this, &ASubmarinePawn::OnNextTarget);
		EI->BindAction(PingAction, ETriggerEvent::Started, this, &ASubmarinePawn::OnPing);
		EI->BindAction(WarpAction, ETriggerEvent::Started, this, &ASubmarinePawn::OnWarp);
		EI->BindAction(ListenAction, ETriggerEvent::Started, this, &ASubmarinePawn::OnListen);
		EI->BindAction(FollowAction, ETriggerEvent::Started, this, &ASubmarinePawn::OnFollow);
		EI->BindAction(GuideAction, ETriggerEvent::Started, this, &ASubmarinePawn::OnGuide);
		EI->BindAction(OrbitAction, ETriggerEvent::Started, this, &ASubmarinePawn::OnOrbit);
		EI->BindAction(OrbitAction, ETriggerEvent::Completed, this, &ASubmarinePawn::OnOrbit);
		EI->BindAction(DeeperAction, ETriggerEvent::Started, this, &ASubmarinePawn::OnDeeper);
		EI->BindAction(ShallowerAction, ETriggerEvent::Started, this, &ASubmarinePawn::OnShallower);
		EI->BindAction(BlowAction, ETriggerEvent::Started, this, &ASubmarinePawn::OnEmergencyBlow);
		EI->BindAction(TalkAction, ETriggerEvent::Started, this, &ASubmarinePawn::OnTalk);
		EI->BindAction(TalkAction, ETriggerEvent::Completed, this, &ASubmarinePawn::OnTalk);
		EI->BindAction(ModeAction, ETriggerEvent::Started, this, &ASubmarinePawn::OnCaptainModeKey);
	}
}

void ASubmarinePawn::PawnClientRestart()
{
	Super::PawnClientRestart();
	BuildInput();
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Sub->AddMappingContext(Mapping, 100);
		}
		if (!Hud)
		{
			Hud = CreateWidget<USubmarineHudWidget>(PC, USubmarineHudWidget::StaticClass());
		}
		if (Hud && !Hud->IsInViewport())
		{
			Hud->AddToViewport(5);
		}
		if (!bTargetsSpawned)
		{
			// taken over in port: full weapons and three practice targets in the basin
			bTargetsSpawned = true;
			Replenish();
			SpawnPracticeTargets();
		}
	}
}

void ASubmarinePawn::UnPossessed()
{
	if (TimeWarp > 1.f)
	{
		TimeWarp = 1.f;
		UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
	}
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			if (Mapping)
			{
				Sub->RemoveMappingContext(Mapping);
			}
		}
	}
	if (Hud)
	{
		Hud->RemoveFromParent();
	}
	Super::UnPossessed();
}

void ASubmarinePawn::OnOrderUp(const FInputActionValue&)
{
	PlayerTakesOver();
	Order = FMath::Min(Order + 1, int32(SubmarineMath::MaxOrder));
}

void ASubmarinePawn::OnOrderDown(const FInputActionValue&)
{
	PlayerTakesOver();
	Order = FMath::Max(Order - 1, int32(SubmarineMath::MinOrder));
}

void ASubmarinePawn::OnRudder(const FInputActionValue& V)
{
	const float In = V.Get<float>();
	bRudderHeld = !FMath::IsNearlyZero(In);
	if (bRudderHeld)
	{
		PlayerTakesOver();
		bHeadingHold = false;   // the captain has the rudder
		bHelmTurn = false;
		bKeepSetCourse = false;   // v0.31: the set course waits for 「設定針路に戻せ」
		// holding A / D swings the ordered rudder; it stays where it was left
		const float Dt = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.016f;
		RudderOrderDeg = FMath::Clamp(RudderOrderDeg + In * 20.f * Dt, -SubmarineMath::MaxRudderDeg, SubmarineMath::MaxRudderDeg);
	}
}

void ASubmarinePawn::OnRudderCentre(const FInputActionValue&)
{
	PlayerTakesOver();
	bHeadingHold = false;
	bHelmTurn = false;
	bKeepSetCourse = false;
	RudderOrderDeg = 0.f;
}

namespace
{
	TAutoConsoleVariable<float> CVarSubWatch(TEXT("Sub.Watch"), 0.f,
		TEXT("Film: after a torpedo or missile is fired, ride along with it (weapon camera) and cut to a camera this many metres from the target ~2 s before the hit (0 = off). C returns to the boat."));
}

namespace
{
	TAutoConsoleVariable<float> CVarSubTrace(TEXT("Sub.Trace"), 0.f,
		TEXT("Test: every this many seconds, log the boat's position, distance from the origin, heading, speed, depth and the weapons in flight (0 = off)."));
}

void ASubmarinePawn::TraceForTest(float Dt)
{
	const float Every = CVarSubTrace.GetValueOnGameThread();
	if (Every <= 0.f || (TraceTimer -= Dt) > 0.f)
	{
		return;
	}
	TraceTimer = Every;
	const FVector P = GetActorLocation();
	int32 NumWeapons = 0;
	FString Weapons;
	for (TActorIterator<ASubWeaponActor> It(GetWorld()); It; ++It)
	{
		++NumWeapons;
		Weapons += FString::Printf(TEXT(" [%s %.0f m, target %s]"), *It->GetName(), FVector::Dist(It->GetActorLocation(), P) / 100.f, *GetNameSafe(It->Target.Get()));
	}
	UE_LOG(LogTemp, Log, TEXT("SubTrace: at (%.0f, %.0f) m  from origin %.0f m  hdg %.0f  %.1f kn  depth %.0f m  contacts %d (selected %s)  weapons %d%s"),
		P.X / 100.f, P.Y / 100.f, FVector2D(P.X, P.Y).Size() / 100.f, FRotator::NormalizeAxis(GetActorRotation().Yaw), SpeedKn(), DepthM, Contacts.Num(), *GetNameSafe(Selected.Get()), NumWeapons, *Weapons);
}

namespace
{
	TAutoConsoleVariable<float> CVarSubLookPitch(TEXT("Sub.LookPitch"), -999.f,
		TEXT("Test: hold the camera at this pitch (degrees; up is positive). Sail view: the view itself; chase view: the arm, so "
			"positive puts the camera under the boat looking up at it and the surface (Snell's window). -999 = off. Exe: -SubLookPitch=<deg>."));
}

bool ASubmarinePawn::TestLookPitch(float& OutPitch) const
{
	float P = CVarSubLookPitch.GetValueOnGameThread();
	if (P <= -900.f && !FParse::Value(FCommandLine::Get(), TEXT("SubLookPitch="), P))
	{
		return false;
	}
	OutPitch = FMath::Clamp(P, -85.f, 85.f);
	return true;
}

float ASubmarinePawn::WatchMeters() const
{
	float M = CVarSubWatch.GetValueOnGameThread();
	if (M <= 0.f)
	{
		FParse::Value(FCommandLine::Get(), TEXT("SubWatch="), M);   // the same from the command line (Shipping has no console)
	}
	return M;
}

ACameraActor* ASubmarinePawn::EnsureWatchCam(const FVector& At)
{
	if (!WatchCam)
	{
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		WatchCam = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), At, FRotator::ZeroRotator, SP);
		if (WatchCam)
		{
			WatchCam->GetCameraComponent()->bConstrainAspectRatio = false;
		}
	}
	return WatchCam;
}

void ASubmarinePawn::StartFollow(AActor* Weapon, AActor* Tgt)
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!Weapon || !PC || !EnsureWatchCam(Weapon->GetActorLocation()))
	{
		return;
	}
	const ASubWeaponActor* W = Cast<ASubWeaponActor>(Weapon);
	bFollowTorpedo = W && W->Kind != ESubWeapon::Missile;
	FollowWeapon = Weapon;
	FollowTarget = Tgt;
	FollowPrev = FollowLast = Weapon->GetActorLocation();
	FollowDir = bFollowTorpedo ? FRotator(0.f, HeadingDeg, 0.f).Vector() : Weapon->GetActorForwardVector();
	FollowHold = 0.f;
	bFollowing = true;
	RiseT = 0.f;
	bUnderwaterRun = bFollowTorpedo && FollowPrev.Z < WaterZAt(FollowPrev) - 100.f;
	WatchCam->GetCameraComponent()->SetFieldOfView(bFollowTorpedo ? 70.f : 60.f);
	UpdateFollowCam(0.f);
	PC->SetViewTargetWithBlend(WatchCam, 0.f);
}

void ASubmarinePawn::StopFollow(bool bBackToBoat)
{
	bFollowing = false;
	FollowWeapon = nullptr;
	if (bBackToBoat)
	{
		if (APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			if (PC->GetViewTarget() == WatchCam)
			{
				PC->SetViewTargetWithBlend(this, 0.4f);
			}
		}
	}
}

void ASubmarinePawn::OnFollow(const FInputActionValue&)
{
	if (bFollowing || bDoorShot)
	{
		bWeaponCam = false;
		bDoorShot = false;
		StopFollow(true);
		Say(TEXT("武装カメラ：切"));
		return;
	}
	bWeaponCam = !bWeaponCam;
	if (bWeaponCam && LastWeapon.IsValid())
	{
		const ASubWeaponActor* W = Cast<ASubWeaponActor>(LastWeapon.Get());
		StartFollow(LastWeapon.Get(), W ? W->Target.Get() : nullptr);
	}
	Say(bWeaponCam ? TEXT("武装カメラ：入（撃つと魚雷・ミサイルを追います。G でもう一度押すと切）") : TEXT("武装カメラ：切"));
}

void ASubmarinePawn::UpdateFollowCam(float Dt)
{
	if (!bFollowing || !WatchCam)
	{
		return;
	}
	AActor* W = FollowWeapon.Get();
	if (!W)
	{
		// hit (or self-destruct): hold on the spot for a moment, then go back to the boat. The lens was ~20 m behind the
		// weapon: right inside the 60-100 m water column (a white screen), so it backs off and climbs to see the column whole.
		FollowHold += Dt;
		{
			FVector D = FollowDir.GetSafeNormal2D();
			if (D.IsNearlyZero())
			{
				D = FRotator(0.f, HeadingDeg, 0.f).Vector();
			}
			const float Sea = SubWeapons::WaterZAt(this, FollowLast);
			FVector Want = FollowLast - D * 25000.f;
			Want.Z = Sea + 6000.f;
			const FVector Eye = FMath::Lerp(WatchCam->GetActorLocation(), Want, 1.f - FMath::Exp(-2.5f * Dt));
			const FVector Look(FollowLast.X, FollowLast.Y, Sea + 3000.f);
			WatchCam->SetActorLocationAndRotation(Eye, FVector(Look - Eye).Rotation());
			SetUnderwaterLook(Eye.Z < SubWeapons::WaterZAt(this, Eye) - 20.f);
		}
		if (FollowHold > 6.f)
		{
			StopFollow(true);
		}
		return;
	}
	const FVector P = W->GetActorLocation();
	float Speed = 0.f;
	if (Dt > 1e-4f)
	{
		const FVector V = (P - FollowPrev) / Dt;
		Speed = V.Size();
		if (Speed > 100.f)
		{
			FollowDir = FMath::Lerp(FollowDir, V.GetSafeNormal(), 1.f - FMath::Exp(-4.f * Dt)).GetSafeNormal();
		}
	}
	FollowPrev = P;
	FollowLast = P;
	FVector Eye, Look;
	if (bFollowTorpedo)
	{
		FVector D = FollowDir.GetSafeNormal2D();
		if (D.IsNearlyZero())
		{
			D = FRotator(0.f, HeadingDeg, 0.f).Vector();
		}
		const float Sea = SubWeapons::WaterZAt(this, P);
		// above the water behind the torpedo: the bubble track runs ahead of the lens
		FVector EyeUp = P - D * 2200.f;
		EyeUp.Z = Sea + 700.f;
		FVector LookUp = P + D * 4000.f;
		LookUp.Z = Sea - 300.f;
		if (bUnderwaterRun)
		{
			// under the sea alongside the torpedo; ~7 s from the target the camera rises out of the water
			const FVector Side(-D.Y, D.X, 0.f);
			const FVector EyeDn = P - D * 900.f + Side * 320.f + FVector(0.f, 0.f, 90.f);
			const FVector LookDn = P + D * 1500.f;
			if (FollowTarget.IsValid() && Speed > 100.f && FVector::Dist2D(P, FollowTarget->GetActorLocation()) / Speed < 7.f)
			{
				RiseT = FMath::Min(1.f, RiseT + Dt / 2.5f);
			}
			const float U = FMath::SmoothStep(0.f, 1.f, RiseT);
			Eye = FMath::Lerp(EyeDn, EyeUp, U);
			Look = FMath::Lerp(LookDn, LookUp, U);
		}
		else
		{
			Eye = EyeUp;
			Look = LookUp;
		}
	}
	else
	{
		// chase-plane view: behind and a little above, slightly to the side
		const FVector Side = FVector::CrossProduct(FollowDir, FVector::UpVector).GetSafeNormal();
		Eye = P - FollowDir * 2800.f + FVector(0.f, 0.f, 500.f) + Side * 400.f;
		Look = P + FollowDir * 1500.f;
		Eye.Z = FMath::Max(Eye.Z, SubWeapons::WaterZAt(this, Eye) + 300.f);   // never under the sea while it climbs out
	}
	WatchCam->SetActorLocationAndRotation(Eye, FVector(Look - Eye).Rotation());
	SetUnderwaterLook(Eye.Z < SubWeapons::WaterZAt(this, Eye) - 20.f);
	// film mode (missiles; a torpedo seen from under the sea already comes up by itself): cut to the camera by the target about 2 s before the hit
	if (!bUnderwaterRun && WatchMeters() > 0.f && FollowTarget.IsValid() && Speed > 100.f
		&& FVector::Dist(P, FollowTarget->GetActorLocation()) / Speed < 2.f)
	{
		bFollowing = false;
		WatchTarget(FollowTarget.Get());
	}
}

void ASubmarinePawn::WatchTarget(AActor* T)
{
	const float M = WatchMeters();
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (M <= 0.f || !T || !PC)
	{
		return;
	}
	const FVector L = T->GetActorLocation();
	const FVector Dir = FVector(GetActorLocation() - L).GetSafeNormal2D();   // from the target toward the boat
	const FVector Side(-Dir.Y, Dir.X, 0.f);
	const FVector Eye = L + (Dir * 0.6f + Side * 0.8f).GetSafeNormal() * (M * 100.f) + FVector(0.f, 0.f, M * 18.f + 1000.f);
	if (EnsureWatchCam(Eye))
	{
		WatchCam->SetActorLocationAndRotation(Eye, FVector(L + FVector(0.f, 0.f, 2500.f) - Eye).Rotation());
		WatchCam->GetCameraComponent()->SetFieldOfView(55.f);
		WatchCam->GetCameraComponent()->bConstrainAspectRatio = false;
		PC->SetViewTargetWithBlend(WatchCam, 0.f);
	}
}

void ASubmarinePawn::OnCamera(const FInputActionValue&)
{
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (WatchCam && PC->GetViewTarget() == WatchCam)
		{
			bFollowing = false;
			bDoorShot = false;
			PC->SetViewTargetWithBlend(this, 0.f);   // back from the watch / weapon camera to the boat's own camera
			return;
		}
	}
	bSailView = !bSailView;
	ChaseCam->SetActive(!bSailView);
	SailCam->SetActive(bSailView);
	LookYaw = 0.f;
	LookPitch = -5.f;
}

void ASubmarinePawn::OnLook(const FInputActionValue& V)
{
	if (!bSailView)
	{
		if (bOrbitHeld)
		{
			// chase camera on its arm: drag right turns the view right, drag up brings the eye down toward the sea
			const FVector2D O = V.Get<FVector2D>();
			OrbitYaw = FRotator::NormalizeAxis(OrbitYaw + O.X * LookSensitivity * 1.5f);
			OrbitPitch = FMath::Clamp(OrbitPitch + O.Y * LookSensitivity, -80.f, -2.f);
		}
		return;
	}
	const FVector2D D = V.Get<FVector2D>();
	LookYaw = FRotator::NormalizeAxis(LookYaw + D.X * LookSensitivity);
	LookPitch = FMath::Clamp(LookPitch + D.Y * LookSensitivity, -80.f, 60.f);
}

void ASubmarinePawn::OnDeeper(const FInputActionValue&)
{
	if (bEmergencyBlow)
	{
		return;
	}
	PlayerTakesOver();
	DepthOrderM = SubmarineMath::NextDepthStop(DepthOrderM, +1);
	Say(FString::Printf(TEXT("深度 %.0f m へ（R：深く　F：浅く　Z：緊急浮上）"), DepthOrderM));
}

void ASubmarinePawn::OnShallower(const FInputActionValue&)
{
	if (bEmergencyBlow)
	{
		return;
	}
	PlayerTakesOver();
	DepthOrderM = SubmarineMath::NextDepthStop(DepthOrderM, -1);
	Say(DepthOrderM <= 0.f ? FString(TEXT("浮上（メインタンク・ブロー）")) : FString::Printf(TEXT("深度 %.0f m へ"), DepthOrderM));
}

void ASubmarinePawn::OnEmergencyBlow(const FInputActionValue&)
{
	if (DepthM <= 0.5f)
	{
		return;
	}
	PlayerTakesOver();
	bEmergencyBlow = true;
	DepthOrderM = 0.f;
	Say(TEXT("緊急浮上！（メインタンク全ブロー）"));
}

static TAutoConsoleVariable<int32> CVarSubIgnoreFloor(TEXT("Sub.IgnoreFloor"), 0,
	TEXT("Development: 1 = the submarine ignores the sea floor (dive anywhere, e.g. in the shallow harbour)."));

float ASubmarinePawn::FloorDepthM(const FVector& P, float SeaZ) const
{
	// development aid: the harbour is only 14-32 m deep; Sub.IgnoreFloor 1 lets the boat dive there to test the deep part
	// (the Shipping exe has no console: -SubIgnoreFloor on its command line does the same)
	static const bool bCmdIgnoreFloor = FParse::Param(FCommandLine::Get(), TEXT("SubIgnoreFloor"));
	if (bCmdIgnoreFloor || CVarSubIgnoreFloor.GetValueOnGameThread() != 0)
	{
		return 10000.f;
	}
	FCollisionQueryParams Q(SCENE_QUERY_STAT(SubFloor), true, this);   // complex: the floor's simple box reaches above the water
	AddIgnoredWaterBodies(Q);
	const FVector From(P.X, P.Y, SeaZ - 200.f);
	const FVector To(P.X, P.Y, SeaZ - 60000.f);
	for (int32 Try = 0; Try < 4; ++Try)
	{
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByChannel(Hit, From, To, ECC_WorldStatic, Q))
		{
			return 10000.f;
		}
		const AActor* A = Hit.GetActor();
		if (A && (A->IsHidden() || A->IsA<ASubWeaponActor>() || A->IsA<APawn>()))
		{
			Q.AddIgnoredActor(A);
			continue;
		}
		return (SeaZ - Hit.ImpactPoint.Z) / 100.f;
	}
	return 10000.f;
}

// ---------------------------------------------------------------------------------------------- world voyage (Phase 20f)

float ASubmarinePawn::SpeedKn() const
{
	return SpeedMs / SubmarineMath::KnToMs;
}

void ASubmarinePawn::VoyageSkipSteer(float Dt, float WantHeadingDeg, float MaxTurnDegS)
{
	// the voyage advances on its own at the cruise speed; the 3D boat only has to look the part
	Order = SubmarineMath::MaxOrder;
	RudderOrderDeg = 0.f;
	bHeadingHold = false;
	LastSkipSteerT = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;   // the crew keeps quiet during the time warp
	const float Delta = FMath::FindDeltaAngleDegrees(HeadingDeg, WantHeadingDeg);
	HeadingDeg = FRotator::NormalizeAxis(HeadingDeg + FMath::Clamp(Delta, -MaxTurnDegS * Dt, MaxTurnDegS * Dt));
}

void ASubmarinePawn::StopAfterJump(float Yaw)
{
	HeadingDeg = Yaw;
	SurfaceForHarbour();
	Order = 0;
	SpeedMs = 0.f;
	TimeWarp = 1.f;
	UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
}

FString ASubmarinePawn::CombatReason() const
{
	UWorld* W = GetWorld();
	for (TActorIterator<ASubWeaponActor> It(W); It; ++It)
	{
		if (It->IsEnemy())
		{
			return TEXT("敵魚雷が向かっています");
		}
	}
	for (TActorIterator<ASubEscortActor> It(W); It; ++It)
	{
		if (!It->IsSinking() && It->IsAlert())
		{
			return TEXT("護衛艦に捜索されています");
		}
	}
	return FString();
}

void ASubmarinePawn::SurfaceForHarbour()
{
	DepthM = 0.f;
	DepthOrderM = 0.f;
	DivePitchDeg = 0.f;
	bEmergencyBlow = false;
	Order = FMath::Min(Order, 1);
	SpeedMs = FMath::Min(SpeedMs, SubmarineMath::TargetSpeedMs(1, true));
	RudderOrderDeg = 0.f;
	bHeadingHold = false;
	FVector P = GetActorLocation();
	P.Z = WaterZAt(P) - SurfacedAxisDepthCm;
	SetActorLocationAndRotation(P, FRotator(0.f, HeadingDeg, 0.f));
	SnapCameraFrames = 2;
	if (Arm)
	{
		Arm->bEnableCameraLag = false;
	}
	Say(TEXT("入港：浮上した"));
}

void ASubmarinePawn::SetMooredBoats(bool bShow, const FVector& Berth, const FVector& Quay)
{
	for (AActor* A : MooredBoats)
	{
		if (IsValid(A))
		{
			A->Destroy();
		}
	}
	MooredBoats.Reset();
	if (!bShow || !Hull || !Hull->GetStaticMesh())
	{
		return;
	}
	// copies of this boat's visible parts (hull, sail, planes, fins, rotor...), placed relative to the actor
	struct FPart { UStaticMesh* Mesh; FTransform Rel; TArray<UMaterialInterface*> Mats; bool bHull; };
	TArray<FPart> Parts;
	const FTransform Me = GetActorTransform();
	TArray<UStaticMeshComponent*> Comps;
	GetComponents<UStaticMeshComponent>(Comps);
	for (UStaticMeshComponent* C : Comps)
	{
		if (!C || !C->GetStaticMesh() || !C->IsVisible() || GuideSegs.Contains(C))
		{
			continue;
		}
		FPart P{ C->GetStaticMesh(), C->GetComponentTransform().GetRelativeTransform(Me), {}, C == Hull };
		for (int32 i = 0; i < C->GetNumMaterials(); ++i)
		{
			P.Mats.Add(C->GetMaterial(i));
		}
		Parts.Add(MoveTemp(P));
	}
	const FBoxSphereBounds B = Hull->GetStaticMesh()->GetBounds();
	const float HalfLen = B.BoxExtent.X, HalfBeam = B.BoxExtent.Y;
	const float Side = (Berth.Y - Quay.Y) >= 0.f ? 1.f : -1.f;   // the water side of the quay face
	const float Gap = HalfLen * 2.f + 2500.f;
	// alongside the quay either side of the berth (the berth itself stays free for this boat), and one moored outboard of
	// another (nested, as submarines lie at a crowded base)
	struct FSpot { float Along; int32 Row; float Yaw; };
	const FSpot Spots[] = { { -Gap, 0, 0.f }, { -Gap, 1, 180.f }, { Gap, 0, 180.f } };
	for (const FSpot& S : Spots)
	{
		if (FMath::Abs(S.Along) + HalfLen > Quay.Z + 2000.f)
		{
			continue;   // past the end of the quay
		}
		const FVector At(Berth.X + S.Along, Quay.Y + Side * (HalfBeam + 250.f + S.Row * (HalfBeam * 2.f + 300.f)), 0.f);
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AActor* A = GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, SP);
		if (!A)
		{
			continue;
		}
		USceneComponent* Root = NewObject<USceneComponent>(A, TEXT("Root"));
		Root->SetMobility(EComponentMobility::Movable);
		A->SetRootComponent(Root);
		Root->RegisterComponent();
		for (const FPart& P : Parts)
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(A);
			C->SetMobility(EComponentMobility::Movable);
			C->SetStaticMesh(P.Mesh);
			for (int32 i = 0; i < P.Mats.Num(); ++i)
			{
				C->SetMaterial(i, P.Mats[i]);
			}
			if (P.bHull)
			{
				// solid to the boat's hull clearance and to the chase camera
				C->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
				C->SetCollisionObjectType(ECC_WorldStatic);
				C->SetCollisionResponseToAllChannels(ECR_Block);
			}
			else
			{
				C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			}
			C->SetupAttachment(Root);
			C->SetRelativeTransform(P.Rel);
			C->RegisterComponent();
		}
		A->SetActorLocationAndRotation(FVector(At.X, At.Y, WaterZAt(At) - SurfacedAxisDepthCm), FRotator(0.f, S.Yaw, 0.f));
		MooredBoats.Add(A);
	}
	UE_LOG(LogTemp, Log, TEXT("SubMoored: %d boats along the quay (berth %s, quay y %.0f, half %.0f)"),
		MooredBoats.Num(), *Berth.ToString(), Quay.Y, Quay.Z);
}

void ASubmarinePawn::SetHarbourShown(bool bShown)
{
	if (!bShown)
	{
		SetMooredBoats(false, FVector::ZeroVector, FVector::ZeroVector);
		ClearEscorts();
		// 20j: a thermal layer for this stretch of sea, and the first patrol some minutes out
		bPatrolSea = true;
		LayerDepthM = SubmarineMath::LayerDepthFor(FMath::FRand(), ASeaStateDirector::CurrentSeaState(this));
		EscortPatrolT = FMath::FRandRange(180.f, 480.f);
		UE_LOG(LogTemp, Log, TEXT("SubEscort: open sea, thermal layer %.0f m, first patrol in %.0f s"), LayerDepthM, EscortPatrolT);
	}
	else
	{
		bPatrolSea = false;
		ClearEscorts();
	}
	for (AActor* T : PracticeTargets)
	{
		if (IsValid(T))
		{
			T->SetActorHiddenInGame(!bShown);
			T->SetActorEnableCollision(bShown);
		}
	}
}

void ASubmarinePawn::OnWarp(const FInputActionValue& V)
{
	TimeWarp = TimeWarp >= 8.f ? 1.f : TimeWarp * 2.f;
	WarpPause.Reset();
	UpdateTimeWarp();
	if (TimeWarp > 1.f)
	{
		Say(FString::Printf(TEXT("早送り ×%.0f（敵魚雷・護衛艦の捜索・試験深度超え・緊急浮上の間は等速に戻ります。9 で切り替え）"), TimeWarp));
	}
	else
	{
		Say(TEXT("等速"));
		UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
	}
	UE_LOG(LogTemp, Log, TEXT("SubWarp: x%.0f"), TimeWarp);
}

void ASubmarinePawn::UpdateTimeWarp()
{
	if (TimeWarp <= 1.f || !IsPlayerControlled())
	{
		return;
	}
	FString Why;
	UWorld* W = GetWorld();
	if (const UVoyageSubsystem* Voy = UVoyageSubsystem::Get(this))
	{
		if (Voy->GetWarp() > 1.01f)
		{
			Why = TEXT("世界地図の早送り");
		}
	}
	if (Why.IsEmpty())
	{
		for (TActorIterator<ASubWeaponActor> It(W); It; ++It)
		{
			if (It->IsEnemy())
			{
				Why = TEXT("敵魚雷");
				break;
			}
		}
	}
	if (Why.IsEmpty())
	{
		for (TActorIterator<ASubEscortActor> It(W); It; ++It)
		{
			if (!It->IsSinking() && It->IsAlert())
			{
				Why = TEXT("護衛艦が捜索中");
				break;
			}
		}
	}
	if (Why.IsEmpty() && (DepthM > SubmarineMath::TestDepthM || bEmergencyBlow))
	{
		Why = bEmergencyBlow ? TEXT("緊急浮上") : TEXT("試験深度超え");
	}
	if (Why != WarpPause)
	{
		if (!Why.IsEmpty())
		{
			CrewSay(TEXT("副長"), FString::Printf(TEXT("早送りを止めます（%s）"), *Why));
		}
		else if (!WarpPause.IsEmpty())
		{
			CrewSay(TEXT("副長"), FString::Printf(TEXT("早送り ×%.0f に戻ります"), TimeWarp));
		}
		WarpPause = Why;
		UE_LOG(LogTemp, Log, TEXT("SubWarp: x%.0f %s"), TimeWarp, Why.IsEmpty() ? TEXT("running") : *Why);
	}
	// paused (the world map's fast-forward included: it moves the voyage itself) = real time
	UGameplayStatics::SetGlobalTimeDilation(this, Why.IsEmpty() ? TimeWarp : 1.f);
}

static TAutoConsoleVariable<int32> CVarSubNoPatrol(TEXT("Sub.NoPatrol"), 0,
	TEXT("1 = no escort patrols on the open sea (tests that need a quiet sea)"));

void ASubmarinePawn::UpdateEscortPatrols(float Dt)
{
	if (!bPatrolSea || !IsPlayerControlled() || CVarSubNoPatrol.GetValueOnGameThread() != 0)
	{
		return;
	}
	UWorld* W = GetWorld();
	for (TActorIterator<ASubEscortActor> It(W); It; ++It)
	{
		if (!It->IsSinking())
		{
			return;   // one group at a time; the next comes after these have gone
		}
	}
	if ((EscortPatrolT -= Dt) > 0.f)
	{
		return;
	}
	EscortPatrolT = FMath::FRandRange(360.f, 900.f);
	// somewhere ahead-ish, 16..26 km off (beyond what a quiet boat gives away), crossing our track
	const float BrgDeg = HeadingDeg + FMath::FRandRange(-70.f, 70.f);
	const float DistCm = FMath::FRandRange(16000.f, 26000.f) * 100.f;
	const FVector Dir = FRotator(0.f, BrgDeg, 0.f).Vector();
	const FVector Side(-Dir.Y, Dir.X, 0.f);
	const float Course = FMath::Fmod(BrgDeg + 180.f + FMath::FRandRange(-80.f, 80.f) + 360.f, 360.f);
	const int32 Count = FMath::FRand() < 0.55f ? 1 : 2;
	++EscortGroups;
	for (int32 I = 0; I < Count; ++I)
	{
		FVector At = GetActorLocation() + Dir * DistCm + Side * (I == 0 ? 0.f : 300000.f);
		At.Z = SubWeapons::WaterZAt(this, At);
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ASubEscortActor* E = W->SpawnActor<ASubEscortActor>(ASubEscortActor::StaticClass(), At, FRotator(0.f, Course, 0.f), SP))
		{
			E->Setup(FString::Printf(TEXT("護衛艦 DD-%02d"), (EscortGroups - 1) * 2 + I + 1), Course);
			UE_LOG(LogTemp, Log, TEXT("SubEscort: patrol %s at %.0f km, bearing %.0f, course %.0f"), *E->Label, DistCm / 100000.f, FMath::Fmod(BrgDeg + 360.f, 360.f), Course);
		}
	}
}

void ASubmarinePawn::SpawnEscorts(int32 Count, float BaseDistM, bool bHunting)
{
	ClearEscorts();
	UWorld* W = GetWorld();
	if (!W) { return; }
	const FVector Loc = GetActorLocation();
	const FVector Fwd = FRotator(0.f, HeadingDeg, 0.f).Vector();
	const FVector Side(-Fwd.Y, Fwd.X, 0.f);
	for (int32 I = 0; I < Count; ++I)
	{
		const float DistCm = (BaseDistM + 3500.f * I) * 100.f;
		const float LatCm = I == 0 ? 40000.f : -90000.f;
		FVector At = Loc + Fwd * DistCm + Side * LatCm;
		At.Z = SubWeapons::WaterZAt(this, At);
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ASubEscortActor* E = W->SpawnActor<ASubEscortActor>(ASubEscortActor::StaticClass(), At, FRotator(0.f, HeadingDeg + 180.f, 0.f), SP))
		{
			E->Setup(FString::Printf(TEXT("護衛艦 DD-%02d"), I + 1), HeadingDeg + 180.f);
			if (bHunting)
			{
				E->StartHunting(Loc);
			}
			UE_LOG(LogTemp, Log, TEXT("SubEscort: spawned %s at %.0f m"), *E->Label, DistCm / 100.f);
		}
	}
}

void ASubmarinePawn::ClearEscorts()
{
	UWorld* W = GetWorld();
	if (!W) { return; }
	TArray<AActor*> ToKill;
	for (TActorIterator<ASubEscortActor> It(W); It; ++It) { ToKill.Add(*It); }
	for (TActorIterator<ASubWeaponActor> It(W); It; ++It) { if (It->IsEnemy()) { ToKill.Add(*It); } }
	for (AActor* A : ToKill) { if (IsValid(A)) { A->Destroy(); } }
}

void ASubmarinePawn::ApplyHullDamage(float Pct, const TCHAR* Reason, bool bQuiet, bool bCountHit)
{
	if (Pct <= 0.f)
	{
		return;
	}
	HullIntegrity = FMath::Max(0.f, HullIntegrity - Pct);
	if (bCountHit)
	{
		++HitsTaken;
	}
	if (!bQuiet || HullIntegrity <= 0.f)
	{
		UE_LOG(LogTemp, Log, TEXT("SubHit: %s -%.1f%% -> hull %.0f%% (hits=%d)"), Reason, Pct, HullIntegrity, HitsTaken);
	}
	if (HullIntegrity <= 0.f)
	{
		CrewSay(TEXT("副長"), FString::Printf(TEXT("%sにより甚大な損傷！緊急浮上・応急修理で船体を復旧します！"), Reason));
		Say(TEXT("甚大な損傷！緊急浮上・応急修理で船体 100% に復旧"));
		bEmergencyBlow = true;
		DepthOrderM = 0.f;
		HullIntegrity = 100.f;
	}
	else if (!bQuiet)
	{
		if (Pct >= 3.f)
		{
			RaiseTacticalEvent(FString::Printf(TEXT("被弾（%s）。船体 %.0f%%%s"), Reason, HullIntegrity, HullIntegrity < 50.f ? TEXT("、浸水") : TEXT("")));
		}
		CrewSay(TEXT("副長"), FString::Printf(TEXT("%s！損傷 %.0f%%、船体耐久 %.0f%%！"), Reason, Pct, HullIntegrity));
		Say(FString::Printf(TEXT("%s！船体耐久 %.0f%%"), Reason, HullIntegrity));
	}
}

void ASubmarinePawn::OnEnemyTorpedoHit(const FVector& At)
{
	ApplyHullDamage(SubmarineMath::EnemyTorpDamagePct, TEXT("敵魚雷直撃"), false, true);
}

void ASubmarinePawn::ShiftWithBoat(const FVector& Move, bool bTurned)
{
	// the actor's own heading follows a turn made by the voyage (arrival / leaving for the sea)
	if (bTurned)
	{
		HeadingDeg = GetActorRotation().Yaw;
	}
	if (!Move.IsNearlyZero())
	{
		for (TActorIterator<ASubWeaponActor> It(GetWorld()); It; ++It)
		{
			It->AddActorWorldOffset(Move);
			It->ShiftAim(Move);
		}
		for (TActorIterator<ASubEscortActor> It(GetWorld()); It; ++It)
		{
			It->ShiftBy(Move);
		}
		for (TActorIterator<ASubTargetActor> It(GetWorld()); It; ++It)
		{
			if (!PracticeTargets.Contains(*It))
			{
				It->AddActorWorldOffset(Move);   // wrecks of sunk ships stay where they went down
			}
		}
		if (WatchCam)
		{
			WatchCam->AddActorWorldOffset(Move);
		}
		UE_LOG(LogTemp, Log, TEXT("SubShift: moved %.0f m with the boat (weapons and wrecks carried along)"), Move.Size() / 100.f);
	}
	SnapCameraFrames = 2;
	if (Arm)
	{
		Arm->bEnableCameraLag = false;
	}
}

namespace
{
	TAutoConsoleVariable<float> CVarSubWet(TEXT("Sub.Wet"), -1.f,
		TEXT("Hull wetness 0..1 held for filming/tests; -1 = automatic (wet after a dive, dries in 2 min, rain)"));
	FAutoConsoleCommandWithWorldAndArgs CmdSubPatrol(TEXT("Sub.Patrol"),
		TEXT("20j: on the open sea, bring the next escort patrol now (16..26 km off)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (!World) { return; }
			for (TActorIterator<ASubmarinePawn> It(World); It; ++It)
			{
				if (!It->IsHidden())
				{
					It->PatrolNow();
					UE_LOG(LogTemp, Log, TEXT("SubEscort: Sub.Patrol (open sea %d, layer %.0f m)"), It->IsOnPatrolSea() ? 1 : 0, It->LayerDepthM);
					return;
				}
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs CmdSubSpawnShip(TEXT("Sub.SpawnShip"),
		TEXT("v0.32 tests: Sub.SpawnShip <DistM> [RelBearingDeg] [RelCourseDeg] [Kn]: a ship at that range and bearing from the bow, steaming on (default: dead ahead 5000 m, head-on, 12 kn)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (!World) { return; }
			const float DistM = Args.Num() > 0 ? FMath::Clamp(FCString::Atof(*Args[0]), 300.f, 30000.f) : 5000.f;
			const float RelBrg = Args.Num() > 1 ? FCString::Atof(*Args[1]) : 0.f;
			const float RelCourse = Args.Num() > 2 ? FCString::Atof(*Args[2]) : 180.f;
			const float Kn = Args.Num() > 3 ? FCString::Atof(*Args[3]) : 12.f;
			for (TActorIterator<ASubmarinePawn> It(World); It; ++It)
			{
				if (It->IsHidden())
				{
					continue;
				}
				const float Yaw = It->GetActorRotation().Yaw;
				const FVector P = It->GetActorLocation() + FRotator(0.f, Yaw + RelBrg, 0.f).Vector() * DistM * 100.f;
				FActorSpawnParameters SP;
				SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				const float Course = Yaw + RelCourse;
				if (ASubTargetActor* T = World->SpawnActor<ASubTargetActor>(ASubTargetActor::StaticClass(),
					FVector(P.X, P.Y, SubWeapons::WaterZAt(*It, P)), FRotator(0.f, Course, 0.f), SP))
				{
					T->Label = TEXT("航行中の船（試験）");
					const FVector V = FRotator(0.f, Course, 0.f).Vector() * Kn * SubmarineMath::KnToMs * 100.f;
					T->DriftCmS = FVector2D(V.X, V.Y);
					UE_LOG(LogTemp, Log, TEXT("SubSpawnShip: %.0f m, bearing %+.0f, course %03.0f, %.0f kn"), DistM, RelBrg, FMath::Fmod(Course + 720.f, 360.f), Kn);
				}
				return;
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs CmdSubSpawnEscort(TEXT("Sub.SpawnEscort"),
		TEXT("Spawn an escort destroyer ahead of the submarine at [DistM] (default 2200 m) for Phase 20i tests"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (!World) { return; }
			const float DistM = Args.Num() > 0 ? FMath::Clamp(FCString::Atof(*Args[0]), 400.f, 30000.f) : 2200.f;
			const bool bHunting = Args.Num() > 1 && Args[1].Equals(TEXT("alert"), ESearchCase::IgnoreCase);
			for (TActorIterator<ASubmarinePawn> It(World); It; ++It)
			{
				if (!It->IsHidden())
				{
					It->SpawnEscorts(1, DistM, bHunting);
					return;
				}
			}
		}));
}

void ASubmarinePawn::UpdateDeckWash(float Dt, const FVector& P, const FVector& Fwd, const FVector& Right)
{
	// coming up from below the deck (~6 m): the casing breaks the surface streaming with water for about 10 s
	if (DepthM > 6.f)
	{
		bWasUnder = true;
	}
	else if (bWasUnder && DepthM < 1.f)
	{
		bWasUnder = false;
		DeckDrainT = 10.f;
		SurfaceViewT = 25.f;
		UE_LOG(LogTemp, Log, TEXT("SubDeckWash: surfaced, water runs off the deck"));
	}
	if (bWasUnder && DepthM < 14.f && DepthOrderM < DepthM - 1.f)
	{
		SurfaceViewT = 25.f;   // coming up: the camera closes in before the casing breaks the surface
	}
	DeckDrainT = FMath::Max(0.f, DeckDrainT - Dt);
	const float Drain = DeckDrainT / 10.f;
	const float Spd = FMath::Clamp(FMath::Abs(SpeedMs) / (12.f * 0.514444f), 0.f, 1.f);
	// awash: the deck just under the surface while moving (the sail cuts a white furrow, the casing a hump of water)
	const float Awash = (DepthM > 0.5f && DepthM < 8.f) ? Spd * (1.f - DepthM / 8.f) : 0.f;
	for (UNiagaraComponent* W : DeckWash)
	{
		if (W)
		{
			W->SetVariableFloat(TEXT("Intensity"), Drain * 0.35f + Awash * 0.25f);
			W->SetVariableFloat(TEXT("Plunge"), 0.25f * Drain * Drain);
		}
	}
	if ((WashFoamT -= Dt) > 0.f || (Drain <= 0.01f && Awash <= 0.01f))
	{
		return;
	}
	WashFoamT = 0.15f;
	const FVector Bow = P + Fwd * 4500.f, Stern = P - Fwd * 4500.f;
	for (const float Side : { -1.f, 1.f })
	{
		// the sheet of water falling off each side spreads as white water along the hull
		ASeaStateDirector::AddFoam(this, Bow + Right * (Side * 650.f), Stern + Right * (Side * 650.f), 350.f + 400.f * Drain, 0.7f * Drain + 0.4f * Awash);
	}
	if (Awash > 0.01f)
	{
		ASeaStateDirector::AddFoam(this, P + Fwd * 2700.f, P - Fwd * 1500.f, 300.f + 300.f * Spd, 0.6f * Awash);
	}
}

void ASubmarinePawn::UpdateHullWetness(float Dt)
{
	// a boat that has just come up streams with water and dries over a couple of minutes; rain keeps it wet
	if (!bHullMIDsMade)
	{
		bHullMIDsMade = true;
		TArray<UStaticMeshComponent*> Meshes;
		GetComponents(Meshes);
		for (UStaticMeshComponent* C : Meshes)
		{
			for (int32 I = 0; I < C->GetNumMaterials(); ++I)
			{
				UMaterialInterface* M = C->GetMaterial(I);
				const UMaterial* Base = M ? M->GetBaseMaterial() : nullptr;
				if (Base && Base->GetName() == TEXT("M_SubHull"))
				{
					HullMIDs.Add(C->CreateDynamicMaterialInstance(I));
				}
			}
		}
		UE_LOG(LogTemp, Log, TEXT("SubHull: %d hull material slots wet at run time"), HullMIDs.Num());
	}
	if (HullMIDs.Num() == 0)
	{
		return;
	}
	const float WetTarget = DepthM > 6.f ? 1.f : 0.f;   // the deck goes under at about 6 m
	HullWetness = FMath::Max(WetTarget, HullWetness - Dt / 120.f);
	HullWetness = FMath::Max(HullWetness, 0.65f * ASeaStateDirector::CurrentRain(this));
	if (CVarSubWet.GetValueOnGameThread() >= 0.f)
	{
		HullWetness = FMath::Clamp(CVarSubWet.GetValueOnGameThread(), 0.f, 1.f);   // filming / tests: hold a wetness
	}
	if ((HullWetT -= Dt) > 0.f)
	{
		return;
	}
	HullWetT = 0.25f;
	const float SeaZ = WaterZAt(GetActorLocation());
	for (UMaterialInstanceDynamic* MID : HullMIDs)
	{
		if (MID)
		{
			MID->SetScalarParameterValue(TEXT("Wetness"), HullWetness);
			MID->SetScalarParameterValue(TEXT("SeaLevelZ"), SeaZ);
		}
	}
}

UMaterialInstanceDynamic* ASubmarinePawn::GetUnderwaterMID()
{
	if (!UnderwaterMID)
	{
		if (UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/CruiseShip/FX/M_PP_Underwater.M_PP_Underwater")))
		{
			UnderwaterMID = UMaterialInstanceDynamic::Create(Mat, this);
		}
	}
	return UnderwaterMID;
}

void ASubmarinePawn::UpdateBoatUnderwater()
{
	UMaterialInstanceDynamic* MID = GetUnderwaterMID();
	if (!MID)
	{
		return;
	}
	bool bAny = false;
	FVector UnderEye = FVector::ZeroVector;
	for (UCameraComponent* Cam : { ChaseCam.Get(), SailCam.Get() })
	{
		if (!Cam)
		{
			continue;
		}
		const FVector Eye = Cam->GetComponentLocation();
		const bool bUnder = Cam->IsActive() && Eye.Z < WaterZAt(Eye) - 20.f;
		if (bUnder)
		{
			UnderEye = Eye;
		}
		bAny |= bUnder;
		Cam->PostProcessBlendWeight = 1.f;
		SetUnderwaterExposure(Cam->PostProcessSettings, bUnder, Eye);
		bool bHave = false;
		for (FWeightedBlendable& B : Cam->PostProcessSettings.WeightedBlendables.Array)
		{
			if (B.Object == MID)
			{
				B.Weight = bUnder ? 1.f : 0.f;
				bHave = true;
			}
		}
		if (!bHave)
		{
			Cam->PostProcessSettings.AddBlendable(MID, bUnder ? 1.f : 0.f);
		}
	}
	if (bAny)
	{
		SetUnderwaterParams(UnderEye);
	}
	UpdateNightFill(bAny);
	UpdateOutline(bAny);
	HideWeatherUnderwater(bAny);
	if (bAny != bBoatUnderLogged)
	{
		bBoatUnderLogged = bAny;
		UE_LOG(LogTemp, Log, TEXT("SubUnderwater: %s (depth %.0f m, light %.0f lux)"), bAny ? TEXT("camera under the sea") : TEXT("camera above"),
			DepthM, WaterLightLux());
	}
}

void ASubmarinePawn::UpdateOutline(bool bUnder)
{
	if (!OutlineMID)
	{
		UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/CruiseShip/FX/M_PP_SubOutline.M_PP_SubOutline"));
		if (!Mat)
		{
			return;
		}
		OutlineMID = UMaterialInstanceDynamic::Create(Mat, this);
	}
	// deeper than ~100 m, or dark water: the hull is lost in the sea, so its lines are drawn (full by 250 m / no light)
	static IConsoleVariable* Scale = IConsoleManager::Get().FindConsoleVariable(TEXT("Sub.Outline"));
	const float Deep = FMath::Clamp((DepthM - 100.f) / 150.f, 0.f, 1.f);
	const float Strength = bUnder && bGuide ? FMath::Max(Deep, FMath::Clamp((DeepDark - 0.3f) / 0.5f, 0.f, 1.f))
		* FMath::Max(Scale ? Scale->GetFloat() : 1.f, 0.f) : 0.f;
	if (Strength > 0.f && !bOutlineMeshes)
	{
		// the boat's own meshes draw into custom depth (not the guide line, not the weapons: they are other actors)
		bOutlineMeshes = true;
		TArray<UPrimitiveComponent*> Prims;
		GetComponents<UPrimitiveComponent>(Prims);
		for (UPrimitiveComponent* P : Prims)
		{
			const UStaticMeshComponent* SM = Cast<UStaticMeshComponent>(P);
			if (SM && !GuideSegs.Contains(SM) && P->IsVisible())
			{
				P->SetRenderCustomDepth(true);
			}
		}
	}
	OutlineMID->SetScalarParameterValue(TEXT("Strength"), FMath::Min(Strength, 1.f));
	for (UCameraComponent* Cam : { ChaseCam.Get(), SailCam.Get() })
	{
		if (!Cam)
		{
			continue;
		}
		bool bHave = false;
		for (FWeightedBlendable& B : Cam->PostProcessSettings.WeightedBlendables.Array)
		{
			if (B.Object == OutlineMID)
			{
				B.Weight = Strength > 0.f ? 1.f : 0.f;
				bHave = true;
			}
		}
		if (!bHave)
		{
			Cam->PostProcessSettings.AddBlendable(OutlineMID, Strength > 0.f ? 1.f : 0.f);
		}
	}
}

void ASubmarinePawn::SetUnderwaterExposure(FPostProcessSettings& PP, bool bUnder, const FVector& Eye) const
{
	// The level's exposure is held to daylight (min EV 6.5). Under the sea the whole view is dim water, so the exposure
	// must be free to open up, or it all comes out black. A negative bias that grows with depth keeps the deep water
	// darker than the shallows (auto exposure alone would show every depth at the same grey).
	PP.bOverride_AutoExposureMinBrightness = bUnder;
	PP.bOverride_AutoExposureBias = bUnder;
	PP.bOverride_AutoExposureSpeedUp = bUnder;
	PP.bOverride_AutoExposureSpeedDown = bUnder;
	if (bUnder)
	{
		const float EyeDepthM = FMath::Max(WaterZAt(Eye) - float(Eye.Z), 0.f) / 100.f;
		PP.AutoExposureMinBrightness = -4.f;
		// and the night: auto exposure alone would lift the dark water to the daytime grey, so take the exposure down with
		// the light at the surface (about 300 lux on an overcast day is the reference; a moonless night: -Sub.NightEV, still readable on film)
		static IConsoleVariable* NightMax = IConsoleManager::Get().FindConsoleVariable(TEXT("Sub.NightEV"));
		const float NightEV = FMath::Clamp(FMath::Log2((WaterLightLux() + 0.3f) / 300.f), -8.f, 0.f) / 8.f * (NightMax ? NightMax->GetFloat() : 1.5f);
		PP.AutoExposureBias = -0.3f - FMath::Clamp(EyeDepthM / 60.f, 0.f, 2.7f) + NightEV;
		PP.AutoExposureSpeedUp = 4.f;
		PP.AutoExposureSpeedDown = 4.f;
	}
}

namespace
{
	TAutoConsoleVariable<float> CVarSubNightEV(TEXT("Sub.NightEV"), 1.5f,
		TEXT("How far (EV) the underwater exposure comes down in a moonless night (the hull should still stand out against the water)."));
	TAutoConsoleVariable<float> CVarSubOutline(TEXT("Sub.Outline"), 1.f,
		TEXT("Strength of the coloured lines along the hull in the deep / dark sea (0 = off; N hides them for filming)."));
	TAutoConsoleVariable<float> CVarSubDeepGlow(TEXT("Sub.DeepGlow"), 1.f,
		TEXT("Faint glow of the water where no light reaches, so the boat shows as a silhouette (0 = true black)."));
	TAutoConsoleVariable<float> CVarSubNightFill(TEXT("Sub.NightFill"), 1.f,
		TEXT("Scale of the film fill light above the boat in the dark sea (0 = off)."));
}

void ASubmarinePawn::HideWeatherUnderwater(bool bUnder)
{
	if (!bUnder && !bWeatherHidden)
	{
		return;
	}
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (CachedWeatherFx.Num() == 0 || Now - WeatherFxScanT > 2.0)
	{
		WeatherFxScanT = Now;
		CachedWeatherFx.Reset();
		for (TObjectIterator<UNiagaraComponent> It; It; ++It)
		{
			UNiagaraComponent* C = *It;
			if (C->GetWorld() != GetWorld() || !C->GetAsset())
			{
				continue;
			}
			const FString Name = C->GetAsset()->GetName();
			if (Name == TEXT("NS_Rain") || Name == TEXT("NS_Snow"))
			{
				CachedWeatherFx.Add(C);
			}
		}
	}
	// every frame while under: the weather blueprint may switch its rain back on when the weather changes
	for (const TWeakObjectPtr<UNiagaraComponent>& W : CachedWeatherFx)
	{
		if (UNiagaraComponent* C = W.Get())
		{
			C->SetHiddenInGame(bUnder);
		}
	}
	bWeatherHidden = bUnder;
}

void ASubmarinePawn::UpdateNightFill(bool bUnder)
{
	if (!NightFill)
	{
		return;
	}
	// how dark it is: full at moonlight or less, gone by an overcast day (~300 lux at the surface)
	// deep down the daylight is gone too (about a tenth left at 140 m): the fill light comes on there by day as well
	const float Lux = bUnder ? WaterLightLux() * FMath::Exp(-FMath::Max(DepthM, 0.f) / 60.f) : 1e6f;
	const float Dark = FMath::Clamp(1.f - FMath::Log2((Lux + 1.f) / 2.f) / FMath::Log2(150.f), 0.f, 1.f);
	NightDark = bUnder ? Dark : 0.f;
	float Cd = NightFillCandela * Dark * FMath::Max(CVarSubNightFill.GetValueOnGameThread(), 0.f);
	FVector At = GetActorLocation() + FVector(0.f, 0.f, 3000.f);
	if (bDoorShot && WatchCam && PendingTube != INDEX_NONE)
	{
		// the muzzle-door shot looks up at a black rubber hull from below: a soft light by the lens shows the door open
		const FVector DoorW = TubeDoorWorld(PendingTube);
		At = FMath::Lerp(WatchCam->GetActorLocation(), DoorW, 0.35f) - FVector(0.f, 0.f, 200.f);
		Cd = FMath::Max(Cd, NightFillCandela * 0.6f * FMath::Max(CVarSubNightFill.GetValueOnGameThread(), 0.f));
	}
	NightFill->SetVisibility(Cd > 1.f);
	if (Cd > 1.f)
	{
		NightFill->SetWorldLocation(At);
		NightFill->SetIntensity(Cd);
	}
}

void ASubmarinePawn::SetUnderwaterParams(const FVector& Eye)
{
	if (!UnderwaterMID)
	{
		return;
	}
	const float Surf = WaterZAt(Eye);
	const float EyeDepthM = FMath::Max(Surf - float(Eye.Z), 0.f) / 100.f;
	// daylight fades with depth (clear ocean water: about a tenth left at 150 m, a little kept for play)
	const float Light = FMath::Exp(-EyeDepthM / 60.f) * 0.97f + 0.03f;
	const float Lux = WaterLightLux();
	UnderwaterMID->SetScalarParameterValue(TEXT("WaterLum"), Lux * Light);
	UnderwaterMID->SetScalarParameterValue(TEXT("SurfaceZ"), Surf);
	// how far one sees: clear open ocean water, about 60 m (the material's own 35 m hid the boat from the chase camera)
	UnderwaterMID->SetScalarParameterValue(TEXT("FogCm"), 6000.f);
	UnderwaterMID->SetScalarParameterValue(TEXT("SurfaceLum"), Lux);   // Snell's window: the light at the surface itself
	// the least brightness of the water on screen (pre-exposed units), so the night water is not pure black
	const float DayFrac = FMath::Clamp(Lux / 2000.f, 0.15f, 1.f);
	float Floor = 0.02f * DayFrac * (0.2f + 0.8f * Light);
	// where no light reaches (deep, or the night): the hull is black (the shader dims every light with depth) and so
	// was the water around it. Keep a faint blue-black glow in the water instead, so the boat stands out against it
	// as a dark silhouette (the nearer the hull, the less water in front of it: darker than the far water).
	// Sub.DeepGlow scales it (0 = the true black).
	static IConsoleVariable* Glow = IConsoleManager::Get().FindConsoleVariable(TEXT("Sub.DeepGlow"));
	const float LitLux = Lux * FMath::Exp(-EyeDepthM / 60.f);
	const float Dark = FMath::Clamp(1.f - FMath::Log2((LitLux + 1.f) / 2.f) / FMath::Log2(150.f), 0.f, 1.f);
	Floor = FMath::Max(Floor, 0.035f * Dark * FMath::Max(Glow ? Glow->GetFloat() : 1.f, 0.f));
	DeepDark = Dark;
	UnderwaterMID->SetScalarParameterValue(TEXT("DisplayFloor"), Floor);
}

void ASubmarinePawn::OnOrbit(const FInputActionValue& V)
{
	bOrbitHeld = V.Get<bool>();
}

void ASubmarinePawn::UpdateOrbit(float Dt)
{
	if (!Arm)
	{
		return;
	}
	// dived: the chase camera comes in close and low and follows the boat under the sea (only ~35 m can be seen there)
	const float Dived = FMath::Clamp((DepthM - SubmarineMath::SubmergedFromM) / 12.f, 0.f, 1.f);
	// in the dark sea the camera comes closer still (35 m): from 55 m the hull is mostly lost in the water
	float ArmLen = FMath::Lerp(ChaseArmLength, FMath::Lerp(4000.f, 3500.f, NightDark), Dived);
	// just surfaced: instead of running straight back out to 170 m (the boat small in the frame while the water pours
	// off it), hold 65 m off the starboard quarter for ~20 s, then ease out over the last 5 s
	SurfaceViewT = FMath::Max(0.f, SurfaceViewT - Dt);
	const float Surf = FMath::SmoothStep(0.f, 1.f, FMath::Min(SurfaceViewT / 5.f, 1.f)) * (1.f - Dived);
	ArmLen = FMath::Lerp(ArmLen, 6500.f, Surf);
	if (bOrbitHeld && !bSailView)
	{
		// development aid (no real mouse in the tests): DeckCam.Spin turns the held orbit too
		static IConsoleVariable* Spin = IConsoleManager::Get().FindConsoleVariable(TEXT("DeckCam.Spin"));
		if (Spin && Spin->GetFloat() != 0.f)
		{
			OrbitYaw = FRotator::NormalizeAxis(OrbitYaw + Spin->GetFloat() * Dt);
		}
	}
	else
	{
		// released: swing back astern. Dived, the camera stands off the starboard quarter and a little higher: from
		// dead astern a boat going down at 15 degrees shows only its screw, from the quarter its length and heading show
		const float A = 1.f - FMath::Exp(-3.f * Dt);
		const float HomeYaw = FMath::Lerp(FMath::Lerp(0.f, 50.f, Dived), 35.f, Surf);
		OrbitYaw = FRotator::NormalizeAxis(OrbitYaw + FRotator::NormalizeAxis(HomeYaw - OrbitYaw) * A);
		OrbitPitch += (FMath::Lerp(FMath::Lerp(-12.f, -14.f, Dived), -10.f, Surf) - OrbitPitch) * A;
	}
	float ForcedPitch = 0.f;
	if (TestLookPitch(ForcedPitch))
	{
		OrbitPitch = ForcedPitch;   // test: positive = the camera under the boat looking up at it and the surface
	}
	Arm->SetRelativeRotation(FRotator(OrbitPitch, OrbitYaw, 0.f));

	// keep the chase camera out of quays, land and ships. A complex line trace rather than the arm's own sweep: the sea
	// floor's simple collision reaches above the water and would pull the camera in everywhere.
	float Want = ArmLen;
	bool bBlocked = false;
	if (!bSailView)
	{
		const FVector From = Arm->GetComponentLocation();
		const FVector Dir = -Arm->GetComponentRotation().Vector();
		FCollisionQueryParams Q(SCENE_QUERY_STAT(SubChaseCam), true, this);
		AddIgnoredWaterBodies(Q);   // the sea has collision: from a dived boat the camera line crosses the surface
		// a test dive below the harbour floor (Sub.IgnoreFloor): the floor above the boat would pull the camera onto the screw
		static const bool bCmdIgnoreFloor = FParse::Param(FCommandLine::Get(), TEXT("SubIgnoreFloor"));
		const bool bFloorIgnoredForTest = bCmdIgnoreFloor || CVarSubIgnoreFloor.GetValueOnGameThread() != 0;
		FHitResult Hit;
		for (int32 Try = 0; Try < 6; ++Try)
		{
			if (!GetWorld()->LineTraceSingleByChannel(Hit, From, From + Dir * ArmLen, ECC_Camera, Q))
			{
				break;
			}
			AActor* A = Hit.GetActor();
			const bool bTestFloor = A && bFloorIgnoredForTest && Hit.GetComponent() && Hit.GetComponent()->GetName().Contains(TEXT("Seabed"));
			const bool bTestFloorMesh = A && bFloorIgnoredForTest && A->GetName().Contains(TEXT("Seabed"));
			if (A && (A->IsHidden() || A->IsA<ACameraActor>() || A->IsA<ASubWeaponActor>() || bTestFloor || bTestFloorMesh))
			{
				Q.AddIgnoredActor(A);   // the hidden cruise ship, the harbour hidden at sea, our own weapons
				continue;
			}
			Want = FMath::Max(Hit.Distance - 400.f, 1500.f);
			bBlocked = true;
			break;
		}
	}
	const float Cur = Arm->TargetArmLength;
	// pull in at once, ease back out
	Arm->TargetArmLength = Want < Cur ? Want : Cur + (Want - Cur) * (1.f - FMath::Exp(-1.5f * Dt));
	// dived the boat stays in the middle of the picture (with the slow lag it ran off the edge at 20 kn and more)
	Arm->CameraLagSpeed = bBlocked ? 15.f : FMath::Lerp(4.f, 12.f, Dived);
}

// ---------------------------------------------------------------------------------------------- weapons (Phase 20e)

void ASubmarinePawn::EndPlay(const EEndPlayReason::Type Reason)
{
	StopListening();
	if (TimeWarp > 1.f && GetWorld())
	{
		UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
	}
	if (WatchCam)
	{
		WatchCam->Destroy();
		WatchCam = nullptr;
	}
	for (AActor* T : PracticeTargets)
	{
		if (IsValid(T))
		{
			T->Destroy();
		}
	}
	PracticeTargets.Reset();
	SetMooredBoats(false, FVector::ZeroVector, FVector::ZeroVector);
	if (SavedWaterUnderwaterPP >= 0)
	{
		if (IConsoleVariable* CV = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Water.EnableUnderwaterPostProcess")))
		{
			CV->Set(SavedWaterUnderwaterPP, ECVF_SetByCode);
		}
		SavedWaterUnderwaterPP = -1;
	}
	Super::EndPlay(Reason);
}

void ASubmarinePawn::Replenish()
{
	TorpedoStock = 16;
	MissilesLeft = 12;
	DecoysLeft = 8;
	HullIntegrity = 100.f;
	HitsTaken = 0;
	for (float& R : TubeReload) { R = 0.f; }
	for (float& O : HatchOpen) { O = 0.f; }
}

void ASubmarinePawn::Say(const FString& InMsg)
{
	Msg = InMsg;
	MsgTimer = 4.f;
}

bool ASubmarinePawn::IsOpenWater(const FVector& P) const
{
	// nothing standing above the water over a ship-sized patch (complex: the seabed's simple box reaches above the water)
	FCollisionQueryParams Q(SCENE_QUERY_STAT(SubOpenWater), true, this);
	AddIgnoredWaterBodies(Q);
	const float Sea = SubWeapons::WaterZAt(this, P);
	for (float Dx : { -3500.f, 0.f, 3500.f })
	{
		for (float Dy : { -800.f, 0.f, 800.f })
		{
			FHitResult H;
			const FVector C = P + FVector(Dx, Dy, 0.f);
			if (GetWorld()->LineTraceSingleByChannel(H, FVector(C.X, C.Y, Sea + 6000.f), FVector(C.X, C.Y, Sea - 300.f), ECC_WorldStatic, Q))
			{
				return false;
			}
		}
	}
	return true;
}

void ASubmarinePawn::SpawnPracticeTargets()
{
	const FRotator Yaw(0.f, HeadingDeg, 0.f);
	const FVector Fwd = Yaw.Vector();
	const FVector Right = FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y);
	struct FSpot { float Ahead, Side, Yaw; };
	const FSpot Spots[] = { { 1200.f, 250.f, 70.f }, { 1900.f, -350.f, -20.f }, { 2700.f, 150.f, 140.f },
		{ 1500.f, -150.f, 30.f }, { 2300.f, 400.f, 100.f }, { 3200.f, -250.f, 0.f } };
	int32 N = 0;
	for (const FSpot& S : Spots)
	{
		if (N >= 3)
		{
			break;
		}
		const FVector P = GetActorLocation() + Fwd * S.Ahead * 100.f + Right * S.Side * 100.f;
		if (!IsOpenWater(P))
		{
			continue;
		}
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ASubTargetActor* T = GetWorld()->SpawnActor<ASubTargetActor>(ASubTargetActor::StaticClass(),
			FVector(P.X, P.Y, SubWeapons::WaterZAt(this, P)), FRotator(0.f, HeadingDeg + S.Yaw, 0.f), SP))
		{
			T->Label = FString::Printf(TEXT("演習標的 %d"), ++N);
			PracticeTargets.Add(T);
		}
	}
}

void ASubmarinePawn::UpdateSonar()
{
	TArray<AActor*> All;
	SubWeapons::GatherTargets(GetWorld(), All);
	const float RangeCm = (SpeedMs / SubmarineMath::KnToMs <= 12.f ? TowedArrayRangeKm : PassiveRangeKm) * 100000.f;
	const FVector Me = GetActorLocation();
	All.RemoveAll([&](const AActor* A) { return !A || FVector::Dist2D(A->GetActorLocation(), Me) > RangeCm; });
	// 20k: only what stands above the sea's noise and our own is heard (held down to -2 dB once heard)
	TMap<const AActor*, float> Excess;
	for (const AActor* A : All)
	{
		Excess.Add(A, SonarExcessDb(A));
	}
	All.RemoveAll([&](const AActor* A)
	{
		const float Db = Excess.FindRef(A);
		return Db < (Contacts.Contains(A) ? -2.f : 0.f) && !(PingTimer > 0.f && Db > -12.f);
	});
	SonarExcess = MoveTemp(Excess);
	All.Sort([&](const AActor& A, const AActor& B) { return FVector::DistSquared2D(A.GetActorLocation(), Me) < FVector::DistSquared2D(B.GetActorLocation(), Me); });
	Contacts.Reset();
	for (AActor* A : All)
	{
		Contacts.Add(A);
	}
	if (Selected.IsValid() && !Contacts.Contains(Selected))
	{
		Selected = nullptr;
	}
	if (!Selected.IsValid() && Contacts.Num() > 0)
	{
		Selected = Contacts[0];
	}
}

void ASubmarinePawn::UpdateWeapons(float Dt)
{
	PingTimer = FMath::Max(0.f, PingTimer - Dt);
	if (PingTimer > 0.f && (NextPingT -= Dt) <= 0.f)
	{
		NextPingT = 5.f;
		SendPing();
	}
	MsgTimer = FMath::Max(0.f, MsgTimer - Dt);
	SonarTimer -= Dt;
	if (SonarTimer <= 0.f)
	{
		SonarTimer = 0.5f;
		UpdateSonar();
		UpdateCrewContacts(0.5f);
		UpdateClassification(0.5f);
		UpdateTma(0.5f);
	}
	// tube reloads from the torpedo room
	for (int32 K = 0; K < 4; ++K)
	{
		if (TubeReload[K] > 0.f)
		{
			const float Was = TubeReload[K];
			TubeReload[K] = FMath::Max(0.f, TubeReload[K] - Dt);
			if (Was > 3.f && TubeReload[K] <= 3.f)
			{
				// the next weapon rolls in from the rack and the breech door latches
				SubWeapons::PlaySound(this, TEXT("SW_Sub_TubeReload"), TubeDoorWorld(K), 0.7f);
			}
			else if (TubeReload[K] <= 0.f && PendingTube == INDEX_NONE)
			{
				CrewSay(TEXT("水雷員"), FString::Printf(TEXT("%d 番管 装填よし"), K + 1));
			}
		}
		if (DrainT[K] > 0.f && (DrainT[K] -= Dt) <= 0.f)
		{
			DrainT[K] = 0.f;
			SubWeapons::PlaySound(this, TEXT("SW_Sub_TubeDrain"), TubeDoorWorld(K), 0.8f);
		}
		DoorOpen[K] = FMath::Max(0.f, DoorOpen[K] - Dt);
		if (TubeDoors.IsValidIndex(K) && TubeDoors[K])
		{
			// the shutter slides open while the tube fires
			const float Side = TubeDoorsAt[K].Y > 0.f ? 1.f : -1.f;
			DoorAmt[K] = FMath::FInterpConstantTo(DoorAmt[K], DoorOpen[K] > 0.f ? 1.f : 0.f, Dt, 0.8f);
			const float Open = FMath::SmoothStep(0.f, 1.f, DoorAmt[K]);
			TubeDoors[K]->SetRelativeRotation(FRotator(0.f, Side * (8.f + 25.f * Open), 0.f));
		}
	}
	// VLS hatches swing open about their outboard edge and close again
	for (int32 K = 0; K < Hatches.Num(); ++K)
	{
		HatchOpen[K] = FMath::Max(0.f, HatchOpen[K] - Dt);
		if (UStaticMeshComponent* H = Hatches[K])
		{
			const FVector C(2800.f + 230.f * (K / 2), (K % 2) ? -120.f : 120.f, 545.f);
			const float Side = C.Y > 0.f ? 1.f : -1.f;
			const float A = 100.f * FMath::Clamp(HatchOpen[K], 0.f, 1.f) * Side;
			const FVector Hinge(0.f, Side * 105.f, 0.f);
			const FRotator R(0.f, 0.f, A);
			H->SetRelativeLocationAndRotation(C + Hinge - R.RotateVector(Hinge), R);
		}
	}
}

FVector ASubmarinePawn::AimPointAt(float BearingDeg, float Km) const
{
	// game axes: +X true north, +Y east, so a yaw of 090 points east
	FVector P = GetActorLocation() + FRotator(0.f, BearingDeg, 0.f).Vector() * (Km * 100000.f);
	P.Z = WaterZAt(P);
	return P;
}

int32 ASubmarinePawn::TubesUnclaimed() const
{
	int32 Free = 0;
	for (int32 K = 0; K < 4; ++K)
	{
		Free += TubeReload[K] <= 0.f && DrainT[K] <= 0.f ? 1 : 0;
	}
	return Free - (PendingTube != INDEX_NONE ? 1 : 0) - TubeQueue.Num();
}

void ASubmarinePawn::FireFromTube(ESubWeapon Kind, const FVector* Aim)
{
	FTubeShot Shot;
	Shot.Kind = Kind;
	Shot.bAim = Aim != nullptr;
	Shot.Aim = Aim ? *Aim : FVector::ZeroVector;
	Shot.Target = Aim ? nullptr : Selected;
	if (PendingTube != INDEX_NONE || TubeQueue.Num() > 0)
	{
		// a drill is running: this shot waits for the next tube, with the target it was ordered at
		if (TubesUnclaimed() <= 0)
		{
			CrewSay(TEXT("水雷員"), TEXT("空いている発射管がありません（装填中）"));
			return;
		}
		TubeQueue.Add(Shot);
		CrewSay(TEXT("水雷員"), FString::Printf(TEXT("%s、続いて発射%s"), Kind == ESubWeapon::Mine ? TEXT("機雷") : TEXT("魚雷"),
			Shot.Target.IsValid() ? *FString::Printf(TEXT("（目標：%s）"), *ContactLabel(Shot.Target.Get())) : TEXT("")));
		UE_LOG(LogTemp, Log, TEXT("SubFire: queued %s (%d waiting)"), Shot.Target.IsValid() ? *ContactLabel(Shot.Target.Get()) : TEXT("-"), TubeQueue.Num());
		return;
	}
	StartTubeDrill(Shot);
}

void ASubmarinePawn::StartTubeDrill(const FTubeShot& Shot)
{
	const ESubWeapon Kind = Shot.Kind;
	const FVector* Aim = Shot.bAim ? &Shot.Aim : nullptr;
	int32 Tube = INDEX_NONE;
	for (int32 K = 0; K < 4; ++K)
	{
		if (TubeReload[K] <= 0.f && DrainT[K] <= 0.f)
		{
			Tube = K;
			break;
		}
	}
	if (Tube == INDEX_NONE)
	{
		CrewSay(TEXT("水雷員"), TEXT("発射管はすべて装填中"));
		return;
	}
	if (PendingTube != INDEX_NONE)
	{
		CrewSay(TEXT("水雷員"), TEXT("前の発射管の発射を待っています"));
		return;
	}
	RecentFireTimer = 25.f;
	const FTransform HullXf = Hull->GetComponentTransform();
	const FVector DoorW = TubeDoorWorld(Tube);
	const bool bCam = Kind == ESubWeapon::Torpedo && (bWeaponCam || WatchMeters() > 0.f);
	if (bCam && DoorW.Z < WaterZAt(DoorW) - 50.f && EnsureWatchCam(DoorW))
	{
		// weapon camera: under the sea off the bow, watch the outer door slide open, then the torpedo swims out
		const float Side = TubeDoorsAt[Tube].Y > 0.f ? 1.f : -1.f;
		FVector Eye = DoorW + HullXf.GetUnitAxis(EAxis::Y) * Side * 900.f + HullXf.GetUnitAxis(EAxis::X) * 1300.f;
		Eye.Z = FMath::Min(DoorW.Z - 60.f, WaterZAt(Eye) - 200.f);
		WatchCam->SetActorLocationAndRotation(Eye, FVector(DoorW - Eye).Rotation());
		WatchCam->GetCameraComponent()->SetFieldOfView(65.f);
		bFollowing = false;
		bDoorShot = true;
		SetUnderwaterLook(true);
		if (APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			PC->SetViewTargetWithBlend(WatchCam, 0.f);
		}
	}
	// the firing drill (Wikipedia "Torpedo tube"; US patent 5,208,422): flood the tube from the WRT tank while the
	// vent lets the air out, equalise with the sea, open the muzzle door, then the water ram throws the weapon out.
	// Shortened to about 4 s for the game; each step has its sound (p20_sub_sounds.py).
	PendingTube = Tube;
	PendingKind = Kind;
	PendingTarget = Shot.Target;
	bPendingAim = Aim != nullptr;
	PendingAim = Aim ? *Aim : FVector::ZeroVector;
	PendingStage = 0;
	AdvanceTubeDrill();
}

FVector ASubmarinePawn::TubeDoorWorld(int32 Tube) const
{
	return Hull->GetComponentTransform().TransformPosition(TubeDoorsAt[FMath::Clamp(Tube, 0, 3)]);
}

void ASubmarinePawn::AdvanceTubeDrill()
{
	const int32 Tube = PendingTube;
	if (Tube == INDEX_NONE)
	{
		return;
	}
	const FVector At = TubeDoorWorld(Tube);
	switch (PendingStage++)
	{
	case 0:
		SubWeapons::PlaySound(this, TEXT("SW_Sub_TubeFlood"), At, 0.9f);
		CrewSay(TEXT("水雷員"), FString::Printf(TEXT("%d 番管 注水"), Tube + 1));
		PendingT = 1.8f;
		break;
	case 1:
		SubWeapons::PlaySound(this, TEXT("SW_Sub_TubeEqualize"), At, 0.8f);
		CrewSay(TEXT("水雷員"), FString::Printf(TEXT("%d 番管 均圧よし"), Tube + 1));
		PendingT = 0.6f;
		break;
	case 2:
		SubWeapons::PlaySound(this, TEXT("SW_Sub_MuzzleDoor"), At, 1.f);
		CrewSay(TEXT("水雷員"), FString::Printf(TEXT("%d 番管 前扉開放"), Tube + 1));
		DoorOpen[Tube] = 1000.f;   // stays open until the shot
		PendingT = 1.9f;
		break;
	default:
	{
		PendingTube = INDEX_NONE;
		SubWeapons::PlaySound(this, TEXT("SW_Sub_TubeFire"), At, 1.f);
		LaunchFromTube(Tube, PendingKind);
		// the door shuts 2 s after the shot (the shutter takes ~1.2 s), then the tube drains
		DoorOpen[Tube] = 2.f;
		DrainT[Tube] = 3.1f;
		if (bUnlimitedAmmo)
		{
			TubeReload[Tube] = TubeReloadS;
		}
		else if (TorpedoStock > 0)
		{
			--TorpedoStock;
			TubeReload[Tube] = TubeReloadS;
		}
		else
		{
			TubeReload[Tube] = 1e9f;   // empty: refilled in port
		}
		break;
	}
	}
}

void ASubmarinePawn::LaunchFromTube(int32 Tube, ESubWeapon Kind)
{
	const FVector Fwd = FRotator(0.f, HeadingDeg, 0.f).Vector();
	const FVector At = Hull->GetComponentTransform().TransformPosition(TubeDoorsAt[Tube] + FVector(300.f, 0.f, 0.f));
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const bool bAimed = bPendingAim;
	bPendingAim = false;
	if (ASubWeaponActor* W = GetWorld()->SpawnActor<ASubWeaponActor>(ASubWeaponActor::StaticClass(), At, Fwd.Rotation(), SP))
	{
		// at a point: the torpedo leaves the tube ahead and turns after its straight run; the mine heads there at once
		W->Launch(Kind, Kind == ESubWeapon::Torpedo && !bAimed ? PendingTarget.Get() : nullptr,
			bAimed && Kind == ESubWeapon::Mine ? FVector(PendingAim - At) : Fwd);
		if (bAimed)
		{
			W->SetAimPoint(PendingAim);
		}
		if (Kind == ESubWeapon::Torpedo)
		{
			LastWeapon = W;
			if (bDoorShot || bWeaponCam || WatchMeters() > 0.f)
			{
				StartFollow(W, bAimed ? nullptr : PendingTarget.Get());   // ride along (under the sea when it starts there)
			}
		}
	}
	bDoorShot = false;
	if (bAimed)
	{
		const FVector D = PendingAim - GetActorLocation();
		const float Brg = FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)) + 360.f, 360.f);
		const float Km = D.Size2D() / 100000.f;
		CrewSay(TEXT("水雷員"), Kind == ESubWeapon::Torpedo
			? FString::Printf(TEXT("%d 番管 魚雷発射（方位 %03.0f・%.1f km の地点へ）"), Tube + 1, Brg, Km)
			: FString::Printf(TEXT("%d 番管 機雷発射（方位 %03.0f・%.1f km の地点に自走して敷設）"), Tube + 1, Brg, Km));
		return;
	}
	CrewSay(TEXT("水雷員"), Kind == ESubWeapon::Torpedo
		? FString::Printf(TEXT("%d 番管 魚雷発射%s"), Tube + 1, PendingTarget.IsValid() ? *FString::Printf(TEXT("（目標：%s）"), *ContactLabel(PendingTarget.Get())) : TEXT("（直進）"))
		: FString::Printf(TEXT("%d 番管 機雷敷設（20 秒後に作動）"), Tube + 1));
}

float ASubmarinePawn::WaterLightLux() const
{
	// daylight reaching the sea: each directional light (sun, moon) times how high it stands (cached 5 s to avoid per-frame TObjectIterator)
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	if (CachedDirLights.Num() == 0 || Now - DirLightsScanT > 5.0)
	{
		DirLightsScanT = Now;
		CachedDirLights.Reset();
		for (TObjectIterator<UDirectionalLightComponent> It; It; ++It)
		{
			UDirectionalLightComponent* C = *It;
			if (C->GetWorld() == GetWorld())
			{
				CachedDirLights.Add(C);
			}
		}
	}
	float L = 0.f;
	for (const TWeakObjectPtr<UDirectionalLightComponent>& W : CachedDirLights)
	{
		const UDirectionalLightComponent* C = W.Get();
		if (!C || !C->IsVisible())
		{
			continue;
		}
		const float Elev = -C->GetForwardVector().Z;   // the light travels along its forward vector
		L += C->Intensity * FMath::Clamp(Elev * 10.f, 0.f, 1.f) * (0.25f + 0.75f * FMath::Max(Elev, 0.f));
	}
	return L;
}

FString ASubmarinePawn::RangeText(float Cm, bool bExact) const
{
	if (bExact)
	{
		return Cm < 100000.f ? FString::Printf(TEXT("%.0f m"), Cm / 100.f) : FString::Printf(TEXT("%.2f km"), Cm / 100000.f);
	}
	// passive sonar: a range estimate from the bearing drift (rounded, marked as an estimate)
	const float Km = Cm / 100000.f;
	return Km < 1.f ? FString::Printf(TEXT("約 %.0f m（推定）"), FMath::RoundToFloat(Cm / 100.f / 100.f) * 100.f)
		: FString::Printf(TEXT("約 %.1f km（推定）"), FMath::RoundToFloat(Km * 2.f) / 2.f);
}

void ASubmarinePawn::OnGuide(const FInputActionValue&)
{
	bGuide = !bGuide;
	Say(bGuide ? TEXT("ガイドライン・目標の印：表示") : TEXT("ガイドライン・目標の印：消す（撮影用）"));
}

void ASubmarinePawn::UpdateGuideLine()
{
	constexpr int32 NumSegs = 24;
	if (GuideSegs.Num() == 0)
	{
		UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/CruiseShip/FX/M_GuideLine.M_GuideLine"));
		if (!Cyl || !Mat)
		{
			return;
		}
		GuideMID = UMaterialInstanceDynamic::Create(Mat, this);
		for (int32 K = 0; K < NumSegs; ++K)
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
			C->SetStaticMesh(Cyl);
			C->SetMaterial(0, GuideMID);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetCastShadow(false);
			C->SetUsingAbsoluteLocation(true);
			C->SetUsingAbsoluteRotation(true);
			C->SetUsingAbsoluteScale(true);
			C->SetupAttachment(Hull);
			C->RegisterComponent();
			C->SetVisibility(false);
			GuideSegs.Add(C);
		}
	}
	const ASubWeaponActor* W = Cast<ASubWeaponActor>(bFollowing && FollowWeapon.IsValid() ? FollowWeapon.Get() : LastWeapon.Get());
	if (W && !W->Target.IsValid() && !W->HasAim())
	{
		W = nullptr;   // running straight with nothing to go to
	}
	// a weapon fired by bearing and range runs to its aim point (not to the selected contact) until it takes a ship there
	const bool bToPoint = W && W->IsGoingToPoint();
	AActor* T = W ? W->Target.Get() : Selected.Get();
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!bGuide || (!T && !bToPoint) || !PC || !PC->PlayerCameraManager)
	{
		for (UStaticMeshComponent* C : GuideSegs) { C->SetVisibility(false); }
		return;
	}
	FVector From, To = bToPoint ? W->GetAimPoint() : T->GetActorLocation();
	if (W)
	{
		// the weapon's course to the target: torpedoes along the surface above their run, missiles in the air
		From = W->GetActorLocation();
		if (W->Kind == ESubWeapon::Missile)
		{
			To.Z += 800.f;
		}
		else
		{
			From.Z = SubWeapons::WaterZAt(this, From) + 40.f;
			To.Z = SubWeapons::WaterZAt(this, To) + 40.f;
		}
		GuideMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.55f, 0.15f, 0.85f));
	}
	else
	{
		// before firing: a fainter line from the bow to the selected contact
		From = Hull->GetComponentTransform().TransformPosition(FVector(5200.f, 0.f, 0.f));
		From.Z = SubWeapons::WaterZAt(this, From) + 40.f;
		To.Z = SubWeapons::WaterZAt(this, To) + 40.f;
		GuideMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.35f, 0.95f, 1.f, 0.55f));
	}
	const FVector CamP = PC->PlayerCameraManager->GetCameraLocation();
	const FVector Dir = (To - From).GetSafeNormal();
	const FRotator Rot = FRotationMatrix::MakeFromZ(Dir).Rotator();
	const float Len = FVector::Dist(From, To);
	for (int32 K = 0; K < NumSegs; ++K)
	{
		// dashes: 70 % of each step drawn
		const float A0 = float(K) / NumSegs, A1 = (K + 0.7f) / NumSegs;
		const FVector Mid = From + (To - From) * (0.5f * (A0 + A1));
		// a nearly constant width on screen: ~0.12 degrees, at least 25 cm
		const float Wd = FMath::Max(25.f, FVector::Dist(CamP, Mid) * 0.0021f);
		UStaticMeshComponent* C = GuideSegs[K];
		C->SetWorldLocationAndRotation(Mid, Rot);
		C->SetWorldScale3D(FVector(Wd / 100.f, Wd / 100.f, Len * (A1 - A0) / 100.f));
		C->SetVisibility(true);
	}
}

void ASubmarinePawn::UpdateCourseLine()
{
	constexpr int32 NumSegs = 16;
	float CDeg = 0.f, CKm = -1.f;
	FString CName;
	APlayerController* PC = Cast<APlayerController>(GetController());
	const bool bShow = bGuide && SetCourseNow(CDeg, CKm, CName) && PC && PC->PlayerCameraManager && !bFollowing;
	if (!bShow)
	{
		for (UStaticMeshComponent* C : CourseSegs) { if (C) { C->SetVisibility(false); } }
		if (Hud) { Hud->SetCourseMarker(false, FVector2D::ZeroVector, FString()); }
		return;
	}
	if (CourseSegs.Num() == 0)
	{
		UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/CruiseShip/FX/M_GuideLine.M_GuideLine"));
		if (!Cyl || !Mat)
		{
			return;
		}
		CourseMID = UMaterialInstanceDynamic::Create(Mat, this);
		CourseMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.35f, 1.f, 0.35f, 0.6f));
		for (int32 K = 0; K < NumSegs; ++K)
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
			C->SetStaticMesh(Cyl);
			C->SetMaterial(0, CourseMID);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetCastShadow(false);
			C->SetUsingAbsoluteLocation(true);
			C->SetUsingAbsoluteRotation(true);
			C->SetUsingAbsoluteScale(true);
			C->SetupAttachment(Hull);
			C->RegisterComponent();
			C->SetVisibility(false);
			CourseSegs.Add(C);
		}
	}
	// the predicted track: from the bow along the set course, up to 3 km (or to the point set, if nearer)
	const float LenCm = FMath::Clamp(CKm < 0.f ? 3000.f * 100.f : CKm * 100000.f, 20000.f, 300000.f);
	const FVector Dir = FRotator(0.f, CDeg, 0.f).Vector();
	FVector From = Hull->GetComponentTransform().TransformPosition(FVector(5200.f, 0.f, 0.f));
	From.Z = SubWeapons::WaterZAt(this, From) + 40.f;
	FVector To = From + Dir * LenCm;
	To.Z = SubWeapons::WaterZAt(this, To) + 40.f;
	const FVector CamP = PC->PlayerCameraManager->GetCameraLocation();
	const FRotator Rot = FRotationMatrix::MakeFromZ((To - From).GetSafeNormal()).Rotator();
	const float Len = FVector::Dist(From, To);
	for (int32 K = 0; K < NumSegs; ++K)
	{
		const float A0 = float(K) / NumSegs, A1 = (K + 0.5f) / NumSegs;
		const FVector Mid = From + (To - From) * (0.5f * (A0 + A1));
		const float Wd = FMath::Max(25.f, FVector::Dist(CamP, Mid) * 0.0018f);
		UStaticMeshComponent* C = CourseSegs[K];
		C->SetWorldLocationAndRotation(Mid, Rot);
		C->SetWorldScale3D(FVector(Wd / 100.f, Wd / 100.f, Len * (A1 - A0) / 100.f));
		C->SetVisibility(true);
	}
	if (Hud)
	{
		FVector2D Pos;
		// the mark ~700 m out on the line (the line's end lies on the horizon, under the voyage's top line)
		const FVector At = From + Dir * FMath::Min(Len, 70000.f) + FVector(0.f, 0.f, 600.f);
		const FString Dist = CKm < 0.f ? FString() : FString::Printf(TEXT("\n%s まで %s"), *CName, *(CKm < 10.f ? FString::Printf(TEXT("%.1f km"), CKm) : FString::Printf(TEXT("%.0f km"), CKm)));
		const bool bOn = UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, At, Pos, false);
		Hud->SetCourseMarker(bOn, Pos, FString::Printf(TEXT("設定針路 %03.0f°%s\n▼"), CDeg, *Dist));
	}
}

void ASubmarinePawn::UpdateTargetMarker()
{
	if (!Hud)
	{
		return;
	}
	if (!bGuide)
	{
		Hud->SetWeaponLine(FString());
		Hud->SetMarker(false, FVector2D::ZeroVector, FString());
		return;
	}
	APlayerController* PC = Cast<APlayerController>(GetController());
	// the weapon in flight (the one being followed, else the last one fired)
	const ASubWeaponActor* W = Cast<ASubWeaponActor>(bFollowing && FollowWeapon.IsValid() ? FollowWeapon.Get() : LastWeapon.Get());
	if (W && (W->Kind == ESubWeapon::Torpedo || W->Kind == ESubWeapon::Missile))
	{
		const bool bTorp = W->Kind == ESubWeapon::Torpedo;
		const FVector P = W->GetActorLocation();
		const float Sea = SubWeapons::WaterZAt(this, P);
		const float V = W->GetSpeedCms();
		FString Line = bTorp ? TEXT("魚雷") : TEXT("ミサイル");
		if (AActor* T = W->Target.Get())
		{
			const float D = FVector::Dist2D(P, T->GetActorLocation());
			Line += FString::Printf(TEXT(" → %s　残り %s"), *SubWeapons::TargetName(T), *RangeText(D, true));
			if (V > 100.f)
			{
				Line += FString::Printf(TEXT("　着弾まで %.0f 秒"), D / V);
			}
		}
		else if (W->IsGoingToPoint())
		{
			const float D = FVector::Dist2D(P, W->GetAimPoint());
			Line += FString::Printf(TEXT(" → 指定地点　残り %s"), *RangeText(D, true));
			if (V > 100.f)
			{
				Line += FString::Printf(TEXT("　到達まで %.0f 秒"), D / V);
			}
		}
		else
		{
			Line += TEXT("（直進）");
		}
		Line += bTorp ? FString::Printf(TEXT("\n%.0f kn　深度 %.0f m　走った距離 %.1f km"), V / 51.444f, FMath::Max(0.f, (Sea - P.Z) / 100.f), FVector::Dist2D(P, GetActorLocation()) / 100000.f)
			: FString::Printf(TEXT("\n%.0f km/h　高度 %.0f m"), V * 0.036f, FMath::Max(0.f, (P.Z - Sea) / 100.f));
		Hud->SetWeaponLine(Line);
	}
	else
	{
		Hud->SetWeaponLine(FString());
	}
	// a weapon fired at a point: the marker sits on the aim point
	if (W && W->IsGoingToPoint())
	{
		FVector2D AimPos;
		FVector Aim = W->GetAimPoint();
		Aim.Z = SubWeapons::WaterZAt(this, Aim) + 2500.f;
		if (PC && UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, Aim, AimPos, false))
		{
			Hud->SetMarker(true, AimPos, FString::Printf(TEXT("指定地点\n%s から %s\n▼"), W->Kind == ESubWeapon::Mine ? TEXT("機雷") : W->Kind == ESubWeapon::Missile ? TEXT("ミサイル") : TEXT("魚雷"),
				*RangeText(FVector::Dist2D(W->GetActorLocation(), W->GetAimPoint()), true)));
		}
		else
		{
			Hud->SetMarker(false, FVector2D::ZeroVector, FString());
		}
		return;
	}
	// marker over the target: the weapon's target while one runs, else the selected contact
	AActor* T = W && W->Target.IsValid() ? W->Target.Get() : Selected.Get();
	FVector2D Pos;
	if (!PC || !T || !UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PC, T->GetActorLocation() + FVector(0.f, 0.f, 2500.f), Pos, false))
	{
		Hud->SetMarker(false, FVector2D::ZeroVector, FString());
		return;
	}
	const FVector From = W ? W->GetActorLocation() : GetActorLocation();
	const bool bExact = W || PingTimer > 0.f;   // a running weapon's own seeker, or an active ping
	Hud->SetMarker(true, Pos, FString::Printf(TEXT("%s\n%s%s\n▼"),*ContactLabel(T), W ? TEXT("魚雷・ミサイルから ") : TEXT(""),
		bExact ? *RangeText(FVector::Dist2D(From, T->GetActorLocation()), true) : *PassiveRangeText(T)));
}

void ASubmarinePawn::SetUnderwaterLook(bool bOn)
{
	if (!WatchCam)
	{
		return;
	}
	UCameraComponent* Cam = WatchCam->GetCameraComponent();
	if (!GetUnderwaterMID())
	{
		return;
	}
	bool bHave = false;
	for (FWeightedBlendable& B : Cam->PostProcessSettings.WeightedBlendables.Array)
	{
		if (B.Object == UnderwaterMID)
		{
			B.Weight = bOn ? 1.f : 0.f;
			bHave = true;
		}
	}
	if (!bHave)
	{
		Cam->PostProcessSettings.AddBlendable(UnderwaterMID, bOn ? 1.f : 0.f);
	}
	SetUnderwaterExposure(Cam->PostProcessSettings, bOn, Cam->GetComponentLocation());
	if (bOn)
	{
		SetUnderwaterParams(Cam->GetComponentLocation());
	}
}

void ASubmarinePawn::OnTorpedo(const FInputActionValue&)
{
	FireFromTube(ESubWeapon::Torpedo);
}

void ASubmarinePawn::OnMine(const FInputActionValue&)
{
	FireFromTube(ESubWeapon::Mine);
}

void ASubmarinePawn::OnMissile(const FInputActionValue&)
{
	FireMissile(nullptr);
}

void ASubmarinePawn::FireMissile(const FVector* Aim)
{
	if (!bUnlimitedAmmo && MissilesLeft <= 0)
	{
		CrewSay(TEXT("水雷員"), TEXT("垂直発射筒は空です（港で補充）"));
		return;
	}
	if (!Aim && !Selected.IsValid())
	{
		CrewSay(TEXT("水雷員"), TEXT("ミサイルは目標か地点が要ります（Tab で選ぶ・声で「方位○○、距離○ km にミサイル」）"));
		return;
	}
	if (DepthM > 30.f)
	{
		CrewSay(TEXT("水雷員"), TEXT("垂直発射は浮上中か潜望鏡深度（30 m より浅い所）で（F で浅く）"));
		return;
	}
	const int32 K = bUnlimitedAmmo ? MissileShots % 12 : 12 - MissilesLeft;
	++MissileShots;
	RecentFireTimer = 25.f;
	if (!bUnlimitedAmmo)
	{
		--MissilesLeft;
	}
	HatchOpen[K] = 4.f;
	const FVector C(2800.f + 230.f * (K / 2), (K % 2) ? -120.f : 120.f, 545.f);
	const FVector At = Hull->GetComponentTransform().TransformPosition(C + FVector(0.f, 0.f, 300.f));
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ASubWeaponActor* W = GetWorld()->SpawnActor<ASubWeaponActor>(ASubWeaponActor::StaticClass(), At, FRotator(90.f, HeadingDeg, 0.f), SP))
	{
		if (Aim)
		{
			W->Launch(ESubWeapon::Missile, nullptr, FVector(*Aim - At));
			W->SetAimPoint(*Aim);
		}
		else
		{
			W->Launch(ESubWeapon::Missile, Selected.Get(), FVector(Selected->GetActorLocation() - At));
		}
		LastWeapon = W;
		if (bWeaponCam || WatchMeters() > 0.f)
		{
			// film mode: watch the launch from the boat for 2.5 s, then fly with the missile and cut to the target
			TWeakObjectPtr<AActor> Tgt = Aim ? nullptr : Selected.Get();
			TWeakObjectPtr<AActor> Wp = W;
			TWeakObjectPtr<ASubmarinePawn> Self(this);
			FTimerHandle H;
			GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([Self, Wp, Tgt]()
			{
				if (Self.IsValid() && Wp.IsValid())
				{
					Self->StartFollow(Wp.Get(), Tgt.Get());
				}
			}), 2.5f, false);
		}
	}
	if (Aim)
	{
		const FVector D = *Aim - GetActorLocation();
		CrewSay(TEXT("水雷員"), FString::Printf(TEXT("垂直発射 %d 番 ミサイル発射（方位 %03.0f・%.1f km の地点へ）"), K + 1,
			FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)) + 360.f, 360.f), D.Size2D() / 100000.f));
		return;
	}
	CrewSay(TEXT("水雷員"), FString::Printf(TEXT("垂直発射 %d 番 ミサイル発射（目標：%s）"), K + 1, *ContactLabel(Selected.Get())));
}

void ASubmarinePawn::OnDecoy(const FInputActionValue&)
{
	if (!bUnlimitedAmmo && DecoysLeft <= 0)
	{
		CrewSay(TEXT("水雷員"), TEXT("デコイは残っていません"));
		return;
	}
	if (!bUnlimitedAmmo)
	{
		--DecoysLeft;
	}
	const FVector Back = -FRotator(0.f, HeadingDeg, 0.f).Vector();
	const FVector At = Hull->GetComponentTransform().TransformPosition(FVector(-3800.f, 0.f, -200.f));
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ASubWeaponActor* W = GetWorld()->SpawnActor<ASubWeaponActor>(ASubWeaponActor::StaticClass(), At, Back.Rotation(), SP))
	{
		W->Launch(ESubWeapon::Decoy, nullptr, Back);
	}
	CrewSay(TEXT("水雷員"), TEXT("デコイ発射（60 秒）"));
}

void ASubmarinePawn::SendPing()
{
	// the bow sonar sends a pulse (heard as in the sonar room), the sea rings; each contact sends an echo back after
	// the round trip at the speed of sound in water (1500 m/s), weaker the farther it is (the four nearest)
	const FVector Bow(4500.f, 0.f, -150.f);
	SubWeapons::PlaySound(this, TEXT("SW_Sub_SonarPing"), Hull->GetComponentTransform().TransformPosition(Bow), 0.8f, nullptr, 400000.f, true);
	TArray<TPair<float, TWeakObjectPtr<AActor>>> Near;
	for (const TWeakObjectPtr<AActor>& C : Contacts)
	{
		if (C.IsValid())
		{
			Near.Emplace(FVector::Dist(C->GetActorLocation(), GetActorLocation()), C);
		}
	}
	Near.Sort([](const auto& A, const auto& B) { return A.Key < B.Key; });
	TWeakObjectPtr<ASubmarinePawn> Self(this);
	for (int32 I = 0; I < FMath::Min(Near.Num(), 4); ++I)
	{
		const float D = Near[I].Key;
		const float Delay = FMath::Min(2.f * D / 150000.f, 20.f);
		const float Vol = 0.12f + 0.6f * FMath::Square(FMath::Clamp(1.f - D / 3000000.f, 0.f, 1.f));
		const float Pitch = FMath::FRandRange(0.97f, 1.03f);   // Doppler of the target's motion
		FTimerHandle H;
		GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([Self, Bow, Vol, Pitch]()
		{
			if (ASubmarinePawn* P = Self.Get())
			{
				if (UAudioComponent* A = SubWeapons::PlaySound(P, TEXT("SW_Sub_SonarEcho"), P->Hull->GetComponentTransform().TransformPosition(Bow), Vol, nullptr, 400000.f, true))
				{
					A->SetPitchMultiplier(Pitch);
				}
			}
		}), Delay, false);
		UE_LOG(LogTemp, Log, TEXT("SubSound: echo from %s %.1f km in %.1f s"), *SubWeapons::TargetName(Near[I].Value.Get()), D / 100000.f, Delay);
	}
}

void ASubmarinePawn::OnNextTarget(const FInputActionValue&)
{
	if (Contacts.Num() == 0)
	{
		CrewSay(TEXT("ソナー員"), TEXT("探知している目標がありません"));
		return;
	}
	if (AActor* Next = NextContact())
	{
		Selected = Next;
	}
}

void ASubmarinePawn::OnPing(const FInputActionValue&)
{
	if (PingTimer <= 0.f)
	{
		NextPingT = 0.f;   // ping at once
	}
	PingTimer = 20.f;
	CrewSay(TEXT("ソナー員"), TEXT("アクティブ・ソナー発信（距離がわかる。相手にも聞こえる）"));
}

