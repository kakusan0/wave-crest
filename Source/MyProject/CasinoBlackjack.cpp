#include "CasinoBlackjack.h"
#include "CasinoMath.h"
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
	constexpr float TableTop = 90.6f;          // felt (SM_Casino_Blackjack: top 0.9 m)
	const FVector2D Centre(0.f, -40.f);        // the chairs' arc centre (mesh-local)
	const FVector ShoeOrigin(74.f, -21.f, TableTop + 4.f);   // card shoe (SM_Casino_Blackjack: x 0.62..0.86, y -0.3..-0.12)
	constexpr float CardStep = 0.45f;          // seconds between dealt cards
	constexpr float DealerStep = 0.8f;
	const FLinearColor Gold(1.f, 0.82f, 0.4f);

	float ChairAngle(int32 K) { return PI + PI * (K + 0.5f) / 5.f; }
}

// ---------------------------------------------------------------------------------------------- the panel

UTextBlock* UCasinoBlackjackWidget::MakeText(int32 Size, const FLinearColor& Color)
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

TSharedRef<SWidget> UCasinoBlackjackWidget::RebuildWidget()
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
		CS->SetAnchors(FAnchors(0.5f, 0.82f));
		CS->SetAlignment(FVector2D(0.5f, 0.5f));
		CS->SetAutoSize(true);
		UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Panel->SetContent(Col);
		UTextBlock* Title = MakeText(17, Gold);
		Title->SetText(FText::FromString(TEXT("ブラックジャック（6 デッキ・ディーラーは 17 で止まる・ブラックジャックは 2.5 倍が戻る）")));
		Col->AddChildToVerticalBox(Title);
		DealerText = MakeText(22, FLinearColor(0.95f, 0.95f, 0.95f));
		Col->AddChildToVerticalBox(DealerText)->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
		PlayerText = MakeText(24, FLinearColor(1.f, 0.95f, 0.8f));
		Col->AddChildToVerticalBox(PlayerText)->SetPadding(FMargin(0.f, 2.f));
		InfoText = MakeText(17, FLinearColor(0.9f, 0.9f, 0.9f));
		Col->AddChildToVerticalBox(InfoText);
		ResultText = MakeText(22, Gold);
		Col->AddChildToVerticalBox(ResultText)->SetPadding(FMargin(0.f, 3.f));
		HelpText = MakeText(15, FLinearColor(0.85f, 0.85f, 0.85f));
		Col->AddChildToVerticalBox(HelpText)->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
	}
	return Super::RebuildWidget();
}

void UCasinoBlackjackWidget::SetLines(const FText& D, const FText& P, const FText& I)
{
	if (DealerText) { DealerText->SetText(D); }
	if (PlayerText) { PlayerText->SetText(P); }
	if (InfoText) { InfoText->SetText(I); }
}

void UCasinoBlackjackWidget::SetResult(const FText& Text, const FLinearColor& Color)
{
	if (ResultText)
	{
		ResultText->SetText(Text);
		ResultText->SetColorAndOpacity(FSlateColor(Color));
	}
}

void UCasinoBlackjackWidget::SetHelp(const FText& Text)
{
	if (HelpText) { HelpText->SetText(Text); }
}

// ---------------------------------------------------------------------------------------------- the table

ACasinoBlackjack::ACasinoBlackjack()
{
	PrimaryActorTick.bCanEverTick = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
}

FString ACasinoBlackjack::CardName(int32 Card)
{
	static const TCHAR* Ranks[13] = { TEXT("A"), TEXT("2"), TEXT("3"), TEXT("4"), TEXT("5"), TEXT("6"), TEXT("7"), TEXT("8"), TEXT("9"),
		TEXT("10"), TEXT("J"), TEXT("Q"), TEXT("K") };
	static const TCHAR* Suits[4] = { TEXT("♠"), TEXT("♥"), TEXT("♦"), TEXT("♣") };
	return FString(Suits[(Card / 13) % 4]) + Ranks[Card % 13];
}

