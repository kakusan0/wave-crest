#include "ShipKeyGuideComponent.h"
#include "ShipWaveCamComponent.h"
#include "ShipDeckCamComponent.h"
#include "SubmarinePawn.h"
#include "JetPawn.h"
#include "JetShowcase.h"
#include "AssaultShip.h"
#include "ShipHarbourComponent.h"
#include "WorldMapWidget.h"
#include "VoyageSubsystem.h"
#include "CrewVoiceSubsystem.h"
#include "CrewMath.h"
#include "HAL/IConsoleManager.h"
#include "ShipVoyageComponent.h"
#include "ShipTrafficComponent.h"
#include "HarbourVarietyComponent.h"
#include "RadarWidget.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "WaterBodyActor.h"
#include "InputModifiers.h"
#include "InputActionValue.h"
#include "ShipWalkComponent.h"
#include "RoutePlanner.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/BorderSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "Engine/GameViewportClient.h"
#include "Slate/SGameLayerManager.h"

// ---------------------------------------------------------------------------------------------- widget

TSharedRef<SWidget> UKeyGuideWidget::RebuildWidget()
{
	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}
	if (!WidgetTree->RootWidget)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Root;
		UBorder* Back = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Back->SetBrushColor(FLinearColor(0.02f, 0.04f, 0.08f, 0.78f));
		Back->SetPadding(FMargin(14.f, 10.f));
		UCanvasPanelSlot* S = Root->AddChildToCanvas(Back);
		// top right, below the route lines; clear of the destination box at the bottom right
		S->SetAnchors(FAnchors(1.f, 0.f));
		S->SetAlignment(FVector2D(1.f, 0.f));
		S->SetPosition(FVector2D(-16.f, 150.f));
		S->SetAutoSize(true);
		UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Back->SetContent(Col);
		TitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		FSlateFontInfo F = TitleText->GetFont();
		F.Size = 15;
		TitleText->SetFont(F);
		TitleText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.85f, 0.45f)));
		Col->AddChildToVerticalBox(TitleText);
		List = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Col->AddChildToVerticalBox(List);
	}
	return Super::RebuildWidget();
}

void UKeyGuideWidget::Show(const FString& Title, const TArray<TPair<FString, TArray<FKeyGuideLine>>>& Groups)
{
	if (!List || !TitleText)
	{
		return;
	}
	TitleText->SetText(FText::FromString(Title));
	List->ClearChildren();
	for (const TPair<FString, TArray<FKeyGuideLine>>& G : Groups)
	{
		UTextBlock* Head = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		FSlateFontInfo HF = Head->GetFont();
		HF.Size = 11;
		Head->SetFont(HF);
		Head->SetText(FText::FromString(G.Key));
		Head->SetColorAndOpacity(FSlateColor(FLinearColor(0.55f, 0.75f, 1.f)));
		if (UVerticalBoxSlot* HS = List->AddChildToVerticalBox(Head))
		{
			HS->SetPadding(FMargin(0.f, 8.f, 0.f, 2.f));
		}
		for (const FKeyGuideLine& L : G.Value)
		{
			UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			// key caps, in a fixed-width column so the descriptions line up
			USizeBox* KeyCol = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			KeyCol->SetMinDesiredWidth(150.f);
			UHorizontalBox* Caps = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			KeyCol->SetContent(Caps);
			for (const FString& K : L.Keys)
			{
				UBorder* Cap = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
				Cap->SetBrushColor(FLinearColor(0.86f, 0.88f, 0.92f, 0.95f));
				Cap->SetPadding(FMargin(7.f, 1.f));
				UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
				FSlateFontInfo KF = T->GetFont();
				KF.Size = 12;
				KF.TypefaceFontName = TEXT("Bold");
				T->SetFont(KF);
				T->SetText(FText::FromString(K));
				T->SetColorAndOpacity(FSlateColor(FLinearColor(0.05f, 0.07f, 0.12f)));
				Cap->SetContent(T);
				if (UHorizontalBoxSlot* CS = Caps->AddChildToHorizontalBox(Cap))
				{
					CS->SetPadding(FMargin(0.f, 1.f, 4.f, 1.f));
					CS->SetVerticalAlignment(VAlign_Center);
				}
			}
			Row->AddChildToHorizontalBox(KeyCol);
			UTextBlock* D = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			FSlateFontInfo DF = D->GetFont();
			DF.Size = 12;
			D->SetFont(DF);
			D->SetText(FText::FromString(L.Text));
			D->SetColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.95f, 0.95f)));
			if (UHorizontalBoxSlot* DS = Row->AddChildToHorizontalBox(D))
			{
				DS->SetVerticalAlignment(VAlign_Center);
			}
			if (UVerticalBoxSlot* RS = List->AddChildToVerticalBox(Row))
			{
				RS->SetPadding(FMargin(0.f, 1.f));
			}
		}
	}
}

// ---------------------------------------------------------------------------------------------- component

namespace
{
	FKeyGuideLine K(const TArray<const TCHAR*>& Keys, const TCHAR* Text)
	{
		FKeyGuideLine L;
		for (const TCHAR* S : Keys)
		{
			L.Keys.Add(S);
		}
		L.Text = Text;
		return L;
	}
}

UShipKeyGuideComponent::UShipKeyGuideComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

float UShipKeyGuideComponent::Num(FName Prop, float Default) const
{
	const UObject* O = GetOwner();
	const FProperty* P = O ? O->GetClass()->FindPropertyByName(Prop) : nullptr;
	if (const FNumericProperty* N = CastField<FNumericProperty>(P))
	{
		const void* Ptr = N->ContainerPtrToValuePtr<void>(O);
		return N->IsFloatingPoint() ? float(N->GetFloatingPointPropertyValue(Ptr)) : float(N->GetSignedIntPropertyValue(Ptr));
	}
	if (const FBoolProperty* B = CastField<FBoolProperty>(P))
	{
		return B->GetPropertyValue_InContainer(O) ? 1.f : 0.f;
	}
	return Default;
}

void UShipKeyGuideComponent::BeginPlay()
{
	Super::BeginPlay();
	if (!GetWorld() || !GetWorld()->IsGameWorld())
	{
		return;
	}
	bOpen = bOpenAtStart;
	AttachShipDetail();
	GetWorld()->GetTimerManager().SetTimer(InputTimer, this, &UShipKeyGuideComponent::SetupInput, 0.5f, true);
	// development: -SubStart takes the submarine a few seconds after the start (tests of the submarine voyage)
	if (FParse::Param(FCommandLine::Get(), TEXT("SubStart")))
	{
		FTimerHandle H;
		GetWorld()->GetTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			if (!Submarine)
			{
				ToggleVessel();
			}
		}), 4.f, false);
	}
}

