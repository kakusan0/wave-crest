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

FVector ACasinoBlackjack::ChairCardSpot(int32 I) const
{
	// between the printed betting spot (0.75 R) and the table's centre
	const float A = ChairAngle(Chair);
	// overlapping fan across the player's view: each card 4.5 cm aside so every rank shows
	const FVector2D D = FVector2D(FMath::Cos(A), -0.84f * FMath::Sin(A)).GetSafeNormal();
	const FVector2D Side(-D.Y, D.X);
	const FVector2D P = Centre + FVector2D(58.f * FMath::Cos(A), -48.f * FMath::Sin(A)) + Side * (4.5f * I - 3.f) - D * (1.5f * I);
	return FVector(P.X, P.Y, TableTop + 0.2f * I);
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

void ACasinoBlackjack::EndPlay(const EEndPlayReason::Type Reason)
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

void ACasinoBlackjack::PlaceCard(bool bDealer, int32 Index, int32 Card, bool bFaceDown)
{
	UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this);
	M->SetupAttachment(Root);
	M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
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
		P = ChairCardSpot(Index);
		// the card's long side (mesh Y) points from the table's centre to the chair
		const float A = ChairAngle(Chair);
		Yaw = FMath::RadiansToDegrees(FMath::Atan2(-0.84f * FMath::Sin(A), FMath::Cos(A))) - 90.f + FMath::FRandRange(-6.f, 6.f);
	}
	M->SetRelativeLocationAndRotation(P, FRotator(0.f, Yaw, 0.f));
	M->SetRelativeScale3D(FVector(0.063f, 0.088f, 0.003f));
	M->RegisterComponent();
	M->SetComponentTickEnabled(false);
	Cards.Add(M);
	// the rank, lying on the card and upright for the seated player (red for hearts and diamonds)
	static const TCHAR* Ranks[13] = { TEXT("A"), TEXT("2"), TEXT("3"), TEXT("4"), TEXT("5"), TEXT("6"), TEXT("7"), TEXT("8"), TEXT("9"),
		TEXT("10"), TEXT("J"), TEXT("Q"), TEXT("K") };
	const float A = ChairAngle(Chair);
	const FVector ToReader = FVector(FMath::Cos(A), -0.84f * FMath::Sin(A), 0.f).GetSafeNormal();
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
	L->SetVisibility(!bFaceDown);
	L->RegisterComponent();
	Labels.Add(L);
	if (bFaceDown)
	{
		M->ComponentTags.Add(TEXT("Hole"));
		L->ComponentTags.Add(TEXT("Hole"));
	}
}

void ACasinoBlackjack::ClearTable()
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
	// double: once, on the first two cards, with chips for it
	UCasinoSubsystem* C = UCasinoSubsystem::Get(this);
	if (PlayerCards.Num() != 2 || bDoubled || !C) { return; }
	if (C->GetChips() < Bet)
	{
		ResultLine = FText::FromString(TEXT("ダブルにはチップが足りません"));
		ResultColor = FLinearColor(1.f, 0.45f, 0.35f);
		Refresh();
		return;
	}
	C->SetChips(C->GetChips() - Bet);
	Bet *= 2;
	bDoubled = true;
	UE_LOG(LogTemp, Log, TEXT("Casino: blackjack double, bet %d"), Bet);
	Hit();
	if (Phase == EPhase::Player) { StandHand(); }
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
	Bet = Want;
	bDoubled = false;
	bHoleShown = false;
	PlayerCards.Reset();
	DealerCards.Reset();
	Phase = EPhase::Dealing;
	DealStep = 0;
	T = 0.f;
	ResultLine = FText::GetEmpty();
	const float A = ChairAngle(Chair);
	Chips->SetRelativeLocation(FVector(Centre.X + 75.f * FMath::Cos(A), Centre.Y - 62.f * FMath::Sin(A), TableTop));
	Chips->SetVisibility(true);
	if (Dealer.IsValid()) { Dealer->Gesture(TEXT("DealerDeal")); }
	UE_LOG(LogTemp, Log, TEXT("Casino: blackjack deal, bet %d, chips %lld"), Bet, C->GetChips());
	Refresh();
}

void ACasinoBlackjack::Hit()
{
	const int32 Card = Draw();
	PlayerCards.Add(Card);
	PlaceCard(false, PlayerCards.Num() - 1, Card, false);
	const int32 Total = CasinoMath::HandValue(PlayerCards.GetData(), PlayerCards.Num()).Total;
	UE_LOG(LogTemp, Log, TEXT("Casino: blackjack hit %s -> %d"), *CardName(Card), Total);
	if (Total > 21)
	{
		Finish();
	}
	else if (Total == 21)
	{
		StandHand();
	}
	else
	{
		Refresh();
	}
}

void ACasinoBlackjack::StandHand()
{
	Phase = EPhase::DealerTurn;
	T = 0.f;
	Refresh();
}