void ACasinoBlackjack::ChairSeats(const FTransform& TableXf, float FloorZ, TArray<FVector>& Pos, TArray<float>& Yaw)
{
	for (int32 K = 0; K < 5; ++K)
	{
		const float A = ChairAngle(K);
		const FVector2D Off(145.f * FMath::Cos(A), -122.f * FMath::Sin(A));
		const FVector2D S = Centre + Off * (1.f + 38.f / Off.Size());
		FVector P = TableXf.TransformPosition(FVector(S.X, S.Y, 0.f));
		P.Z = FloorZ + 100.f;
		Pos.Add(P);
		const FVector2D In = Centre - S;
		Yaw.Add(FRotator::NormalizeAxis(TableXf.Rotator().Yaw + FMath::RadiansToDegrees(FMath::Atan2(In.Y, In.X))));
	}
}

FVector ACasinoBlackjack::ChairCardSpot(int32 HandIdx, int32 I) const
{
	// between the printed betting spot (0.75 R) and the table's centre
	const float A = ChairAngle(Chair);
	// overlapping fan across the player's view: each card 4.5 cm aside so every rank shows
	const FVector2D D = FVector2D(FMath::Cos(A), -0.84f * FMath::Sin(A)).GetSafeNormal();
	const FVector2D Side(-D.Y, D.X);
	const float SplitShift = NumHands == 2 ? (HandIdx == 0 ? -11.f : 11.f) : 0.f;
	const FVector2D P = Centre + FVector2D(58.f * FMath::Cos(A), -48.f * FMath::Sin(A))
		+ Side * (SplitShift + 4.5f * I - 3.f) - D * (1.5f * I);
	return FVector(P.X, P.Y, TableTop + 0.2f * I);
}

FVector ACasinoBlackjack::ChairChipSpot(int32 HandIdx) const
{
	const float A = ChairAngle(Chair);
	const FVector2D D = FVector2D(FMath::Cos(A), -0.84f * FMath::Sin(A)).GetSafeNormal();
	const FVector2D Side(-D.Y, D.X);
	const float SplitShift = NumHands == 2 ? (HandIdx == 0 ? -10.f : 10.f) : 0.f;
	const FVector2D P = Centre + FVector2D(75.f * FMath::Cos(A), -62.f * FMath::Sin(A)) + Side * SplitShift;
	return FVector(P.X, P.Y, TableTop);
}

bool ACasinoBlackjack::CanSplitNow() const
{
	return bSeated && Phase == EPhase::Player && NumHands == 1 && Hands[0].Num() == 2
		&& CasinoMath::CanSplit(Hands[0][0], Hands[0][1]);
}

ACasinoBlackjack* ACasinoBlackjack::Spawn(UWorld* World, USceneComponent* ShipBody, const FTransform& TableXf)
{
	if (!World || !ShipBody)
	{
		return nullptr;
	}
	const FTransform ShipX(ShipBody->GetComponentQuat(), ShipBody->GetComponentLocation());
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACasinoBlackjack* B = World->SpawnActor<ACasinoBlackjack>(ACasinoBlackjack::StaticClass(), TableXf * ShipX, SP);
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
		B->BackMat = Make(FColor(120, 20, 30), 0.5f);
		B->ChipMat = Make(FColor(210, 170, 60), 0.3f);
		B->SuitRedMat = Make(FColor(185, 24, 28), 0.45f);
		B->SuitBlackMat = Make(FColor(20, 20, 24), 0.45f);
	}
	UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	for (int32 H = 0; H < 2; ++H)
	{
		B->Chips[H] = NewObject<UStaticMeshComponent>(B);
		B->Chips[H]->SetupAttachment(B->Root);
		B->Chips[H]->SetStaticMesh(Cyl);
		B->Chips[H]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		B->Chips[H]->SetMaterial(0, B->ChipMat);
		B->Chips[H]->SetVisibility(false);
		B->Chips[H]->RegisterComponent();
	}
	return B;
}

void ACasinoBlackjack::EndPlay(const EEndPlayReason::Type Reason)
{
	// the room went away mid-hand: the bets go back
	const int32 TotalBet = HandBet[0] + HandBet[1];
	if (TotalBet > 0 && Phase != EPhase::Done && Phase != EPhase::Idle)
	{
		if (UCasinoSubsystem* C = UCasinoSubsystem::Get(this))
		{
			C->SetChips(C->GetChips() + TotalBet);
		}
		HandBet[0] = HandBet[1] = 0;
	}
	Stand();
	Super::EndPlay(Reason);
}

