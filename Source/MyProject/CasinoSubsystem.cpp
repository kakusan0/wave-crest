#include "CasinoSubsystem.h"
#include "CasinoMath.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	const TCHAR* SlotName = TEXT("Casino");

	FAutoConsoleCommandWithWorldAndArgs GCasinoChips(TEXT("Casino.Chips"),
		TEXT("Development: set the casino chips (Casino.Chips 1000)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
		{
			if (UCasinoSubsystem* C = UCasinoSubsystem::Get(W))
			{
				if (Args.Num() > 0) { C->SetChips(FCString::Atoi64(*Args[0])); }
				UE_LOG(LogTemp, Log, TEXT("Casino: chips %lld"), C->GetChips());
			}
		}));
	FAutoConsoleCommandWithWorldAndArgs GCasinoSeed(TEXT("Casino.Seed"),
		TEXT("Development: seed the casino's random numbers (Casino.Seed 7) so a test sees the same spins."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
		{
			if (UCasinoSubsystem* C = UCasinoSubsystem::Get(W); C && Args.Num() > 0)
			{
				C->SetSeed(FCString::Atoi(*Args[0]));
			}
		}));
	FAutoConsoleCommandWithWorldAndArgs GCasinoRefill(TEXT("Casino.Refill"),
		TEXT("Development: the +500 chips of a departure or port call."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* W)
		{
			if (UCasinoSubsystem* C = UCasinoSubsystem::Get(W)) { C->Refill(TEXT("console")); }
		}));
}

UCasinoSubsystem* UCasinoSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* W = WorldContext ? WorldContext->GetWorld() : nullptr;
	UGameInstance* GI = W ? W->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UCasinoSubsystem>() : nullptr;
}

void UCasinoSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Rng.Initialize(int32(FDateTime::Now().GetTicks() & 0x7fffffff));
	Save = Cast<UCasinoSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0));
	if (!Save)
	{
		Save = Cast<UCasinoSaveGame>(UGameplayStatics::CreateSaveGameObject(UCasinoSaveGame::StaticClass()));
		Save->Chips = CasinoMath::StartChips;
		Save->BestChips = Save->Chips;
		Store();
	}
}

void UCasinoSubsystem::Store()
{
	if (Save)
	{
		Save->BestChips = FMath::Max(Save->BestChips, Save->Chips);
		UGameplayStatics::SaveGameToSlot(Save, SlotName, 0);
	}
}

void UCasinoSubsystem::SetChips(int64 N)
{
	if (Save)
	{
		Save->Chips = FMath::Max<int64>(0, N);
		Store();
	}
}

void UCasinoSubsystem::Refill(const TCHAR* Why)
{
	if (!Save)
	{
		return;
	}
	const int64 Before = Save->Chips;
	Save->Chips = CasinoMath::Refill(Save->Chips);
	Store();
	UE_LOG(LogTemp, Log, TEXT("Casino: refill (%s) %lld -> %lld chips"), Why, Before, Save->Chips);
}

FSlotSpin UCasinoSubsystem::SpinSlot(int32 Bet)
{
	FSlotSpin S;
	S.Bet = Bet;
	if (!Save || Bet <= 0 || Save->Chips < Bet)
	{
		return S;
	}
	for (int32 I = 0; I < 3; ++I)
	{
		S.Stops[I] = Rng.RandRange(0, CasinoMath::StopsPerReel - 1);
	}
	S.Win = Bet * CasinoMath::LinePay(CasinoMath::StripSymbol(S.Stops[0]), CasinoMath::StripSymbol(S.Stops[1]),
		CasinoMath::StripSymbol(S.Stops[2]));
	S.bOk = true;
	// the chips change only when the reels have stopped (UShipWalkComponent pays then), but the spin is decided and
	// stored now, so quitting mid-spin neither loses nor repeats it
	Save->Chips += S.Win - Bet;
	++Save->SlotSpins;
	Save->SlotBet += Bet;
	Save->SlotWon += S.Win;
	Store();
	UE_LOG(LogTemp, Log, TEXT("Casino: slot bet %d stops %d %d %d win %d chips %lld"), Bet, S.Stops[0], S.Stops[1], S.Stops[2],
		S.Win, Save->Chips);
	return S;
}