void UShipKeyGuideComponent::AttachShipDetail()
{
	// fine exterior detail (balconies, window piers, railings, sunloungers, antennas: build_ship_detail.py), a separate
	// mesh with no collision on the rolling ship body, so the ship's walkable collision stays as it is
	AActor* Ship = GetOwner();
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/CruiseShip/Meshes/SM_CruiseShip_Detail.SM_CruiseShip_Detail"));
	USceneComponent* Body = nullptr;
	TArray<USceneComponent*> Comps;
	Ship->GetComponents(Comps);
	for (USceneComponent* C : Comps)
	{
		if (C->GetFName() == FName(TEXT("ShipBody")))
		{
			Body = C;
			break;
		}
	}
	if (!Mesh || !Body)
	{
		return;
	}
	UStaticMeshComponent* D = NewObject<UStaticMeshComponent>(Ship, TEXT("ShipDetail"));
	D->SetStaticMesh(Mesh);
	D->SetMobility(EComponentMobility::Movable);
	D->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	D->SetupAttachment(Body);
	D->RegisterComponent();
	D->SetRelativeTransform(FTransform::Identity);
}

void UShipKeyGuideComponent::SetupInput()
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	UEnhancedInputComponent* EI = PC ? Cast<UEnhancedInputComponent>(PC->InputComponent) : nullptr;
	UEnhancedInputLocalPlayerSubsystem* Sub = PC ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()) : nullptr;
	if (!EI || !Sub)
	{
		return;
	}
	ToggleAction = NewObject<UInputAction>(this, TEXT("IA_KeyGuide"));
	ToggleAction->ValueType = EInputActionValueType::Boolean;
	ToggleAction->bConsumeInput = false;
	Mapping = NewObject<UInputMappingContext>(this, TEXT("IMC_KeyGuide"));
	// F1 (guide) and F2 (cruise ship <-> submarine) stay on whichever vessel the player commands
	VesselMapping = NewObject<UInputMappingContext>(this, TEXT("IMC_Vessel"));
	VesselMapping->MapKey(ToggleAction, EKeys::F1);
	VesselAction = NewObject<UInputAction>(this, TEXT("IA_Vessel"));
	VesselAction->ValueType = EInputActionValueType::Boolean;
	VesselAction->bConsumeInput = false;
	VesselMapping->MapKey(VesselAction, EKeys::F2);
	JetAction = NewObject<UInputAction>(this, TEXT("IA_Jet"));
	JetAction->ValueType = EInputActionValueType::Boolean;
	VesselMapping->MapKey(JetAction, EKeys::F4);
	SubMapAction = NewObject<UInputAction>(this, TEXT("IA_SubWorldMap"));
	SubMapAction->ValueType = EInputActionValueType::Boolean;
	SubMapAction->bConsumeInput = false;
	VesselMapping->MapKey(SubMapAction, EKeys::O);
	SubWeatherAction = NewObject<UInputAction>(this, TEXT("IA_SubWeather"));
	SubWeatherAction->ValueType = EInputActionValueType::Boolean;
	SubWeatherAction->bConsumeInput = false;
	VesselMapping->MapKey(SubWeatherAction, EKeys::Y);
	SubTimeAction = NewObject<UInputAction>(this, TEXT("IA_SubTime"));
	SubTimeAction->ValueType = EInputActionValueType::Boolean;
	SubTimeAction->bConsumeInput = false;
	VesselMapping->MapKey(SubTimeAction, EKeys::T);
	FilmAction = NewObject<UInputAction>(this, TEXT("IA_Filming"));
	FilmAction->ValueType = EInputActionValueType::Boolean;
	FilmAction->bConsumeInput = false;
	VesselMapping->MapKey(FilmAction, EKeys::F3);
	// Y under way: the ship Blueprint only lets the weather be chosen in port; at sea we change it here, blending slowly
	WeatherAction = NewObject<UInputAction>(this, TEXT("IA_SeaWeather"));
	WeatherAction->ValueType = EInputActionValueType::Boolean;
	WeatherAction->bConsumeInput = false;
	Mapping->MapKey(WeatherAction, EKeys::Y);
	// B: wave-level camera (its component is added here so the ship Blueprint needs no change)
	WaveCam = GetOwner()->FindComponentByClass<UShipWaveCamComponent>();
	if (!WaveCam)
	{
		WaveCam = NewObject<UShipWaveCamComponent>(GetOwner(), TEXT("WaveCam"));
		WaveCam->RegisterComponent();
	}
	WaveCamAction = NewObject<UInputAction>(this, TEXT("IA_WaveCam"));
	WaveCamAction->ValueType = EInputActionValueType::Boolean;
	WaveCamAction->bConsumeInput = false;
	Mapping->MapKey(WaveCamAction, EKeys::B);
	// L: deck-top free-look camera (mouse turns it 360 degrees, wheel zooms)
	DeckCam = GetOwner()->FindComponentByClass<UShipDeckCamComponent>();
	if (!DeckCam)
	{
		DeckCam = NewObject<UShipDeckCamComponent>(GetOwner(), TEXT("DeckCam"));
		DeckCam->RegisterComponent();
	}
	DeckCamAction = NewObject<UInputAction>(this, TEXT("IA_DeckCam"));
	DeckCamAction->ValueType = EInputActionValueType::Boolean;
	DeckCamAction->bConsumeInput = false;
	Mapping->MapKey(DeckCamAction, EKeys::L);
	DeckLookAction = NewObject<UInputAction>(this, TEXT("IA_DeckLook"));
	DeckLookAction->ValueType = EInputActionValueType::Axis2D;
	DeckLookAction->bConsumeInput = false;
	Mapping->MapKey(DeckLookAction, EKeys::Mouse2D);
	DeckZoomAction = NewObject<UInputAction>(this, TEXT("IA_DeckZoom"));
	DeckZoomAction->ValueType = EInputActionValueType::Axis1D;
	DeckZoomAction->bConsumeInput = false;
	Mapping->MapKey(DeckZoomAction, EKeys::MouseWheelAxis);
	// wheel press (middle mouse button) held: orbit round the ship with the mouse; released: back to the ship's camera
	OrbitAction = NewObject<UInputAction>(this, TEXT("IA_ShipOrbit"));
	OrbitAction->ValueType = EInputActionValueType::Boolean;
	OrbitAction->bConsumeInput = false;
	Mapping->MapKey(OrbitAction, EKeys::MiddleMouseButton);
	// H: tugs; Left/Right: sideways (bow + stern thrusters). Component added here so the Blueprint needs no change.
	Harbour = GetOwner()->FindComponentByClass<UShipHarbourComponent>();
	if (!Harbour)
	{
		Harbour = NewObject<UShipHarbourComponent>(GetOwner(), TEXT("Harbour"));
		Harbour->RegisterComponent();
	}
	TugAction = NewObject<UInputAction>(this, TEXT("IA_Tugs"));
	TugAction->ValueType = EInputActionValueType::Boolean;
	TugAction->bConsumeInput = false;
	Mapping->MapKey(TugAction, EKeys::H);
	CrabAction = NewObject<UInputAction>(this, TEXT("IA_Crab"));
	CrabAction->ValueType = EInputActionValueType::Axis1D;
	CrabAction->bConsumeInput = false;
	Mapping->MapKey(CrabAction, EKeys::Right);
	FEnhancedActionKeyMapping& LeftMap = Mapping->MapKey(CrabAction, EKeys::Left);
	LeftMap.Modifiers.Add(NewObject<UInputModifierNegate>(Mapping));
	// Phase 16e: the link between the 3D ship and the real voyage
	if (!GetOwner()->FindComponentByClass<UShipVoyageComponent>())
	{
		UShipVoyageComponent* VC = NewObject<UShipVoyageComponent>(GetOwner(), TEXT("Voyage"));
		VC->RegisterComponent();
	}
	// Phase 17: open-sea 3D AI traffic pool (no Blueprint edits required)
	if (!GetOwner()->FindComponentByClass<UShipTrafficComponent>())
	{
		UShipTrafficComponent* TC = NewObject<UShipTrafficComponent>(GetOwner(), TEXT("Traffic"));
		TC->RegisterComponent();
	}
	// Phase 18: runtime harbour style variety inside L_Harbor (no Blueprint edits required)
	if (!GetOwner()->FindComponentByClass<UHarbourVarietyComponent>())
	{
		UHarbourVarietyComponent* HV = NewObject<UHarbourVarietyComponent>(GetOwner(), TEXT("HarbourVariety"));
		HV->RegisterComponent();
	}
	WorldMapAction = NewObject<UInputAction>(this, TEXT("IA_WorldMap"));
	WorldMapAction->ValueType = EInputActionValueType::Boolean;
	WorldMapAction->bConsumeInput = false;
	Mapping->MapKey(WorldMapAction, EKeys::O);
	RadarAction = NewObject<UInputAction>(this, TEXT("IA_Radar"));
	RadarAction->ValueType = EInputActionValueType::Boolean;
	RadarAction->bConsumeInput = false;
	Mapping->MapKey(RadarAction, EKeys::Tab);
	VoicePortAction = NewObject<UInputAction>(this, TEXT("IA_ShipVoicePort"));
	VoicePortAction->ValueType = EInputActionValueType::Boolean;
	VoicePortAction->bConsumeInput = false;
	Mapping->MapKey(VoicePortAction, EKeys::Q);
	Sub->AddMappingContext(Mapping, 210);
	Sub->AddMappingContext(VesselMapping, 220);
	EI->BindAction(VesselAction, ETriggerEvent::Started, this, &UShipKeyGuideComponent::ToggleVessel);
	EI->BindAction(JetAction, ETriggerEvent::Started, this, &UShipKeyGuideComponent::ToggleJet);
	EI->BindAction(SubMapAction, ETriggerEvent::Started, this, &UShipKeyGuideComponent::SubWorldMap);
	EI->BindAction(SubWeatherAction, ETriggerEvent::Started, this, &UShipKeyGuideComponent::SubWeather);
	EI->BindAction(SubTimeAction, ETriggerEvent::Started, this, &UShipKeyGuideComponent::SubTime);
	EI->BindAction(FilmAction, ETriggerEvent::Started, this, &UShipKeyGuideComponent::ToggleFilming);
	EI->BindAction(TugAction, ETriggerEvent::Started, Harbour.Get(), &UShipHarbourComponent::ToggleTugs);
	EI->BindAction(CrabAction, ETriggerEvent::Triggered, this, &UShipKeyGuideComponent::OnCrab);
	EI->BindAction(CrabAction, ETriggerEvent::Completed, this, &UShipKeyGuideComponent::OnCrabEnd);
	EI->BindAction(WaveCamAction, ETriggerEvent::Started, WaveCam.Get(), &UShipWaveCamComponent::Cycle);
	EI->BindAction(DeckCamAction, ETriggerEvent::Started, DeckCam.Get(), &UShipDeckCamComponent::Toggle);
	EI->BindAction(DeckLookAction, ETriggerEvent::Triggered, DeckCam.Get(), &UShipDeckCamComponent::OnLook);
	EI->BindAction(DeckZoomAction, ETriggerEvent::Triggered, DeckCam.Get(), &UShipDeckCamComponent::OnZoom);
	EI->BindAction(OrbitAction, ETriggerEvent::Started, DeckCam.Get(), &UShipDeckCamComponent::OnOrbitStart);
	EI->BindAction(OrbitAction, ETriggerEvent::Completed, DeckCam.Get(), &UShipDeckCamComponent::OnOrbitEnd);
	EI->BindAction(ToggleAction, ETriggerEvent::Started, this, &UShipKeyGuideComponent::ToggleGuide);
	EI->BindAction(WeatherAction, ETriggerEvent::Started, this, &UShipKeyGuideComponent::CycleWeatherAtSea);
	EI->BindAction(WorldMapAction, ETriggerEvent::Started, this, &UShipKeyGuideComponent::ToggleWorldMap);
	EI->BindAction(RadarAction, ETriggerEvent::Started, this, &UShipKeyGuideComponent::ToggleRadar);
	EI->BindAction(VoicePortAction, ETriggerEvent::Started, this, &UShipKeyGuideComponent::OnVoicePortTalk);
	EI->BindAction(VoicePortAction, ETriggerEvent::Completed, this, &UShipKeyGuideComponent::OnVoicePortTalk);
	GetWorld()->GetTimerManager().ClearTimer(InputTimer);

	Radar = CreateWidget<URadarWidget>(PC, URadarWidget::StaticClass());
	if (Radar)
	{
		Radar->SetVoyage(GetOwner()->FindComponentByClass<UShipVoyageComponent>());
		Radar->AddToViewport(36);
	}
	Panel = CreateWidget<UKeyGuideWidget>(PC, UKeyGuideWidget::StaticClass());
	if (Panel)
	{
		Panel->AddToViewport(40);
	}
	Context.Reset();
	Refresh();
}

