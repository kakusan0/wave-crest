#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ShipDeckCamComponent.generated.h"

class ACameraActor;
struct FInputActionValue;

/**
 * Deck-top free-look camera (L): a camera on top of the superstructure that rides with the hull (heave, pitch, roll move
 * its position) while the view stays level; the mouse turns it all the way round (360 degrees, relative to the ship's
 * heading) and up/down, the wheel zooms. L again (or B / V / another view) returns to the normal camera.
 * Created at run time by UShipKeyGuideComponent (no Blueprint change needed).
 */
UCLASS(ClassGroup = (CruiseShip), meta = (BlueprintSpawnableComponent))
class MYPROJECT_API UShipDeckCamComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UShipDeckCamComponent();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	UFUNCTION(BlueprintCallable, Category = "DeckCam") void Toggle();
	void OnLook(const FInputActionValue& V);
	void OnZoom(const FInputActionValue& V);
	bool IsOn() const { return bOn; }

	/** Middle mouse button (wheel press) held: orbit a camera all the way round the ship from the current view's distance;
	 *  released: back to the ship's own camera. Works from the normal camera and the wave camera (B). */
	void OnOrbitStart();
	void OnOrbitEnd();
	bool IsOrbiting() const { return bOrbit; }

	/** Point the orbit camera turns about, above the ship's origin (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeckCam|Orbit") float OrbitPivotHeight = 3000.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeckCam|Orbit") float OrbitMinDistance = 9000.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeckCam|Orbit") float OrbitMaxDistance = 150000.f;
	/** The eye never goes lower than this above the ship's origin (about the waterline). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeckCam|Orbit") float OrbitMinEyeHeight = 400.f;

	/** Eye position in the hull's local frame (cm): on top of the superstructure, just aft of the mast. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeckCam") FVector EyeOffset = FVector(7000.f, 0.f, 5700.f);
	/** Degrees per mouse unit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeckCam") float LookSensitivity = 0.2f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeckCam") float MinPitch = -80.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeckCam") float MaxPitch = 60.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeckCam") float FieldOfView = 80.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeckCam") float MinFieldOfView = 20.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DeckCam") float MaxFieldOfView = 100.f;

	/** View direction relative to the ship's heading (0 = over the bow) and above the horizon (degrees). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DeckCam|State") float LookYaw = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "DeckCam|State") float LookPitch = -8.f;

private:
	bool CanUse() const;
	void Place();
	void TurnOff(bool bRestoreView);
	void PlaceOrbit();

	UPROPERTY(Transient) TObjectPtr<ACameraActor> Cam;
	bool bOn = false;

	UPROPERTY(Transient) TObjectPtr<ACameraActor> OrbitCam;
	bool bOrbit = false;
	float OrbitYaw = 180.f;    // around the ship, relative to its heading (180 = astern)
	float OrbitElev = 15.f;    // above the pivot's horizon (degrees)
	float OrbitDist = 30000.f;
};
