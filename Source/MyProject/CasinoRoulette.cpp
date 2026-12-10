#include "CasinoRoulette.h"
#include "CasinoNpc.h"
#include "CasinoSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace
{
	const FVector RotorAt(100.f, 0.f, 96.f);   // table mesh: the wheel's centre (SM_Casino_RouletteRotor's origin)
	constexpr float BetTime = 15.f;
	constexpr float SpinTime = 7.f;           // ball released -> settled in its pocket
	constexpr float ResultTime = 6.f;
	constexpr float RotorSpeed = 36.f;        // deg/s
	constexpr float BallTravel = 2520.f;      // degrees the ball runs against the rotor
	constexpr float RailR = 43.f, PocketR = 33.f;    // the ball track (Int_Linen ring 40.5..45.5 cm) and the pockets
	constexpr float RailZ = 8.f, PocketZ = 6.6f;     // ball centre above the rotor's origin
	constexpr float FeltZ = 90.35f;                  // betting layout top (SM_Casino_Roulette top = 90 cm)
	constexpr int32 MaxRoundBet = 2000;
	const FLinearColor Gold(1.f, 0.82f, 0.4f);
}

// ---------------------------------------------------------------------------------------------- the panel

FLinearColor UCasinoRouletteWidget::NumberColor(int32 N)
{
	if (N == 0)
	{
		return FLinearColor(0.35f, 0.9f, 0.45f);
	}
	return CasinoMath::IsRed(N) ? FLinearColor(1.f, 0.3f, 0.25f) : FLinearColor(0.85f, 0.85f, 0.88f);
}

FString UCasinoRouletteWidget::NumberName(int32 N)
{
	if (N == 0)
	{
		return TEXT("0（緑）");
	}
	return FString::Printf(TEXT("%d（%s）"), N, CasinoMath::IsRed(N) ? TEXT("赤") : TEXT("黒"));
}

UTextBlock* UCasinoRouletteWidget::MakeText(int32 Size, const FLinearColor& Color)
{
	UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	FSlateFontInfo F = T->GetFont();
	F.Size = Size;
	T->SetFont(F);
	T->SetColorAndOpacity(FSlateColor(Color));
	T->SetJustification(ETextJustify::Center);
	T->SetShadowOffset(FVector2D(1.5f, 1.5f));
	T->SetShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.8f));
	return T;
}

TSharedRef<SWidget> UCasinoRouletteWidget::RebuildWidget()
{
	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Root;
		UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Panel->SetBrushColor(FLinearColor(0.01f, 0.03f, 0.02f, 0.8f));
		Panel->SetPadding(FMargin(26.f, 14.f));
		UCanvasPanelSlot* CS = Root->AddChildToCanvas(Panel);
		CS->SetAnchors(FAnchors(0.5f, 0.78f));
		CS->SetAlignment(FVector2D(0.5f, 0.5f));
		CS->SetAutoSize(true);
		UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Panel->SetContent(Col);
		UTextBlock* Title = MakeText(18, Gold);
		Title->SetText(FText::FromString(TEXT("ルーレット（0 が 1 つ・37 の数字）")));
		Col->AddChildToVerticalBox(Title);
		PhaseText = MakeText(28, FLinearColor::White);
		Col->AddChildToVerticalBox(PhaseText)->SetPadding(FMargin(0.f, 4.f));
		HistoryBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UVerticalBoxSlot* HS = Col->AddChildToVerticalBox(HistoryBox);
		HS->SetHorizontalAlignment(HAlign_Center);
		HS->SetPadding(FMargin(0.f, 2.f, 0.f, 6.f));
		TargetText = MakeText(20, FLinearColor(1.f, 0.95f, 0.8f));
		Col->AddChildToVerticalBox(TargetText);
		BetsText = MakeText(16, FLinearColor(0.9f, 0.9f, 0.9f));
		Col->AddChildToVerticalBox(BetsText)->SetPadding(FMargin(0.f, 3.f));
		InfoText = MakeText(17, FLinearColor(0.95f, 0.95f, 0.95f));
		Col->AddChildToVerticalBox(InfoText);
		ResultText = MakeText(22, Gold);
		Col->AddChildToVerticalBox(ResultText)->SetPadding(FMargin(0.f, 3.f));
		UTextBlock* Help = MakeText(15, FLinearColor(0.85f, 0.85f, 0.85f));
		Help->SetText(FText::FromString(TEXT("←→：賭ける所　↑↓：チップ　スペース：置く　BackSpace：取り消す　マウス：見回す　E：席を立つ\n"
			"当たると：赤・黒・奇数・偶数・1〜18・19〜36 は 2 倍、12 の数（3 つの組・列）は 3 倍、1 つの数字は 36 倍")));
		Col->AddChildToVerticalBox(Help)->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	}
	return Super::RebuildWidget();
}

