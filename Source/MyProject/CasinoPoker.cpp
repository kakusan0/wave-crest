#include "CasinoPoker.h"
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
	constexpr float TableTop = 90.6f;          // felt (SM_Casino_Stud: top 0.9 m)
	const FVector2D Centre(0.f, -40.f);        // chairs' arc centre (mesh-local)
	const FVector ShoeOrigin(74.f, -21.f, TableTop + 4.f);
	constexpr float CardStep = 0.18f;          // seconds between dealt cards
	constexpr float RevealWait = 0.65f;
	const FLinearColor Gold(1.f, 0.82f, 0.4f);

	float ChairAngle(int32 K) { return PI + PI * (K + 0.5f) / 5.f; }
}

// ---------------------------------------------------------------------------------------------- the panel

UTextBlock* UCasinoPokerWidget::MakeText(int32 Size, const FLinearColor& Color)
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

TSharedRef<SWidget> UCasinoPokerWidget::RebuildWidget()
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
		Title->SetText(FText::FromString(TEXT("カリビアンスタッド・ポーカー（ディーラーは A・K 以上で成立・レイズはアンティの 2 倍）")));
		Col->AddChildToVerticalBox(Title);
		DealerText = MakeText(21, FLinearColor(0.95f, 0.95f, 0.95f));
		Col->AddChildToVerticalBox(DealerText)->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
		PlayerText = MakeText(22, FLinearColor(1.f, 0.95f, 0.8f));
		Col->AddChildToVerticalBox(PlayerText)->SetPadding(FMargin(0.f, 2.f));
		InfoText = MakeText(17, FLinearColor(0.9f, 0.9f, 0.9f));
		Col->AddChildToVerticalBox(InfoText);
		TableText = MakeText(14, FLinearColor(0.8f, 0.86f, 0.82f));
		Col->AddChildToVerticalBox(TableText)->SetPadding(FMargin(0.f, 2.f));
		ResultText = MakeText(21, Gold);
		Col->AddChildToVerticalBox(ResultText)->SetPadding(FMargin(0.f, 3.f));
		HelpText = MakeText(15, FLinearColor(0.85f, 0.85f, 0.85f));
		Col->AddChildToVerticalBox(HelpText)->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
	}
	return Super::RebuildWidget();
}

void UCasinoPokerWidget::SetLines(const FText& D, const FText& P, const FText& I, const FText& Tb)
{
	if (DealerText) { DealerText->SetText(D); }
	if (PlayerText) { PlayerText->SetText(P); }
	if (InfoText) { InfoText->SetText(I); }
	if (TableText) { TableText->SetText(Tb); }
}

void UCasinoPokerWidget::SetResult(const FText& Text, const FLinearColor& Color)
{
	if (ResultText)
	{
		ResultText->SetText(Text);
		ResultText->SetColorAndOpacity(FSlateColor(Color));
	}
}

void UCasinoPokerWidget::SetHelp(const FText& Text)
{
	if (HelpText) { HelpText->SetText(Text); }
}

// ---------------------------------------------------------------------------------------------- the table

ACasinoPoker::ACasinoPoker()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
}

FString ACasinoPoker::HandName(CasinoMath::EStudHand H)
{
	switch (H)
	{
	case CasinoMath::EStudHand::RoyalFlush: return TEXT("ロイヤルフラッシュ");
	case CasinoMath::EStudHand::StraightFlush: return TEXT("ストレートフラッシュ");
	case CasinoMath::EStudHand::FourOfAKind: return TEXT("フォーカード");
	case CasinoMath::EStudHand::FullHouse: return TEXT("フルハウス");
	case CasinoMath::EStudHand::Flush: return TEXT("フラッシュ");
	case CasinoMath::EStudHand::Straight: return TEXT("ストレート");
	case CasinoMath::EStudHand::ThreeOfAKind: return TEXT("スリーカード");
	case CasinoMath::EStudHand::TwoPair: return TEXT("ツーペア");
	case CasinoMath::EStudHand::OnePair: return TEXT("ワンペア");
	default: return TEXT("ハイカード");
	}
}

