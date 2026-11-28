#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VoyageTrafficMath.h"
#include "AIShipActor.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

/**
 * Phase 17: lightweight 3D AI ship actor spawned on the open sea by UShipTrafficComponent.
 * Inherits AActor (NOT AStaticMeshActor) so UShipVoyageComponent::ShowHarbour(false) never hides it.
 */
UCLASS()
class MYPROJECT_API AAIShipActor : public AActor
{
	GENERATED_BODY()

public:
	AAIShipActor();

	void Configure(UStaticMesh* Mesh, VoyageTrafficMath::EShipClass InClass, int32 InShipId);
	void UpdatePose(const FVector& WorldLoc, float YawDeg, float PitchDeg, float RollDeg, bool bVisible);

	int32 GetAssignedShipId() const { return AssignedShipId; }
	VoyageTrafficMath::EShipClass GetShipClass() const { return ShipClass; }

private:
	UPROPERTY(VisibleAnywhere, Category = "Traffic")
	TObjectPtr<UStaticMeshComponent> HullMesh;

	int32 AssignedShipId = -1;
	VoyageTrafficMath::EShipClass ShipClass = VoyageTrafficMath::EShipClass::Container;
};