void UCasinoRouletteWidget::SetPhase(const FText& Text, const FLinearColor& Color)
{
	if (PhaseText)
	{
		PhaseText->SetText(Text);
		PhaseText->SetColorAndOpacity(FSlateColor(Color));
	}
}

void UCasinoRouletteWidget::SetHistory(const TArray<int32>& Numbers)
{
	if (!HistoryBox)
	{
		return;
	}
	HistoryBox->ClearChildren();
	UTextBlock* Label = MakeText(15, FLinearColor(0.75f, 0.75f, 0.75f));
	Label->SetText(FText::FromString(Numbers.Num() ? TEXT("これまで：") : TEXT("これまで：まだなし")));
	HistoryBox->AddChildToHorizontalBox(Label);
	for (int32 I = Numbers.Num() - 1; I >= FMath::Max(0, Numbers.Num() - 12); --I)
	{
		UTextBlock* T = MakeText(I == Numbers.Num() - 1 ? 19 : 15, NumberColor(Numbers[I]));
		T->SetText(FText::AsNumber(Numbers[I]));
		HistoryBox->AddChildToHorizontalBox(T)->SetPadding(FMargin(5.f, 0.f));
	}
}

void UCasinoRouletteWidget::SetLines(const FText& Target, const FText& Bets, const FText& Info)
{
	if (TargetText) { TargetText->SetText(Target); }
	if (BetsText) { BetsText->SetText(Bets); }
	if (InfoText) { InfoText->SetText(Info); }
}

void UCasinoRouletteWidget::SetResult(const FText& Text, const FLinearColor& Color)
{
	if (ResultText)
	{
		ResultText->SetText(Text);
		ResultText->SetColorAndOpacity(FSlateColor(Color));
	}
}

// ---------------------------------------------------------------------------------------------- the wheel

ACasinoRoulette::ACasinoRoulette()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	Rotor = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Rotor"));
	Rotor->SetupAttachment(Root);
	Rotor->SetRelativeLocation(RotorAt);
	Rotor->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Rotor->SetMobility(EComponentMobility::Movable);
	Ball = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Ball"));
	Ball->SetupAttachment(Root);
	Ball->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ball->SetMobility(EComponentMobility::Movable);
	Ball->SetRelativeScale3D(FVector(0.02f));   // engine sphere is 1 m: a 2 cm ball
	Ball->SetCastShadow(false);
	Lamp = CreateDefaultSubobject<USpotLightComponent>(TEXT("Lamp"));
	Lamp->SetupAttachment(Root);
	Lamp->SetRelativeLocationAndRotation(RotorAt + FVector(0.f, 0.f, 130.f), FRotator(-90.f, 0.f, 0.f));
	Lamp->SetIntensityUnits(ELightUnits::Candelas);
	Lamp->SetIntensity(450.f);
	Lamp->SetLightColor(FLinearColor(1.f, 0.9f, 0.75f));
	Lamp->SetInnerConeAngle(14.f);
	Lamp->SetOuterConeAngle(26.f);
	Lamp->SetAttenuationRadius(320.f);
	Lamp->SetCastShadows(true);
	if (UStaticMesh* S = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")))
	{
		Ball->SetStaticMesh(S);
	}
}