void ACasinoPoker::ChairSeats(const FTransform& TableXf, float FloorZ, TArray<FVector>& Pos, TArray<float>& Yaw)
{
	ACasinoBlackjack::ChairSeats(TableXf, FloorZ, Pos, Yaw);
}

FVector ACasinoPoker::ChairCardSpot(int32 Index) const
{
	const float A = ChairAngle(Chair);
	const FVector2D D = FVector2D(FMath::Cos(A), -0.84f * FMath::Sin(A)).GetSafeNormal();
	const FVector2D Side(-D.Y, D.X);
	const FVector2D P = Centre + FVector2D(56.f * FMath::Cos(A), -46.f * FMath::Sin(A))
		+ Side * (5.2f * (Index - 2)) - D * (0.6f * Index);
	return FVector(P.X, P.Y, TableTop + 0.18f * Index);
}

FVector ACasinoPoker::ChairChipSpot(bool bRaiseStack) const
{
	const float A = ChairAngle(Chair);
	const FVector2D D = FVector2D(FMath::Cos(A), -0.84f * FMath::Sin(A)).GetSafeNormal();
	const FVector2D Side(-D.Y, D.X);
	const FVector2D P = Centre + FVector2D(75.f * FMath::Cos(A), -62.f * FMath::Sin(A))
		+ Side * (bRaiseStack ? 7.f : -7.f);
	return FVector(P.X, P.Y, TableTop);
}

ACasinoPoker* ACasinoPoker::Spawn(UWorld* World, USceneComponent* ShipBody, const FTransform& TableXf)
{
	if (!World || !ShipBody)
	{
		return nullptr;
	}
	const FTransform ShipX(ShipBody->GetComponentQuat(), ShipBody->GetComponentLocation());
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACasinoPoker* B = World->SpawnActor<ACasinoPoker>(ACasinoPoker::StaticClass(), TableXf * ShipX, SP);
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
		B->BackMat = Make(FColor(22, 55, 115), 0.5f);
		B->ChipMat = Make(FColor(210, 170, 60), 0.3f);
		B->SuitRedMat = Make(FColor(185, 24, 28), 0.45f);
		B->SuitBlackMat = Make(FColor(20, 20, 24), 0.45f);
	}
	UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	auto MakeChip = [&]()
	{
		UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(B);
		M->SetupAttachment(B->Root);
		M->SetStaticMesh(Cyl);
		M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		M->SetMaterial(0, B->ChipMat);
		M->SetVisibility(false);
		M->RegisterComponent();
		return M;
	};
	B->AnteChips = MakeChip();
	B->RaiseChips = MakeChip();
	return B;
}

void ACasinoPoker::EndPlay(const EEndPlayReason::Type Reason)
{
	const int32 TotalBet = Ante + RaiseBet;
	if (TotalBet > 0 && Phase != EPhase::Done && Phase != EPhase::Idle)
	{
		if (UCasinoSubsystem* C = UCasinoSubsystem::Get(this))
		{
			C->SetChips(C->GetChips() + TotalBet);
		}
		Ante = RaiseBet = 0;
	}
	Stand();
	Super::EndPlay(Reason);
}

