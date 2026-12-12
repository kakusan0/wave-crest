#include "JetStovlRig.h"
#include "JetStovlMath.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"

namespace
{
	JetStovlMath::EGroup GroupOf(FName Group)
	{
		static TMap<FName, JetStovlMath::EGroup> Cache;
		if (const JetStovlMath::EGroup* G = Cache.Find(Group))
		{
			return *G;
		}
		const JetStovlMath::EGroup G = JetStovlMath::GroupFromName(TCHAR_TO_ANSI(*Group.ToString()));
		Cache.Add(Group, G);
		return G;
	}
}

UJetStovlRigComponent::UJetStovlRigComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UJetStovlRigComponent::AddPart(const FJetPartMotion& M)
{
	Parts.Add(M);
	const JetStovlMath::EGroup G = GroupOf(M.Group);
	PartGroups.Add(static_cast<uint8>(G));
	bHasGearDoors |= G == JetStovlMath::EGroup::GearDoor;
}

float UJetStovlRigComponent::GroupWeight(FName Group) const
{
	// the conversion sequence (overlapping eased windows of STOVL_Blend) lives in JetStovlMath.h
	return JetStovlMath::GroupWeight(GroupOf(Group), STOVL_Blend, NozzleExtra, GearUp, BayOpen, CanopyOpen, bHasGearDoors);
}

float UJetStovlRigComponent::GetNozzleDeg() const
{
	return JetStovlMath::NozzleDeg(STOVL_Blend, NozzleExtra);
}

void UJetStovlRigComponent::Apply()
{
	// each group's weight once per call; every part (also each segment of the nozzle chain) takes its own rot x weight
	constexpr int32 NumGroups = static_cast<int32>(JetStovlMath::EGroup::Canopy) + 1;
	float W[NumGroups];
	for (int32 g = 0; g < NumGroups; ++g)
	{
		W[g] = JetStovlMath::GroupWeight(static_cast<JetStovlMath::EGroup>(g), STOVL_Blend, NozzleExtra, GearUp, BayOpen, CanopyOpen, bHasGearDoors);
	}
	for (int32 i = 0; i < Parts.Num(); ++i)
	{
		const FJetPartMotion& M = Parts[i];
		if (USceneComponent* C = M.Comp.Get())
		{
			const uint8 G = PartGroups.IsValidIndex(i) ? PartGroups[i] : 0;
			const float Wt = G < NumGroups ? W[G] : FMath::Clamp(STOVL_Blend, 0.f, 1.f);
			C->SetRelativeRotation(FRotator(M.Base.Pitch + M.Full.Pitch * Wt, M.Base.Yaw + M.Full.Yaw * Wt, M.Base.Roll + M.Full.Roll * Wt));
		}
	}
}

void UJetStovlRigComponent::SyncDirectWrite()
{
	// someone wrote STOVL_Blend directly (Jet.Stovl, Jet.Show, a Blueprint): take it as the new start and stop moving
	if (STOVL_Blend != LastBlend)
	{
		STOVL_Blend = FMath::Clamp(STOVL_Blend, 0.f, 1.f);
		StovlTarget = STOVL_Blend;
		LastBlend = STOVL_Blend;
	}
}

void UJetStovlRigComponent::SetStovlTarget(float Target, float FullSeconds)
{
	SyncDirectWrite();
	StovlTarget = FMath::Clamp(Target, 0.f, 1.f);
	StovlFullSeconds = FMath::Max(FullSeconds, 0.f);
	MoveSeconds = 0.f;
	if (StovlFullSeconds <= 0.f)
	{
		STOVL_Blend = LastBlend = StovlTarget;
		Apply();
	}
	UE_LOG(LogTemp, Log, TEXT("JetStovl: %.2f -> %.2f (full conversion %.1f s)"), STOVL_Blend, StovlTarget, StovlFullSeconds);
}

void UJetStovlRigComponent::SetStovlBlendNow(float Blend)
{
	STOVL_Blend = LastBlend = StovlTarget = FMath::Clamp(Blend, 0.f, 1.f);
	Apply();
}

void UJetStovlRigComponent::BeginPlay()
{
	Super::BeginPlay();
	STOVL_Blend = FMath::Clamp(STOVL_Blend, 0.f, 1.f);
	StovlTarget = LastBlend = STOVL_Blend;
}

void UJetStovlRigComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	SyncDirectWrite();
	if (STOVL_Blend != StovlTarget)
	{
		MoveSeconds += DeltaTime;
		STOVL_Blend = JetStovlMath::StepToward(STOVL_Blend, StovlTarget, StovlFullSeconds, DeltaTime);
		LastBlend = STOVL_Blend;
		if (STOVL_Blend == StovlTarget)
		{
			UE_LOG(LogTemp, Log, TEXT("JetStovl: reached %.2f in %.1f s (nozzle %.0f deg)"), STOVL_Blend, MoveSeconds, GetNozzleDeg());
		}
	}
	Apply();
}

namespace
{
	float JetArg(const TArray<FString>& A, int32 I, float Def)
	{
		return A.IsValidIndex(I) ? FCString::Atof(*A[I]) : Def;
	}

	template <typename F>
	int32 ForEachRig(UWorld* W, F&& Fn)
	{
		int32 N = 0;
		if (!W)
		{
			return 0;
		}
		for (TActorIterator<AActor> It(W); It; ++It)
		{
			if (UJetStovlRigComponent* R = It->FindComponentByClass<UJetStovlRigComponent>())
			{
				Fn(R);
				++N;
			}
		}
		return N;
	}

	FAutoConsoleCommandWithWorldAndArgs GJetStovlTo(TEXT("Jet.StovlTo"),
		TEXT("Jet.StovlTo <0..1> [seconds for a full conversion, default 9]: run the STOVL conversion in time"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
		{
			const float Target = FMath::Clamp(JetArg(A, 0, 1.f), 0.f, 1.f);
			const float Secs = JetArg(A, 1, JetStovlMath::DefaultConversionS);
			const int32 N = ForEachRig(W, [&](UJetStovlRigComponent* R) { R->SetStovlTarget(Target, Secs); });
			UE_LOG(LogTemp, Log, TEXT("Jet.StovlTo %.2f %.1f s: %d jet(s)"), Target, Secs, N);
		}));
	FAutoConsoleCommandWithWorldAndArgs GJetNozzleExtra(TEXT("Jet.NozzleExtra"),
		TEXT("Jet.NozzleExtra <0..1>: the last 5 deg of the swivel nozzle (90 -> 95)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
		{
			const float V = FMath::Clamp(JetArg(A, 0, 1.f), 0.f, 1.f);
			ForEachRig(W, [&](UJetStovlRigComponent* R) { R->NozzleExtra = V; });
		}));
}
