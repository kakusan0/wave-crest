#include "JetStovlRig.h"

UJetStovlRigComponent::UJetStovlRigComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UJetStovlRigComponent::AddPart(const FJetPartMotion& M)
{
	Parts.Add(M);
}

float UJetStovlRigComponent::GroupWeight(FName Group) const
{
	// first version: every STOVL group follows the blend together (the sequence comes later)
	static const FName Gear(TEXT("Gear")), Bay(TEXT("Bay")), Canopy(TEXT("Canopy"));
	if (Group == Gear)
	{
		return FMath::Clamp(GearUp, 0.f, 1.f);
	}
	if (Group == Bay)
	{
		return FMath::Clamp(BayOpen, 0.f, 1.f);
	}
	if (Group == Canopy)
	{
		return FMath::Clamp(CanopyOpen, 0.f, 1.f);
	}
	return FMath::Clamp(STOVL_Blend, 0.f, 1.f);
}

void UJetStovlRigComponent::Apply()
{
	for (const FJetPartMotion& M : Parts)
	{
		if (USceneComponent* C = M.Comp.Get())
		{
			const float W = GroupWeight(M.Group);
			C->SetRelativeRotation(FRotator(M.Base.Pitch + M.Full.Pitch * W, M.Base.Yaw + M.Full.Yaw * W, M.Base.Roll + M.Full.Roll * W));
		}
	}
}

void UJetStovlRigComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	Apply();
}
