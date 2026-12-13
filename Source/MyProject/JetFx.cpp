#include "JetFx.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "OceanFFTSubsystem.h"
#include "SeaStateDirector.h"

namespace
{
	// where the exhaust leaves the last nozzle segment / the lift fan's lower vanes (local cm, see F35B_parts_stovl.json:
	// NozzleB pivot x -745, the exit about 55 cm behind it; FanLow at x -10, z -96)
	const FVector NozzleExitLocal(-55.f, 0.f, 0.f);
	const FVector FanExitLocal(-10.f, 0.f, -100.f);
	const float FanDoorOpenDeg = 70.f;   // FanDoor's full rotation in the STOVL rig
}

UJetFxComponent::UJetFxComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;   // after the owner moved and the STOVL rig turned the nozzle
}

void UJetFxComponent::Init(USceneComponent* InNozzle, USceneComponent* InFanDoor, USceneComponent* InBody)
{
	Nozzle = InNozzle;
	FanDoor = InFanDoor;
	Body = InBody;
	FanDoorRest = InFanDoor ? InFanDoor->GetRelativeRotation().Quaternion() : FQuat::Identity;
	bBuilt = false;
}

void UJetFxComponent::Build()
{
	bBuilt = true;
	AActor* Owner = GetOwner();
	USceneComponent* B = Body.IsValid() ? Body.Get() : (Owner ? Owner->GetRootComponent() : nullptr);
	if (!Owner || !B)
	{
		return;
	}
	UStaticMesh* Cone = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/CruiseShip/FX/SM_Jet_HazeCone.SM_Jet_HazeCone"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	UMaterialInterface* Haze = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/CruiseShip/FX/M_JetHeatHaze.M_JetHeatHaze"), nullptr, LOAD_Quiet | LOAD_NoWarn);
	auto MakeTube = [&](USceneComponent* Parent, const FVector& Loc, const FRotator& Rot, const TCHAR* Name, TObjectPtr<UMaterialInstanceDynamic>& OutMID)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner, FName(Name));
		C->SetStaticMesh(Cone);
		C->SetMobility(EComponentMobility::Movable);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->SetReceivesDecals(false);
		C->bAffectDistanceFieldLighting = false;
		C->SetupAttachment(Parent);
		C->SetRelativeLocationAndRotation(Loc, Rot);
		C->SetVisibility(false);
		C->RegisterComponent();
		if (Haze)
		{
			OutMID = C->CreateDynamicMaterialInstance(0, Haze);
		}
		return C;
	};
	if (Cone)
	{
		// the tube's +X runs along the jet: the nozzle exhausts along the last segment's -X, the fan straight down
		NozzleHazeMesh = MakeTube(Nozzle.IsValid() ? Nozzle.Get() : B, Nozzle.IsValid() ? NozzleExitLocal : FVector(-800.f, 0.f, 0.f),
			FRotator(0.f, 180.f, 0.f), TEXT("Fx_NozzleHaze"), NozzleHazeMID);
		FanHazeMesh = MakeTube(B, FanExitLocal, FRotator(-90.f, 0.f, 0.f), TEXT("Fx_FanHaze"), FanHazeMID);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("JetFx: SM_Jet_HazeCone missing (run SourceArt/Tools/phase22/p22_fx.py)"));
	}
	WaterWash = MakeWash(TEXT("NS_JetDownwashWater"));
	DeckWash = MakeWash(TEXT("NS_JetDownwashDeck"));
}

UNiagaraComponent* UJetFxComponent::MakeWash(const TCHAR* Name)
{
	UNiagaraSystem* Sys = LoadObject<UNiagaraSystem>(nullptr, *FString::Printf(TEXT("/Game/CruiseShip/FX/%s.%s"), Name, Name), nullptr, LOAD_Quiet | LOAD_NoWarn);
	if (!Sys || !GetWorld())
	{
		UE_LOG(LogTemp, Warning, TEXT("JetFx: %s missing"), Name);
		return nullptr;
	}
	// world space, not attached: the ring stays on the surface while the aircraft moves above it
	UNiagaraComponent* C = UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Sys, GetOwner()->GetActorLocation(), FRotator::ZeroRotator,
		FVector(1.f), false, false);
	if (C)
	{
		C->SetVariableFloat(TEXT("Intensity"), 0.f);
		C->SetVariableFloat(TEXT("Plunge"), 0.f);
	}
	return C;
}

