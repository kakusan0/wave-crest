#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SeaStateDirector.generated.h"

class UNiagaraSystem;
class UNiagaraComponent;
class UWaterBodyComponent;
class UExponentialHeightFogComponent;
class UTextureRenderTarget2D;
class UMaterialInstanceDynamic;

/**
 * Ties the look of the ocean to the weather's wind (Phase 13).
 * Reads the current wind from BP_WeatherManager (CWindX / CWindY, knots) every frame and drives:
 *  - the ocean material: small-wave normal strength, roughness and whitecap foam
 *  - sea mist: the second layer of the height fog, hugging the water in strong wind
 *  - storm spray: Niagara bursts blown off the crests around the camera
 * The wave shapes themselves come from the WW_* JONSWAP assets that the weather manager swaps.
 */
UCLASS()
class MYPROJECT_API ASeaStateDirector : public AActor
{
	GENERATED_BODY()

public:
	ASeaStateDirector();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual bool ShouldTickIfViewportsOnly() const override { return bPreviewInEditor; }

	/** Run in the editor viewport too, using PreviewWindKn (for screenshots and tuning). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea") bool bPreviewInEditor = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea", meta = (ClampMin = 0, UIMax = 60)) float PreviewWindKn = 14.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea") float PreviewWindTowardDeg = 0.f;

	/** Wind (kn) at which every effect reaches its storm value. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea") float StormWindKn = 45.f;
	/** Seconds to follow wind changes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea") float Smoothing = 3.f;

	// ---- ocean material, X = calm value, Y = storm value
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Water") FVector2D NearNormal = FVector2D(0.18, 0.75);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Water") FVector2D DistantNormal = FVector2D(0.22, 0.6);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Water") FVector2D Roughness = FVector2D(0.02, 0.07);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Water") FVector2D FoamHeightBias = FVector2D(-1.4, -0.35);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Water") FVector2D FoamBoost = FVector2D(0.4, 3.0);
	/** Open-water whitecaps (M_WaterWhitecap): foam amount and the crest height (cm above mean level) where foam starts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Water") FVector2D WhitecapAmount = FVector2D(0.0, 2.5);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Water") FVector2D WhitecapHeightCm = FVector2D(50.0, 150.0);
	/** Wind (kn) below which no whitecaps form (Beaufort 3: scattered whitecaps start around 7-10 kn). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Water") float WhitecapStartKn = 8.f;

	// ---- ship wake drawn by M_WaterWhitecap (Kelvin arms, propeller wash, foam along the hull)
	/** Speed (kn) at which the wake reaches full strength. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Wake") float WakeFullKn = 12.f;
	/** Seconds the foam stays visible behind the ship (sets the wake length from the speed). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Wake") float WakeLifeS = 70.f;
	/** Seconds for the wake to build up or die down after a speed change. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Wake") float WakeResponseS = 12.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sea|State") float WakeStrength = 0.f;
	/** the water material's own "Wake Half Beam" (it also clips the water inside the hull); 0 while the ship is hidden */
	float HullHalfBeamCm = -1.f;
	/** The analytic wake (Kelvin arms, wash) assumes a straight course, so it is kept short; the trail map carries the rest. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Wake") float WakeAnalyticMaxCm = 90000.f;

	// ---- wake trail map: foam drawn along the ship's real (curved) track into a ship-centred render target
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Wake") bool bWakeTrail = true;
	/** Width of the area the map covers (cm). 1024 texels over 8 km = 7.8 m per texel. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Wake") float WakeMapSizeCm = 800000.f;
	/** Half width of the foam laid down behind the stern (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Wake") float WakeTrailRadiusCm = 2500.f;
	/** How much the wash spreads sideways each 1/60 s (0..1, a small blur). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Wake") float WakeTrailSpread = 0.004f;
	/** Midships to stern (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Wake") float HullHalfLengthCm = 15000.f;

	/** Strength of the rain rings on the water at full rain (M_WaterWhitecap "Rain Ripples"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Rain") float RainRipples = 3.f;

	// ---- sky and light (Phase 15, 3.): night sky, moon, exposure, atmosphere and volumetric fog by weather
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Sky") bool bSkyDirector = true;
	/** Moonlight (lux) on a clear night. The real full moon is ~0.3 lux; a little more keeps the game readable. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Sky") float MoonLux = 0.8f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Sky") float MoonElevationDeg = 35.f;
	/** Auto exposure minimum (EV100) at night; the day value is read from the level's PPV. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Sky") float NightMinEV = -2.f;
	/** Auto exposure minimum (EV100) in a daytime storm so heavy clouds/rain stay readable instead of crushing to black. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Sky") float StormDayMinEV = 2.2f;
	/** Exposure compensation (stops) in a daytime storm (slightly moody, not sunny-bright). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Sky") float StormDayExposureBias = -0.35f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Sky") float StarBrightness = 3.f;
	/** Exposure compensation (stops) added at night on top of the day value. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Sky") float NightExposureBias = -1.5f;
	/** How much overcast multiplies the atmosphere's Mie scattering (haze) and cuts the Rayleigh (blue). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Sky") float OvercastMie = 5.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Sky") float OvercastRayleighCut = 0.5f;
	/** Volumetric fog in wet weather (rain, fog, storm): light shafts and a thicker air near the sea. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Sky") bool bWetVolumetricFog = true;
	/** Fade the directional sun light smoothly to zero as it drops below the horizon (prevents a lingering orange band at night). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Sky") bool bFadeSunBelowHorizon = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Sky", meta = (ClampMin = 1, ClampMax = 15)) float TwilightEndDeg = 6.f;
	/** Cloud glow of the current lightning strike (0..1), synced to the weather manager's Flash. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sea|State") float LightningFlash = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sea|State") float Night = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sea|State") float Overcast = 0.f;

	// ---- sea mist (second fog layer)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Mist") float MistStartKn = 25.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Mist") float MistDensity = 0.08f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Mist") float MistHeightFalloff = 0.6f;

	// ---- storm spray
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Spray") TObjectPtr<UNiagaraSystem> StormSprayFX;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Spray") float SprayStartKn = 28.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Spray", meta = (ClampMin = 0, ClampMax = 16)) int32 SprayPatches = 8;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Spray") float SprayRadiusCm = 12000.f;

	// ---- state
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sea|State") float WindKn = 0.f;
	/** 0 = flat calm, 1 = storm. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sea|State") float SeaState = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sea|State") float Whitecaps = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sea|State") float Mist = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sea|State") float Spray = 0.f;
	/** Frames per second averaged over the last 2 s of play (for the Phase 13 performance checks). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sea|State") float MeasuredFps = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sea|State") float MinFps = 0.f;
	/** Frame time split (ms): game thread, render thread, GPU (for performance checks). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sea|State") float GameMs = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sea|State") float DrawMs = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sea|State") float GpuMs = 0.f;

private:
	void FindTargets();
	bool ReadWind(FVector2D& OutWindKn) const;
	float WaterHeight(const FVector& At) const;
	void UpdateSpray(float DeltaSeconds, const FVector2D& Toward);
	void UpdateSky(float DeltaSeconds);
	float WeatherNum(const TCHAR* Name, float Default) const;
	TWeakObjectPtr<class UDirectionalLightComponent> Sun;
	TWeakObjectPtr<class USkyAtmosphereComponent> Atmosphere;
	TWeakObjectPtr<class APostProcessVolume> ExposurePPV;
	UPROPERTY(Transient) TObjectPtr<class ADirectionalLight> Moon;
	UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> StarDome;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> StarMID;
	TWeakObjectPtr<class UVolumetricCloudComponent> CloudComp;
	float StrikeAge = 99.f, LastBpFlash = 0.f;
	FVector StrikePosKm = FVector(0, 0, 4);
	float BaseMie = -1.f, BaseRayleigh = -1.f, DayMinEV = 6.5f, DayBias = 0.f;
	bool bSkyInit = false;
	void UpdateWakeTrail(float DeltaSeconds, UMaterialInstanceDynamic* WaterMID, const FVector& ShipPos, const FVector& ShipDir);
public:
	/** The world was moved by -DeltaCm (open-sea re-centring): move the wake map with it so the trail stays behind the ship. */
	void ShiftWorld(const FVector& DeltaCm) { WakeCenter -= FVector2D(DeltaCm.X, DeltaCm.Y); WakeLastStern -= FVector2D(DeltaCm.X, DeltaCm.Y); }
	/**
	 * Phase 20 look: draw extra foam into the wake map this frame (a capsule from A to B, world cm), e.g. the
	 * submarine's own wake, a torpedo's bubble track, the slick left by an explosion. It fades with the ship's wake
	 * (WakeLifeS). Strength 0..1. No-op without a director or the wake-trail assets.
	 */
	static void AddFoam(const UObject* WorldContext, const FVector& A, const FVector& B, float RadiusCm, float Strength);
	/** The weather manager's current rain 0..1 (CRain), 0 without a director. */
	static float CurrentRain(const UObject* WorldContext);
	/** The sea state 0 (calm) .. 1 (storm), 0 without a director. */
	static float CurrentSeaState(const UObject* WorldContext);
private:
	struct FFoamStamp { FVector2D A, B; float RadiusCm, Strength; };
	TArray<FFoamStamp> FoamQueue;

	UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> WakeRT0;
	UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> WakeRT1;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> WakeUpdateMID;
	FVector2D WakeCenter = FVector2D::ZeroVector;
	FVector2D WakeLastStern = FVector2D::ZeroVector;
	bool bWakeInit = false;
	bool bWakeFront0 = true;   // true: WakeRT0 holds the current map
	float LastYaw = 0.f;
	float YawRate = 0.f;       // deg/s, smoothed
	bool bHaveLastYaw = false;

	UPROPERTY(Transient) TArray<TObjectPtr<UNiagaraComponent>> SprayComps;
	TWeakObjectPtr<AActor> Weather;
	TWeakObjectPtr<AActor> Ship;
	TWeakObjectPtr<UWaterBodyComponent> Water;
	TWeakObjectPtr<UExponentialHeightFogComponent> Fog;
	TArray<FVector> SprayOffsets;
	FVector2D SmoothWind = FVector2D::ZeroVector;
	float RetryTimer = 0.f;
	float FpsTime = 0.f;
	int32 FpsFrames = 0;
	float WorstDt = 0.f;
};
