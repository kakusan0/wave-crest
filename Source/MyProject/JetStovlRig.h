#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "JetStovlRig.generated.h"

/** One moving part of the F-35B, from Content/CruiseShip/Jet/Data/F35B_parts_*.json "Motion" (see SourceArt/Tools/f35b_common.py). */
struct FJetPartMotion
{
	FName Part;
	FRotator Full = FRotator::ZeroRotator;   // relative rotation when its group is fully deployed (weight 1)
	FName Group;                             // FanDoor, FanLow, Nozzle, RollPost, AuxInlet (STOVL_Blend), Gear, Bay, Canopy
	FName Parent;                            // the part it rides on (None = the airframe)
	FRotator Base = FRotator::ZeroRotator;   // its rest rotation
	TWeakObjectPtr<USceneComponent> Comp;
};

/**
 * Phase 22: drives the F-35B's moving parts (separate static meshes, the same way as the submarine's) from a few floats.
 * STOVL_Blend 0..1 runs the conversion: lift fan doors, the swivel nozzle down, the roll posts, the auxiliary inlets.
 * GearUp / BayOpen / CanopyOpen 0..1 move their groups. Owners (AJetShowcaseActor, later the jet pawn) add the parts.
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class MYPROJECT_API UJetStovlRigComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UJetStovlRigComponent();

	/** 0 = conventional flight, 1 = the lift system fully open and the nozzle down */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jet", meta = (ClampMin = "0", ClampMax = "1"))
	float STOVL_Blend = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jet", meta = (ClampMin = "0", ClampMax = "1"))
	float GearUp = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jet", meta = (ClampMin = "0", ClampMax = "1"))
	float BayOpen = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jet", meta = (ClampMin = "0", ClampMax = "1"))
	float CanopyOpen = 0.f;

	void AddPart(const FJetPartMotion& M);
	const TArray<FJetPartMotion>& GetParts() const { return Parts; }
	/** how far a group is deployed (0..1) for the current floats */
	float GroupWeight(FName Group) const;
	/** puts every part where the floats say (also called every tick) */
	void Apply();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	TArray<FJetPartMotion> Parts;
};