float UJetFxComponent::FindSurfaceZ(const FVector& P) const
{
	const float Fallback = HeightM >= 0.f ? float(P.Z) - HeightM * 100.f : float(P.Z) - 10000.f;
	if (bOverWater)
	{
		// the sea: the FFT surface (as SubmarinePawn::WaterZAt), the trace would hit the water body's flat collision
		if (const UOceanFFTSubsystem* Fft = UOceanFFTSubsystem::Get(this))
		{
			if (Fft->IsActive())
			{
				return Fft->SurfaceZ(P, 20000.f);
			}
		}
		return Fallback;
	}
	// The carrier has no collision. A trace would find the harbour floor under it.
	if (HeightM >= 0.f) return Fallback;
	UWorld* W = GetWorld();
	if (!W)
	{
		return Fallback;
	}
	FCollisionQueryParams Q(SCENE_QUERY_STAT(JetFxSurface), true, GetOwner());
	FHitResult Hit;
	if (W->LineTraceSingleByChannel(Hit, P, P - FVector(0.f, 0.f, 10000.f), ECC_Visibility, Q))
	{
		return float(Hit.ImpactPoint.Z);
	}
	return Fallback;
}

void UJetFxComponent::SetHaze(UStaticMeshComponent* Mesh, UMaterialInstanceDynamic* MID, float Strength, float LenCm, float Width)
{
	if (!Mesh)
	{
		return;
	}
	const bool bOn = Strength > 0.01f && LenCm > 50.f;
	if (Mesh->IsVisible() != bOn)
	{
		Mesh->SetVisibility(bOn);
	}
	if (!bOn)
	{
		return;
	}
	Mesh->SetRelativeScale3D(FVector(LenCm / 100.f, Width, Width));   // the tube is 1 m long, radius 0.5 .. 1 m
	if (MID)
	{
		MID->SetScalarParameterValue(TEXT("Heat"), Strength);
	}
}

void UJetFxComponent::DriveWash(UNiagaraComponent* C, float Intensity, const FVector& At, float Scale)
{
	if (!C)
	{
		return;
	}
	if (Intensity > 0.02f)
	{
		C->SetWorldLocation(At);
		C->SetWorldScale3D(FVector(Scale, Scale, 1.f));
		C->SetVariableFloat(TEXT("Intensity"), Intensity);
		if (!C->IsActive())
		{
			C->Activate(false);
		}
	}
	else if (C->IsActive())
	{
		C->SetVariableFloat(TEXT("Intensity"), 0.f);
		C->Deactivate();   // the particles in the air finish
	}
}

void UJetFxComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!bBuilt)
	{
		Build();
	}
	AActor* Owner = GetOwner();
	USceneComponent* B = Body.IsValid() ? Body.Get() : (Owner ? Owner->GetRootComponent() : nullptr);
	if (!B)
	{
		return;
	}
	const float H = FMath::Clamp(Heat, 0.f, 1.f);
	const FVector Origin = B->GetComponentLocation();
	SurfaceZ = FindSurfaceZ(Origin);
	const float HeightAbove = HeightM >= 0.f ? HeightM : float(Origin.Z - SurfaceZ) / 100.f;

	// how far the lift fan door is open (0..1) and where the jets point
	float FanOpen = 0.f;
	if (FanDoor.IsValid())
	{
		const FQuat Rel = FanDoor->GetRelativeRotation().Quaternion();
		FanOpen = FMath::Clamp(FMath::RadiansToDegrees(Rel.AngularDistance(FanDoorRest)) / FanDoorOpenDeg, 0.f, 1.f);
	}
	// a tube's length: as long as the hot gas stays visibly hot, but not through the surface below
	auto TubeLen = [&](UStaticMeshComponent* Tube, float MaxLen) -> float
	{
		if (!Tube)
		{
			return 0.f;
		}
		const FVector E = Tube->GetComponentLocation();
		const FVector D = Tube->GetForwardVector();
		if (E.Z <= SurfaceZ)
		{
			return 0.f;
		}
		if (D.Z < -0.15f)
		{
			const float ToSurface = float(E.Z - SurfaceZ) / float(-D.Z);
			return FMath::Min(MaxLen, ToSurface + 80.f);   // a little into it: the material's depth fade softens the meeting line
		}
		return MaxLen;
	};
	const float NozzleLen = TubeLen(NozzleHazeMesh, 600.f + 900.f * H);
	const float FanLen = TubeLen(FanHazeMesh, 400.f + 500.f * H);
	SetHaze(NozzleHazeMesh, NozzleHazeMID, H * NozzleHaze, NozzleLen, 1.1f);
	SetHaze(FanHazeMesh, FanHazeMID, H * FanOpen * FanHaze, FanLen, 1.3f);

	// downwash: the downward share of the thrust (about half nozzle, half lift fan in the hover), weaker with height
	const float NozzleDown = NozzleHazeMesh ? FMath::Max(0.f, -float(NozzleHazeMesh->GetForwardVector().Z)) : 0.f;
	const float Down = H * (0.5f * NozzleDown + 0.5f * FanOpen);
	const float Span = FMath::Max(1.f, DownwashMaxM - DownwashFullM);
	const float Fall = FMath::Pow(FMath::Clamp(1.f - (HeightAbove - DownwashFullM) / Span, 0.f, 1.f), 1.3f);
	Downwash = FMath::Clamp(Down * Fall * 1.25f, 0.f, 1.f);

	// the ring's centre: under the middle of the two jets, on the surface
	FVector Mid = Origin;
	if (NozzleHazeMesh && FanHazeMesh)
	{
		Mid = 0.5f * (NozzleHazeMesh->GetComponentLocation() + FanHazeMesh->GetComponentLocation());
	}
	const FVector At(Mid.X, Mid.Y, SurfaceZ + 20.f);
	const float RingScale = FMath::Clamp(0.7f + HeightAbove / 15.f, 0.7f, 3.f);   // higher up the downwash spreads wider
	DriveWash(WaterWash, bOverWater ? Downwash : 0.f, At, RingScale);
	DriveWash(DeckWash, bOverWater ? 0.f : Downwash, At, RingScale);

	// white water: a ring of foam in the wake map (5 times a second, it adds up and fades with the wake)
	FoamClock += DeltaTime;
	if (bOverWater && Downwash > 0.05f && FoamClock >= 0.2f)
	{
		FoamClock = 0.f;
		const float R = 550.f * RingScale;
		const int32 N = 10;
		for (int32 i = 0; i < N; ++i)
		{
			const float A0 = 2.f * PI * i / N, A1 = 2.f * PI * (i + 1) / N;
			ASeaStateDirector::AddFoam(this, At + FVector(FMath::Cos(A0) * R, FMath::Sin(A0) * R, 0.f),
				At + FVector(FMath::Cos(A1) * R, FMath::Sin(A1) * R, 0.f), 200.f * RingScale, 0.12f * Downwash);
		}
		ASeaStateDirector::AddFoam(this, At, At, 300.f * RingScale, 0.08f * Downwash);
	}

	LogClock += DeltaTime;
	if (LogClock >= 2.f)
	{
		LogClock = 0.f;
		UE_LOG(LogTemp, Log, TEXT("JetFx: heat %.2f fan %.2f nozzle down %.2f height %.1f m surface %.0f %s downwash %.2f haze %.0f / %.0f cm"),
			H, FanOpen, NozzleDown, HeightAbove, SurfaceZ, bOverWater ? TEXT("water") : TEXT("deck"), Downwash, NozzleLen, FanLen);
	}
}

void UJetFxComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (UNiagaraComponent* C : { WaterWash.Get(), DeckWash.Get() })
	{
		if (C)
		{
			C->DestroyComponent();
		}
	}
	WaterWash = nullptr;
	DeckWash = nullptr;
	Super::EndPlay(EndPlayReason);
}
