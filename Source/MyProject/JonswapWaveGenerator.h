#pragma once

#include "CoreMinimal.h"
#include "GerstnerWaterWaves.h"
#include "JonswapWaveGenerator.generated.h"

/**
 * Gerstner wave generator that samples a JONSWAP spectrum (Phase 13).
 * Two separate systems are summed:
 *  - wind sea: spectrum from wind speed and fetch, broad directional spread around the wind direction
 *  - swell:   narrow spectrum (high peak factor) from a distant storm, its own direction and small spread
 * Wavelengths follow deep-water dispersion, so periods, speeds and heights match real sea statistics.
 * The water plugin evaluates these waves both on the GPU (the visible surface) and on the CPU (buoyancy queries),
 * so anything sampling the water body moves with the same waves that are drawn.
 */
UCLASS(EditInlineNew, BlueprintType, meta = (DisplayName = "JONSWAP Spectrum (Wind + Swell)"))
class MYPROJECT_API UJonswapWaveGenerator : public UGerstnerWaterWaveGeneratorBase
{
	GENERATED_BODY()

public:
	virtual void GenerateGerstnerWaves_Implementation(TArray<FGerstnerWave>& OutWaves) const override;

	/** Set while the FFT ocean runs: the plugin's own waves go flat (the FFT sea is drawn and queried instead). */
	static bool bSuppressForFFT;

	/** One-line summary of the generated sea (Hs and Tp of wind sea and swell). */
	UFUNCTION(BlueprintCallable, Category = "Waves")
	FString DescribeSea() const;

	// ------------------------------------------------------------------ wind sea
	/** Wind speed at 10 m (knots). Drives the height and peak period of the wind sea. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind Sea", meta = (ClampMin = 0, UIMax = 70))
	float WindSpeedKn = 14.f;

	/** Direction the wind sea travels toward (world degrees, 0 = +X, 90 = +Y). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind Sea", meta = (UIMin = -180, UIMax = 180, Units = deg))
	float WindAngleDeg = 0.f;

	/** Distance over which the wind has blown (km). Short fetch = smaller, shorter waves. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind Sea", meta = (ClampMin = 1, UIMax = 1000))
	float FetchKm = 150.f;

	/** JONSWAP peak enhancement factor (3.3 is the standard value). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind Sea", meta = (ClampMin = 1, UIMax = 7))
	float Gamma = 3.3f;

	/** Directional spread of the wind sea (+- degrees, roughly cos^2 shaped). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind Sea", meta = (ClampMin = 0, UIMax = 90, Units = deg))
	float WindSpreadDeg = 45.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind Sea", meta = (ClampMin = 0, UIMax = 48))
	int32 NumWindWaves = 20;

	/** Shortest wavelength generated (m). Smaller detail is left to the normal maps of the water material. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind Sea", meta = (ClampMin = 0.5, UIMax = 50))
	float MinWavelengthM = 6.f;

	/** Highest wind-sea frequency as a multiple of the peak (wider = more short, choppy waves). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wind Sea", meta = (ClampMin = 1.5, UIMax = 10))
	float WindTailFactor = 6.f;

	// ------------------------------------------------------------------ swell
	/** Significant height of the swell (m). 0 = no swell. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swell", meta = (ClampMin = 0, UIMax = 8))
	float SwellHeightM = 1.f;

	/** Peak period of the swell (s). Long swell = long, fast, low-slope waves. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swell", meta = (ClampMin = 3, UIMax = 20, Units = s))
	float SwellPeriodS = 11.f;

	/** Direction the swell travels toward (world degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swell", meta = (UIMin = -180, UIMax = 180, Units = deg))
	float SwellAngleDeg = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swell", meta = (ClampMin = 0, UIMax = 45, Units = deg))
	float SwellSpreadDeg = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Swell", meta = (ClampMin = 0, UIMax = 16))
	int32 NumSwellWaves = 6;

	// ------------------------------------------------------------------ shape
	/** Gerstner Q (0..1): horizontal crest displacement as a share of each wave's height. Higher = sharper crests, flatter troughs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shape", meta = (ClampMin = 0, ClampMax = 1))
	float Choppiness = 0.8f;

	/** Overall height multiplier (artistic). 1 = physical height from the spectrum. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shape", meta = (ClampMin = 0, UIMax = 2))
	float HeightScale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shape")
	int32 Seed = 7;

	/** Significant wave height of the wind sea from the fetch-limited JONSWAP relations (m). */
	UFUNCTION(BlueprintPure, Category = "Waves")
	float WindSeaHs() const;

	/** Peak period of the wind sea (s). */
	UFUNCTION(BlueprintPure, Category = "Waves")
	float WindSeaTp() const;
};