void ACasinoPoker::PlaceCard(bool bDealer, int32 Index, int32 Card, bool bFaceDown)
{
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this);
	M->SetupAttachment(Root);
	M->SetStaticMesh(Cube);
	M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	M->SetCastShadow(false);
	M->SetMaterial(0, bFaceDown ? BackMat.Get() : FaceMat.Get());
	FVector P;
	float Yaw;
	if (bDealer)
	{
		P = FVector(-18.f + 9.f * Index, -14.f, TableTop + 0.18f * Index);
		Yaw = 90.f;
	}
	else
	{
		P = ChairCardSpot(Index);
		const float A = ChairAngle(Chair);
		Yaw = FMath::RadiansToDegrees(FMath::Atan2(-0.84f * FMath::Sin(A), FMath::Cos(A))) - 90.f + FMath::FRandRange(-3.f, 3.f);
	}
	M->SetRelativeLocationAndRotation(ShoeOrigin, FRotator(0.f, Yaw, 0.f));
	M->SetRelativeScale3D(FVector(0.063f, 0.088f, 0.003f));
	M->RegisterComponent();
	M->SetComponentTickEnabled(false);
	Cards.Add(M);

	const int32 Rank = Card % 13;
	const int32 Suit = (Card / 13) % 4;
	const bool bRed = Suit == 1 || Suit == 2;
	const FRotator CardRot(0.f, Yaw, 0.f);
	const FVector BadgeOff = CardRot.RotateVector(FVector(-1.8f, -2.8f, 0.22f));
	UStaticMeshComponent* Badge = NewObject<UStaticMeshComponent>(this);
	Badge->SetupAttachment(Root);
	Badge->SetStaticMesh(Cube);
	Badge->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Badge->SetCastShadow(false);
	Badge->SetMaterial(0, bRed ? SuitRedMat.Get() : SuitBlackMat.Get());
	Badge->SetRelativeLocationAndRotation(ShoeOrigin + BadgeOff, FRotator(0.f, Yaw + (bRed ? 45.f : 0.f), 0.f));
	Badge->SetRelativeScale3D(FVector(0.011f, 0.011f, 0.0015f));
	Badge->SetVisibility(!bFaceDown);
	Badge->RegisterComponent();
	Badge->SetComponentTickEnabled(false);
	Cards.Add(Badge);

	UStaticMeshComponent* Frame = nullptr;
	if (Rank >= 10)
	{
		Frame = NewObject<UStaticMeshComponent>(this);
		Frame->SetupAttachment(Root);
		Frame->SetStaticMesh(Cube);
		Frame->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Frame->SetCastShadow(false);
		Frame->SetMaterial(0, ChipMat.Get());
		Frame->SetRelativeLocationAndRotation(ShoeOrigin - FVector(0.f, 0.f, 0.08f), CardRot);
		Frame->SetRelativeScale3D(FVector(0.069f, 0.094f, 0.002f));
		Frame->SetVisibility(!bFaceDown);
		Frame->RegisterComponent();
		Frame->SetComponentTickEnabled(false);
		Cards.Add(Frame);
	}

	static const TCHAR* Ranks[13] = { TEXT("A"), TEXT("2"), TEXT("3"), TEXT("4"), TEXT("5"), TEXT("6"), TEXT("7"), TEXT("8"), TEXT("9"),
		TEXT("10"), TEXT("J"), TEXT("Q"), TEXT("K") };
	const float A = ChairAngle(Chair);
	const FVector ToReader = FVector(FMath::Cos(A), -0.84f * FMath::Sin(A), 0.f).GetSafeNormal();
	UTextRenderComponent* L = NewObject<UTextRenderComponent>(this);
	L->SetupAttachment(Root);
	L->SetText(FText::FromString(Ranks[Rank]));
	L->SetWorldSize(3.4f);
	L->SetHorizontalAlignment(EHTA_Center);
	L->SetVerticalAlignment(EVRTA_TextCenter);
	L->SetTextRenderColor(bRed ? FColor(180, 20, 25) : FColor(15, 15, 18));
	L->SetRelativeLocationAndRotation(ShoeOrigin + FVector(0.f, 0.f, 0.4f), FRotationMatrix::MakeFromXZ(FVector::UpVector, -ToReader).Rotator());
	L->SetCastShadow(false);
	L->SetVisibility(!bFaceDown);
	L->RegisterComponent();
	Labels.Add(L);

	if (bFaceDown)
	{
		M->ComponentTags.Add(TEXT("Hole"));
		Badge->ComponentTags.Add(TEXT("HoleDecor"));
		if (Frame) { Frame->ComponentTags.Add(TEXT("HoleDecor")); }
		L->ComponentTags.Add(TEXT("Hole"));
	}

	FCardAnim Anim;
	Anim.Card = M;
	Anim.Label = L;
	Anim.Badge = Badge;
	Anim.Frame = Frame;
	Anim.Start = ShoeOrigin;
	Anim.Goal = P;
	Anim.BadgeOff = BadgeOff;
	CardAnims.Add(Anim);
}

