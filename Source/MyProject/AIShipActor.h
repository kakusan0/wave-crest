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
	/** Place the ship. Out of the lookout's sight (fog, night) it is still placed, hidden, so sonar and weapons can track it. */
	void UpdatePose(const FVector& WorldLoc, float YawDeg, float PitchDeg, float RollDeg, bool bVisible);
	/** Not standing for any ship now (pool spare, harbour, sunk): hidden and not a contact. */
	void Untrack();
	/** Stands for a ship within 30 km this frame (seen or not). */
	bool IsTracked() const { return bTracked; }

	int32 GetAssignedShipId() const { return AssignedShipId; }
	VoyageTrafficMath::EShipClass GetShipClass() const { return ShipClass; }

private:
	UPROPERTY(VisibleAnywhere, Category = "Traffic")
	TObjectPtr<UStaticMeshComponent> HullMesh;

	int32 AssignedShipId = -1;
	bool bTracked = false;
	VoyageTrafficMath::EShipClass ShipClass = VoyageTrafficMath::EShipClass::Container;
};