void ACasinoRoulette::StoolSeats(const FTransform& TableXf, float FloorZ, TArray<FVector>& Pos, TArray<float>& Yaw)
{
	for (int32 I = 0; I < 5; ++I)
	{
		FVector P = TableXf.TransformPosition(FVector(-125.f + 60.f * I, 150.f, 0.f));
		P.Z = FloorZ + 100.f;
		Pos.Add(P);
		Yaw.Add(FRotator::NormalizeAxis(TableXf.Rotator().Yaw - 90.f));
	}
}

ACasinoRoulette* ACasinoRoulette::Spawn(UWorld* World, USceneComponent* ShipBody, const FTransform& TableXf, AActor* Room)
{
	if (!World || !ShipBody)
	{
		return nullptr;
	}
	const FTransform ShipX(ShipBody->GetComponentQuat(), ShipBody->GetComponentLocation());
	const FTransform W = TableXf * ShipX;
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACasinoRoulette* R = World->SpawnActor<ACasinoRoulette>(ACasinoRoulette::StaticClass(), W, SP);
	if (!R)
	{
		return nullptr;
	}
	R->AttachToComponent(ShipBody, FAttachmentTransformRules::KeepWorldTransform);
	// take over the room's (still) rotor: same mesh and theme materials, the instance hidden
	if (Room)
	{
		TArray<UHierarchicalInstancedStaticMeshComponent*> Hs;
		Room->GetComponents(Hs);
		for (UHierarchicalInstancedStaticMeshComponent* H : Hs)
		{
			if (H && H->GetStaticMesh() && H->GetStaticMesh()->GetName().Contains(TEXT("RouletteRotor")))
			{
				R->Rotor->SetStaticMesh(H->GetStaticMesh());
				for (int32 I = 0; I < H->GetNumMaterials(); ++I)
				{
					R->Rotor->SetMaterial(I, H->GetMaterial(I));
				}
				H->SetVisibility(false);
			}
		}
	}
	// the red pockets (the theme's accent is violet): the people's one-colour material in roulette red; the black pockets are the dark wood
	if (UMaterialInterface* Col = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/CruiseShip/Interior/Casino/Npc/M_NpcColor.M_NpcColor")))
	{
		const int32 Acc = R->Rotor->GetMaterialIndex(TEXT("Int_Accent"));
		if (Acc != INDEX_NONE)
		{
			UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Col, R);
			M->SetVectorParameterValue(TEXT("Color"), FLinearColor::FromSRGBColor(FColor(150, 18, 22)));
			M->SetScalarParameterValue(TEXT("Roughness"), 0.35f);
			R->Rotor->SetMaterial(Acc, M);
		}
		// chip stack materials: 0 = player (gold), 1..4 = NPC guests
		static const FColor ChipCols[5] = {
			FColor(215, 175, 55), FColor(205, 55, 55), FColor(55, 115, 205), FColor(235, 232, 220), FColor(55, 165, 95)
		};
		for (int32 I = 0; I < 5; ++I)
		{
			UMaterialInstanceDynamic* CM = UMaterialInstanceDynamic::Create(Col, R);
			CM->SetVectorParameterValue(TEXT("Color"), FLinearColor::FromSRGBColor(ChipCols[I]));
			CM->SetScalarParameterValue(TEXT("Roughness"), 0.3f);
			R->ChipMats.Add(CM);
		}
	}
	if (!R->Rotor->GetStaticMesh())
	{
		R->Rotor->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/CruiseShip/Interior/Casino/SM_Casino_RouletteRotor.SM_Casino_RouletteRotor")));
	}
	if (UCasinoSubsystem* C = UCasinoSubsystem::Get(World))
	{
		R->Number = C->RollRoulette();
	}
	R->Phi = FMath::FRandRange(0.f, 360.f);
	R->PhaseT = FMath::FRandRange(0.f, BetTime * 0.5f);
	R->PlanNpcBets();
	for (FNpcBet& NB : R->NpcBets)
	{
		if (NB.At <= R->PhaseT) { NB.bPlaced = true; }
	}
	R->RebuildChips(false);
	R->PlaceBall(0.f);
	return R;
}

