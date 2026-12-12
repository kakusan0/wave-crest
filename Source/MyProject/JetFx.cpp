#include "JetFx.h"

UJetFxComponent::UJetFxComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UJetFxComponent::Init(USceneComponent* InNozzle, USceneComponent* InFanDoor, USceneComponent* InBody)
{
	Nozzle = InNozzle;
	FanDoor = InFanDoor;
	Body = InBody;
}

void UJetFxComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
}