int32 ACasinoBlackjack::Draw()
{
	if (Shoe.Num() == 0 || ShoePos > Shoe.Num() * 3 / 4)
	{
		// a fresh shoe: 6 decks, shuffled with the casino's random numbers (Casino.Seed repeats a test)
		Shoe.Reset();
		for (int32 I = 0; I < CasinoMath::BjDecks * 52; ++I) { Shoe.Add(I % 52); }
		UCasinoSubsystem* C = UCasinoSubsystem::Get(this);
		for (int32 I = Shoe.Num() - 1; I > 0; --I) { Shoe.Swap(I, C ? C->RandRange(0, I) : FMath::RandRange(0, I)); }
		ShoePos = 0;
		UE_LOG(LogTemp, Log, TEXT("Casino: blackjack new shoe"));
	}
	return Shoe[ShoePos++];
}

void ACasinoBlackjack::PlaceCard(bool bDealer, int32 HandIdx, int32 Index, int32 Card, bool bFaceDown, bool bAnimate)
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
		P = FVector(-14.f + 9.5f * Index, -14.f, TableTop + 0.2f * Index);
		Yaw = 90.f;
	}
	else
	{
		P = ChairCardSpot(HandIdx, Index);
		// the card's long side (mesh Y) points from the table's centre to the chair
		const float A = ChairAngle(Chair);
		Yaw = FMath::RadiansToDegrees(FMath::Atan2(-0.84f * FMath::Sin(A), FMath::Cos(A))) - 90.f + FMath::FRandRange(-4.f, 4.f);
	}
	const FVector InitPos = bAnimate ? ShoeOrigin : P;
	M->SetRelativeLocationAndRotation(InitPos, FRotator(0.f, Yaw, 0.f));
	M->SetRelativeScale3D(FVector(0.063f, 0.088f, 0.003f));
	M->RegisterComponent();
	M->SetComponentTickEnabled(false);
	if (!bDealer) { M->ComponentTags.Add(TEXT("PlayerCard")); }
	Cards.Add(M);

	// suit colour pip in the corner (diamond/heart = red, spade/club = black) + gold border on face cards (J/Q/K)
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
	// diamonds & hearts rotated 45 deg, spades & clubs square
	Badge->SetRelativeLocationAndRotation(InitPos + BadgeOff, FRotator(0.f, Yaw + (bRed ? 45.f : 0.f), 0.f));
	Badge->SetRelativeScale3D(FVector(0.011f, 0.011f, 0.0015f));
	Badge->SetVisibility(!bFaceDown);
	Badge->RegisterComponent();
	Badge->SetComponentTickEnabled(false);
	if (!bDealer) { Badge->ComponentTags.Add(TEXT("PlayerCard")); }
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
		Frame->SetRelativeLocationAndRotation(InitPos - FVector(0.f, 0.f, 0.08f), CardRot);
		Frame->SetRelativeScale3D(FVector(0.069f, 0.094f, 0.002f));
		Frame->SetVisibility(!bFaceDown);
		Frame->RegisterComponent();
		Frame->SetComponentTickEnabled(false);
		if (!bDealer) { Frame->ComponentTags.Add(TEXT("PlayerCard")); }
		Cards.Add(Frame);
	}

	// the rank, lying on the card and upright for the seated player (red for hearts and diamonds)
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
	L->SetRelativeLocationAndRotation(InitPos + FVector(0.f, 0.f, 0.4f), FRotationMatrix::MakeFromXZ(FVector::UpVector, -ToReader).Rotator());
	L->SetCastShadow(false);
	L->SetVisibility(!bFaceDown);
	L->RegisterComponent();
	if (!bDealer) { L->ComponentTags.Add(TEXT("PlayerCard")); }
	Labels.Add(L);

	if (bFaceDown)
	{
		M->ComponentTags.Add(TEXT("Hole"));
		Badge->ComponentTags.Add(TEXT("HoleDecor"));
		if (Frame) { Frame->ComponentTags.Add(TEXT("HoleDecor")); }
		L->ComponentTags.Add(TEXT("Hole"));
	}
	if (bAnimate)
	{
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
}

