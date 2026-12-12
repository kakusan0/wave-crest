#include "JetView.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

UJetViewComponent::UJetViewComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UJetViewComponent::Init(USceneComponent* InAirframe, const FVector& InEyeLocal)
{
	Airframe = InAirframe;
	EyeLocal = InEyeLocal;
	if (!Cam && GetOwner())
	{
		Cam = NewObject<UCameraComponent>(GetOwner(), TEXT("JetViewCam"));
		Cam->SetupAttachment(InAirframe ? InAirframe : GetOwner()->GetRootComponent());
		Cam->RegisterComponent();
		Cam->SetFieldOfView(70.f);
	}
}

void UJetViewComponent::SetMode(FName InMode)
{
	Mode = InMode;
	Place();
	if (Cam && GetOwner())
	{
		Cam->SetActive(true);
		if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
		{
			PC->SetViewTargetWithBlend(GetOwner(), 0.f);
		}
	}
}

void UJetViewComponent::Place()
{
	if (!Cam)
	{
		return;
	}
	// aircraft frame (cm): x forward, y right, z up
	FVector At(-2600.f, 900.f, 700.f), Look(-100.f, 0.f, 0.f);
	float Fov = 60.f;
	if (Mode == TEXT("hover"))
	{
		At = FVector(1100.f, -2600.f, -350.f);
		Look = FVector(-150.f, 0.f, -60.f);
	}
	else if (Mode == TEXT("deck"))
	{
		At = FVector(2200.f, 1300.f, -140.f);
		Look = FVector(0.f, 0.f, -40.f);
	}
	else if (Mode == TEXT("cockpit"))
	{
		At = EyeLocal;
		Look = EyeLocal + FVector(1000.f, 0.f, -170.f);
		Fov = 80.f;
	}
	Cam->SetRelativeLocation(At);
	Cam->SetRelativeRotation((Look - At).Rotation());
	Cam->SetFieldOfView(Fov);
}

void UJetViewComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	Place();
}