void ACasinoPoker::ClearTable()
{
	CardAnims.Reset();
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
	if (AnteChips) { AnteChips->SetVisibility(false); }
	if (RaiseChips) { RaiseChips->SetVisibility(false); }
}

void ACasinoPoker::Space()
{
	if (!bSeated) { return; }
	if (Phase == EPhase::Idle || Phase == EPhase::Done) { Deal(); }
	else if (Phase == EPhase::Decision) { Raise(); }
}

void ACasinoPoker::Side(int32 Dir)
{
	if (!bSeated || Phase != EPhase::Decision) { return; }
	if (Dir < 0) { Raise(); }
	else { Fold(); }
}

void ACasinoPoker::ChangeBet(int32 Dir)
{
	if (!bSeated || (Phase != EPhase::Idle && Phase != EPhase::Done)) { return; }
	BetIdx = FMath::Clamp(BetIdx + Dir, 0, CasinoMath::NumBetSteps - 1);
	Refresh();
}

void ACasinoPoker::Deal()
{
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
	Ante = Want;
	RaiseBet = 0;
	PlayerShown = 0;
	DealerShown = 0;
	bDealerRevealed = false;
	bPlayerRaised = false;
	DealStep = 0;
	T = 0.f;
	ResultLine = FText::GetEmpty();

	// shuffle a fresh 52-card deck using the casino RNG (Casino.Seed repeats tests)
	int32 Deck[52];
	for (int32 I = 0; I < 52; ++I) { Deck[I] = I; }
	for (int32 I = 51; I > 0; --I)
	{
		const int32 J = C->RandRange(0, I);
		Swap(Deck[I], Deck[J]);
	}
	int32 Pos = 0;
	for (int32 I = 0; I < 5; ++I) { PlayerCards[I] = Deck[Pos++]; }
	for (int32 I = 0; I < 5; ++I) { DealerCards[I] = Deck[Pos++]; }

	// deal hands to NPCs at the same table (up to 4) and compute their raise/fold choices
	NpcHands.Reset();
	const int32 NumGuests = FMath::Min(Guests.Num(), 4);
	int32 NpcRaiseCount = 0;
	for (int32 G = 0; G < NumGuests && Pos + 5 <= 52; ++G)
	{
		FNpcHand H;
		for (int32 I = 0; I < 5; ++I) { H.Cards[I] = Deck[Pos++]; }
		H.Personality = G % 3;   // 0 basic, 1 cautious, 2 bold
		H.bRaised = CasinoMath::StudNpcRaises(H.Cards, DealerCards[0], H.Personality);
		NpcRaiseCount += H.bRaised ? 1 : 0;
		NpcHands.Add(H);
	}
	NpcSummary = NumGuests > 0
		? FString::Printf(TEXT("他の客（%d 人）：%d 人レイズ・%d 人降りる"), NumGuests, NpcRaiseCount, NumGuests - NpcRaiseCount)
		: TEXT("他の客：なし");

	if (AnteChips)
	{
		AnteChips->SetRelativeLocation(ChairChipSpot(false));
		AnteChips->SetVisibility(true);
	}
	if (Dealer.IsValid()) { Dealer->Gesture(TEXT("DealerDeal")); }
	Phase = EPhase::Dealing;
	UE_LOG(LogTemp, Log, TEXT("Casino: poker deal, ante %d, chips %lld"), Ante, C->GetChips());
	Refresh();
}