void ACasinoBlackjack::RebuildPlayerCards()
{
	CardAnims.Reset();
	for (int32 I = Cards.Num() - 1; I >= 0; --I)
	{
		if (Cards[I] && Cards[I]->ComponentHasTag(TEXT("PlayerCard")))
		{
			Cards[I]->DestroyComponent();
			Cards.RemoveAt(I);
		}
	}
	for (int32 I = Labels.Num() - 1; I >= 0; --I)
	{
		if (Labels[I] && Labels[I]->ComponentHasTag(TEXT("PlayerCard")))
		{
			Labels[I]->DestroyComponent();
			Labels.RemoveAt(I);
		}
	}
	for (int32 H = 0; H < NumHands; ++H)
	{
		for (int32 I = 0; I < Hands[H].Num(); ++I)
		{
			PlaceCard(false, H, I, Hands[H][I], false, I == Hands[H].Num() - 1);
		}
	}
}

void ACasinoBlackjack::ClearTable()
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
	for (int32 H = 0; H < 2; ++H)
	{
		if (Chips[H]) { Chips[H]->SetVisibility(false); }
	}
}

void ACasinoBlackjack::Space()
{
	if (!bSeated) { return; }
	if (Phase == EPhase::Idle || Phase == EPhase::Done) { Deal(); }
	else if (Phase == EPhase::Player) { Hit(); }
}

void ACasinoBlackjack::Side(int32 Dir)
{
	if (!bSeated || Phase != EPhase::Player) { return; }
	if (Dir > 0) { StandHand(); return; }
	// double: once on the active hand's first two cards, with chips for it
	UCasinoSubsystem* C = UCasinoSubsystem::Get(this);
	if (Hands[ActiveHand].Num() != 2 || bHandDoubled[ActiveHand] || !C) { return; }
	const int32 CurBet = HandBet[ActiveHand];
	if (C->GetChips() < CurBet)
	{
		ResultLine = FText::FromString(TEXT("ダブルにはチップが足りません"));
		ResultColor = FLinearColor(1.f, 0.45f, 0.35f);
		Refresh();
		return;
	}
	C->SetChips(C->GetChips() - CurBet);
	HandBet[ActiveHand] *= 2;
	bHandDoubled[ActiveHand] = true;
	UE_LOG(LogTemp, Log, TEXT("Casino: blackjack double hand %d, bet %d"), ActiveHand + 1, HandBet[ActiveHand]);
	const int32 PrevHand = ActiveHand;
	Hit();
	if (Phase == EPhase::Player && ActiveHand == PrevHand) { StandHand(); }
}

void ACasinoBlackjack::Split()
{
	if (!CanSplitNow()) { return; }
	UCasinoSubsystem* C = UCasinoSubsystem::Get(this);
	if (!C) { return; }
	const int32 CurBet = HandBet[0];
	if (C->GetChips() < CurBet)
	{
		ResultLine = FText::FromString(TEXT("スプリットにはチップが足りません"));
		ResultColor = FLinearColor(1.f, 0.45f, 0.35f);
		Refresh();
		return;
	}
	C->SetChips(C->GetChips() - CurBet);
	HandBet[1] = CurBet;
	bHandDoubled[1] = false;
	NumHands = 2;
	ActiveHand = 0;
	Hands[1].Reset();
	Hands[1].Add(Hands[0][1]);
	Hands[0].SetNum(1);
	Hands[0].Add(Draw());
	Hands[1].Add(Draw());
	RebuildPlayerCards();
	for (int32 H = 0; H < 2; ++H)
	{
		if (Chips[H])
		{
			Chips[H]->SetRelativeLocation(ChairChipSpot(H));
			Chips[H]->SetVisibility(true);
		}
	}
	if (Dealer.IsValid()) { Dealer->Gesture(TEXT("DealerDeal")); }
	ResultLine = FText::GetEmpty();
	UE_LOG(LogTemp, Log, TEXT("Casino: blackjack split, bet %d x 2, chips %lld"), CurBet, C->GetChips());
	if (CasinoMath::HandValue(Hands[0].GetData(), Hands[0].Num()).Total == 21)
	{
		AdvanceHand();
		return;
	}
	Refresh();
}

void ACasinoBlackjack::ChangeBet(int32 Dir)
{
	if (!bSeated || (Phase != EPhase::Idle && Phase != EPhase::Done)) { return; }
	BetIdx = FMath::Clamp(BetIdx + Dir, 0, CasinoMath::NumBetSteps - 1);
	Refresh();
}