void UShipKeyGuideComponent::OnCrab(const FInputActionValue& V)
{
	if (Harbour)
	{
		Harbour->SetCrabInput(V.Get<float>());
	}
}

void UShipKeyGuideComponent::OnCrabEnd(const FInputActionValue& V)
{
	if (Harbour)
	{
		Harbour->SetCrabInput(0.f);
	}
}

void UShipKeyGuideComponent::ToggleWorldMap()
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!PC)
	{
		return;
	}
	if (WorldMap)
	{
		// the widget closes itself with O / Esc (it has the keyboard while open); this path is for the input action
		WorldMap->RemoveFromParent();
		WorldMap = nullptr;
		PC->SetInputMode(FInputModeGameOnly());
		PC->SetShowMouseCursor(false);
		return;
	}
	const FString C = CurrentContext();
	if (C == TEXT("walk") || C == TEXT("workshop") || C == TEXT("chart"))
	{
		return;
	}
	WorldMap = CreateWidget<UWorldMapWidget>(PC, UWorldMapWidget::StaticClass());
	if (!WorldMap)
	{
		return;
	}
	WorldMap->OnClose.BindUObject(this, &UShipKeyGuideComponent::ToggleWorldMap);
	WorldMap->AddToViewport(60);
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(WorldMap->TakeWidget());
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PC->SetInputMode(Mode);
	PC->SetShowMouseCursor(true);
	if (const UVoyageSubsystem* V = UVoyageSubsystem::Get(this); V && V->State == EVoyageState::None)
	{
		WorldMap->FocusOn(140.0, 30.0, 1.f);
	}
	// Phase 20h: the submarine's map (naval ports, the home port, voyages start where the boat lies)
	WorldMap->SetSubMode(Submarine != nullptr);
}

