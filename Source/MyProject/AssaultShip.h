#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AssaultShip.generated.h"

class UStaticMeshComponent;

/**
 * Phase 22: the fictional amphibious assault ship, the F-35B's mother ship (SourceArt/Tools/build_assault_ship.py,
 * 257 m x 32 m). Origin: midships on the waterline, x forward. The flight deck is a plane 20 m up; the take-off lane runs
 * along the port side (y = -4 m) with six landing spots. It steams straight at SpeedMs (0 in port).
 */
UCLASS()
class MYPROJECT_API AAssaultShipActor : public AActor
{
	GENERATED_BODY()

public:
	AAssaultShipActor();

	static constexpr float DeckZCm = 2000.f;
	static constexpr float LaneYCm = -400.f;
	static constexpr float DeckHalfWidthCm = 1600.f;
	static constexpr float DeckAftCm = -12550.f;
	static constexpr float DeckFwdCm = 12500.f;
	static constexpr float StartXCm = -11200.f;
	static constexpr int32 NumSpots = 6;
	static float SpotXCm(int32 Spot);

	/** a landing spot on the deck, in the world (Spot 0 = forward) */
	FVector SpotWorld(int32 Spot) const;
	/** the point of the deck's plane under a world position, and whether it is on the deck */
	bool DeckBelow(const FVector& World, FVector& OutDeckPoint) const;
	FVector DeckVelocity() const { return GetActorForwardVector() * SpeedMs * 100.f; }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship")
	float SpeedMs = 0.f;

	virtual void Tick(float DeltaSeconds) override;

protected:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Hull;
};