void ACasinoRoulette::EndPlay(const EEndPlayReason::Type Reason)
{
	// the casino room went away mid-round (walk ended): the chips on the table go back
	if (Bets.Num() > 0 && Phase != EPhase::Result)
	{
		if (UCasinoSubsystem* C = UCasinoSubsystem::Get(this))
		{
			int64 Back = 0;
			for (const FBetPlaced& B : Bets) { Back += B.Amount; }
			C->SetChips(C->GetChips() + Back);
		}
		Bets.Reset();
	}
	Stand();
	Super::EndPlay(Reason);
}

FString ACasinoRoulette::TargetName(int32 T)
{
	static const TCHAR* Outside[12] = { TEXT("赤"), TEXT("黒"), TEXT("奇数"), TEXT("偶数"), TEXT("1〜18"), TEXT("19〜36"),
		TEXT("1〜12"), TEXT("13〜24"), TEXT("25〜36"), TEXT("1 列目（1・4…34）"), TEXT("2 列目（2・5…35）"), TEXT("3 列目（3・6…36）") };
	return T < 12 ? FString(Outside[T]) : FString::Printf(TEXT("数字 %s"), *UCasinoRouletteWidget::NumberName(T - 12));
}

int32 ACasinoRoulette::TargetReturn(int32 T)
{
	return T < 6 ? 2 : (T < 12 ? 3 : 36);
}

FVector2D ACasinoRoulette::SpotXY(int32 T)
{
	// SM_Casino_Roulette layout (table-local cm; Unreal Y = -Blender y):
	// numbers 1..36 sit on a 12x3 grid at X = -125 + c*13 + 6.5, Y = +16.7 / 0 / -16.7; 0 sits at left (-133, 0);
	// columns sit on the right (+37), dozens and even-money bets on the player-side outside strip (Y = +32..+41).
	if (T >= 12)
	{
		const int32 N = T - 12;
		if (N == 0) { return FVector2D(-133.f, 0.f); }
		const int32 Col = (N - 1) / 3;
		const int32 Row = (N - 1) % 3;
		return FVector2D(-118.5f + 13.f * Col, 16.7f - 16.7f * Row);
	}
	// outside bets: 0 Red, 1 Black, 2 Odd, 3 Even, 4 Low, 5 High, 6..8 Dozens, 9..11 Columns
	switch (T)
	{
	case 4: return FVector2D(-112.f, 41.f);   // 1..18
	case 3: return FVector2D(-86.f, 41.f);    // Even
	case 0: return FVector2D(-60.f, 41.f);    // Red
	case 1: return FVector2D(-34.f, 41.f);    // Black
	case 2: return FVector2D(-8.f, 41.f);     // Odd
	case 5: return FVector2D(18.f, 41.f);     // 19..36
	case 6: return FVector2D(-99.f, 32.f);    // 1..12
	case 7: return FVector2D(-47.f, 32.f);    // 13..24
	case 8: return FVector2D(5.f, 32.f);      // 25..36
	case 9: return FVector2D(37.f, 16.7f);    // Col 1
	case 10: return FVector2D(37.f, 0.f);     // Col 2
	default: return FVector2D(37.f, -16.7f);  // Col 3
	}
}

void ACasinoRoulette::PlanNpcBets()
{
	NpcBets.Reset();
	const int32 Guests = FMath::RandRange(2, 4);
	for (int32 G = 0; G < Guests; ++G)
	{
		const int32 Count = FMath::RandRange(1, 2);
		for (int32 K = 0; K < Count; ++K)
		{
			FNpcBet NB;
			NB.Guest = G + 1;
			// mix of outside bets (65%) and straight numbers (35%)
			NB.Target = FMath::FRand() < 0.65f ? FMath::RandRange(0, 11) : FMath::RandRange(12, NumTargets - 1);
			NB.Amount = CasinoMath::BetSteps[FMath::RandRange(0, 3)];
			NB.At = FMath::FRandRange(1.f, BetTime - 2.5f);
			NpcBets.Add(NB);
		}
	}
}