void ACasinoBlackjack::Deal()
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
	HandBet[0] = Want;
	HandBet[1] = 0;
	bHandDoubled[0] = bHandDoubled[1] = false;
	NumHands = 1;
	ActiveHand = 0;
	bHoleShown = false;
	Hands[0].Reset();
	Hands[1].Reset();
	DealerCards.Reset();
	Phase = EPhase::Dealing;
	DealStep = 0;
	T = 0.f;
	ResultLine = FText::GetEmpty();
	if (Chips[0])
	{
		Chips[0]->SetRelativeLocation(ChairChipSpot(0));
		Chips[0]->SetVisibility(true);
	}
	if (Dealer.IsValid()) { Dealer->Gesture(TEXT("DealerDeal")); }
	UE_LOG(LogTemp, Log, TEXT("Casino: blackjack deal, bet %d, chips %lld"), HandBet[0], C->GetChips());
	Refresh();
}

void ACasinoBlackjack::Hit()
{
	const int32 Card = Draw();
	TArray<int32>& Hand = Hands[ActiveHand];
	Hand.Add(Card);
	PlaceCard(false, ActiveHand, Hand.Num() - 1, Card, false);
	const int32 Total = CasinoMath::HandValue(Hand.GetData(), Hand.Num()).Total;
	UE_LOG(LogTemp, Log, TEXT("Casino: blackjack hit h%d %s -> %d"), ActiveHand + 1, *CardName(Card), Total);
	if (Total >= 21)
	{
		AdvanceHand();
	}
	else
	{
		Refresh();
	}
}

void ACasinoBlackjack::StandHand()
{
	AdvanceHand();
}

void ACasinoBlackjack::AdvanceHand()
{
	if (ActiveHand + 1 < NumHands)
	{
		++ActiveHand;
		if (CasinoMath::HandValue(Hands[ActiveHand].GetData(), Hands[ActiveHand].Num()).Total == 21)
		{
			AdvanceHand();
			return;
		}
		Refresh();
		return;
	}
	bool bAnyLive = false;
	for (int32 H = 0; H < NumHands; ++H)
	{
		if (CasinoMath::HandValue(Hands[H].GetData(), Hands[H].Num()).Total <= 21) { bAnyLive = true; }
	}
	if (!bAnyLive)
	{
		Finish();
		return;
	}
	Phase = EPhase::DealerTurn;
	T = 0.f;
	Refresh();
}

