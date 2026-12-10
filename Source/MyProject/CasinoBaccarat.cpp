#include "CasinoBaccarat.h"
#include "CasinoBlackjack.h"
#include "CasinoNpc.h"
#include "CasinoSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextBlock.h"
#include "Components/TextRenderComponent.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	constexpr float TableTop = 90.6f;        // felt (SM_Casino_Baccarat: top 0.9 m)
	constexpr float CardStep = 0.45f;        // seconds between initial 4 cards
	constexpr float DrawWait = 0.7f;         // seconds between 3rd-card draws
	const FLinearColor Gold(1.f, 0.82f, 0.4f);

	float ChairAngle(int32 K) { return PI + PI * (K + 0.5f) / 6.f; }

	const TCHAR* BetLabel(CasinoMath::EBaccaratBet B)
	{
		switch (B)
		{
		case CasinoMath::EBaccaratBet::Player: return TEXT("プレイヤー（2 倍）");
		case CasinoMath::EBaccaratBet::Banker: return TEXT("バンカー（1.95 倍）");
		default: return TEXT("タイ（9 倍）");
		}
	}

	const TCHAR* BetShort(CasinoMath::EBaccaratBet B)
	{
		switch (B)
		{
		case CasinoMath::EBaccaratBet::Player: return TEXT("Player");
		case CasinoMath::EBaccaratBet::Banker: return TEXT("Banker");
		default: return TEXT("Tie");
		}
	}
}

// ---------------------------------------------------------------------------------------------- the panel

UTextBlock* UCasinoBaccaratWidget::MakeText(int32 Size, const FLinearColor& Color)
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

TSharedRef<SWidget> UCasinoBaccaratWidget::RebuildWidget()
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
		Panel->SetPadding(FMargin(26.f, 12.f));
		UCanvasPanelSlot* CS = Root->AddChildToCanvas(Panel);
		CS->SetAnchors(FAnchors(0.5f, 0.79f));
		CS->SetAlignment(FVector2D(0.5f, 0.5f));
		CS->SetAutoSize(true);
		UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Panel->SetContent(Col);
		UTextBlock* Title = MakeText(17, Gold);
		Title->SetText(FText::FromString(TEXT("バカラ（8 デッキ・プント・バンコ・プレイヤー 2 倍／バンカー 1.95 倍／タイ 9 倍）")));
		Col->AddChildToVerticalBox(Title);
		BankerText = MakeText(22, FLinearColor(1.f, 0.88f, 0.86f));
		Col->AddChildToVerticalBox(BankerText)->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
		PlayerText = MakeText(22, FLinearColor(0.86f, 0.94f, 1.f));
		Col->AddChildToVerticalBox(PlayerText)->SetPadding(FMargin(0.f, 2.f));
		InfoText = MakeText(17, FLinearColor(0.95f, 0.95f, 0.9f));
		Col->AddChildToVerticalBox(InfoText);
		HistoryText = MakeText(14, FLinearColor(0.8f, 0.85f, 0.82f));
		Col->AddChildToVerticalBox(HistoryText)->SetPadding(FMargin(0.f, 2.f));
		ResultText = MakeText(22, Gold);
		Col->AddChildToVerticalBox(ResultText)->SetPadding(FMargin(0.f, 3.f));
		HelpText = MakeText(15, FLinearColor(0.85f, 0.85f, 0.85f));
		Col->AddChildToVerticalBox(HelpText)->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
	}
	return Super::RebuildWidget();
}

void UCasinoBaccaratWidget::SetLines(const FText& B, const FText& P, const FText& I, const FText& H)
{
	if (BankerText) { BankerText->SetText(B); }
	if (PlayerText) { PlayerText->SetText(P); }
	if (InfoText) { InfoText->SetText(I); }
	if (HistoryText) { HistoryText->SetText(H); }
}

void UCasinoBaccaratWidget::SetResult(const FText& Text, const FLinearColor& Color)
{
	if (ResultText)
	{
		ResultText->SetText(Text);
		ResultText->SetColorAndOpacity(FSlateColor(Color));
	}
}

void UCasinoBaccaratWidget::SetHelp(const FText& Text)
{
	if (HelpText) { HelpText->SetText(Text); }
}

// ---------------------------------------------------------------------------------------------- the table

ACasinoBaccarat::ACasinoBaccarat()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
}

