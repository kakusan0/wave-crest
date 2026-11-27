#include "ShipWaveCamComponent.h"
#include "OceanFFTSubsystem.h"
#include "ShipWaveMotionComponent.h"
#include "ShipWalkComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"
#include "WaterBodyActor.h"
#include "WaterBodyComponent.h"
#include "WaterBodyTypes.h"

UShipWaveCamComponent::UShipWaveCamComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;   // after the ship has moved this frame
}

const TCHAR* UShipWaveCamComponent::ModeName(int32 M)
{
	switch (M)
	{
	case 1: return TEXT("波面カメラ：船首の斜め前");
	case 2: return TEXT("波面カメラ：船尾の斜め後ろ");
	case 3: return TEXT("波面カメラ：船体のすぐ横");
	default: return TEXT("");
	}
}

void UShipWaveCamComponent::FindWater()
{
	UWaterBodyComponent* Fallback = nullptr;
	for (TActorIterator<AWaterBody> It(GetWorld()); It; ++It)
	{
		if (UWaterBodyComponent* C = It->GetWaterBodyComponent())
		{
			if (It->GetWaterBodyType() == EWaterBodyType::Ocean)
			{
				Water = C;
				return;
			}
			Fallback = Fallback ? Fallback : C;
		}
	}
	Water = Fallback;
}

float UShipWaveCamComponent::WaveHeightAt(const FVector& P) const
{
	if (!Water.IsValid())
	{
		return 0.f;
	}
	// same water depth as the hull uses, so the camera bobs with the waves the player sees around the ship
	const UShipWaveMotionComponent* WM = GetOwner()->FindComponentByClass<UShipWaveMotionComponent>();
	const float Depth = WM && WM->HullWaterDepth > 0.f ? WM->HullWaterDepth : 20000.f;
	if (const UOceanFFTSubsystem* Fft = UOceanFFTSubsystem::Get(this))
	{
		if (Fft->IsActive())
		{
			return Fft->SurfaceZ(P, Depth) - float(Water->GetComponentLocation().Z);
		}
	}
	FWaveInfo Info;
	return Water->GetWaveInfoAtPosition(P, Depth, false, Info) ? Info.Height : 0.f;
}

void UShipWaveCamComponent::Cycle()
{
	AActor* Ship = GetOwner();
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!Ship || !PC)
	{
		return;
	}
	if (const FBoolProperty* Ws = CastField<FBoolProperty>(Ship->GetClass()->FindPropertyByName(TEXT("InWorkshop"))))
	{
		if (Ws->GetPropertyValue_InContainer(Ship))
		{
			return;   // B buys parts in the engine room
		}
	}
	if (const UShipWalkComponent* Walk = Ship->FindComponentByClass<UShipWalkComponent>())
	{
		if (Walk->bWalking)
		{
			return;   // the passenger's own eyes while walking
		}
	}
	Mode = (Mode + 1) % 4;
	if (Mode == 0)
	{
		PC->SetViewTargetWithBlend(Ship, 0.6f);
		return;
	}
	if (!Water.IsValid())
	{
		FindWater();
	}
	if (!Cam)
	{
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Cam = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), Ship->GetActorTransform(), SP);
		if (Cam)
		{
			Cam->GetCameraComponent()->SetFieldOfView(FieldOfView);
			Cam->GetCameraComponent()->bConstrainAspectRatio = false;
		}
	}
	if (!Cam)
	{
		Mode = 0;
		return;
	}
	const AActor* Pending = PC->PlayerCameraManager ? PC->PlayerCameraManager->PendingViewTarget.Target.Get() : nullptr;
	const bool bFirst = PC->GetViewTarget() != Cam && Pending != Cam;
	PlaceCamera(0.f, true);
	if (bFirst)
	{
		PC->SetViewTargetWithBlend(Cam, 0.6f);
	}
}

void UShipWaveCamComponent::PlaceCamera(float DeltaTime, bool bSnap)
{
	AActor* Ship = GetOwner();
	// the hull's middle (the actor origin is not at midships)
	FVector S = Ship->GetActorLocation();
	TArray<UPrimitiveComponent*> Prims;
	Ship->GetComponents(Prims);
	for (UPrimitiveComponent* Pc : Prims)
	{
		if (Pc->GetFName() == FName(TEXT("ShipBody")))
		{
			S = Pc->Bounds.Origin;
			break;
		}
	}
	S.Z = Ship->GetActorLocation().Z;
	FVector Fwd = Ship->GetActorForwardVector();
	Fwd.Z = 0.f;
	Fwd = Fwd.GetSafeNormal();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Fwd);
	// shot layouts (ship-relative, cm): where the camera floats and what it looks at
	FVector Off, LookOff;
	switch (Mode)
	{
	case 1: Off = Fwd * 22000.f + Right * 11000.f;  LookOff = Fwd * 7000.f;  break;   // bow quarter, looking back at the bow
	case 2: Off = -Fwd * 15000.f - Right * 15000.f; LookOff = -Fwd * 5000.f; break;   // stern quarter, the wake and the swell
	default: Off = Fwd * 17000.f + Right * 4500.f;  LookOff = -Fwd * 3000.f; break;   // just off the bow, looking along the hull
	}
	SmoothOffset = bSnap ? Off : FMath::VInterpTo(SmoothOffset, Off, DeltaTime, 1.5f);
	FVector P = S + SmoothOffset;
	const float BaseZ = Water.IsValid() ? Water->GetComponentLocation().Z : 0.f;
	// highest of the surface here and a few metres around (Gerstner crests lean sideways), so the lens stays dry
	float H = WaveHeightAt(P);
	for (const FVector& D : { FVector(600, 0, 0), FVector(-600, 0, 0), FVector(0, 600, 0), FVector(0, -600, 0) })
	{
		H = FMath::Max(H, WaveHeightAt(P + D));
	}
	SmoothH = bSnap ? H : (H > SmoothH ? FMath::FInterpTo(SmoothH, H, DeltaTime, RideSpeed * 3.f) : FMath::FInterpTo(SmoothH, H, DeltaTime, RideSpeed));
	P.Z = BaseZ + SmoothH + HeightAboveWaveCm;
	const FVector Look = S + LookOff + FVector(0.f, 0.f, 900.f);
	FRotator R = (Look - P).Rotation();
	R.Roll = 0.f;
	Cam->SetActorLocationAndRotation(P, R);
}

void UShipWaveCamComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (Mode == 0 || !Cam)
	{
		return;
	}
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	const AActor* Pending = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->PendingViewTarget.Target.Get() : nullptr;
	if (!PC || (PC->GetViewTarget() != Cam && Pending != Cam))
	{
		Mode = 0;   // something else took the view (walking, a restart): this camera is off again
		return;
	}
	PlaceCamera(DeltaTime, false);
}

void UShipWaveCamComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Cam)
	{
		Cam->Destroy();
		Cam = nullptr;
	}
	Super::EndPlay(Reason);
}
