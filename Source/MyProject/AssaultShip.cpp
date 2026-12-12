#include "AssaultShip.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

AAssaultShipActor::AAssaultShipActor()
{
	PrimaryActorTick.bCanEverTick = true;
	Hull = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Hull"));
	RootComponent = Hull;
	Hull->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Hull->SetMobility(EComponentMobility::Movable);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(TEXT("/Game/CruiseShip/Meshes/Jet/SM_AssaultShip.SM_AssaultShip"));
	if (Mesh.Succeeded())
	{
		Hull->SetStaticMesh(Mesh.Object);
	}
}

float AAssaultShipActor::SpotXCm(int32 Spot)
{
	static const float X[NumSpots] = { 8800.f, 5800.f, 2800.f, -1200.f, -5200.f, -9200.f };
	return X[FMath::Clamp(Spot, 0, NumSpots - 1)];
}

FVector AAssaultShipActor::SpotWorld(int32 Spot) const
{
	return GetActorTransform().TransformPosition(FVector(SpotXCm(Spot), LaneYCm, DeckZCm));
}

bool AAssaultShipActor::DeckBelow(const FVector& World, FVector& OutDeckPoint) const
{
	const FVector L = GetActorTransform().InverseTransformPosition(World);
	OutDeckPoint = GetActorTransform().TransformPosition(FVector(L.X, L.Y, DeckZCm));
	return L.X > DeckAftCm && L.X < DeckFwdCm && FMath::Abs(L.Y) < DeckHalfWidthCm;
}

void AAssaultShipActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (SpeedMs != 0.f)
	{
		AddActorWorldOffset(GetActorForwardVector() * SpeedMs * 100.f * DeltaSeconds);
	}
}