void ACasinoBaccarat::ChairSeats(const FTransform& TableXf, float FloorZ, TArray<FVector>& Pos, TArray<float>& Yaw)
{
	for (int32 K = 0; K < 6; ++K)
	{
		const float A = ChairAngle(K);
		const FVector2D Off(185.f * FMath::Cos(A), -105.f * FMath::Sin(A));
		const FVector2D S = Off * (1.f + 38.f / Off.Size());
		FVector P = TableXf.TransformPosition(FVector(S.X, S.Y, 0.f));
		P.Z = FloorZ + 100.f;
		Pos.Add(P);
		const FVector2D In = -S;
		Yaw.Add(FRotator::NormalizeAxis(TableXf.Rotator().Yaw + FMath::RadiansToDegrees(FMath::Atan2(In.Y, In.X))));
	}
}

ACasinoBaccarat* ACasinoBaccarat::Spawn(UWorld* World, USceneComponent* ShipBody, const FTransform& TableXf)
{
	if (!World || !ShipBody)
	{
		return nullptr;
	}
	const FTransform ShipX(ShipBody->GetComponentQuat(), ShipBody->GetComponentLocation());
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACasinoBaccarat* B = World->SpawnActor<ACasinoBaccarat>(ACasinoBaccarat::StaticClass(), TableXf * ShipX, SP);
	if (!B)
	{
		return nullptr;
	}
	B->AttachToComponent(ShipBody, FAttachmentTransformRules::KeepWorldTransform);
	if (UMaterialInterface* Col = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/CruiseShip/Interior/Casino/Npc/M_NpcColor.M_NpcColor")))
	{
		auto Make = [&](const FColor& C, float Rough)
		{
			UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Col, B);
			M->SetVectorParameterValue(TEXT("Color"), FLinearColor::FromSRGBColor(C));
			M->SetScalarParameterValue(TEXT("Roughness"), Rough);
			return M;
		};
		B->FaceMat = Make(FColor(245, 243, 235), 0.6f);
		B->ChipMat = Make(FColor(210, 170, 60), 0.3f);
	}
	B->Chips = NewObject<UStaticMeshComponent>(B);
	B->Chips->SetupAttachment(B->Root);
	B->Chips->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
	B->Chips->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	B->Chips->SetMaterial(0, B->ChipMat);
	B->Chips->SetVisibility(false);
	B->Chips->RegisterComponent();
	return B;
}

void ACasinoBaccarat::EndPlay(const EEndPlayReason::Type Reason)
{
	// the room went away mid-hand: the bet goes back
	if (Bet > 0 && Phase != EPhase::Done && Phase != EPhase::Idle)
	{
		if (UCasinoSubsystem* C = UCasinoSubsystem::Get(this))
		{
			C->SetChips(C->GetChips() + Bet);
		}
		Bet = 0;
	}
	Stand();
	Super::EndPlay(Reason);
}

int32 ACasinoBaccarat::Draw()
{
	if (Shoe.Num() == 0 || ShoePos > Shoe.Num() * 3 / 4)
	{
		// fresh 8-deck shoe, shuffled with the casino's RNG (Casino.Seed repeats a test)
		Shoe.Reset();
		for (int32 I = 0; I < CasinoMath::BacDecks * 52; ++I) { Shoe.Add(I % 52); }
		UCasinoSubsystem* C = UCasinoSubsystem::Get(this);
		for (int32 I = Shoe.Num() - 1; I > 0; --I) { Shoe.Swap(I, C ? C->RandRange(0, I) : FMath::RandRange(0, I)); }
		ShoePos = 0;
		UE_LOG(LogTemp, Log, TEXT("Casino: baccarat new shoe"));
	}
	return Shoe[ShoePos++];
}