void ACasinoRoulette::RebuildChips(bool bWinnersOnly)
{
	for (UStaticMeshComponent* M : ChipMeshes)
	{
		if (M) { M->DestroyComponent(); }
	}
	ChipMeshes.Reset();
	UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (!Cyl || ChipMats.Num() == 0)
	{
		return;
	}
	TMap<int32, int32> PerSpot;
	auto AddStack = [&](int32 InTarget, int32 Amount, int32 MatIdx)
	{
		if (bWinnersOnly && CasinoMath::RoulettePay(TargetBet(InTarget), TargetArg(InTarget), Number) < 0)
		{
			return;
		}
		int32& Seen = PerSpot.FindOrAdd(InTarget);
		const int32 Slot = Seen++;
		const FVector2D Base = SpotXY(InTarget);
		// spread multiple stacks on the same spot slightly so each guest's stack shows
		const float OffX = Slot == 0 ? 0.f : ((Slot % 2 == 1 ? 1.f : -1.f) * 2.4f);
		const float OffY = Slot < 2 ? 0.f : ((Slot / 2 % 2 == 1 ? 1.f : -1.f) * 2.4f);
		const float H = FMath::Clamp(Amount / 10.f, 1.f, 16.f) * 0.35f;
		UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this);
		M->SetupAttachment(Root);
		M->SetStaticMesh(Cyl);
		M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		M->SetCastShadow(false);
		M->SetMaterial(0, ChipMats[FMath::Clamp(MatIdx, 0, ChipMats.Num() - 1)]);
		M->SetRelativeLocation(FVector(Base.X + OffX, Base.Y + OffY, FeltZ + H * 0.5f));
		M->SetRelativeScale3D(FVector(0.036f, 0.036f, H / 100.f));
		M->RegisterComponent();
		M->SetComponentTickEnabled(false);
		ChipMeshes.Add(M);
	};
	for (const FBetPlaced& B : Bets) { AddStack(B.Target, B.Amount, 0); }
	for (const FNpcBet& NB : NpcBets)
	{
		if (NB.bPlaced) { AddStack(NB.Target, NB.Amount, NB.Guest); }
	}
}

void ACasinoRoulette::StartSpin()
{
	Phase = EPhase::Spinning;
	PhaseT = 0.f;
	if (UCasinoSubsystem* C = UCasinoSubsystem::Get(this))
	{
		Number = C->RollRoulette();
	}
	if (Dealer.IsValid())
	{
		Dealer->Gesture(TEXT("DealerSpin"));
	}
	int32 Total = 0;
	for (const FBetPlaced& B : Bets) { Total += B.Amount; }
	UE_LOG(LogTemp, Log, TEXT("Casino: roulette spin, %d bets %d chips"), Bets.Num(), Total);
	RefreshUi(true);
}

void ACasinoRoulette::Resolve()
{
	Phase = EPhase::Result;
	PhaseT = 0.f;
	History.Add(Number);
	if (History.Num() > 40)
	{
		History.RemoveAt(0);
	}
	int64 Back = 0, Staked = 0;
	for (const FBetPlaced& B : Bets)
	{
		Staked += B.Amount;
		const int32 Pay = CasinoMath::RoulettePay(TargetBet(B.Target), TargetArg(B.Target), Number);
		if (Pay >= 0)
		{
			Back += int64(B.Amount) * (Pay + 1);
		}
	}
	LastWin = Back;
	UCasinoSubsystem* C = UCasinoSubsystem::Get(this);
	if (C && Back > 0)
	{
		C->SetChips(C->GetChips() + Back);
	}
	UE_LOG(LogTemp, Log, TEXT("Casino: roulette %d, staked %lld back %lld chips %lld"), Number, Staked, Back, C ? C->GetChips() : 0);
	RebuildChips(true);   // clear losing stacks, keep winning stacks on the felt during the result phase
	if (Dealer.IsValid() && Staked > 0 && Back > 0)
	{
		Dealer->Gesture(TEXT("Bow"));
	}
	if (Ui)
	{
		if (Staked == 0)
		{
			Ui->SetResult(FText::GetEmpty(), FLinearColor::White);
		}
		else if (Back > 0)
		{
			Ui->SetResult(FText::FromString(FString::Printf(TEXT("当たり！ ＋%s チップ"), *FText::AsNumber(Back).ToString())), Gold);
		}
		else
		{
			Ui->SetResult(FText::FromString(TEXT("はずれ")), FLinearColor(0.7f, 0.7f, 0.7f));
		}
	}
	Bets.Reset();
	RefreshUi(true);
}

