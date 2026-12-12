#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "JetFx.generated.h"

class UStaticMeshComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class UMaterialInstanceDynamic;

/**
 * Phase 22: the F-35B's exhaust effects (heat haze under the nozzles, the hover downwash on water / deck).
 * The owner sets Heat (0 idle .. 1 full vertical thrust), the nozzle / fan positions and the height above the surface.
 *
 * - Heat haze: a refracting tube (SM_Jet_HazeCone + M_JetHeatHaze) from the nozzle exit along the jet, and a weaker
 *   one under the lift fan while its door is open. Clipped at the surface below, gone at Heat 0.
 * - Downwash: where the jet meets the surface, NS_JetDownwashWater (spray ring + mist, and a ring of white foam in the
 *   wake map) or NS_JetDownwashDeck (dust + steam). Stronger the lower the aircraft and the more the thrust points down.
 * Details: Prompts/Phase22/fx.md.
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class MYPROJECT_API UJetFxComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UJetFxComponent();

	/** 0..1 engine / lift system output */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jet")
	float Heat = 0.f;
	/** height of the aircraft's origin above the surface below (m); < 0 = unknown */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jet")
	float HeightM = -1.f;
	/** the surface below is water (spray) rather than a deck (dust, steam) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jet")
	bool bOverWater = true;

	/** haze strength multipliers (the material's Heat) for the nozzle and the lift fan (cool air: weak) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jet")
	float NozzleHaze = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jet")
	float FanHaze = 0.35f;
	/** the downwash fades out between these heights of the aircraft's origin above the surface (m) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jet")
	float DownwashFullM = 4.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jet")
	float DownwashMaxM = 45.f;

	/** what the effects showed last tick (for the log and tests): downwash 0..1, the surface height (cm) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Jet")
	float Downwash = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Jet")
	float SurfaceZ = 0.f;

	/** the components the effects hang on (any may be null): the nozzle's last segment, the lift fan door, the airframe */
	void Init(USceneComponent* InNozzle, USceneComponent* InFanDoor, USceneComponent* InBody);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

protected:
	TWeakObjectPtr<USceneComponent> Nozzle, FanDoor, Body;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> NozzleHazeMesh;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> FanHazeMesh;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> NozzleHazeMID;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FanHazeMID;
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> WaterWash;
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> DeckWash;

	bool bBuilt = false;
	float FoamClock = 0.f, LogClock = 0.f;
	/** the lift fan door's rest rotation (taken at Init, before the STOVL rig opens it) */
	FQuat FanDoorRest = FQuat::Identity;

	void Build();
	/** the surface below P (cm): the sea (FFT) over water, else a line trace (the aircraft ignored), else from HeightM */
	float FindSurfaceZ(const FVector& P) const;
	/** fade one haze tube (Strength 0 hides it) and stretch it to LenCm, Width x the tube's radius */
	static void SetHaze(UStaticMeshComponent* Mesh, UMaterialInstanceDynamic* MID, float Strength, float LenCm, float Width);
	UNiagaraComponent* MakeWash(const TCHAR* Name);
	static void DriveWash(UNiagaraComponent* C, float Intensity, const FVector& At, float Scale);
};
