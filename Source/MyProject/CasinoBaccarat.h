// Phase 19f: baccarat (Punto Banco) at the casino's baccarat table. A passenger on a free chair bets on Player (1:1),
// Banker (0.95:1) or Tie (8:1); an 8-deck shoe deals two cards each and applies the standard 3rd-card tableau (CasinoMath.h).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Blueprint/UserWidget.h"
#include "CasinoMath.h"
#include "CasinoBaccarat.generated.h"

class ACasinoNpc;
class UStaticMeshComponent;
class UTextRenderComponent;
class UMaterialInstanceDynamic;
class UTextBlock;
class APlayerController;

UCLASS()
class MYPROJECT_API UCasinoBaccaratWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	void SetLines(const FText& Banker, const FText& Player, const FText& Info, const FText& History);
	void SetResult(const FText& Text, const FLinearColor& Color);
	void SetHelp(const FText& Text);
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
private:
	UTextBlock* MakeText(int32 Size, const FLinearColor& Color);
	UPROPERTY(Transient) TObjectPtr<UTextBlock> BankerText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PlayerText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> InfoText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HistoryText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ResultText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HelpText;
};

UCLASS()
class MYPROJECT_API ACasinoBaccarat : public AActor
{
	GENERATED_BODY()
public:
	ACasinoBaccarat();
	virtual void Tick(float Dt) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/** the game at the table piece at ship-local TableXf (SM_Casino_Baccarat) */
	static ACasinoBaccarat* Spawn(UWorld* World, USceneComponent* ShipBody, const FTransform& TableXf);
	/** the 6 chairs: ship-local stand points (just behind each chair) and facing the table */
	static void ChairSeats(const FTransform& TableXf, float FloorZ, TArray<FVector>& Pos, TArray<float>& Yaw);

	TWeakObjectPtr<ACasinoNpc> Dealer;

	void Sit(APlayerController* PC, int32 Chair);
	void Stand();
	void Deal();
	void ChangeSide(int32 Dir);   // ←→ cycle Player / Banker / Tie
	void ChangeBet(int32 Dir);    // ↑↓ 10..200

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;

private:
	enum class EPhase : uint8 { Idle, Dealing, Drawing, Done };
	int32 Draw();
	void PlaceCard(bool bBanker, int32 Index, int32 Card);
	void UpdateChipSpot();
	void Finish();
	void ClearTable();
	void Refresh();

	EPhase Phase = EPhase::Idle;
	float T = 0.f;
	TArray<int32> Shoe;
	int32 ShoePos = 0;
	TArray<int32> PlayerCards, BankerCards;
	TArray<CasinoMath::EBaccaratWinner> History;
	int32 Bet = 0;
	int32 BetIdx = 1;
	CasinoMath::EBaccaratBet BetSide = CasinoMath::EBaccaratBet::Banker;
	int32 Chair = 2;
	int32 DealStep = 0;
	int32 DrawStep = 0;   // 0 = check player 3rd, 1 = check banker 3rd, 2 = pause before finish
	int32 PlayerThird = -1;
	bool bSeated = false;

	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Cards;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextRenderComponent>> Labels;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Chips;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> FaceMat;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> ChipMat;
	UPROPERTY(Transient) TObjectPtr<UCasinoBaccaratWidget> Ui;
	FText ResultLine;
	FLinearColor ResultColor = FLinearColor::White;
};