void ACasinoBaccarat::PlaceCard(bool bBanker, int32 Index, int32 Card)
{
	UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this);
	M->SetupAttachment(Root);
	M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	M->SetCastShadow(false);
	M->SetMaterial(0, FaceMat.Get());
	// Player sits at +Y looking toward -Y: +X is left (Player hand), -X is right (Banker hand); 3rd card lies sideways
	const float Sign = bBanker ? -1.f : 1.f;
	const float X = Index < 2 ? Sign * (12.f + 8.5f * Index) : Sign * 30.5f;
	const float Yaw = Index == 2 ? 90.f : FMath::FRandRange(-4.f, 4.f);
	const FVector P(X, -4.f, TableTop + 0.2f * Index);
	M->SetRelativeLocationAndRotation(P, FRotator(0.f, Yaw, 0.f));
	M->SetRelativeScale3D(FVector(0.063f, 0.088f, 0.003f));
	M->RegisterComponent();
	M->SetComponentTickEnabled(false);
	Cards.Add(M);
	static const TCHAR* Ranks[13] = { TEXT("A"), TEXT("2"), TEXT("3"), TEXT("4"), TEXT("5"), TEXT("6"), TEXT("7"), TEXT("8"), TEXT("9"),
		TEXT("10"), TEXT("J"), TEXT("Q"), TEXT("K") };
	const float A = ChairAngle(Chair);
	const FVector ToReader = FVector(185.f * FMath::Cos(A), -105.f * FMath::Sin(A), 0.f).GetSafeNormal();
	UTextRenderComponent* L = NewObject<UTextRenderComponent>(this);
	L->SetupAttachment(Root);
	L->SetText(FText::FromString(Ranks[Card % 13]));
	L->SetWorldSize(3.4f);
	L->SetHorizontalAlignment(EHTA_Center);
	L->SetVerticalAlignment(EVRTA_TextCenter);
	const int32 Suit = (Card / 13) % 4;
	L->SetTextRenderColor(Suit == 1 || Suit == 2 ? FColor(180, 20, 25) : FColor(15, 15, 18));
	L->SetRelativeLocationAndRotation(P + FVector(0.f, 0.f, 0.4f), FRotationMatrix::MakeFromXZ(FVector::UpVector, -ToReader).Rotator());
	L->SetCastShadow(false);
	L->RegisterComponent();
	Labels.Add(L);
}

void ACasinoBaccarat::UpdateChipSpot()
{
	if (!Chips) { return; }
	const float A = ChairAngle(Chair);
	float Rx = 88.f, Ry = 38.5f;   // Banker box (SM_Casino_Baccarat accent circle)
	if (BetSide == CasinoMath::EBaccaratBet::Player) { Rx = 110.f; Ry = 55.f; }
	else if (BetSide == CasinoMath::EBaccaratBet::Tie) { Rx = 66.f; Ry = 24.f; }
	Chips->SetRelativeLocation(FVector(Rx * FMath::Cos(A), -Ry * FMath::Sin(A), TableTop));
}

void ACasinoBaccarat::ClearTable()
{
	for (UStaticMeshComponent* M : Cards)
	{
		if (M) { M->DestroyComponent(); }
	}
	Cards.Reset();
	for (UTextRenderComponent* L : Labels)
	{
		if (L) { L->DestroyComponent(); }
	}
	Labels.Reset();
	if (Chips) { Chips->SetVisibility(false); }
}

void ACasinoBaccarat::ChangeSide(int32 Dir)
{
	if (!bSeated || (Phase != EPhase::Idle && Phase != EPhase::Done)) { return; }
	const int32 N = int32(CasinoMath::EBaccaratBet::Count);
	BetSide = CasinoMath::EBaccaratBet((int32(BetSide) + Dir + N) % N);
	Refresh();
}

void ACasinoBaccarat::ChangeBet(int32 Dir)
{
	if (!bSeated || (Phase != EPhase::Idle && Phase != EPhase::Done)) { return; }
	BetIdx = FMath::Clamp(BetIdx + Dir, 0, CasinoMath::NumBetSteps - 1);
	Refresh();
}

void ACasinoBaccarat::Deal()
{
	if (!bSeated || (Phase != EPhase::Idle && Phase != EPhase::Done)) { return; }
	UCasinoSubsystem* C = UCasinoSubsystem::Get(this);
	const int32 Want = CasinoMath::BetSteps[BetIdx];
	if (!C) { return; }
	if (C->GetChips() < Want)
	{
		ResultLine = FText::FromString(TEXT("チップが足りません（出港と寄港地で 500 補充）"));
		ResultColor = FLinearColor(1.f, 0.45f, 0.35f);
		Refresh();
		return;
	}
	ClearTable();
	C->SetChips(C->GetChips() - Want);
	Bet = Want;
	PlayerCards.Reset();
	BankerCards.Reset();
	Phase = EPhase::Dealing;
	DealStep = 0;
	DrawStep = 0;
	PlayerThird = -1;
	T = 0.f;
	ResultLine = FText::GetEmpty();
	UpdateChipSpot();
	if (Chips) { Chips->SetVisibility(true); }
	if (Dealer.IsValid()) { Dealer->Gesture(TEXT("DealerDeal")); }
	UE_LOG(LogTemp, Log, TEXT("Casino: baccarat deal, bet %s %d, chips %lld"), BetShort(BetSide), Bet, C->GetChips());
	Refresh();
}