void ACasinoPoker::Raise()
{
	if (!bSeated || Phase != EPhase::Decision) { return; }
	UCasinoSubsystem* C = UCasinoSubsystem::Get(this);
	if (!C) { return; }
	const int32 Need = Ante * 2;
	if (C->GetChips() < Need)
	{
		ResultLine = FText::FromString(FString::Printf(TEXT("レイズには %d チップ必要です（→ で降りる）"), Need));
		ResultColor = FLinearColor(1.f, 0.45f, 0.35f);
		Refresh();
		return;
	}
	C->SetChips(C->GetChips() - Need);
	RaiseBet = Need;
	bPlayerRaised = true;
	if (RaiseChips)
	{
		RaiseChips->SetRelativeLocation(ChairChipSpot(true));
		RaiseChips->SetVisibility(true);
	}
	UE_LOG(LogTemp, Log, TEXT("Casino: poker raise %d, chips %lld"), RaiseBet, C->GetChips());
	Phase = EPhase::Reveal;
	T = 0.f;
	ResultLine = FText::GetEmpty();
	Refresh();
}

void ACasinoPoker::Fold()
{
	if (!bSeated || Phase != EPhase::Decision) { return; }
	UE_LOG(LogTemp, Log, TEXT("Casino: poker fold, ante %d lost"), Ante);
	RevealAll();
	Finish(false);
}

void ACasinoPoker::RevealAll()
{
	if (bDealerRevealed) { return; }
	bDealerRevealed = true;
	for (UStaticMeshComponent* M : Cards)
	{
		if (M && M->ComponentHasTag(TEXT("Hole"))) { M->SetMaterial(0, FaceMat); }
		if (M && M->ComponentHasTag(TEXT("HoleDecor"))) { M->SetVisibility(true); }
	}
	for (UTextRenderComponent* L : Labels)
	{
		if (L && L->ComponentHasTag(TEXT("Hole"))) { L->SetVisibility(true); }
	}
}

void ACasinoPoker::Finish(bool bRaised)
{
	RevealAll();
	const int64 Back = CasinoMath::StudReturn(PlayerCards, DealerCards, Ante, bRaised);
	const int64 Staked = Ante + RaiseBet;
	UCasinoSubsystem* C = UCasinoSubsystem::Get(this);
	if (C && Back > 0) { C->SetChips(C->GetChips() + Back); }
	const CasinoMath::FStudEval PE = CasinoMath::EvaluateStud(PlayerCards);
	const CasinoMath::FStudEval DE = CasinoMath::EvaluateStud(DealerCards);
	const bool bQual = CasinoMath::StudDealerQualifies(DealerCards);

	// settle NPCs and trigger their cheer / sad reactions
	int32 NpcWins = 0, NpcRaised = 0;
	for (int32 G = 0; G < NpcHands.Num(); ++G)
	{
		const FNpcHand& H = NpcHands[G];
		if (!H.bRaised) { continue; }
		++NpcRaised;
		const int64 NB = CasinoMath::StudReturn(H.Cards, DealerCards, 10, true);
		if (NB > 30)
		{
			++NpcWins;
			if (Guests.IsValidIndex(G) && Guests[G].IsValid()) { Guests[G]->Gesture(TEXT("SitChairCheer")); }
		}
		else if (NB == 0)
		{
			if (Guests.IsValidIndex(G) && Guests[G].IsValid()) { Guests[G]->Gesture(TEXT("SitChairSad")); }
		}
	}
	if (NpcHands.Num() > 0)
	{
		NpcSummary = FString::Printf(TEXT("他の客：%d 人レイズ → %d 人勝ち"), NpcRaised, NpcWins);
	}

	FString Why;
	if (!bRaised)
	{
		Why = TEXT("降りた（アンティを失う）");
	}
	else if (!bQual)
	{
		Why = TEXT("ディーラー不成立（アンティ勝ち・レイズ返金）");
	}
	else if (PE.Score > DE.Score)
	{
		const int32 Mul = CasinoMath::StudRaisePay(PE.Hand);
		Why = FString::Printf(TEXT("%sで勝ち！（レイズ %d 倍）"), *HandName(PE.Hand), Mul);
	}
	else if (PE.Score == DE.Score)
	{
		Why = TEXT("引き分け（賭け金が戻る）");
	}
	else
	{
		Why = FString::Printf(TEXT("ディーラーの%sに負け"), *HandName(DE.Hand));
	}
	ResultLine = FText::FromString(Back > Staked
		? FString::Printf(TEXT("%s　＋%lld チップ"), *Why, Back)
		: Why);
	ResultColor = Back > Staked ? Gold : (Back == Staked && bRaised ? FLinearColor(0.85f, 0.9f, 1.f) : FLinearColor(0.7f, 0.7f, 0.7f));
	UE_LOG(LogTemp, Log, TEXT("Casino: poker %s vs %s (qual=%d), %s staked %lld back %lld chips %lld"),
		*HandName(PE.Hand), *HandName(DE.Hand), bQual ? 1 : 0, bRaised ? TEXT("raise") : TEXT("fold"),
		Staked, Back, C ? C->GetChips() : 0);
	if (Dealer.IsValid() && Back > Staked) { Dealer->Gesture(TEXT("Bow")); }
	Phase = EPhase::Done;
	T = 0.f;
	Ante = RaiseBet = 0;
	Refresh();
}

