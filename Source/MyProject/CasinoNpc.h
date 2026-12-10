// Phase 19c: the casino's people (fictional, made in Blender by build_casino_npc.py): dealers, guests at the tables and
// slot machines, people at the bar and walking the aisle. Looks only (no game logic yet); they ride the ship.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CasinoNpc.generated.h"

class UAnimSequence;
class USkeletalMesh;
class USkeletalMeshComponent;
class URoomTypeData;
struct FShipRoomSpec;

UENUM()
enum class ECasinoNpcRole : uint8 { SlotPlayer, TableGuest, StoolGuest, Dealer, Roulette, Drinker, Watcher, Walker };

UCLASS()
class MYPROJECT_API ACasinoNpc : public AActor
{
	GENERATED_BODY()
public:
	ACasinoNpc();
	virtual void Tick(float Dt) override;

	/** builds the crowd of the casino room R (ship-local places from the room's fixed pieces); SlotTaken gets the slot
	 *  seats (UShipWalkComponent's order: slot banks in list order, three machines each) the slot players sit at */
	static void SpawnCrowd(UWorld* World, USceneComponent* ShipBody, const FShipRoomSpec& R, const URoomTypeData* Type, int32 Seed,
		TArray<ACasinoNpc*>& Out, TSet<int32>& SlotTaken, TSet<int32>& StoolTaken, TSet<int32>& BjTaken, TSet<int32>& BacTaken, TSet<int32>& StudTaken);

	UPROPERTY(VisibleAnywhere) TObjectPtr<USkeletalMeshComponent> Body;

	ECasinoNpcRole GetRole() const { return Role; }
	/** plays motion A_Npc_<Name> once (then back to the idle) */
	void Gesture(const TCHAR* Name);

private:
	void Setup(USkeletalMesh* Mesh, ECasinoNpcRole InRole, FRandomStream& Rng);
	void Loop(UAnimSequence* A, bool bRandomStart);
	void Once(UAnimSequence* A);
	void PlaceLocal(const FVector& Local, float Yaw);
	UAnimSequence* Idle() const;

	ECasinoNpcRole Role = ECasinoNpcRole::Watcher;
	TWeakObjectPtr<USceneComponent> Ship;
	FRandomStream Rng;
	float NextAct = 0.f;      // seconds to the next gesture
	float OnceLeft = -1.f;    // a one-shot motion playing
	// walkers: ship-local aisle box (x0, y0, x1, y1) and the walk
	FBox2D Aisle = FBox2D(ForceInit);
	FVector Pos = FVector::ZeroVector;
	FVector Goal = FVector::ZeroVector;
	float Yaw = 0.f;
	float Pause = 0.f;
};
