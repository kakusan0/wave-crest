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
	/** the last 5 deg of the 3BSM (90 -> 95), for the flight model's slow-down; only with the nozzle down */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jet", meta = (ClampMin = "0", ClampMax = "1"))
	float NozzleExtra = 0.f;

	/** where SetStovlTarget is taking STOVL_Blend (follows STOVL_Blend when it is set directly) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Jet")
	float StovlTarget = 0.f;
	/** seconds for a full 0 <-> 1 conversion at the current SetStovlTarget speed */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Jet")
	float StovlFullSeconds = 9.f;

	/** run the conversion toward Target (0..1) at a constant speed; a full 0 <-> 1 takes FullSeconds (<= 0: at once) */
	UFUNCTION(BlueprintCallable, Category = "Jet")
	void SetStovlTarget(float Target, float FullSeconds = 9.f);
	/** set STOVL_Blend at once and stop any timed conversion (same as writing STOVL_Blend) */
	UFUNCTION(BlueprintCallable, Category = "Jet")
	void SetStovlBlendNow(float Blend);
	UFUNCTION(BlueprintPure, Category = "Jet")
	bool IsStovlMoving() const { return STOVL_Blend != StovlTarget; }
	/** the 3BSM angle in degrees for the current floats (0..95) */
	UFUNCTION(BlueprintPure, Category = "Jet")
	float GetNozzleDeg() const;

	void AddPart(const FJetPartMotion& M);
	const TArray<FJetPartMotion>& GetParts() const { return Parts; }
	/** how far a group is deployed (0..1) for the current floats */
	float GroupWeight(FName Group) const;
	/** puts every part where the floats say (also called every tick) */
	void Apply();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	TArray<FJetPartMotion> Parts;
	TArray<uint8> PartGroups;          // JetStovlMath::EGroup per part, resolved once in AddPart
	bool bHasGearDoors = false;        // a GearDoor group exists: the gear runs door -> leg -> door
	float LastBlend = 0.f;             // STOVL_Blend as this component left it (to spot direct writes)
	float MoveSeconds = 0.f;           // time spent in the current timed conversion (for the log)

	void SyncDirectWrite();
};