void ACasinoPoker::Tick(float Dt)
{
	Super::Tick(Dt);
	for (int32 I = CardAnims.Num() - 1; I >= 0; --I)
	{
		FCardAnim& A = CardAnims[I];
		A.T += Dt;
		const float U = FMath::SmoothStep(0.f, 1.f, FMath::Clamp(A.T / A.Dur, 0.f, 1.f));
		const FVector Pos = FMath::Lerp(A.Start, A.Goal, U) + FVector(0.f, 0.f, 1.8f * FMath::Sin(PI * U));
		if (A.Card.IsValid()) { A.Card->SetRelativeLocation(Pos); }
		if (A.Label.IsValid()) { A.Label->SetRelativeLocation(Pos + FVector(0.f, 0.f, 0.4f)); }
		if (A.Badge.IsValid()) { A.Badge->SetRelativeLocation(Pos + A.BadgeOff); }
		if (A.Frame.IsValid()) { A.Frame->SetRelativeLocation(Pos - FVector(0.f, 0.f, 0.08f)); }
		if (A.T >= A.Dur) { CardAnims.RemoveAtSwap(I); }
	}
	T += Dt;
	if (Phase == EPhase::Dealing && T >= CardStep)
	{
		T = 0.f;
		// deal 5 cards to player (steps 0..4) then 5 to dealer (steps 5..9; only dealer's 1st is face up)
		if (DealStep < 5)
		{
			PlaceCard(false, DealStep, PlayerCards[DealStep], false);
			PlayerShown = DealStep + 1;
		}
		else
		{
			const int32 Di = DealStep - 5;
			PlaceCard(true, Di, DealerCards[Di], Di > 0);
			DealerShown = Di + 1;
		}
		if (++DealStep == 10)
		{
			Phase = EPhase::Decision;
		}
		Refresh();
	}
	else if (Phase == EPhase::Reveal && T >= RevealWait)
	{
		Finish(true);
	}
	auto SizeStack = [&](UStaticMeshComponent* M, int32 Val)
	{
		if (M && M->IsVisible())
		{
			const float H = FMath::Clamp(Val / 10.f, 1.f, 24.f) * 0.33f;
			M->SetRelativeScale3D(FVector(0.04f, 0.04f, H / 100.f));
			FVector L = M->GetRelativeLocation();
			L.Z = TableTop + H * 0.5f;
			M->SetRelativeLocation(L);
		}
	};
	SizeStack(AnteChips, Ante > 0 ? Ante : CasinoMath::BetSteps[BetIdx]);
	SizeStack(RaiseChips, RaiseBet > 0 ? RaiseBet : CasinoMath::BetSteps[BetIdx] * 2);
}