void ACasinoRoulette::PlaceBall(float Dt)
{
	// angles in the table's frame: pocket i of the rotor sits at Phi - 360 i / 37
	const float PsiF = -360.f * CasinoMath::PocketOf(Number) / 37.f;
	float Psi = PsiF, R = PocketR, Z = PocketZ;
	if (Phase == EPhase::Spinning)
	{
		const float U = FMath::Clamp(PhaseT / SpinTime, 0.f, 1.f);
		Psi = PsiF + BallTravel * FMath::Square(1.f - U);
		// on the rail until it slows, then down the bowl with a few hops over the frets
		const float S = FMath::SmoothStep(0.58f, 0.8f, U);
		R = FMath::Lerp(RailR, PocketR, S);
		Z = FMath::Lerp(RailZ, PocketZ, S);
		if (U > 0.66f && U < 0.92f)
		{
			Z += 1.6f * FMath::Abs(FMath::Sin((U - 0.66f) * 70.f)) * (0.92f - U) / 0.26f;
		}
	}
	const float A = FMath::DegreesToRadians(Phi + Psi);
	Ball->SetRelativeLocation(RotorAt + FVector(R * FMath::Cos(A), R * FMath::Sin(A), Z));
}

void ACasinoRoulette::Tick(float Dt)
{
	Super::Tick(Dt);
	PhaseT += Dt;
	Phi = FMath::Fmod(Phi + RotorSpeed * Dt, 360.f);
	Rotor->SetRelativeRotation(FRotator(0.f, Phi, 0.f));
	switch (Phase)
	{
	case EPhase::Betting:
		{
			bool bNpcPlaced = false;
			for (FNpcBet& NB : NpcBets)
			{
				if (!NB.bPlaced && PhaseT >= NB.At)
				{
					NB.bPlaced = true;
					bNpcPlaced = true;
				}
			}
			if (bNpcPlaced) { RebuildChips(false); }
		}
		if (PhaseT >= BetTime) { StartSpin(); }
		break;
	case EPhase::Spinning:
		if (PhaseT >= SpinTime + 1.f) { Resolve(); }
		break;
	case EPhase::Result:
		if (PhaseT >= ResultTime)
		{
			Phase = EPhase::Betting;
			PhaseT = 0.f;
			PlanNpcBets();
			RebuildChips(false);
			if (Ui) { Ui->SetResult(FText::GetEmpty(), FLinearColor::White); }
			RefreshUi(true);
		}
		break;
	}
	PlaceBall(Dt);
	const int32 Sec = FMath::FloorToInt(PhaseT);
	if (Ui && Sec != ShownSecond)
	{
		RefreshUi(false);
	}
}

void ACasinoRoulette::RefreshUi(bool bAll)
{
	if (!Ui)
	{
		return;
	}
	ShownSecond = FMath::FloorToInt(PhaseT);
	switch (Phase)
	{
	case EPhase::Betting:
		Ui->SetPhase(FText::FromString(FString::Printf(TEXT("賭けてください　あと %d 秒"), FMath::Max(1, FMath::CeilToInt(BetTime - PhaseT)))),
			FLinearColor::White);
		break;
	case EPhase::Spinning:
		Ui->SetPhase(FText::FromString(TEXT("ノー・モア・ベット")), FLinearColor(0.8f, 0.85f, 1.f));
		break;
	case EPhase::Result:
		Ui->SetPhase(FText::FromString(UCasinoRouletteWidget::NumberName(Number)), UCasinoRouletteWidget::NumberColor(Number));
		break;
	}
	if (!bAll)
	{
		return;
	}
	Ui->SetHistory(History);
	FString BetLine;
	int32 Total = 0;
	for (const FBetPlaced& B : Bets)
	{
		BetLine += FString::Printf(TEXT("%s%s %d"), BetLine.IsEmpty() ? TEXT("") : TEXT("、"), *TargetName(B.Target), B.Amount);
		Total += B.Amount;
	}
	BetLine = Bets.Num() ? FString::Printf(TEXT("あなたの賭け：%s（合計 %d）"), *BetLine, Total) : FString(TEXT("あなたの賭け：なし"));
	const UCasinoSubsystem* C = UCasinoSubsystem::Get(this);
	Ui->SetLines(
		FText::FromString(FString::Printf(TEXT("◀ %s（当たると %d 倍） ▶　　チップ %d"), *TargetName(Target), TargetReturn(Target),
			CasinoMath::BetSteps[ChipIdx])),
		FText::FromString(BetLine),
		FText::FromString(FString::Printf(TEXT("手持ち %s チップ　（1 回に %d まで）"), C ? *FText::AsNumber(C->GetChips()).ToString() : TEXT("-"), MaxRoundBet)));
}