void ACasinoBlackjack::Finish()
{
	ShowHole();
	const int32 Dt = CasinoMath::HandValue(DealerCards.GetData(), DealerCards.Num()).Total;
	const bool DB = CasinoMath::IsBlackjack(DealerCards.GetData(), DealerCards.Num());
	const bool bAllowBj = NumHands == 1;
	int64 TotalBack = 0, TotalStake = 0;
	int32 BestHalf = -2;
	FString Summary;
	for (int32 H = 0; H < NumHands; ++H)
	{
		const int32 Half = CasinoMath::BjSettle(Hands[H].GetData(), Hands[H].Num(), DealerCards.GetData(), DealerCards.Num(), bAllowBj);
		const int64 Stake = HandBet[H];
		const int64 Back = Half < 0 ? 0 : Stake + Stake * Half / 2;
		TotalStake += Stake;
		TotalBack += Back;
		BestHalf = FMath::Max(BestHalf, Half);
		const int32 Pt = CasinoMath::HandValue(Hands[H].GetData(), Hands[H].Num()).Total;
		const bool PB = bAllowBj && CasinoMath::IsBlackjack(Hands[H].GetData(), Hands[H].Num());
		FString Why;
		if (Half == 3) { Why = TEXT("ブラックジャック！"); }
		else if (Pt > 21) { Why = TEXT("バスト（22 以上）"); }
		else if (DB && !PB) { Why = TEXT("ディーラーのブラックジャック"); }
		else if (Dt > 21) { Why = TEXT("ディーラーがバスト"); }
		else if (Half > 0) { Why = FString::Printf(TEXT("%d 対 %d で勝ち"), Pt, Dt); }
		else if (Half == 0) { Why = TEXT("引き分け"); }
		else { Why = FString::Printf(TEXT("%d 対 %d で負け"), Pt, Dt); }
		if (NumHands == 2)
		{
			Summary += (H ? TEXT("　／　") : TEXT("")) + FString::Printf(TEXT("手 %d：%s"), H + 1, *Why);
		}
		else
		{
			Summary = Half == 0 ? TEXT("引き分け（賭け金が戻る）") : Why;
		}
	}
	UCasinoSubsystem* C = UCasinoSubsystem::Get(this);
	if (C && TotalBack > 0) { C->SetChips(C->GetChips() + TotalBack); }
	ResultLine = FText::FromString(TotalBack > TotalStake
		? FString::Printf(TEXT("%s　＋%lld チップ"), *Summary, TotalBack)
		: (TotalBack > 0 && NumHands == 2 ? FString::Printf(TEXT("%s　（戻し %lld）"), *Summary, TotalBack) : Summary));
	ResultColor = TotalBack > TotalStake ? Gold : (TotalBack == TotalStake ? FLinearColor(0.85f, 0.9f, 1.f) : FLinearColor(0.7f, 0.7f, 0.7f));
	const int32 Pt0 = CasinoMath::HandValue(Hands[0].GetData(), Hands[0].Num()).Total;
	UE_LOG(LogTemp, Log, TEXT("Casino: blackjack %d%s vs %d, bet %lld back %lld chips %lld"), Pt0,
		NumHands == 2 ? *FString::Printf(TEXT("/%d"), CasinoMath::HandValue(Hands[1].GetData(), Hands[1].Num()).Total) : TEXT(""),
		Dt, TotalStake, TotalBack, C ? C->GetChips() : 0);
	if (Dealer.IsValid() && TotalBack > TotalStake) { Dealer->Gesture(TEXT("Bow")); }
	Phase = EPhase::Done;
	T = 0.f;
	HandBet[0] = HandBet[1] = 0;
	Refresh();
}

void ACasinoBlackjack::ShowHole()
{
	if (bHoleShown)
	{
		return;
	}
	bHoleShown = true;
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

void ACasinoBlackjack::Tick(float Dt)
{
	Super::Tick(Dt);
	// slide newly dealt cards from the shoe to their spot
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
		// player, dealer up, player, dealer hole
		const int32 Card = Draw();
		const bool bDealer = DealStep % 2 == 1;
		TArray<int32>& Hand = bDealer ? DealerCards : Hands[0];
		Hand.Add(Card);
		PlaceCard(bDealer, 0, Hand.Num() - 1, Card, DealStep == 3);
		if (++DealStep == 4)
		{
			// blackjacks end the hand at once (the dealer peeks under an ace or a ten)
			if (CasinoMath::IsBlackjack(Hands[0].GetData(), 2) || CasinoMath::IsBlackjack(DealerCards.GetData(), 2))
			{
				Finish();
				return;
			}
			Phase = EPhase::Player;
		}
		Refresh();
	}
	else if (Phase == EPhase::DealerTurn && T >= DealerStep)
	{
		T = 0.f;
		if (!bHoleShown)
		{
			ShowHole();
			Refresh();
			return;
		}
		if (CasinoMath::DealerHits(DealerCards.GetData(), DealerCards.Num()))
		{
			const int32 Card = Draw();
			DealerCards.Add(Card);
			PlaceCard(true, 0, DealerCards.Num() - 1, Card, false);
			Refresh();
			return;
		}
		Finish();
	}
	for (int32 H = 0; H < 2; ++H)
	{
		if (Chips[H] && Chips[H]->IsVisible())
		{
			const int32 ShownBet = HandBet[H] > 0 ? HandBet[H] : CasinoMath::BetSteps[BetIdx];
			const float Height = FMath::Clamp(ShownBet / 10.f, 1.f, 20.f) * 0.33f;   // a chip 0.33 cm thick per 10
			Chips[H]->SetRelativeScale3D(FVector(0.04f, 0.04f, Height / 100.f));
			FVector L = Chips[H]->GetRelativeLocation();
			L.Z = TableTop + Height * 0.5f;
			Chips[H]->SetRelativeLocation(L);
		}
	}
}

