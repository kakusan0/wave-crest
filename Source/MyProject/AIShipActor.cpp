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
	const bool bShow = bVisible && HullMesh && HullMesh->GetStaticMesh() != nullptr;
	SetActorHiddenInGame(!bShow);
	if (bShow)
	{
		SetActorLocationAndRotation(WorldLoc, FRotator(PitchDeg, YawDeg, RollDeg), false, nullptr, ETeleportType::TeleportPhysics);
	}
}