void ACasinoBlackjack::Finish()
{
	ShowHole();
	const int32 Half = CasinoMath::BjSettle(PlayerCards.GetData(), PlayerCards.Num(), DealerCards.GetData(), DealerCards.Num());
	const int64 Back = Half < 0 ? 0 : int64(Bet) + int64(Bet) * Half / 2;   // stake back plus the win
	UCasinoSubsystem* C = UCasinoSubsystem::Get(this);
	if (C && Back > 0) { C->SetChips(C->GetChips() + Back); }
	const int32 Pt = CasinoMath::HandValue(PlayerCards.GetData(), PlayerCards.Num()).Total;
	const int32 Dt = CasinoMath::HandValue(DealerCards.GetData(), DealerCards.Num()).Total;
	const bool PB = CasinoMath::IsBlackjack(PlayerCards.GetData(), PlayerCards.Num());
	const bool DB = CasinoMath::IsBlackjack(DealerCards.GetData(), DealerCards.Num());
	FString Why;
	if (Half == 3) { Why = TEXT("ブラックジャック！"); }
	else if (Pt > 21) { Why = TEXT("バスト（22 以上）"); }
	else if (DB && !PB) { Why = TEXT("ディーラーのブラックジャック"); }
	else if (Dt > 21) { Why = TEXT("ディーラーがバスト"); }
	else if (Half > 0) { Why = FString::Printf(TEXT("%d 対 %d で勝ち"), Pt, Dt); }
	else if (Half == 0) { Why = TEXT("引き分け（賭け金が戻る）"); }
	else { Why = FString::Printf(TEXT("%d 対 %d で負け"), Pt, Dt); }
	ResultLine = FText::FromString(Back > Bet ? FString::Printf(TEXT("%s　＋%lld チップ"), *Why, Back) : Why);
	ResultColor = Half > 0 ? Gold : (Half == 0 ? FLinearColor(0.85f, 0.9f, 1.f) : FLinearColor(0.7f, 0.7f, 0.7f));
	UE_LOG(LogTemp, Log, TEXT("Casino: blackjack %d vs %d, bet %d back %lld chips %lld"), Pt, Dt, Bet, Back, C ? C->GetChips() : 0);
	if (Dealer.IsValid() && Half > 0) { Dealer->Gesture(TEXT("Bow")); }
	Phase = EPhase::Done;
	T = 0.f;
	Bet = 0;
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
	}
	for (UTextRenderComponent* L : Labels)
	{
		if (L && L->ComponentHasTag(TEXT("Hole"))) { L->SetVisibility(true); }
	}
}

void ACasinoBlackjack::Tick(float Dt)
{
	Super::Tick(Dt);
	T += Dt;
	if (Phase == EPhase::Dealing && T >= CardStep)
	{
		T = 0.f;
		// player, dealer up, player, dealer hole
		const int32 Card = Draw();
		const bool bDealer = DealStep % 2 == 1;
		TArray<int32>& Hand = bDealer ? DealerCards : PlayerCards;
		Hand.Add(Card);
		PlaceCard(bDealer, Hand.Num() - 1, Card, DealStep == 3);
		if (++DealStep == 4)
		{
			// blackjacks end the hand at once (the dealer peeks under an ace or a ten)
			if (CasinoMath::IsBlackjack(PlayerCards.GetData(), 2) || CasinoMath::IsBlackjack(DealerCards.GetData(), 2))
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
			PlaceCard(true, DealerCards.Num() - 1, Card, false);
			Refresh();
			return;
		}
		Finish();
	}
	if (Chips && Chips->IsVisible())
	{
		const float H = FMath::Clamp(Bet / 10.f, 1.f, 20.f) * 0.33f;   // a chip 0.33 cm thick per 10
		Chips->SetRelativeScale3D(FVector(0.04f, 0.04f, H / 100.f));
		FVector L = Chips->GetRelativeLocation();
		L.Z = TableTop + H * 0.5f;
		Chips->SetRelativeLocation(L);
	}
}

void ACasinoBlackjack::Refresh()
{
	if (!Ui) { return; }
	auto Hand = [](const TArray<int32>& H, int32 Hide)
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
		D += Hand(DealerCards, bHide ? 1 : -1);
		const int32 V = bHide ? CasinoMath::CardPoints(DealerCards[0]) : CasinoMath::HandValue(DealerCards.GetData(), DealerCards.Num()).Total;
		D += FString::Printf(TEXT("　（%d）"), V);
	}
	FString P = TEXT("あなた：");
	if (PlayerCards.Num() == 0) { P += TEXT("―"); }
	else
	{
		const CasinoMath::FBjValue V = CasinoMath::HandValue(PlayerCards.GetData(), PlayerCards.Num());
		P += Hand(PlayerCards, -1) + FString::Printf(TEXT("　（%d%s）"), V.Total, V.bSoft && V.Total < 21 ? TEXT("・A を 11") : TEXT(""));
	}
	const UCasinoSubsystem* C = UCasinoSubsystem::Get(this);
	const FString Info = FString::Printf(TEXT("賭け %d%s　　手持ち %s チップ"), Bet > 0 ? Bet : CasinoMath::BetSteps[BetIdx],
		bDoubled ? TEXT("（ダブル）") : TEXT(""), C ? *FText::AsNumber(C->GetChips()).ToString() : TEXT("-"));
	Ui->SetLines(FText::FromString(D), FText::FromString(P), FText::FromString(Info));
	Ui->SetResult(ResultLine, ResultColor);
	const bool bTurn = Phase == EPhase::Player;
	Ui->SetHelp(FText::FromString(bTurn
		? TEXT("スペース：ヒット（もう 1 枚）　→：スタンド（止める）　←：ダブル（賭けを倍にして 1 枚だけ）　E：席を立つ")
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
	// a hand in play is finished by the dealer as if the player stood
	if (Phase == EPhase::Player) { StandHand(); }
	bSeated = false;
	if (Ui) { Ui->RemoveFromParent(); }
}
