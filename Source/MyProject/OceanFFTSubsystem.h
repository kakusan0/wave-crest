#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "OceanFFTSubsystem.generated.h"

class UTextureRenderTarget2D;
class UWaterBodyComponent;
class UJonswapWaveGenerator;
struct FOceanCascadeGPU;

/** Sea state the FFT spectrum is built from (same meaning as UJonswapWaveGenerator's properties). */
USTRUCT(BlueprintType)
struct FOceanSeaParams
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean") float WindKn = 10.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean") float WindDeg = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean") float FetchKm = 150.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean") float Gamma = 3.3f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean") float SpreadDeg = 45.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean") float SwellHeightM = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean") float SwellPeriodS = 11.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean") float SwellDeg = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean") float SwellSpreadDeg = 12.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean") float HeightScale = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ocean") float Choppiness = 0.8f;

	bool NearlyEquals(const FOceanSeaParams& O) const;
	static FOceanSeaParams Lerp(const FOceanSeaParams& A, const FOceanSeaParams& B, float T);
};

/**
 * Real-time FFT ocean (Tessendorf). Three cascades (1000 m, 180 m, 32 m patches, 256x256 each) are evolved and
 * inverse-transformed on the GPU every frame into render targets the water material samples
 * (/Game/CruiseShip/Ocean/RT_OceanDisp0..2: displacement in cm, RT_OceanNorm0..2: slopes, Jacobian, foam).
 * The long waves (wavelength > ~5 m) are also transformed on the CPU at 64x64 so the ship, the cameras and the
 * tugs ride exactly the sea that is drawn. The sea state comes from the ocean's current wave asset
 * (UJonswapWaveGenerator: wind, fetch, swell...), blended over BlendSeconds when the weather changes.
 * While it runs, the water plugin's own Gerstner waves are flattened.
 */
UCLASS()
class MYPROJECT_API UOceanFFTSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickableInEditor() const override { return false; }

	static UOceanFFTSubsystem* Get(const UObject* WorldContext);

	/** True once the render targets and the ocean are found and the first spectrum is built. */
	bool IsActive() const { return bActive; }

	/** World Z (cm) of the sea surface above WorldPos (horizontal displacement inverted), with the water plugin's
	 *  shallow-water attenuation for WaterDepthCm. */
	float SurfaceZ(const FVector& WorldPos, float WaterDepthCm) const;

	/** 1 - Jacobian of the long waves' horizontal displacement at WorldPos: > ~0.3 where a crest is folding over and breaking
	 *  (where the GPU foam forms). 0 when the FFT ocean is not running. */
	float Folding(const FVector& WorldPos) const;

	/** Phase 16: a sea set from real data (wind, wind-sea height, swell) instead of the water body's wave asset. */
	void SetExternalSea(const FOceanSeaParams& P) { External = P; bExternal = true; }
	void ClearExternalSea() { bExternal = false; }
	bool HasExternalSea() const { return bExternal; }
	/** Fetch (km) that makes the wind sea reach HsM at WindKn (fetch-limited JONSWAP), clamped to 5..2000 km. */
	static float FetchForHs(float WindKn, float HsM);

	/** Patch sizes (m) of the cascades. */
	static constexpr int32 NumCascades = 3;
	static const float PatchM[NumCascades];

	UPROPERTY(Transient) FOceanSeaParams Current;
	UPROPERTY(Transient) FOceanSeaParams Target;
	/** Seconds to blend the sea into a new weather (the weather manager's blend is about 40 s). */
	float BlendSeconds = 30.f;
	/** Overall amplitude tweak on top of the weather's HeightScale. */
	float GlobalHeight = 1.f;

private:
	bool Init();
	void ReadTarget();
	void BuildSpectra();
	void UpdateCpu(float Time);
	void SuppressGerstner(bool bSuppress);
	FVector SampleDisp(float Xm, float Ym) const;   // (dx, dy, h) in m from the CPU grids

	bool bActive = false;
	bool bExternal = false;
	FVector2D OriginM = FVector2D::ZeroVector;   // Phase 16e re-centring (from UVoyageSubsystem)
	FOceanSeaParams External;
	bool bTriedInit = false;
	bool bUpload = false;
	float RebuildTimer = 0.f;
	float PrevTime = -1.f;
	TWeakObjectPtr<UWaterBodyComponent> Ocean;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextureRenderTarget2D>> DispRT;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextureRenderTarget2D>> NormRT;

	// spectra (game thread), random draws fixed per cascade so a changing sea state changes amplitudes only
	TArray<FVector4f> H0[NumCascades];
	TArray<FVector2f> Xi[NumCascades];
	// CPU copy of the long waves: cascades 0 and 1, 64x64, displacement x, y and height (m)
	static constexpr int32 CpuN = 64;
	TArray<FVector3f> CpuGrid[2];
	TSharedPtr<FOceanCascadeGPU, ESPMode::ThreadSafe> Gpu[NumCascades];
};
