#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VoyageTrafficMath.h"
#include "ShipTrafficComponent.generated.h"

class AAIShipActor;
class UStaticMesh;

/**
 * Phase 17: manages the 3D pool of up to 12 nearby AI ships on the open sea.
 * Attached to BP_CruiseShip at run time by UShipKeyGuideComponent (no Blueprint edits).
 * Places AI ships relative to the player ship's current 3D location so 2 km open-sea recentring is seamless.
 */
UCLASS(ClassGroup = (Ship), meta = (BlueprintSpawnableComponent))
class MYPROJECT_API UShipTrafficComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UShipTrafficComponent();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	const TArray<VoyageTrafficMath::FNearbyShip>& GetCachedNearbyShips() const { return CachedNearby; }

private:
	void LoadMeshes();
	void EnsurePoolSize(int32 Needed);
	void HideAllPool();
	UStaticMesh* MeshForClass(VoyageTrafficMath::EShipClass ShipClass) const;
	float ShipNum(const TCHAR* Name, float Default) const;

	UPROPERTY(Transient) TObjectPtr<UStaticMesh> ContainerMesh;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> TankerMesh;
	UPROPERTY(Transient) TObjectPtr<UStaticMesh> CruiseMesh;
	UPROPERTY(Transient) TArray<TObjectPtr<AAIShipActor>> Pool;
	TArray<VoyageTrafficMath::FNearbyShip> CachedNearby;
};
