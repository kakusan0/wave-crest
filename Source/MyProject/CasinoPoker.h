// Phase 19g: Caribbean Stud Poker at the casino's stud table (SM_Casino_Stud). A passenger on a free chair places an ante,
// gets 5 cards against the dealer's 5 (1 up, 4 down), and chooses Raise (2x ante) or Fold. NPCs at the same table also
// decide via CasinoMath::StudNpcRaises and react to the outcome.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Blueprint/UserWidget.h"
#include "CasinoMath.h"
#include "CasinoPoker.generated.h"

class ACasinoNpc;
class UStaticMeshComponent;
class UTextRenderComponent;
class UMaterialInstanceDynamic;
class UTextBlock;
class APlayerController;

UCLASS()
class MYPROJECT_API UCasinoPokerWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	void SetLines(const FText& Dealer, const FText& Player, const FText& Info, const FText& TableLine);
	void SetResult(const FText& Text, const FLinearColor& Color);
	void SetHelp(const FText& Text);
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
private:
	UTextBlock* MakeText(int32 Size, const FLinearColor& Color);
	UPROPERTY(Transient) TObjectPtr<UTextBlock> DealerText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PlayerText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> InfoText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TableText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ResultText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HelpText;
};

UCLASS()
class MYPROJECT_API ACasinoPoker : public AActor
{
	GENERATED_BODY()
public:
	ACasinoPoker();
	virtual void Tick(float Dt) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/** the game at the table piece at ship-local TableXf (SM_Casino_Stud) */
	static ACasinoPoker* Spawn(UWorld* World, USceneComponent* ShipBody, const FTransform& TableXf);
	/** the 5 chairs (same half-moon layout as blackjack) */
	static void ChairSeats(const FTransform& TableXf, float FloorZ, TArray<FVector>& Pos, TArray<float>& Yaw);
	static FString HandName(CasinoMath::EStudHand H);

	TWeakObjectPtr<ACasinoNpc> Dealer;
	TArray<TWeakObjectPtr<ACasinoNpc>> Guests;

	void Sit(APlayerController* PC, int32 InChair);
	void Stand();
	void Space();               // deal / raise
	void Side(int32 Dir);       // -1 raise, +1 fold
	void Fold();                // BackSpace: fold
	void ChangeBet(int32 Dir);  // ↑↓ ante 10..200

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;

private:
	enum class EPhase : uint8 { Idle, Dealing, Decision, Reveal, Done };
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
		float Dur = 0.22f;
	};
	struct FNpcHand
	{
		int32 Cards[5] = {};
		int32 Personality = 0;
		bool bRaised = false;
	};

	void Deal();
	void Raise();
	void RevealAll();
	void Finish(bool bRaised);
	void PlaceCard(bool bDealer, int32 Index, int32 Card, bool bFaceDown);
	void ClearTable();
	void Refresh();
	FVector ChairCardSpot(int32 Index) const;
	FVector ChairChipSpot(bool bRaiseStack) const;

	EPhase Phase = EPhase::Idle;
	float T = 0.f;
	int32 DealStep = 0;
	int32 PlayerCards[5] = {};
	int32 DealerCards[5] = {};
	int32 PlayerShown = 0;
	int32 DealerShown = 0;
	bool bDealerRevealed = false;
	bool bPlayerRaised = false;
	int32 Ante = 0;
	int32 RaiseBet = 0;
	int32 BetIdx = 1;
	int32 Chair = 2;
	bool bSeated = false;
	TArray<FNpcHand> NpcHands;
	FString NpcSummary;
	TArray<FCardAnim> CardAnims;

	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Cards;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextRenderComponent>> Labels;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> AnteChips;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> RaiseChips;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> FaceMat;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BackMat;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> ChipMat;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> SuitRedMat;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> SuitBlackMat;
	UPROPERTY(Transient) TObjectPtr<UCasinoPokerWidget> Ui;
	FText ResultLine;
	FLinearColor ResultColor = FLinearColor::White;
};
