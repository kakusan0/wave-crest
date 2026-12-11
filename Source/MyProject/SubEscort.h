// Phase 20i: fictional escort destroyer (ASubEscortActor) that patrols the open sea and fires enemy ASW torpedoes.
// 20j (realistic): it listens passively while patrolling (SubmarineMath::PassiveExcessDb, a chance each second),
// hunts a contact by sprint and drift with active pings, searches the last position (datum) when it loses it,
// and gives up after DatumSearchS. Prompts/Phase20_Submarine.md 20j.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SubWeapons.h"
#include "SubEscort.generated.h"

class UStaticMeshComponent;

UCLASS()
class MYPROJECT_API ASubEscortActor : public AActor
{
	GENERATED_BODY()

public:
	ASubEscortActor();
	virtual void Tick(float DeltaSeconds) override;

	void Setup(const FString& InLabel, float InHeadingDeg);
	/** Sunk by the player's torpedo, missile or mine: spawns a sinking wreck and removes this actor. */
	void SinkBy(const FVector& At, ESubWeapon By);
	bool IsSinking() const { return bSinking; }
	/** hunting the submarine (holding a contact or searching where it was last) */
	bool IsAlert() const { return Mode != EMode::Patrol; }
	bool HasContact() const { return Mode == EMode::Contact; }
	/** its speed now (kn): what the submarine's sonar hears of it */
	float SpeedKnNow() const { return SpeedMs / 0.514444f; }
	/** the voyage re-centred the world: the patrol station and the datum move with it */
	void ShiftBy(const FVector& Move);
	/** dev / tests (Sub.SpawnEscort ... alert): start already holding a contact on the boat */
	void StartHunting(const FVector& SubAt);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SubEscort") TObjectPtr<UStaticMeshComponent> Mesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SubEscort") FString Label = TEXT("護衛艦");

private:
	enum class EMode : uint8 { Patrol, Contact, Datum };
	void OnDetect(class ASubmarinePawn* Sub, const FVector& SubAt, float DistM, const TCHAR* How);

	bool bSinking = false;
	EMode Mode = EMode::Patrol;
	FVector PatrolCentre = FVector::ZeroVector;
	FVector LastKnown = FVector::ZeroVector;
	float ContactAge = 0.f;     // s since the boat was last detected
	float DatumT = 0.f;         // s searching the datum
	float RollT = 0.f;          // once-a-second detection roll
	float SprintT = 0.f;        // sprint-and-drift cycle
	float WanderT = 30.f;       // patrol: next change of heading
	float LogT = 0.f;           // test log of what it hears, every 10 s
	bool bPingHeardSaid = false;
	float HeadingDeg = 0.f;
	float SpeedMs = 7.2f;       // ~14 kn patrol
	float PingTimer = 3.f;
	float FireCooldown = 6.f;
	float FoamTimer = 0.f;
	TWeakObjectPtr<ASubWeaponActor> ActiveTorpedo;
};
