#include "ShipDeckCamComponent.h"
#include "RoutePlanner.h"
#include "ShipWalkComponent.h"
#include "ShipWaveCamComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputActionValue.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	// development aid (screenshots without a real mouse): turn the deck camera at this many degrees per second
	TAutoConsoleVariable<float> CVarDeckCamSpin(TEXT("DeckCam.Spin"), 0.f,
		TEXT("Development: turn the deck-top camera (L), and the wheel-press orbit cameras of the ship and the submarine, by this many degrees per second."));
}

UShipDeckCamComponent::UShipDeckCamComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;   // after the ship and the wave motion have moved this frame
}

bool UShipDeckCamComponent::CanUse() const
{
	const AActor* Ship = GetOwner();
	if (!Ship)
	{
		return false;
	}
	if (const FBoolProperty* Ws = CastField<FBoolProperty>(Ship->GetClass()->FindPropertyByName(TEXT("InWorkshop"))))
	{
		if (Ws->GetPropertyValue_InContainer(Ship))
		{
			return false;   // engine room
		}
	}
	if (const UShipWalkComponent* Walk = Ship->FindComponentByClass<UShipWalkComponent>())
	{
		if (Walk->bWalking)
		{
			return false;   // the passenger's own eyes
		}
	}
	for (TActorIterator<ARoutePlanner> It(GetWorld()); It; ++It)
	{
		if (It->bOpen)
		{
			return false;   // L loads a route in the chart
		}
	}
	return true;
}

void UShipDeckCamComponent::Toggle()
{
	AActor* Ship = GetOwner();
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!Ship || !PC)
	{
		return;
	}
	if (bOn)
	{
		TurnOff(true);
		return;
	}
	if (!CanUse())
	{
		return;
	}
	if (!Cam)
	{
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Cam = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), Ship->GetActorTransform(), SP);
		if (!Cam)
		{
			return;
		}
		Cam->GetCameraComponent()->bConstrainAspectRatio = false;
	}
	// the wave camera (B) gives up its view
	if (UShipWaveCamComponent* Wave = Ship->FindComponentByClass<UShipWaveCamComponent>())
	{
		Wave->Mode = 0;
	}
	LookYaw = 0.f;
	LookPitch = -8.f;
	Cam->GetCameraComponent()->SetFieldOfView(FieldOfView);
	bOn = true;
	Place();
	PC->SetViewTargetWithBlend(Cam, 0.5f);
}

void UShipDeckCamComponent::TurnOff(bool bRestoreView)
{
	bOn = false;
	if (bRestoreView)
	{
		if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
		{
			PC->SetViewTargetWithBlend(GetOwner(), 0.5f);
		}
	}
}

void UShipDeckCamComponent::OnLook(const FInputActionValue& V)
{
	if (bOrbit)
	{
		// drag right: the view turns right (the eye goes round the ship); drag up: the eye comes down toward the sea (looking up)
		const FVector2D D = V.Get<FVector2D>();
		OrbitYaw = FRotator::NormalizeAxis(OrbitYaw + D.X * LookSensitivity * 1.5f);
		OrbitElev = FMath::Clamp(OrbitElev - D.Y * LookSensitivity, -5.f, 85.f);
		return;
	}
	if (!bOn)
	{
		return;
	}
	const FVector2D D = V.Get<FVector2D>();
	LookYaw = FRotator::NormalizeAxis(LookYaw + D.X * LookSensitivity);
	LookPitch = FMath::Clamp(LookPitch + D.Y * LookSensitivity, MinPitch, MaxPitch);
}

void UShipDeckCamComponent::OnZoom(const FInputActionValue& V)
{
	if (bOrbit)
	{
		OrbitDist = FMath::Clamp(OrbitDist * FMath::Pow(0.9f, V.Get<float>()), OrbitMinDistance, OrbitMaxDistance);
		return;
	}
	if (!bOn || !Cam)
	{
		return;
	}
	FieldOfView = FMath::Clamp(FieldOfView - V.Get<float>() * 5.f, MinFieldOfView, MaxFieldOfView);
	Cam->GetCameraComponent()->SetFieldOfView(FieldOfView);
}

