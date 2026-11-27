#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ShipWaveCamComponent.generated.h"

class ACameraActor;
class UWaterBodyComponent;

/**
 * Wave-level camera (B): a camera a few metres above the sea beside the ship that rides the waves, so their height
 * reads against the hull and the horizon. B cycles: off -> bow quarter -> stern quarter -> close along the hull -> off.
 * Created at run time by UShipKeyGuideComponent (no Blueprint change needed).
 */
UCLASS(ClassGroup = (CruiseShip), meta = (BlueprintSpawnableComponent))
class MYPROJECT_API UShipWaveCamComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UShipWaveCamComponent();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	UFUNCTION(BlueprintCallable, Category = "WaveCam") void Cycle();

	/** Camera height above the local wave surface (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveCam") float HeightAboveWaveCm = 450.f;
	/** How closely the camera follows the wave under it (1/s). Lower = calmer ride. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveCam") float RideSpeed = 2.5f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveCam") float FieldOfView = 70.f;

	/** 0 = off, 1 = bow quarter, 2 = stern quarter, 3 = close along the hull. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WaveCam|State") int32 Mode = 0;

	static const TCHAR* ModeName(int32 M);

private:
	void FindWater();
	float WaveHeightAt(const FVector& P) const;
	void PlaceCamera(float DeltaTime, bool bSnap);

	UPROPERTY(Transient) TObjectPtr<ACameraActor> Cam;
	TWeakObjectPtr<UWaterBodyComponent> Water;
	float SmoothH = 0.f;
	FVector SmoothOffset = FVector::ZeroVector;
};
