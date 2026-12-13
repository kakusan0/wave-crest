#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "JetShowcase.generated.h"

class UStaticMeshComponent;
class UJetStovlRigComponent;
class UJetFxComponent;
class UJetViewComponent;
class AAssaultShipActor;

/**
 * Phase 22: the F-35B put together from its parts (Content/CruiseShip/Jet/Data/F35B_parts_*.json + the meshes
 * /Game/CruiseShip/Meshes/Jet/SM_F35B_<part>), to look at its shape, materials, STOVL parts, effects and cockpit.
 * The flyable pawn uses the same assembly (BuildAirframe).
 *
 * Console (editor -game): Jet.Show [deck|deckhover|hover|air] puts the assault ship in open water beside the cruise ship
 * and the aircraft on / over it; Jet.Stovl <0..1>, Jet.Gear <0..1> (1 = up), Jet.Bay <0..1>, Jet.Canopy <0..1>,
 * Jet.View chase|hover|cockpit|deck, Jet.Heat <0..1>, Jet.Hide.
 */
UCLASS()
class MYPROJECT_API AJetShowcaseActor : public AActor
{
	GENERATED_BODY()

public:
	AJetShowcaseActor();
	static FTransform FindDeckSpawn(UWorld* World, AActor* CruiseShip);

	/** reads the parts files and makes a mesh component per part on Owner (attached under Root); returns the pivots (cm) */
	static TMap<FName, FVector> BuildAirframe(AActor* Owner, USceneComponent* Root, UJetStovlRigComponent* Rig,
		TMap<FName, UStaticMeshComponent*>& OutParts);

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USceneComponent> Airframe;
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UJetStovlRigComponent> Rig;
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UJetFxComponent> Fx;
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UJetViewComponent> View;

	TMap<FName, UStaticMeshComponent*> Parts;
	TMap<FName, FVector> Pivots;
	TWeakObjectPtr<AAssaultShipActor> Ship;

	void SetHeat(float Heat);

protected:
	virtual void BeginPlay() override;
};
