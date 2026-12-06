#include "AIShipActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

AAIShipActor::AAIShipActor()
{
	PrimaryActorTick.bCanEverTick = false;
	HullMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HullMesh"));
	RootComponent = HullMesh;
	HullMesh->SetMobility(EComponentMobility::Movable);
	HullMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HullMesh->SetGenerateOverlapEvents(false);
	HullMesh->SetCastShadow(true);
	SetActorHiddenInGame(true);
}

void AAIShipActor::Configure(UStaticMesh* Mesh, VoyageTrafficMath::EShipClass InClass, int32 InShipId)
{
	AssignedShipId = InShipId;
	ShipClass = InClass;
	if (HullMesh && HullMesh->GetStaticMesh() != Mesh)
	{
		HullMesh->SetStaticMesh(Mesh);
	}
}

void AAIShipActor::UpdatePose(const FVector& WorldLoc, float YawDeg, float PitchDeg, float RollDeg, bool bVisible)
{
	const bool bHasMesh = HullMesh && HullMesh->GetStaticMesh() != nullptr;
	bTracked = bHasMesh;
	SetActorHiddenInGame(!(bVisible && bHasMesh));
	if (bHasMesh)
	{
		SetActorLocationAndRotation(WorldLoc, FRotator(PitchDeg, YawDeg, RollDeg), false, nullptr, ETeleportType::TeleportPhysics);
	}
}

void AAIShipActor::Untrack()
{
	bTracked = false;
	AssignedShipId = -1;
	SetActorHiddenInGame(true);
}
