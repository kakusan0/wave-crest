// Phase 20i: fictional escort destroyer (ASubEscortActor) that patrols the open sea, detects the submarine by
// SubmarineMath::EscortDetectRangeM, closes in with active sonar pings, and fires enemy ASW torpedoes.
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
	bool IsAlert() const { return bAlert; }

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SubEscort") TObjectPtr<UStaticMeshComponent> Mesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SubEscort") FString Label = TEXT("護衛艦");

private:
	bool bSinking = false;
	bool bAlert = false;
	float AlertMemory = 0.f;
	float HeadingDeg = 0.f;
	float SpeedMs = 7.2f;       // ~14 kn patrol
	float PingTimer = 4.f;
	float FireCooldown = 6.f;
	float FoamTimer = 0.f;
	TWeakObjectPtr<ASubWeaponActor> ActiveTorpedo;
};