void ACasinoBaccarat::Finish()
{
	const int32 Pt = CasinoMath::BacTotal(PlayerCards.GetData(), PlayerCards.Num());
	const int32 Bt = CasinoMath::BacTotal(BankerCards.GetData(), BankerCards.Num());
	const CasinoMath::EBaccaratWinner Win = CasinoMath::BacWinner(Pt, Bt);
	const int64 Back = CasinoMath::BacReturn(BetSide, Win, Bet);
	UCasinoSubsystem* C = UCasinoSubsystem::Get(this);
	if (C && Back > 0) { C->SetChips(C->GetChips() + Back); }
	History.Add(Win);
	if (History.Num() > 12) { History.RemoveAt(0); }
	const TCHAR* WinStr = Win == CasinoMath::EBaccaratWinner::Player ? TEXT("プレイヤーの勝ち")
		: (Win == CasinoMath::EBaccaratWinner::Banker ? TEXT("バンカーの勝ち") : TEXT("タイ（引き分け）"));
	if (Back > Bet)
	{
		ResultLine = FText::FromString(FString::Printf(TEXT("%s（%d 対 %d）　当たり！ ＋%lld チップ"), WinStr, Pt, Bt, Back));
		ResultColor = Gold;
		if (Dealer.IsValid()) { Dealer->Gesture(TEXT("Bow")); }
	}
	else if (Back == Bet)
	{
		ResultLine = FText::FromString(FString::Printf(TEXT("%s（%d 対 %d）　賭け金が戻る"), WinStr, Pt, Bt));
		ResultColor = FLinearColor(0.85f, 0.9f, 1.f);
	}
	else
	{
		ResultLine = FText::FromString(FString::Printf(TEXT("%s（%d 対 %d）　はずれ"), WinStr, Pt, Bt));
		ResultColor = FLinearColor(0.7f, 0.7f, 0.7f);
	}
	UE_LOG(LogTemp, Log, TEXT("Casino: baccarat P %d vs B %d, bet %s %d back %lld chips %lld"),
		Pt, Bt, BetShort(BetSide), Bet, Back, C ? C->GetChips() : 0);
	Phase = EPhase::Done;
	T = 0.f;
	Bet = 0;
	Refresh();
}

void ACasinoBaccarat::Tick(float Dt)
{
	Super::Tick(Dt);
	T += Dt;
	if (Phase == EPhase::Dealing && T >= CardStep)
	{
		T = 0.f;
		// player 1, banker 1, player 2, banker 2
		const int32 Card = Draw();
		const bool bBanker = DealStep % 2 == 1;
		TArray<int32>& Hand = bBanker ? BankerCards : PlayerCards;
		Hand.Add(Card);
		PlaceCard(bBanker, Hand.Num() - 1, Card);
		if (++DealStep == 4)
		{
			const int32 P2 = CasinoMath::BacTotal(PlayerCards.GetData(), 2);
			const int32 B2 = CasinoMath::BacTotal(BankerCards.GetData(), 2);
			if (CasinoMath::BacIsNatural(P2, B2))
			{
				Finish();
				return;
			}
			Phase = EPhase::Drawing;
			DrawStep = 0;
		}
		Refresh();
	}
	else if (Phase == EPhase::Drawing && T >= DrawWait)
	{
		T = 0.f;
		const int32 P2 = CasinoMath::BacTotal(PlayerCards.GetData(), 2);
		const int32 B2 = CasinoMath::BacTotal(BankerCards.GetData(), 2);
		if (DrawStep == 0)
		{
			DrawStep = 1;
			if (CasinoMath::BacPlayerDraws(P2, B2))
			{
				PlayerThird = Draw();
				PlayerCards.Add(PlayerThird);
				PlaceCard(false, 2, PlayerThird);
				Refresh();
				return;
			}
			// player stood on 6 or 7: check banker right away on the same beat
		}
		if (DrawStep == 1)
		{
			DrawStep = 2;
			if (CasinoMath::BacBankerDraws(P2, B2, PlayerThird))
			{
				const int32 Card = Draw();
				BankerCards.Add(Card);
				PlaceCard(true, 2, Card);
				Refresh();
				return;
			}
		}
		Finish();
	}
	if (Chips && Chips->IsVisible())
	{
		const float H = FMath::Clamp(Bet / 10.f, 1.f, 20.f) * 0.33f;
		Chips->SetRelativeScale3D(FVector(0.04f, 0.04f, H / 100.f));
		FVector L = Chips->GetRelativeLocation();
		L.Z = TableTop + H * 0.5f;
		Chips->SetRelativeLocation(L);
	}
}