void ACasinoRoulette::Sit(APlayerController* PC)
{
	if (!PC)
	{
		return;
	}
	bSeated = true;
	if (!Ui)
	{
		Ui = CreateWidget<UCasinoRouletteWidget>(PC, UCasinoRouletteWidget::StaticClass());
	}
	if (Ui && !Ui->IsInViewport())
	{
		Ui->AddToViewport(60);
	}
	RefreshUi(true);
}

void ACasinoRoulette::Stand()
{
	bSeated = false;
	if (Ui)
	{
		Ui->RemoveFromParent();
	}
}

void ACasinoRoulette::PlaceChip()
{
	UCasinoSubsystem* C = UCasinoSubsystem::Get(this);
	if (!bSeated || !C || !Ui)
	{
		return;
	}
	if (Phase != EPhase::Betting)
	{
		Ui->SetResult(FText::FromString(TEXT("次の回まで待ってください")), FLinearColor(0.8f, 0.85f, 1.f));
		return;
	}
	const int32 Amount = CasinoMath::BetSteps[ChipIdx];
	int32 Total = 0;
	for (const FBetPlaced& B : Bets) { Total += B.Amount; }
	if (Total + Amount > MaxRoundBet)
	{
		Ui->SetResult(FText::FromString(FString::Printf(TEXT("1 回に賭けられるのは %d チップまで"), MaxRoundBet)), FLinearColor(1.f, 0.45f, 0.35f));
		return;
	}
	if (C->GetChips() < Amount)
	{
		Ui->SetResult(FText::FromString(TEXT("チップが足りません（出港と寄港地で 500 補充）")), FLinearColor(1.f, 0.45f, 0.35f));
		return;
	}
	C->SetChips(C->GetChips() - Amount);
	FBetPlaced* Same = Bets.FindByPredicate([this](const FBetPlaced& B) { return B.Target == Target; });
	if (Same) { Same->Amount += Amount; } else { Bets.Add({ Target, Amount }); }
	RebuildChips(false);
	UE_LOG(LogTemp, Log, TEXT("Casino: roulette bet %s %d, chips %lld"), *TargetName(Target), Amount, C->GetChips());
	Ui->SetResult(FText::GetEmpty(), FLinearColor::White);
	RefreshUi(true);
}

void ACasinoRoulette::MoveTarget(int32 Dir)
{
	Target = (Target + Dir + NumTargets) % NumTargets;
	RefreshUi(true);
}

void ACasinoRoulette::ChangeChip(int32 Dir)
{
	ChipIdx = FMath::Clamp(ChipIdx + Dir, 0, CasinoMath::NumBetSteps - 1);
	RefreshUi(true);
}

void ACasinoRoulette::ClearBets()
{
	UCasinoSubsystem* C = UCasinoSubsystem::Get(this);
	if (!bSeated || !C || Phase != EPhase::Betting || Bets.Num() == 0)
	{
		return;
	}
	int64 Back = 0;
	for (const FBetPlaced& B : Bets) { Back += B.Amount; }
	C->SetChips(C->GetChips() + Back);
	Bets.Reset();
	RebuildChips(false);
	RefreshUi(true);
}