void UShipKeyGuideComponent::CallShipFunction(const TCHAR* Name)
{
	AActor* Ship = GetOwner();
	UFunction* F = Ship ? Ship->FindFunction(Name) : nullptr;
	if (!F)
	{
		UE_LOG(LogTemp, Warning, TEXT("KeyGuide: the ship has no %s"), Name);
		return;
	}
	TArray<uint8> Parms;
	Parms.SetNumZeroed(FMath::Max<int32>(F->ParmsSize, 1));
	Ship->ProcessEvent(F, Parms.GetData());
	UE_LOG(LogTemp, Log, TEXT("KeyGuide: %s (submarine)"), Name);
}

void UShipKeyGuideComponent::SubWeather()
{
	if (Jet || CurrentContext() == TEXT("sub"))
	{
		CallShipFunction(TEXT("CycleWeather"));   // on the ship the Blueprint's own Y does it
	}
}

void UShipKeyGuideComponent::ToggleFilming()
{
	// the whole widget layer over the game's picture (key guide, HUDs, radar, crew log, walk hints): the scene stays
	UGameViewportClient* VC = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
	const TSharedPtr<IGameLayerManager> Layers = VC ? VC->GetGameLayerManager() : nullptr;
	if (!Layers.IsValid())
	{
		return;
	}
	static EVisibility PrevVis = EVisibility::Visible;
	const TSharedPtr<SGameLayerManager> L = StaticCastSharedPtr<SGameLayerManager>(Layers);
	bFilming = !bFilming;
	if (bFilming)
	{
		PrevVis = L->GetVisibility();
	}
	L->SetVisibility(bFilming ? EVisibility::Hidden : PrevVis);
	UE_LOG(LogTemp, Log, TEXT("Filming: on-screen guides %s"), bFilming ? TEXT("hidden") : TEXT("shown"));
}

void UShipKeyGuideComponent::SubTime()
{
	if (Jet || CurrentContext() == TEXT("sub"))
	{
		CallShipFunction(TEXT("CycleTimeOfDay"));
	}
}

void UShipKeyGuideComponent::SubWorldMap()
{
	if (Submarine || WorldMap)
	{
		ToggleWorldMap();
	}
}

void UShipKeyGuideComponent::ToggleRadar()
{
	if (Radar)
	{
		Radar->Toggle();
	}
}

void UShipKeyGuideComponent::CycleWeatherAtSea()
{
	AActor* Ship = GetOwner();
	if (!Ship || CurrentContext() != TEXT("voyage"))
	{
		return; // in port the Blueprint's own Y handles it; never while walking, in the chart or the engine room
	}
	const FObjectPropertyBase* WxP = CastField<FObjectPropertyBase>(Ship->GetClass()->FindPropertyByName(TEXT("Wx")));
	UObject* Wx = WxP ? WxP->GetObjectPropertyValue_InContainer(Ship) : nullptr;
	UFunction* Choose = Wx ? Wx->FindFunction(TEXT("ChoosePlan")) : nullptr;
	FNumericProperty* PlanP = CastField<FNumericProperty>(Ship->GetClass()->FindPropertyByName(TEXT("WPlan")));
	if (!Choose || !PlanP)
	{
		return;
	}
	// cycle the six fixed weathers (the "changing weather" plan is a departure forecast, not offered at sea)
	void* PlanPtr = PlanP->ContainerPtrToValuePtr<void>(Ship);
	const int32 Next = (int32(PlanP->GetSignedIntPropertyValue(PlanPtr)) + 1) % 6;
	PlanP->SetIntPropertyValue(PlanPtr, int64(Next));
	struct { int32 P; } Params{ Next };
	Wx->ProcessEvent(Choose, &Params);
	// ChoosePlan uses the quick port blend; at sea the change takes BlendTime (about 40 s), as in Phase 8
	FNumericProperty* Speed = CastField<FNumericProperty>(Wx->GetClass()->FindPropertyByName(TEXT("BlendSpeed")));
	const FNumericProperty* Time = CastField<FNumericProperty>(Wx->GetClass()->FindPropertyByName(TEXT("BlendTime")));
	if (Speed && Time)
	{
		const double Bt = FMath::Max(Time->GetFloatingPointPropertyValue(Time->ContainerPtrToValuePtr<void>(Wx)), 1.0);
		Speed->SetFloatingPointPropertyValue(Speed->ContainerPtrToValuePtr<void>(Wx), 3.0 / Bt);
	}
}

void UShipKeyGuideComponent::ToggleGuide()
{
	bOpen = !bOpen;
	Context.Reset();
	Refresh();
}

FString UShipKeyGuideComponent::CurrentContext() const
{
	if (Jet) return TEXT("jet");
	const AActor* Ship = GetOwner();
	if (Submarine)
	{
		return TEXT("sub");
	}
	if (const UShipWalkComponent* W = Ship ? Ship->FindComponentByClass<UShipWalkComponent>() : nullptr)
	{
		if (W->bWalking)
		{
			return TEXT("walk");
		}
	}
	if (Num(TEXT("InWorkshop"), 0.f) > 0.5f)
	{
		return TEXT("workshop");
	}
	for (TActorIterator<ARoutePlanner> It(GetWorld()); It; ++It)
	{
		if (It->bOpen)
		{
			return TEXT("chart");
		}
	}
	const int32 M = FMath::RoundToInt(Num(TEXT("MissionState"), 0.f));
	return M == 0 ? TEXT("port") : (M == 1 ? TEXT("voyage") : TEXT("docked"));
}