void ACasinoBaccarat::Refresh()
{
	if (!Ui) { return; }
	auto Hand = [](const TArray<int32>& H)
	{
		FString S;
		for (int32 I = 0; I < H.Num(); ++I)
		{
			S += (I ? TEXT("  ") : TEXT("")) + ACasinoBlackjack::CardName(H[I]);
		}
		return S;
	};
	const bool bNat = PlayerCards.Num() == 2 && BankerCards.Num() == 2
		&& CasinoMath::BacIsNatural(CasinoMath::BacTotal(PlayerCards.GetData(), 2), CasinoMath::BacTotal(BankerCards.GetData(), 2));
	FString B = TEXT("バンカー：");
	if (BankerCards.Num() == 0) { B += TEXT("―"); }
	else
	{
		const int32 V = CasinoMath::BacTotal(BankerCards.GetData(), BankerCards.Num());
		B += Hand(BankerCards) + FString::Printf(TEXT("　（%d%s）"), V, bNat && V >= 8 ? TEXT("・ナチュラル") : TEXT(""));
	}
	FString P = TEXT("プレイヤー：");
	if (PlayerCards.Num() == 0) { P += TEXT("―"); }
	else
	{
		const int32 V = CasinoMath::BacTotal(PlayerCards.GetData(), PlayerCards.Num());
		P += Hand(PlayerCards) + FString::Printf(TEXT("　（%d%s）"), V, bNat && V >= 8 ? TEXT("・ナチュラル") : TEXT(""));
	}
	const UCasinoSubsystem* C = UCasinoSubsystem::Get(this);
	const FString Info = FString::Printf(TEXT("賭け先：%s　賭け %d　　手持ち %s チップ"),
		BetLabel(BetSide), Bet > 0 ? Bet : CasinoMath::BetSteps[BetIdx],
		C ? *FText::AsNumber(C->GetChips()).ToString() : TEXT("-"));
	FString Hist = TEXT("直近：");
	if (History.Num() == 0) { Hist += TEXT("―"); }
	else
	{
		for (int32 I = 0; I < History.Num(); ++I)
		{
			Hist += (I ? TEXT("  ") : TEXT(""));
			Hist += History[I] == CasinoMath::EBaccaratWinner::Player ? TEXT("P")
				: (History[I] == CasinoMath::EBaccaratWinner::Banker ? TEXT("B") : TEXT("T"));
		}
	}
	Ui->SetLines(FText::FromString(B), FText::FromString(P), FText::FromString(Info), FText::FromString(Hist));
	Ui->SetResult(ResultLine, ResultColor);
	Ui->SetHelp(FText::FromString(
		TEXT("スペース：配る　←→：賭け先（プレイヤー／バンカー／タイ）　↑↓：賭け金（10〜200）　マウス：見回す　E：席を立つ\n9 に近いほうが勝ち。10・J・Q・K は 0、A は 1、合計の 1 の位で勝負（引き分けはタイ以外は返金）")));
}

void ACasinoBaccarat::Sit(APlayerController* PC, int32 InChair)
{
	if (!PC) { return; }
	bSeated = true;
	if (Phase == EPhase::Idle || Phase == EPhase::Done)
	{
		Chair = InChair;
		ClearTable();
	}
	if (!Ui) { Ui = CreateWidget<UCasinoBaccaratWidget>(PC, UCasinoBaccaratWidget::StaticClass()); }
	if (Ui && !Ui->IsInViewport()) { Ui->AddToViewport(60); }
	Refresh();
}

void ACasinoBaccarat::Stand()
{
	bSeated = false;
	if (Ui) { Ui->RemoveFromParent(); }
}