void ACasinoPoker::Refresh()
{
	if (!Ui) { return; }
	FString D = TEXT("ディーラー：");
	if (DealerShown == 0) { D += TEXT("―"); }
	else
	{
		for (int32 I = 0; I < DealerShown; ++I)
		{
			D += (I ? TEXT("  ") : TEXT("")) + (I > 0 && !bDealerRevealed ? FString(TEXT("■")) : ACasinoBlackjack::CardName(DealerCards[I]));
		}
		if (bDealerRevealed)
		{
			const CasinoMath::FStudEval DE = CasinoMath::EvaluateStud(DealerCards);
			const bool bQ = CasinoMath::StudDealerQualifies(DealerCards);
			D += FString::Printf(TEXT("　（%s%s）"), *HandName(DE.Hand), bQ ? TEXT("") : TEXT("・不成立"));
		}
	}
	FString P = TEXT("あなた：");
	if (PlayerShown == 0) { P += TEXT("―"); }
	else
	{
		for (int32 I = 0; I < PlayerShown; ++I)
		{
			P += (I ? TEXT("  ") : TEXT("")) + ACasinoBlackjack::CardName(PlayerCards[I]);
		}
		if (PlayerShown == 5)
		{
			P += FString::Printf(TEXT("　（%s）"), *HandName(CasinoMath::EvaluateStud(PlayerCards).Hand));
		}
	}
	const UCasinoSubsystem* C = UCasinoSubsystem::Get(this);
	const int32 CurAnte = Ante > 0 ? Ante : CasinoMath::BetSteps[BetIdx];
	const FString Info = FString::Printf(TEXT("アンティ %d%s　　手持ち %s チップ"),
		CurAnte, RaiseBet > 0 ? *FString::Printf(TEXT(" ＋ レイズ %d"), RaiseBet) : TEXT(""),
		C ? *FText::AsNumber(C->GetChips()).ToString() : TEXT("-"));
	Ui->SetLines(FText::FromString(D), FText::FromString(P), FText::FromString(Info), FText::FromString(NpcSummary));
	Ui->SetResult(ResultLine, ResultColor);
	const bool bDec = Phase == EPhase::Decision;
	Ui->SetHelp(FText::FromString(bDec
		? FString::Printf(TEXT("スペース／←：レイズ（＋%d チップで勝負）　→／BackSpace：降りる　E：席を立つ"), Ante * 2)
		: TEXT("スペース：配る　↑↓：アンティ（10〜200）　マウス：見回す　E：席を立つ\nワンペア 1 倍・ツーペア 2 倍・スリーカード 3 倍・ストレート 4 倍・フラッシュ 5 倍・フルハウス 7 倍・フォーカード 20 倍")));
}

void ACasinoPoker::Sit(APlayerController* PC, int32 InChair)
{
	if (!PC) { return; }
	bSeated = true;
	if (Phase == EPhase::Idle || Phase == EPhase::Done)
	{
		Chair = InChair;
		ClearTable();
	}
	if (!Ui) { Ui = CreateWidget<UCasinoPokerWidget>(PC, UCasinoPokerWidget::StaticClass()); }
	if (Ui && !Ui->IsInViewport()) { Ui->AddToViewport(60); }
	Refresh();
}

void ACasinoPoker::Stand()
{
	if (Phase == EPhase::Decision) { Fold(); }
	bSeated = false;
	if (Ui) { Ui->RemoveFromParent(); }
}
