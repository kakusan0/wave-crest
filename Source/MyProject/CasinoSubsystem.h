// Phase 19b: the casino's chips (kept apart from the ship's Money) and the slot machine spins.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "CasinoSubsystem.generated.h"

UCLASS()
class MYPROJECT_API UCasinoSaveGame : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY() int64 Chips = 1000;
	UPROPERTY() int64 BestChips = 1000;
	UPROPERTY() int32 SlotSpins = 0;
	UPROPERTY() int64 SlotBet = 0;
	UPROPERTY() int64 SlotWon = 0;
};

/** One slot spin: the stop of each reel (the line is the middle row) and what it paid. */
struct FSlotSpin
{
	int32 Stops[3] = { 0, 0, 0 };
	int32 Bet = 0;
	int32 Win = 0;
	bool bOk = false;
};

UCLASS()
class MYPROJECT_API UCasinoSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()
public:
	static UCasinoSubsystem* Get(const UObject* WorldContext);
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	int64 GetChips() const { return Save ? Save->Chips : 0; }
	void SetChips(int64 N);
	/** +500 chips (up to 5,000): leaving port on a voyage and every port of call */
	void Refill(const TCHAR* Why);
	/** takes the bet, picks the stops and pays the line; bOk false when the chips do not cover the bet */
	FSlotSpin SpinSlot(int32 Bet);
	void SetSeed(int32 Seed) { Rng.Initialize(Seed); }
	/** the roulette's next number, 0..36 (Phase 19d) */
	int32 RollRoulette() { return Rng.RandRange(0, 36); }
	/** the casino's random numbers (the blackjack shoe) */
	int32 RandRange(int32 A, int32 B) { return Rng.RandRange(A, B); }
	const UCasinoSaveGame* Stats() const { return Save; }

private:
	void Store();
	UPROPERTY(Transient) TObjectPtr<UCasinoSaveGame> Save;
	FRandomStream Rng;
};
