#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "JetFx.generated.h"

/**
 * Phase 22: the F-35B's exhaust effects (heat haze under the nozzles, the hover downwash on water / deck).
 * The owner sets Heat (0 idle .. 1 full vertical thrust), the nozzle / fan positions and the height above the surface.
 * First version: an empty shell; the effects come in the FX pass.
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class MYPROJECT_API UJetFxComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UJetFxComponent();

	/** 0..1 engine / lift system output */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jet")
	float Heat = 0.f;
	/** height of the aircraft's origin above the surface below (m); < 0 = unknown */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jet")
	float HeightM = -1.f;
	/** the surface below is water (spray) rather than a deck (dust, steam) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jet")
	bool bOverWater = true;

	/** the components the effects hang on (any may be null): the nozzle's last segment, the lift fan door, the airframe */
	void Init(USceneComponent* InNozzle, USceneComponent* InFanDoor, USceneComponent* InBody);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	TWeakObjectPtr<USceneComponent> Nozzle, FanDoor, Body;
};
