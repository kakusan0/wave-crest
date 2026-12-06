#include "ShipTrafficComponent.h"
#include "AIShipActor.h"
#include "ShipVoyageComponent.h"
#include "VoyageSubsystem.h"
#include "VoyageWeatherSubsystem.h"
#include "VoyageTrafficSubsystem.h"
#include "OceanFFTSubsystem.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "UObject/UnrealType.h"

UShipTrafficComponent::UShipTrafficComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UShipTrafficComponent::BeginPlay()
{
	Super::BeginPlay();
	LoadMeshes();
}

void UShipTrafficComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	for (AAIShipActor* A : Pool)
	{
		if (IsValid(A))
		{
			A->Destroy();
		}
	}
	Pool.Reset();
	CachedNearby.Reset();
	Super::EndPlay(Reason);
}

void UShipTrafficComponent::LoadMeshes()
{
	// Static meshes imported by SourceArt/Tools/phase17/p17_import_traffic_ships.py into /Game/CruiseShip/Meshes/Traffic
	ContainerMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/CruiseShip/Meshes/Traffic/SM_AI_Container.SM_AI_Container"));
	TankerMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/CruiseShip/Meshes/Traffic/SM_AI_Tanker.SM_AI_Tanker"));
	CruiseMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/CruiseShip/Meshes/Traffic/SM_AI_Cruise.SM_AI_Cruise"));
}

UStaticMesh* UShipTrafficComponent::MeshForClass(VoyageTrafficMath::EShipClass ShipClass) const
{
	switch (ShipClass)
	{
	case VoyageTrafficMath::EShipClass::Container: return ContainerMesh;
	case VoyageTrafficMath::EShipClass::Tanker:    return TankerMesh;
	case VoyageTrafficMath::EShipClass::Cruise:    return CruiseMesh;
	default:                                       return ContainerMesh;
	}
}

float UShipTrafficComponent::ShipNum(const TCHAR* Name, float Default) const
{
	const AActor* S = GetOwner();
	const FNumericProperty* P = S ? CastField<FNumericProperty>(S->GetClass()->FindPropertyByName(Name)) : nullptr;
	if (!P)
	{
		return Default;
	}
	const void* V = P->ContainerPtrToValuePtr<void>(S);
	return P->IsFloatingPoint() ? float(P->GetFloatingPointPropertyValue(V)) : float(P->GetSignedIntPropertyValue(V));
}

void UShipTrafficComponent::EnsurePoolSize(int32 Needed)
{
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	const int32 Target = FMath::Clamp(Needed, 0, VoyageTrafficMath::kMaxVisible3DShips);
	while (Pool.Num() < Target)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AAIShipActor* Actor = W->SpawnActor<AAIShipActor>(AAIShipActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
		if (!Actor)
		{
			break;
		}
		Pool.Add(Actor);
	}
}

void UShipTrafficComponent::HideAllPool()
{
	for (AAIShipActor* A : Pool)
	{
		if (IsValid(A))
		{
			A->Untrack();
		}
	}
}

void UShipTrafficComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const AActor* Owner = GetOwner();
	const UShipVoyageComponent* VC = Owner ? Owner->FindComponentByClass<UShipVoyageComponent>() : nullptr;
	const UVoyageSubsystem* V = UVoyageSubsystem::Get(this);
	UVoyageTrafficSubsystem* Traffic = UVoyageTrafficSubsystem::Get(this);
	if (!Owner || !VC || !V || !Traffic || VC->Stage != EVoyageStage::OpenSea || V->State != EVoyageState::AtSea)
	{
		CachedNearby.Reset();
		HideAllPool();
		return;
	}

	double SunElev = 30.0;
	double SunAz = 180.0;
	V->GetSun(SunElev, SunAz);

	double VisibilityM = 20000.0;
	if (const UVoyageWeatherSubsystem* WS = UVoyageWeatherSubsystem::Get(this))
	{
		if (WS->Now.bValid)
		{
			VisibilityM = double(WS->Now.VisibilityM);
		}
	}

	// the submarine, when it sails the voyage instead of the ship (Phase 20f)
	const double PlayerSpeedKn = VC->GetSubmarine() ? double(VC->MoverSpeedKn()) : double(ShipNum(TEXT("SpeedKnots"), float(V->CruiseKn)));
	Traffic->GetNearbyShips(V->Lon, V->Lat, V->HeadingDeg, PlayerSpeedKn, VisibilityM, SunElev, CachedNearby);

	EnsurePoolSize(CachedNearby.Num());

	const FVector PlayerLoc = VC->Mover()->GetActorLocation();
	const UOceanFFTSubsystem* FFT = UOceanFFTSubsystem::Get(this);
	constexpr double KmToCm = 100000.0;

	// each ship keeps its pool actor while it stays near (the list is sorted by range and reorders as ships pass):
	// a torpedo homing on an actor must not find it standing for another ship the next frame
	TArray<AAIShipActor*> ActorFor;
	ActorFor.SetNumZeroed(CachedNearby.Num());
	TArray<bool> Used;
	Used.SetNumZeroed(Pool.Num());
	for (int32 n = 0; n < CachedNearby.Num(); ++n)
	{
		for (int32 i = 0; i < Pool.Num(); ++i)
		{
			if (!Used[i] && IsValid(Pool[i]) && Pool[i]->IsTracked() && Pool[i]->GetAssignedShipId() == CachedNearby[n].Id)
			{
				ActorFor[n] = Pool[i];
				Used[i] = true;
				break;
			}
		}
	}
	for (int32 n = 0; n < CachedNearby.Num(); ++n)
	{
		for (int32 i = 0; i < Pool.Num() && !ActorFor[n]; ++i)
		{
			if (!Used[i] && IsValid(Pool[i]))
			{
				ActorFor[n] = Pool[i];
				Used[i] = true;
			}
		}
	}
	for (int32 i = 0; i < Pool.Num(); ++i)
	{
		if (!Used[i] && IsValid(Pool[i]))
		{
			Pool[i]->Untrack();
		}
	}

	for (int32 n = 0; n < CachedNearby.Num(); ++n)
	{
		AAIShipActor* Actor = ActorFor[n];
		if (!Actor)
		{
			continue;
		}
		const VoyageTrafficMath::FNearbyShip& Nb = CachedNearby[n];
		// Game axes: +X = north, +Y = east
		FVector WorldLoc(
			PlayerLoc.X + Nb.RelNorthKm * KmToCm,
			PlayerLoc.Y + Nb.RelEastKm * KmToCm,
			0.0);
		float PitchDeg = 0.f;
		float RollDeg = 0.f;
		if (FFT && FFT->IsActive())
		{
			const float ZMid = FFT->SurfaceZ(WorldLoc, 10000.f);
			WorldLoc.Z = double(ZMid);
			const double HalfLenCm = Nb.LengthM * 40.0;
			const double Rad = FMath::DegreesToRadians(Nb.HeadingDeg);
			const FVector Fwd(FMath::Cos(Rad) * HalfLenCm, FMath::Sin(Rad) * HalfLenCm, 0.0);
			const float ZBow = FFT->SurfaceZ(WorldLoc + Fwd, 10000.f);
			const float ZStern = FFT->SurfaceZ(WorldLoc - Fwd, 10000.f);
			PitchDeg = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(ZBow - ZStern, float(2.0 * HalfLenCm))), -8.f, 8.f);
		}
		Actor->Configure(MeshForClass(Nb.ShipClass), Nb.ShipClass, Nb.Id);
		// Visual 3D visibility obeys lookout range (fog/night), while radar/world map still detect within 30 km
		Actor->UpdatePose(WorldLoc, float(Nb.HeadingDeg), PitchDeg, RollDeg, Nb.bVisibleByLookout);
	}
}