void UShipDeckCamComponent::OnOrbitStart()
{
	AActor* Ship = GetOwner();
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (bOrbit || bOn || !Ship || !PC || !PC->PlayerCameraManager || !CanUse() || (GetWorld() && GetWorld()->GetTimeSeconds() < 2.0))
	{
		return;   // the deck camera (L) already turns with the mouse; ignore spurious input right after start
	}
	if (PC->GetViewTarget() != Ship)
	{
		// only from the ship's own camera or the wave camera (B), not from a camera that belongs to something else
		const UShipWaveCamComponent* Wave = Ship->FindComponentByClass<UShipWaveCamComponent>();
		if (!Wave || Wave->Mode == 0)
		{
			UE_LOG(LogTemp, Log, TEXT("ShipOrbit: view target is %s, not the ship"), *GetNameSafe(PC->GetViewTarget()));
			return;
		}
	}
	if (!OrbitCam)
	{
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		OrbitCam = GetWorld()->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), Ship->GetActorTransform(), SP);
		if (!OrbitCam)
		{
			return;
		}
		OrbitCam->GetCameraComponent()->bConstrainAspectRatio = false;
	}
	if (UShipWaveCamComponent* Wave = Ship->FindComponentByClass<UShipWaveCamComponent>())
	{
		Wave->Mode = 0;   // the wave camera gives up its view; release returns to the ship's camera
	}
	// start from where the current camera is, so the view does not jump
	const FVector Pivot = Ship->GetActorLocation() + FVector(0.f, 0.f, OrbitPivotHeight);
	const FVector Off = PC->PlayerCameraManager->GetCameraLocation() - Pivot;
	OrbitDist = FMath::Clamp(Off.Size(), OrbitMinDistance, OrbitMaxDistance);
	OrbitElev = FMath::Clamp(FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Off.Z / FMath::Max(Off.Size(), 1.f), -1.f, 1.f))), -5.f, 85.f);
	OrbitYaw = FRotator::NormalizeAxis(FMath::RadiansToDegrees(FMath::Atan2(Off.Y, Off.X)) - Ship->GetActorRotation().Yaw);
	OrbitCam->GetCameraComponent()->SetFieldOfView(FMath::Clamp(PC->PlayerCameraManager->GetFOVAngle(), 40.f, 100.f));
	bOrbit = true;
	UE_LOG(LogTemp, Log, TEXT("ShipOrbit: start dist %.0f m elev %.0f yaw %.0f"), OrbitDist / 100.f, OrbitElev, OrbitYaw);
	PlaceOrbit();
	PC->SetViewTargetWithBlend(OrbitCam, 0.2f);
}

void UShipDeckCamComponent::OnOrbitEnd()
{
	if (!bOrbit)
	{
		return;
	}
	bOrbit = false;
	UE_LOG(LogTemp, Log, TEXT("ShipOrbit: released"));
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		if (PC->GetViewTarget() == OrbitCam || (PC->PlayerCameraManager && PC->PlayerCameraManager->PendingViewTarget.Target == OrbitCam))
		{
			PC->SetViewTargetWithBlend(GetOwner(), 0.6f);
		}
	}
}

void UShipDeckCamComponent::PlaceOrbit()
{
	AActor* Ship = GetOwner();
	if (!Ship || !OrbitCam)
	{
		return;
	}
	const FVector Pivot = Ship->GetActorLocation() + FVector(0.f, 0.f, OrbitPivotHeight);
	const float Y = FMath::DegreesToRadians(Ship->GetActorRotation().Yaw + OrbitYaw);
	const float E = FMath::DegreesToRadians(OrbitElev);
	FVector Eye = Pivot + OrbitDist * FVector(FMath::Cos(E) * FMath::Cos(Y), FMath::Cos(E) * FMath::Sin(Y), FMath::Sin(E));
	Eye.Z = FMath::Max(Eye.Z, Ship->GetActorLocation().Z + OrbitMinEyeHeight);   // stay above the sea
	OrbitCam->SetActorLocationAndRotation(Eye, (Pivot - Eye).Rotation());
}

void UShipDeckCamComponent::Place()
{
	AActor* Ship = GetOwner();
	if (!Ship || !Cam)
	{
		return;
	}
	// the hull (ShipBody) carries the wave heave, pitch and roll: the eye rides with it
	const USceneComponent* Body = Ship->GetRootComponent();
	for (UActorComponent* C : Ship->GetComponents())
	{
		if (C && C->GetFName() == FName(TEXT("ShipBody")))
		{
			if (const USceneComponent* S = Cast<USceneComponent>(C))
			{
				Body = S;
			}
			break;
		}
	}
	const FVector Eye = Body ? Body->GetComponentTransform().TransformPosition(EyeOffset) : Ship->GetActorLocation();
	// the view stays level (no roll), turning with the ship's heading
	const FRotator View(LookPitch, Ship->GetActorRotation().Yaw + LookYaw, 0.f);
	Cam->SetActorLocationAndRotation(Eye, View);
}

void UShipDeckCamComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (bOrbit && OrbitCam && PC)
	{
		const AActor* Pend = PC->PlayerCameraManager ? PC->PlayerCameraManager->PendingViewTarget.Target.Get() : nullptr;
		if (PC->GetViewTarget() != OrbitCam && Pend != OrbitCam)
		{
			bOrbit = false;   // something else took the view (walking, the submarine, a restart)
			UE_LOG(LogTemp, Log, TEXT("ShipOrbit: view taken by %s"), *GetNameSafe(PC->GetViewTarget()));
		}
		else
		{
			if (const float Spin = CVarDeckCamSpin.GetValueOnGameThread(); Spin != 0.f)
			{
				OrbitYaw = FRotator::NormalizeAxis(OrbitYaw + Spin * DeltaTime);
			}
			PlaceOrbit();
		}
	}
	if (!bOn || !Cam || !PC)
	{
		return;
	}
	// another view took over (wave camera, walking, engine room...): stop quietly
	const AActor* Pending = PC->PlayerCameraManager ? PC->PlayerCameraManager->PendingViewTarget.Target.Get() : nullptr;
	if (PC->GetViewTarget() != Cam && Pending != Cam)
	{
		TurnOff(false);
		return;
	}
	if (const float Spin = CVarDeckCamSpin.GetValueOnGameThread(); Spin != 0.f)
	{
		LookYaw = FRotator::NormalizeAxis(LookYaw + Spin * DeltaTime);
	}
	Place();
}

void UShipDeckCamComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Cam)
	{
		Cam->Destroy();
		Cam = nullptr;
	}
	if (OrbitCam)
	{
		OrbitCam->Destroy();
		OrbitCam = nullptr;
	}
	Super::EndPlay(Reason);
}