void UShipKeyGuideComponent::Refresh()
{
	if (!Panel)
	{
		return;
	}
	if (!bOpen)
	{
		// closed: only a small reminder of how to open it
		Panel->Show(Jet ? Jet->Status() : FString(TEXT("F1：操作ガイド")), {});
		Context = TEXT("closed");
		return;
	}
	const FString Base = CurrentContext();
	const bool bDeck = DeckCam && DeckCam->IsOn() && (Base == TEXT("port") || Base == TEXT("voyage") || Base == TEXT("docked"));
	const FString C = Base;
	if ((bDeck ? Base + TEXT("/deck") : Base) == Context)
	{
		return;
	}
	Context = bDeck ? Base + TEXT("/deck") : Base;
	using FGroup = TPair<FString, TArray<FKeyGuideLine>>;
	TArray<FGroup> G;
	auto AddG = [&G](const TCHAR* Head, const TArray<FKeyGuideLine>& Lines) { G.Add(FGroup(FString(Head), Lines)); };
	const TArray<FKeyGuideLine> Steer = {
		K({TEXT("W"), TEXT("S")}, TEXT("テレグラフ（速さの号令）")),
		K({TEXT("A"), TEXT("D")}, TEXT("舵（取舵／面舵）")),
		K({TEXT("X")}, TEXT("舵中央")),
		K({TEXT("Q"), TEXT("E")}, TEXT("バウスラスター（4 kn 以下）")),
		K({TEXT("G")}, TEXT("2軸モード（I／K で右舷）")),
	};
	const TArray<FKeyGuideLine> Views = {
		K({TEXT("C")}, TEXT("カメラ切り替え")),
		K({TEXT("B")}, TEXT("波面カメラ（海面すれすれ・3種類→戻る）")),
		K({TEXT("L")}, TEXT("船上カメラ（マウスで 360° 見回す）")),
		K({TEXT("ホイール押し")}, TEXT("押したままマウスで船のまわりを 360° 見回す（離すと戻る）")),
		K({TEXT("H")}, TEXT("タグボートを呼ぶ／離す")),
		K({TEXT("T")}, TEXT("時刻（夕方・夜・昼）")),
		K({TEXT("N")}, TEXT("航路ガイドの表示")),
		K({TEXT("M")}, TEXT("電子海図（航路計画）")),
		K({TEXT("O")}, TEXT("世界の航海（世界地図）")),
		K({TEXT("Q")}, TEXT("マイクで地名を伝える（世界地図を開かずに航路設定。例：釜山へ・ホノルルに向かえ）")),
		K({TEXT("Tab")}, TEXT("PPI レーダー表示の切替")),
		K({TEXT("V")}, TEXT("船内を歩く")),
	};
	const FKeyGuideLine Crab = K({TEXT("←"), TEXT("→")}, TEXT("真横に動く（4 kn 以下）"));
	const FKeyGuideLine SeaWeather = K({TEXT("Y")}, TEXT("天候を切り替える（約40秒で変わる）"));
	const TArray<FKeyGuideLine> Auto = {
		K({TEXT("1"), TEXT("2")}, TEXT("針路保持／速度保持")),
		K({TEXT("3"), TEXT("4")}, TEXT("航路追従／自動着岸")),
		K({TEXT("0")}, TEXT("自動操船をすべて解除")),
		K({TEXT("9")}, TEXT("早送り（×1〜×8）")),
	};
	FString Title = TEXT("操作ガイド（F1 で閉じる）");
	if (C == TEXT("jet"))
	{
		AddG(TEXT("F-35B"), {
			K({TEXT("W"), TEXT("S")}, TEXT("速度設定／巡航時は出力")),
			K({TEXT("↓"), TEXT("↑")}, TEXT("上昇／下降")),
			K({TEXT("←"), TEXT("→")}, TEXT("横移動／旋回")),
			K({TEXT("A"), TEXT("D")}, TEXT("向きを変える")),
			K({TEXT("V")}, TEXT("STOVL／巡航")), K({TEXT("G")}, TEXT("脚")),
			K({TEXT("B")}, TEXT("減速・ブレーキ")), K({TEXT("C")}, TEXT("視点切替")),
			K({TEXT("H")}, TEXT("操縦席のヘルメット表示")),
			K({TEXT("K")}, TEXT("甲板でリング演習を開始／終了")),
			K({TEXT("F4")}, TEXT("甲板で停止後または飛行終了後に客船へ")),
		});
	}
	else if (C == TEXT("sub"))
	{
		AddG(TEXT("潜水艦 SSN-01「アビス」（架空）"), {
			K({TEXT("W"), TEXT("S")}, TEXT("号令（後進全速〜前進全速の 7 段）")),
			K({TEXT("A"), TEXT("D")}, TEXT("舵（押している間だけ動く）")),
			K({TEXT("X")}, TEXT("舵中央")),
			K({TEXT("R"), TEXT("F")}, TEXT("深く／浅く（浮上・潜望鏡 18 m・40・80・150・250・350・490 m。試験深度 490 m・圧壊深度 730 m）")),
			K({TEXT("Z")}, TEXT("緊急浮上（メインタンク全ブロー）")),
			K({TEXT("C")}, TEXT("カメラ（追従・セイルの上。潜望鏡深度では潜望鏡）")),
			K({TEXT("マウス")}, TEXT("見回す（セイルの上のとき）")),
			K({TEXT("ホイール押し")}, TEXT("押したままマウスで艦のまわりを 360° 見回す（離すと戻る）")),
			K({TEXT("O")}, TEXT("世界地図（航海を決める・再開・早送り。燃料なし・報酬なし）")),
			K({TEXT("9")}, TEXT("早送り（×1〜×8。敵魚雷・護衛艦の捜索中は等速）")),
			K({TEXT("F2")}, TEXT("客船に戻る（港にいるときだけ）")),
			K({TEXT("F3")}, TEXT("撮影用：画面の表示を全部消す／戻す（3D のガイドラインは N）")),
			K({TEXT("Y")}, TEXT("天候（快晴・曇り・雨・霧・嵐・雪・変わる天気）")),
			K({TEXT("T")}, TEXT("時刻（夕方・夜・昼）")),
		});
		AddG(TEXT("武装・ソナー（架空）"), {
			K({TEXT("1")}, TEXT("魚雷（選んだ目標を追う）")),
			K({TEXT("2")}, TEXT("垂直発射の巡航ミサイル")),
			K({TEXT("3")}, TEXT("デコイ")),
			K({TEXT("4")}, TEXT("機雷（20 秒後に作動）")),
			K({TEXT("Tab")}, TEXT("目標を選ぶ")),
			K({TEXT("P")}, TEXT("アクティブ・ソナー（距離）")),
			K({TEXT("L")}, TEXT("聴音（ヘッドホンで選んだ目標の音・海・自艦を聞く。識別が速い）")),
			K({TEXT("G")}, TEXT("武装カメラ（魚雷は発射管の扉から水中を並走、目標の近くで水上へ）")),
			K({TEXT("N")}, TEXT("ガイドライン・目標の印・距離の表示（撮影のときは消す）")),
		});
		AddG(TEXT("乗員（AI）"), {
			K({TEXT("Q")}, TEXT("押している間、マイクで号令（離すと乗員に伝わる。例：面舵、針路 090、前進全速、S3 に魚雷、横浜に向かえ）")),
			K({TEXT("K")}, TEXT("艦長モード（AI の艦長が指揮：哨戒・追尾・回避）⇔ 副長モード。号令で「哨戒」「S3 を追尾」「回避」「帰港」も任せられる")),
		});
	}
	else if (C == TEXT("walk"))
	{
		AddG(TEXT("船内を歩く"), {
			K({TEXT("W"), TEXT("A"), TEXT("S"), TEXT("D")}, TEXT("歩く")),
			K({TEXT("Shift")}, TEXT("走る")),
			K({TEXT("マウス")}, TEXT("見回す")),
			K({TEXT("Space")}, TEXT("ジャンプ")),
			K({TEXT("E")}, TEXT("ドア（行き先は画面下）")),
			K({TEXT("V")}, TEXT("操船に戻る")),
		});
	}
	else if (C == TEXT("workshop"))
	{
		AddG(TEXT("機関室"), {
			K({TEXT("↑"), TEXT("↓")}, TEXT("スロットを選ぶ")),
			K({TEXT("←"), TEXT("→")}, TEXT("部品を選ぶ")),
			K({TEXT("B")}, TEXT("購入して装着")),
			K({TEXT("F")}, TEXT("機関室を出る")),
		});
	}
	else if (C == TEXT("chart"))
	{
		AddG(TEXT("電子海図"), {
			K({TEXT("左クリック")}, TEXT("変針点を足す／ドラッグで動かす")),
			K({TEXT("右クリック")}, TEXT("変針点を消す")),
			K({TEXT("ホイール")}, TEXT("拡大・縮小")),
			K({TEXT("↑"), TEXT("↓"), TEXT("←"), TEXT("→")}, TEXT("海図を動かす")),
			K({TEXT("["), TEXT("]")}, TEXT("選んだ点の予定速度")),
			K({TEXT(","), TEXT(".")}, TEXT("選んだ点の旋回半径")),
			K({TEXT("U")}, TEXT("自動提案")),
			K({TEXT("V")}, TEXT("ハーバーラン／自由航海（出港前）")),
			K({TEXT("Z"), TEXT("O"), TEXT("L")}, TEXT("保存先／保存／読み込み")),
			K({TEXT("J")}, TEXT("今の位置から引き直す")),
			K({TEXT("M")}, TEXT("海図を閉じる")),
		});
	}
	else
	{
		if (bDeck)
		{
			AddG(TEXT("船上カメラ"), {
				K({TEXT("マウス")}, TEXT("見回す（360°）")),
				K({TEXT("ホイール")}, TEXT("ズーム")),
				K({TEXT("L")}, TEXT("元のカメラに戻る")),
			});
		}
		if (C == TEXT("port"))
		{
			AddG(TEXT("出港前"), {
				K({TEXT("Space")}, TEXT("出港")),
				K({TEXT("F")}, TEXT("機関室（部品の組み替え）")),
				K({TEXT("Y")}, TEXT("天候を選ぶ")),
				K({TEXT("R")}, TEXT("操船モード（リアルさ）")),
				K({TEXT("P")}, TEXT("自動操船のアシスト段階")),
				K({TEXT("F2")}, TEXT("潜水艦に乗り換える")),
				K({TEXT("F3")}, TEXT("撮影用：画面の表示を全部消す／戻す")),
			});
		}
		else if (C == TEXT("docked"))
		{
			AddG(TEXT("着岸しました"), {
				K({TEXT("Space")}, TEXT("最初からやり直す")),
				K({TEXT("F")}, TEXT("機関室（報酬で部品を買う）")),
			});
		}
		TArray<FKeyGuideLine> SteerPlus = Steer;
		if (C != TEXT("docked")) SteerPlus.Add(K({TEXT("F4")}, TEXT("F-35B に乗り換える")));
		if (C == TEXT("voyage"))
		{
			SteerPlus.Add(Crab);
		}
		AddG(TEXT("操船"), SteerPlus);
		AddG(TEXT("自動操船"), Auto);
		TArray<FKeyGuideLine> More = Views;
		if (C == TEXT("voyage"))
		{
			More.Add(SeaWeather);
		}
		AddG(TEXT("表示・そのほか"), More);
	}
	Panel->Show(Title, G);
}