void ACasinoBlackjack::Refresh()
{
	if (!Ui) { return; }
	auto HandStr = [](const TArray<int32>& H, int32 Hide)
	{
		FString S;
		for (int32 I = 0; I < H.Num(); ++I)
		{
			S += (I ? TEXT("  ") : TEXT("")) + (I == Hide ? FString(TEXT("■")) : CardName(H[I]));
		}
		return S;
	};
	const bool bHide = !bHoleShown && DealerCards.Num() >= 2;
	FString D = TEXT("ディーラー：");
	if (DealerCards.Num() == 0) { D += TEXT("―"); }
	else
	{
		D += HandStr(DealerCards, bHide ? 1 : -1);
		const int32 V = bHide ? CasinoMath::CardPoints(DealerCards[0]) : CasinoMath::HandValue(DealerCards.GetData(), DealerCards.Num()).Total;
		D += FString::Printf(TEXT("　（%d）"), V);
	}
	FString P;
	if (NumHands == 2)
	{
		for (int32 H = 0; H < 2; ++H)
		{
			const CasinoMath::FBjValue V = CasinoMath::HandValue(Hands[H].GetData(), Hands[H].Num());
			const bool bCur = Phase == EPhase::Player && ActiveHand == H;
			P += (H ? TEXT("　／　") : TEXT("")) + FString::Printf(TEXT("%s手%d：%s（%d）"),
				bCur ? TEXT("▶") : TEXT(""), H + 1, *HandStr(Hands[H], -1), V.Total);
		}
	}
	else
	{
		P = TEXT("あなた：");
		if (Hands[0].Num() == 0) { P += TEXT("―"); }
		else
		{
			const CasinoMath::FBjValue V = CasinoMath::HandValue(Hands[0].GetData(), Hands[0].Num());
			P += HandStr(Hands[0], -1) + FString::Printf(TEXT("　（%d%s）"), V.Total, V.bSoft && V.Total < 21 ? TEXT("・A を 11") : TEXT(""));
		}
	}
	const UCasinoSubsystem* C = UCasinoSubsystem::Get(this);
	const int32 TotalBet = HandBet[0] + HandBet[1];
	const FString Info = FString::Printf(TEXT("賭け %d%s　　手持ち %s チップ"),
		TotalBet > 0 ? TotalBet : CasinoMath::BetSteps[BetIdx],
		NumHands == 2 ? TEXT("（スプリット）") : (bHandDoubled[0] ? TEXT("（ダブル）") : TEXT("")),
		C ? *FText::AsNumber(C->GetChips()).ToString() : TEXT("-"));
	Ui->SetLines(FText::FromString(D), FText::FromString(P), FText::FromString(Info));
	Ui->SetResult(ResultLine, ResultColor);
	const bool bTurn = Phase == EPhase::Player;
	const FString TurnHelp = CanSplitNow()
		? TEXT("スペース：ヒット　→：スタンド　←：ダブル　BackSpace：スプリット（分ける）　E：席を立つ")
		: TEXT("スペース：ヒット（もう 1 枚）　→：スタンド（止める）　←：ダブル（賭けを倍にして 1 枚だけ）　E：席を立つ");
	Ui->SetHelp(FText::FromString(bTurn ? TurnHelp
		: TEXT("スペース：配る　↑↓：賭け金（10〜200）　マウス：見回す　E：席を立つ\n21 に近いほうが勝ち。22 以上はバスト（負け）。絵札は 10、A は 1 か 11")));
}

void ACasinoBlackjack::Sit(APlayerController* PC, int32 InChair)
{
	if (!PC) { return; }
	bSeated = true;
	if (Phase == EPhase::Idle || Phase == EPhase::Done)
	{
		Chair = InChair;
		ClearTable();
	}
	if (!Ui) { Ui = CreateWidget<UCasinoBlackjackWidget>(PC, UCasinoBlackjackWidget::StaticClass()); }
	if (Ui && !Ui->IsInViewport()) { Ui->AddToViewport(60); }
	Refresh();
}

void ACasinoBlackjack::Stand()
{
	// a hand in play is finished by the dealer as if the player stood on all hands
	if (Phase == EPhase::Player)
	{
		ActiveHand = NumHands - 1;
		AdvanceHand();
	}
	bSeated = false;
	if (Ui) { Ui->RemoveFromParent(); }
}
