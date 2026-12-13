#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "JetView.generated.h"

class UCameraComponent;
class URectLightComponent;
class APostProcessVolume;
class ASeaStateDirector;

/**
 * Phase 22: the cameras around the F-35B and their look (exposure, cockpit fill light).
 * Modes: chase (behind and above), hover (low front-left three-quarter, for the STOVL pose), cockpit (the pilot's eye),
 * deck (from the deck ahead of the aircraft). The owner calls Init with the pilot's eye (aircraft frame, cm).
 *
 * The look (Prompts/Phase22/lighting.md): the camera's post process only adds differences on top of the level's
 * unbound volume, which ASeaStateDirector drives for day / storm / night (min EV, bias). Cockpit: local exposure lifts
 * the dark panel and holds the bright canopy, and a weak white light over the panel becomes the main light at night.
 * Outside: higher Lumen quality, light motion blur. Console: Jet.Exposure <EV>, Jet.Dof 0|1, Jet.PanelLight <scale>.
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class MYPROJECT_API UJetViewComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UJetViewComponent();

	void Init(USceneComponent* InAirframe, const FVector& InEyeLocal);
	/** chase | hover | cockpit | deck; makes the first local player look through this camera */
	void SetMode(FName InMode);
	void UpdateInstruments(float FuelRatio, float LeverRatio, bool bInStovl, bool bGearDown);
	FName GetMode() const { return Mode; }
	UCameraComponent* GetCamera() const { return Cam; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Base candela before time-of-day scaling and Jet.PanelLight. */
	UPROPERTY(EditAnywhere, Category = "Jet|Look")
	float PanelLightCandela = 3.f;

protected:
	void Place();
	/** exposure, local exposure, Lumen, motion blur and depth of field for the current mode */
	void UpdateLook();
	/** the level's exposure volume and the sky director (looked up again every few seconds while missing) */
	void FindLevelLook();
	void InitFinishes();
	void DrawPanel();
	UPROPERTY(Transient)
	TObjectPtr<class UTextureRenderTarget2D> Display;
	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInstanceDynamic> DisplayMat;
	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInstanceDynamic> CanopyMat;
	float RefreshIn = 0.f;
	float LastNight = -1.f;
	float Fuel = -1.f;
	float Lever = 0.f;
	bool bStovl = false;
	bool bGear = true;

	UPROPERTY(Transient)
	TObjectPtr<UCameraComponent> Cam;
	UPROPERTY(Transient)
	TObjectPtr<URectLightComponent> PanelLight;
	TWeakObjectPtr<USceneComponent> Airframe;
	TWeakObjectPtr<APostProcessVolume> LevelPPV;
	TWeakObjectPtr<ASeaStateDirector> Director;
	double LookScanT = -100.0;
	FVector EyeLocal = FVector(162.f, 0.f, 47.f);
	FName Mode = TEXT("chase");
};