void UShipKeyGuideComponent::HideHudKeyLine()
{
	// the HUD's single line of key names at the top of the screen (the guide replaces it)
	AActor* Ship = GetOwner();
	const FObjectPropertyBase* P = Ship ? CastField<FObjectPropertyBase>(Ship->GetClass()->FindPropertyByName(TEXT("HUD"))) : nullptr;
	UUserWidget* Hud = P ? Cast<UUserWidget>(P->GetObjectPropertyValue_InContainer(Ship)) : nullptr;
	if (!Hud || !Hud->WidgetTree)
	{
		return;
	}
	Hud->WidgetTree->ForEachWidget([this](UWidget* Wd)
	{
		if (UTextBlock* T = Cast<UTextBlock>(Wd))
		{
			if (T->GetText().ToString().Contains(TEXT("W/S TELEGRAPH")))
			{
				T->SetVisibility(ESlateVisibility::Collapsed);
				bHudLineHidden = true;
			}
		}
	});
}

void UShipKeyGuideComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (bTestToggle)
	{
		bTestToggle = false;
		ToggleGuide();
	}
	CheckTimer -= DeltaTime;
	if (CheckTimer > 0.f || !Panel)
	{
		return;
	}
	CheckTimer = 0.2f;
	if (bHideHudKeyLine && !bHudLineHidden)
	{
		HideHudKeyLine();
	}
	if (bOpen || Jet)
	{
		Refresh();
	}
}

