#include "ShipKeyGuideComponent.h"
#include "ShipWaveCamComponent.h"
#include "ShipHarbourComponent.h"
#include "WorldMapWidget.h"
#include "ShipVoyageComponent.h"
#include "ShipTrafficComponent.h"
#include "HarbourVarietyComponent.h"
#include "RadarWidget.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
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
	Mapping->MapKey(ToggleAction, EKeys::F1);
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
	Sub->AddMappingContext(Mapping, 210);
	EI->BindAction(TugAction, ETriggerEvent::Started, Harbour.Get(), &UShipHarbourComponent::ToggleTugs);
	EI->BindAction(CrabAction, ETriggerEvent::Triggered, this, &UShipKeyGuideComponent::OnCrab);
	EI->BindAction(CrabAction, ETriggerEvent::Completed, this, &UShipKeyGuideComponent::OnCrabEnd);
	EI->BindAction(WaveCamAction, ETriggerEvent::Started, WaveCam.Get(), &UShipWaveCamComponent::Cycle);
	EI->BindAction(ToggleAction, ETriggerEvent::Started, this, &UShipKeyGuideComponent::ToggleGuide);
	EI->BindAction(WeatherAction, ETriggerEvent::Started, this, &UShipKeyGuideComponent::CycleWeatherAtSea);
	EI->BindAction(WorldMapAction, ETriggerEvent::Started, this, &UShipKeyGuideComponent::ToggleWorldMap);
	EI->BindAction(RadarAction, ETriggerEvent::Started, this, &UShipKeyGuideComponent::ToggleRadar);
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
	const AActor* Ship = GetOwner();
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
		Panel->Show(TEXT("F1：操作ガイド"), {});
		Context = TEXT("closed");
		return;
	}
	const FString C = CurrentContext();
	if (C == Context)
	{
		return;
	}
	Context = C;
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
		K({TEXT("H")}, TEXT("タグボートを呼ぶ／離す")),
		K({TEXT("T")}, TEXT("時刻（夕方・夜・昼）")),
		K({TEXT("N")}, TEXT("航路ガイドの表示")),
		K({TEXT("M")}, TEXT("電子海図（航路計画）")),
		K({TEXT("O")}, TEXT("世界の航海（世界地図）")),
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
	if (C == TEXT("walk"))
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
		if (C == TEXT("port"))
		{
			AddG(TEXT("出港前"), {
				K({TEXT("Space")}, TEXT("出港")),
				K({TEXT("F")}, TEXT("機関室（部品の組み替え）")),
				K({TEXT("Y")}, TEXT("天候を選ぶ")),
				K({TEXT("R")}, TEXT("操船モード（リアルさ）")),
				K({TEXT("P")}, TEXT("自動操船のアシスト段階")),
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
	if (bOpen)
	{
		Refresh();
	}
}
