// Phase 19e: blackjack at the casino's blackjack table. A passenger on a free chair plays against the dealer (6-deck shoe,
// dealer stands on 17, blackjack pays 3:2, double on two cards). Cards and the bet lie on the felt; the rules are in CasinoMath.h.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Blueprint/UserWidget.h"
#include "CasinoBlackjack.generated.h"

class ACasinoNpc;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UTextBlock;
class APlayerController;

UCLASS()
class MYPROJECT_API UCasinoBlackjackWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	void SetLines(const FText& Dealer, const FText& Player, const FText& Info);
	void SetResult(const FText& Text, const FLinearColor& Color);
	void SetHelp(const FText& Text);
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
private:
	UTextBlock* MakeText(int32 Size, const FLinearColor& Color);
	UPROPERTY(Transient) TObjectPtr<UTextBlock> DealerText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PlayerText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> InfoText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ResultText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HelpText;
};

UCLASS()
class MYPROJECT_API ACasinoBlackjack : public AActor
{
	GENERATED_BODY()
public:
	ACasinoBlackjack();
	virtual void Tick(float Dt) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/** the game at the table piece at ship-local TableXf (SM_Casino_Blackjack) */
	static ACasinoBlackjack* Spawn(UWorld* World, USceneComponent* ShipBody, const FTransform& TableXf);
	/** the 5 chairs: ship-local stand points (just behind each chair) and facing the table */
	static void ChairSeats(const FTransform& TableXf, float FloorZ, TArray<FVector>& Pos, TArray<float>& Yaw);
	static FString CardName(int32 Card);

	TWeakObjectPtr<ACasinoNpc> Dealer;

	void Sit(APlayerController* PC, int32 Chair);
	void Stand();
	void Space();               // deal / hit
	void Side(int32 Dir);       // -1 double, +1 stand
	void Split();               // BackSpace: split a pair once
	void ChangeBet(int32 Dir);

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;

private:
	enum class EPhase : uint8 { Idle, Dealing, Player, DealerTurn, Done };
	struct FCardAnim
	{
		TWeakObjectPtr<USceneComponent> Card;
		TWeakObjectPtr<USceneComponent> Label;
		TWeakObjectPtr<USceneComponent> Badge;
		TWeakObjectPtr<USceneComponent> Frame;
		FVector Start = FVector::ZeroVector;
		FVector Goal = FVector::ZeroVector;
		FVector BadgeOff = FVector::ZeroVector;
		float T = 0.f;
		float Dur = 0.25f;
	};
	int32 Draw();
	void Deal();
	void Hit();
	void StandHand();
	void AdvanceHand();
	void Finish();
	void PlaceCard(bool bDealer, int32 HandIdx, int32 Index, int32 Card, bool bFaceDown, bool bAnimate = true);
	void RebuildPlayerCards();
	void ClearTable();
	void Refresh();
	FVector ChairCardSpot(int32 HandIdx, int32 I) const;
	FVector ChairChipSpot(int32 HandIdx) const;
	bool CanSplitNow() const;

	EPhase Phase = EPhase::Idle;
	float T = 0.f;
	TArray<int32> Shoe;
	int32 ShoePos = 0;
	TArray<int32> Hands[2];
	TArray<int32> DealerCards;
	int32 HandBet[2] = { 0, 0 };
	bool bHandDoubled[2] = { false, false };
	int32 NumHands = 1;
	int32 ActiveHand = 0;
	bool bHoleShown = false;
	int32 BetIdx = 1;
	int32 Chair = 2;
	int32 DealStep = 0;
	bool bSeated = false;
	TArray<FCardAnim> CardAnims;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Cards;
	UPROPERTY(Transient) TArray<TObjectPtr<class UTextRenderComponent>> Labels;   // the rank printed on each card
	void ShowHole();
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Chips[2];
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> FaceMat;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BackMat;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> ChipMat;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> SuitRedMat;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> SuitBlackMat;
	UPROPERTY(Transient) TObjectPtr<UCasinoBlackjackWidget> Ui;
	FText ResultLine;
	FLinearColor ResultColor = FLinearColor::White;
};