void UShipKeyGuideComponent::SetShipHudVisible(bool bVisible)
{
	AActor* Ship = GetOwner();
	const FObjectPropertyBase* P = Ship ? CastField<FObjectPropertyBase>(Ship->GetClass()->FindPropertyByName(TEXT("HUD"))) : nullptr;
	if (UUserWidget* Hud = P ? Cast<UUserWidget>(P->GetObjectPropertyValue_InContainer(Ship)) : nullptr)
	{
		Hud->SetVisibility(bVisible ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (Radar)
	{
		Radar->SetVisibility(bVisible ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void UShipKeyGuideComponent::ToggleJet()
{
	APawn* Ship = Cast<APawn>(GetOwner());
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!Ship || !PC || !PC->GetLocalPlayer() || WorldMap || Submarine) return;
	auto* Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer());
	if (!Sub) return;
	auto* ShipMapping = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/CruiseShip/Input/IMC_Ship.IMC_Ship"));
	if (Jet)
	{
		if (!Jet->CanLeave()) return;
		PC->Possess(Ship);
		Jet->Destroy();
		Jet = nullptr;
		if (ShipMapping && !Sub->HasMappingContext(ShipMapping)) Sub->AddMappingContext(ShipMapping, 0);
		if (!Sub->HasMappingContext(Mapping)) Sub->AddMappingContext(Mapping, 210);
		SetShipHudVisible(true);
		UE_LOG(LogTemp, Log, TEXT("JetPawn: returned to ship"));
	}
	else
	{
		const FString C = CurrentContext();
		if (PC->GetPawn() != Ship || (C != TEXT("port") && C != TEXT("voyage"))) return;
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FTransform Spawn = AJetShowcaseActor::FindDeckSpawn(GetWorld(), Ship);
		auto* Carrier = GetWorld()->SpawnActor<AAssaultShipActor>(AAssaultShipActor::StaticClass(),Spawn,SP);
		if (!Carrier) return;
		auto* VC = Ship->FindComponentByClass<UShipVoyageComponent>();
		if (VC && VC->Stage == EVoyageStage::OpenSea) Carrier->SpeedMs = 7.7f;
		Jet = GetWorld()->SpawnActor<AJetPawn>(AJetPawn::StaticClass(),Spawn,SP);
		if (!Jet) { Carrier->Destroy(); return; }
		if (ShipMapping) Sub->RemoveMappingContext(ShipMapping);
		Sub->RemoveMappingContext(Mapping);
		SetShipHudVisible(false);
		PC->Possess(Jet);
		Jet->StartOnDeck(Carrier);
	}
	Context.Reset();
	Refresh();
}

void UShipKeyGuideComponent::ToggleVessel()
{
	if (Jet) return;
	APawn* Ship = Cast<APawn>(GetOwner());
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	UEnhancedInputLocalPlayerSubsystem* Sub = PC ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()) : nullptr;
	if (!Ship || !PC || !Sub)
	{
		return;
	}
	UInputMappingContext* ShipMapping = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/CruiseShip/Input/IMC_Ship.IMC_Ship"));
	UShipVoyageComponent* VC = Ship->FindComponentByClass<UShipVoyageComponent>();
	if (Submarine)
	{
		// back to the cruise ship (it waited in port): only in a harbour, never out on the open sea
		if (VC && VC->Stage == EVoyageStage::OpenSea)
		{
			VC->Say(TEXT("外洋では客船に戻れません（港に着いてから F2）"), 6.f);
			return;
		}
		if (VC)
		{
			VC->SetVessel(nullptr);
		}
		PC->Possess(Ship);
		Submarine->Destroy();
		Submarine = nullptr;
		SetShipShown(true);
		if (ShipMapping && !Sub->HasMappingContext(ShipMapping))
		{
			Sub->AddMappingContext(ShipMapping, 0);
		}
		if (!Sub->HasMappingContext(Mapping))
		{
			Sub->AddMappingContext(Mapping, 210);
		}
		SetShipHudVisible(true);
		Context.Reset();
		if (VC)
		{
			VC->SaveLocationNow();   // v0.27: next start in the cruise ship
		}
		return;
	}
	// only before sailing: in port, not walking, no chart, no engine room
	if (CurrentContext() != TEXT("port"))
	{
		return;
	}
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FRotator Yaw(0.f, Ship->GetActorRotation().Yaw, 0.f);
	// the ship actor's origin is not at midships (it sits near the quay): start where the hull's middle floats
	FVector At = Ship->GetActorLocation();
	for (UActorComponent* C : Ship->GetComponents())
	{
		if (C && C->GetFName() == FName(TEXT("Hull")))
		{
			if (const UPrimitiveComponent* Body = Cast<UPrimitiveComponent>(C))
			{
				At.X = Body->Bounds.Origin.X;
				At.Y = Body->Bounds.Origin.Y;
			}
			break;
		}
	}
	// the ship's berth has piers / aprons under the big hull: slide sideways until the spot is open water
	{
		FCollisionQueryParams Q(SCENE_QUERY_STAT(SubSpawn), true, Ship);   // complex: the seabed's simple box reaches above the water
		TArray<AActor*> Attached;
		Ship->GetAttachedActors(Attached, true, true);
		Q.AddIgnoredActors(Attached);
		for (TActorIterator<AWaterBody> It(GetWorld()); It; ++It)
		{
			Q.AddIgnoredActor(*It);   // the sea itself has collision
		}
		const FVector Right = FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y);
		const FVector Fwd = Yaw.Vector();
		const float WaterZ = Ship->GetActorLocation().Z;
		FString Blocker;
		auto Open = [&](const FVector& P)
		{
			// a hull-length strip must be free of anything standing above the water
			for (float Along : { -5000.f, -2500.f, 0.f, 2500.f, 5000.f })
			{
				for (float Side : { -700.f, 0.f, 700.f })
				{
					const FVector C = P + Fwd * Along + Right * Side;
					FHitResult H;
					if (GetWorld()->LineTraceSingleByChannel(H, FVector(C.X, C.Y, WaterZ + 6000.f), FVector(C.X, C.Y, WaterZ - 300.f), ECC_WorldStatic, Q))
					{
						Blocker = GetNameSafe(H.GetActor());
						return false;
					}
				}
			}
			return true;
		};
		// beside the ship's berth (its footprint leaves a hole in the sea while the ship is hidden), then ahead in the basin
		const FVector Tries[] = { Right * 4500.f, Right * -4500.f, Right * 8000.f, Right * -8000.f, Fwd * 20000.f + Right * 4500.f,
			Fwd * 30000.f, Fwd * 40000.f, Fwd * 50000.f, Fwd * 60000.f };
		bool bFound = false;
		for (const FVector& T : Tries)
		{
			if (Open(At + T))
			{
				At += T;
				bFound = true;
				break;
			}
		}
		UE_LOG(LogTemp, Log, TEXT("Submarine spawn: %s at %s (last blocker %s)"), bFound ? TEXT("open water") : TEXT("no open spot"), *At.ToString(), *Blocker);
	}
	Submarine = GetWorld()->SpawnActor<ASubmarinePawn>(ASubmarinePawn::StaticClass(), At, Yaw, SP);
	if (!Submarine)
	{
		return;
	}
	SetShipShown(false);
	if (VC)
	{
		VC->SetVessel(Submarine);   // Phase 20f: the submarine sails the world voyage
	}
	if (ShipMapping)
	{
		Sub->RemoveMappingContext(ShipMapping);
	}
	Sub->RemoveMappingContext(Mapping);
	SetShipHudVisible(false);
	PC->Possess(Submarine);
	Context.Reset();
	if (VC)
	{
		VC->SetSubBerth(At, Yaw.Yaw);   // v0.27: a jump to a port puts the boat back here
		VC->SubReady();   // Phase 20h: "lying at home port X", and the boats moored in a naval port
		VC->SaveLocationNow();   // v0.27: next start in the submarine
	}
}

void UShipKeyGuideComponent::SetShipShown(bool bShown)
{
	AActor* Ship = GetOwner();
	if (!Ship)
	{
		return;
	}
	// the ship and everything attached to it (hull mask / deck props are separate actors on the hull)
	TArray<AActor*> All;
	Ship->GetAttachedActors(All, true, true);
	All.Add(Ship);
	for (AActor* A : All)
	{
		if (A)
		{
			A->SetActorHiddenInGame(!bShown);
			A->SetActorEnableCollision(bShown);
		}
	}
	if (Harbour)
	{
		Harbour->SetTugsAway(!bShown);   // the tugs lay ahead of the berth, right across the submarine's bow
	}
}

void UShipKeyGuideComponent::OnVoicePortTalk(const FInputActionValue& V)
{
	UCrewVoiceSubsystem* Voice = UCrewVoiceSubsystem::Get(this);
	if (!Voice)
	{
		return;
	}
	if (V.Get<bool>())
	{
		Voice->EnsureStarted();
		if (!Voice->CanHear())
		{
			UE_LOG(LogTemp, Log, TEXT("ShipVoicePort: voice not ready (%s)"), *Voice->StateText());
			return;
		}
		bShipVoiceTalking = Voice->StartListening();
		return;
	}
	if (!bShipVoiceTalking)
	{
		return;
	}
	bShipVoiceTalking = false;
	TWeakObjectPtr<UShipKeyGuideComponent> Weak(this);
	Voice->StopListening([Weak](bool bOk, const FString& Heard, const FString& Fixed, double)
	{
		if (UShipKeyGuideComponent* Self = Weak.Get())
		{
			if (!bOk)
			{
				UE_LOG(LogTemp, Log, TEXT("ShipVoicePort: heard nothing (%s)"), *Heard);
				return;
			}
			const FString Msg = Self->ApplyShipVoiceDestination(Fixed.IsEmpty() ? Heard : Fixed);
			if (UCrewVoiceSubsystem* Vc = UCrewVoiceSubsystem::Get(Self))
			{
				Vc->Speak(TEXT("副長"), Msg, Self);
			}
		}
	});
}

FString UShipKeyGuideComponent::ApplyShipVoiceDestination(const FString& RawText)
{
	UVoyageSubsystem* V = UVoyageSubsystem::Get(this);
	if (!V)
	{
		return TEXT("航海システムが利用できません");
	}
	const std::wstring Extracted = CrewMath::ExtractVoyagePort(*RawText);
	const FString Query = Extracted.empty() ? RawText.TrimStartAndEnd() : FString(Extracted.c_str());
	int32 ToPort = -1;
	const TArray<FVoyagePort>& All = V->GetPorts();
	const int32 Exact = V->FindPort(Query);
	if (Exact >= 0 && All.IsValidIndex(Exact) && All[Exact].bCivil)
	{
		ToPort = Exact;
	}
	else
	{
		for (int32 I = 0; I < All.Num(); ++I)
		{
			if (All[I].bCivil && All[I].Name.Contains(Query, ESearchCase::IgnoreCase))
			{
				ToPort = I;
				break;
			}
		}
	}
	if (ToPort < 0)
	{
		const FString Msg = FString::Printf(TEXT("「%s」という民間港は海図に見つかりません"), *Query);
		UE_LOG(LogTemp, Log, TEXT("ShipVoicePort: %s (raw=%s)"), *Msg, *RawText);
		return Msg;
	}
	const FString DestName = All[ToPort].Name;
	if (V->State == EVoyageState::AtSea)
	{
		if (V->SetItineraryFromSea({ ToPort }))
		{
			const FString Msg = FString::Printf(TEXT("現在位置から %s への航路を設定しました（残り %.0f km）"), *DestName, V->Route.TotalKm);
			UE_LOG(LogTemp, Log, TEXT("ShipVoicePort: %s"), *Msg);
			return Msg;
		}
		return FString::Printf(TEXT("%s への海路が見つかりません"), *DestName);
	}
	int32 FromPort = V->Route.ToPort >= 0 && All.IsValidIndex(V->Route.ToPort) && All[V->Route.ToPort].bCivil
		? V->Route.ToPort : V->FindPort(TEXT("Yokohama"));
	if (FromPort < 0) { FromPort = 0; }
	if (FromPort == ToPort)
	{
		const FString Msg = FString::Printf(TEXT("すでに %s に停泊しています"), *DestName);
		UE_LOG(LogTemp, Log, TEXT("ShipVoicePort: %s"), *Msg);
		return Msg;
	}
	if (V->SetVoyage(FromPort, ToPort))
	{
		const FString Msg = FString::Printf(TEXT("%s への航路を設定しました（距離 %.0f km）"), *DestName, V->Route.TotalKm);
		UE_LOG(LogTemp, Log, TEXT("ShipVoicePort: %s"), *Msg);
		return Msg;
	}
	return FString::Printf(TEXT("%s への海路が見つかりません"), *DestName);
}

namespace
{
	FAutoConsoleCommandWithWorldAndArgs GVoyageVoiceCmd(TEXT("Voyage.Voice"),
		TEXT("Set a voyage destination by spoken/typed place name without opening the world map (cruise ship or submarine). Example: Voyage.Voice 釜山に向かえ"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (!World || Args.Num() == 0) { return; }
			const FString Text = FString::Join(Args, TEXT(" "));
			for (TActorIterator<AActor> It(World); It; ++It)
			{
				if (UShipKeyGuideComponent* KG = It->FindComponentByClass<UShipKeyGuideComponent>())
				{
					KG->ApplyShipVoiceDestination(Text);
					return;
				}
			}
		}));
}
