#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AssaultShip.generated.h"

class UStaticMeshComponent;
class USpotLightComponent;
class UPointLightComponent;
class ASeaStateDirector;

/**
 * Phase 22: the fictional amphibious assault ship, the F-35B's mother ship (SourceArt/Tools/build_assault_ship.py,
 * 257 m x 32 m). Origin: midships on the waterline, x forward. The flight deck is a plane 20 m up; the take-off lane runs
 * along the port side (y = -4 m) with six landing spots. It steams straight at SpeedMs (0 in port).
 * Night lighting (Prompts/Phase22/lighting.md): flood lights on the island mast and faces and along the port deck edge,
 * and a weak lamp over each landing spot. They fade in with ASeaStateDirector's Night (or the sun's height) and are off
 * in daylight. Console: Jet.DeckLights -1 (auto) | 0 | 1, Jet.DeckLightScale <x>.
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

	/** flood light candela at full night (before Jet.DeckLightScale) */
	UPROPERTY(EditAnywhere, Category = "Ship|Lights")
	float MastFloodCandela = 12000.f;
	UPROPERTY(EditAnywhere, Category = "Ship|Lights")
	float IslandFloodCandela = 5000.f;
	UPROPERTY(EditAnywhere, Category = "Ship|Lights")
	float EdgeFloodCandela = 1500.f;
	/** the weak lamp over each landing spot */
	UPROPERTY(EditAnywhere, Category = "Ship|Lights")
	float SpotLampCandela = 40.f;

protected:
	/** 0 = day (all off) .. 1 = night */
	float DeckLightLevel();
	void UpdateDeckLights();

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Hull;
	UPROPERTY(VisibleAnywhere)
	TArray<TObjectPtr<USpotLightComponent>> Floods;
	UPROPERTY(VisibleAnywhere)
	TArray<TObjectPtr<UPointLightComponent>> SpotLamps;
	/** which candela property each flood uses at full night: 0 mast, 1 island, 2 edge (same order as Floods) */
	TArray<uint8> FloodKind;
	TWeakObjectPtr<ASeaStateDirector> Director;
	double DirectorScanT = -100.0;
	float LastLevel = -1.f;
};
