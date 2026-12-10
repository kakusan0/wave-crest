// Phase 19d: the roulette table plays (European wheel, one zero). The dealer runs rounds all the time (bets 15 s, spin,
// result); a passenger sitting on a free stool bets chips with the keys. The rules are in CasinoMath.h.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Blueprint/UserWidget.h"
#include "CasinoMath.h"
#include "CasinoRoulette.generated.h"

class ACasinoNpc;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
class UTextBlock;
class UHorizontalBox;
class APlayerController;

UCLASS()
class MYPROJECT_API UCasinoRouletteWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	void SetPhase(const FText& Text, const FLinearColor& Color);
	void SetHistory(const TArray<int32>& Numbers);
	void SetLines(const FText& Target, const FText& Bets, const FText& Info);
	void SetResult(const FText& Text, const FLinearColor& Color);
	static FLinearColor NumberColor(int32 N);
	static FString NumberName(int32 N);
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
private:
	UTextBlock* MakeText(int32 Size, const FLinearColor& Color);
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PhaseText;
	UPROPERTY(Transient) TObjectPtr<UHorizontalBox> HistoryBox;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TargetText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> BetsText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> InfoText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ResultText;
};

UCLASS()
class MYPROJECT_API ACasinoRoulette : public AActor
{
	GENERATED_BODY()
public:
	ACasinoRoulette();
	virtual void Tick(float Dt) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/** the wheel of the table piece at ship-local TableXf (SM_Casino_Roulette); Room is the casino room's builder (its rotor
	 *  instance is hidden: this actor turns its own copy) */
	static ACasinoRoulette* Spawn(UWorld* World, USceneComponent* ShipBody, const FTransform& TableXf, AActor* Room);

	TWeakObjectPtr<ACasinoNpc> Dealer;

	// the passenger on a stool
	void Sit(APlayerController* PC);
	void Stand();
	void PlaceChip();
	void MoveTarget(int32 Dir);
	void ChangeChip(int32 Dir);
	void ClearBets();

	/** the 5 stools: ship-local stand points and facing (table mesh: stools at (-125 + 60 i, 95)) */
	static void StoolSeats(const FTransform& TableXf, float FloorZ, TArray<FVector>& Pos, TArray<float>& Yaw);

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Rotor;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Ball;
	UPROPERTY(VisibleAnywhere) TObjectPtr<class USpotLightComponent> Lamp;   // over the wheel: the ball shows in the dim room

private:
	enum class EPhase : uint8 { Betting, Spinning, Result };
	struct FBetPlaced { int32 Target = 0; int32 Amount = 0; };
	struct FNpcBet { int32 Guest = 0; int32 Target = 0; int32 Amount = 0; float At = 0.f; bool bPlaced = false; };
	static constexpr int32 NumTargets = 12 + 37;   // 12 outside bets, then the numbers 0..36
	static CasinoMath::ERouletteBet TargetBet(int32 T) { return T < 12 ? CasinoMath::ERouletteBet(T + 1) : CasinoMath::ERouletteBet::Straight; }
	static int32 TargetArg(int32 T) { return T < 12 ? 0 : T - 12; }
	static FString TargetName(int32 T);
	static int32 TargetReturn(int32 T);   // what a winning chip brings back (2, 3 or 36)
	static FVector2D SpotXY(int32 Target);

	void StartSpin();
	void Resolve();
	void PlaceBall(float Dt);
	void RefreshUi(bool bAll);
	void PlanNpcBets();
	void RebuildChips(bool bWinnersOnly);

	EPhase Phase = EPhase::Betting;
	float PhaseT = 0.f;
	float Phi = 0.f;               // rotor yaw (deg)
	int32 Number = 0;              // this round's (or the last) number
	TArray<int32> History;
	TArray<FBetPlaced> Bets;
	TArray<FNpcBet> NpcBets;
	int32 Target = 0;
	int32 ChipIdx = 0;
	int32 ShownSecond = -1;
	bool bSeated = false;
	int64 LastWin = 0;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> ChipMeshes;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> ChipMats;   // 0 = player (gold), 1..4 = NPC guests
	UPROPERTY(Transient) TObjectPtr<UCasinoRouletteWidget> Ui;
};
