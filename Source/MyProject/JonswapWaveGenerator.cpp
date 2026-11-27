#include "JonswapWaveGenerator.h"
#include "Math/RandomStream.h"

namespace
{
	constexpr float G = 9.81f;          // m/s^2
	constexpr float KnToMs = 0.514444f;
	// Fully developed sea limit (Pierson-Moskowitz) expressed as a dimensionless fetch g*F/U^2.
	constexpr float MaxDimFetch = 1.72e4f;

	float JonswapShape(float W, float Wp, float InGamma)
	{
		const float Sigma = W <= Wp ? 0.07f : 0.09f;
		const float R = FMath::Exp(-FMath::Square(W - Wp) / (2.f * Sigma * Sigma * Wp * Wp));
		return FMath::Pow(W, -5.f) * FMath::Exp(-1.25f * FMath::Pow(Wp / W, 4.f)) * FMath::Pow(InGamma, R);
	}

	/** Adds Num waves sampled from a JONSWAP shape with peak Wp, scaled so their significant height is Hs (m). */
	void AddSystem(TArray<FGerstnerWave>& Out, TArray<float>& OutSlope, FRandomStream& Rng, int32 Num, float Hs, float Wp, float InGamma,
		float WMax, float AngleDeg, float SpreadDeg, float HeightScale)
	{
		if (Num <= 0 || Hs <= 0.f || Wp <= 0.f)
		{
			return;
		}
		const float WMin = 0.72f * Wp;
		WMax = FMath::Max(WMax, WMin * 1.2f);
		const float LogA = FMath::Loge(WMin), LogB = FMath::Loge(WMax);
		const int32 First = Out.Num();
		double Energy = 0.0;
		for (int32 i = 0; i < Num; ++i)
		{
			// log-spaced bins, one wave per bin at a jittered frequency
			const float W0 = FMath::Exp(FMath::Lerp(LogA, LogB, float(i) / Num));
			const float W1 = FMath::Exp(FMath::Lerp(LogA, LogB, float(i + 1) / Num));
			const float W = FMath::Lerp(W0, W1, Rng.FRandRange(0.25f, 0.75f));
			const float A = FMath::Sqrt(2.f * JonswapShape(W, Wp, InGamma) * (W1 - W0));
			Energy += 0.5 * A * A;

			// directional spread: triangular distribution (close to cos^2), alternating sides so the set stays balanced
			float Off = SpreadDeg * 0.5f * (Rng.FRand() + Rng.FRand());
			Off *= (i % 2 == 0) ? 1.f : -1.f;
			if (i == 0)
			{
				Off *= 0.2f;
			}
			FGerstnerWave& Wave = Out.AddDefaulted_GetRef();
			const float Ang = FMath::DegreesToRadians(AngleDeg + Off);
			Wave.Direction = FVector(FMath::Cos(Ang), FMath::Sin(Ang), 0.f);
			Wave.WaveLength = 2.f * PI * G / (W * W) * 100.f; // deep water dispersion, cm
			Wave.Amplitude = A;                                 // normalised below
			Wave.Steepness = 0.f;
		}
		const float Scale = Energy > 0.0 ? Hs / (4.f * float(FMath::Sqrt(Energy))) : 0.f;
		for (int32 i = First; i < Out.Num(); ++i)
		{
			FGerstnerWave& Wave = Out[i];
			const float Am = Wave.Amplitude * Scale * HeightScale; // m
			const float K = 2.f * PI / (Wave.WaveLength / 100.f);  // 1/m
			Wave.Amplitude = FMath::Max(Am * 100.f, 0.01f);        // cm
			OutSlope.Add(K * Am);
		}
	}
}

float UJonswapWaveGenerator::WindSeaHs() const
{
	const float U = WindSpeedKn * KnToMs;
	if (U < 0.5f)
	{
		return 0.f;
	}
	const float DimF = FMath::Min(G * FetchKm * 1000.f / (U * U), MaxDimFetch);
	return 0.0016f * FMath::Sqrt(DimF) * U * U / G;
}

float UJonswapWaveGenerator::WindSeaTp() const
{
	const float U = FMath::Max(WindSpeedKn * KnToMs, 0.5f);
	const float DimF = FMath::Min(G * FetchKm * 1000.f / (U * U), MaxDimFetch);
	const float Wp = 22.f * G / U * FMath::Pow(DimF, -1.f / 3.f);
	return 2.f * PI / Wp;
}

bool UJonswapWaveGenerator::bSuppressForFFT = false;

void UJonswapWaveGenerator::GenerateGerstnerWaves_Implementation(TArray<FGerstnerWave>& OutWaves) const
{
	if (bSuppressForFFT)
	{
		FGerstnerWave& Flat = OutWaves.AddDefaulted_GetRef();
		Flat.Direction = FVector(1, 0, 0);
		Flat.WaveLength = 1000.f;
		Flat.Amplitude = 0.01f;
		Flat.Steepness = 0.f;
		return;
	}
	FRandomStream Rng(Seed);
	TArray<float> Slope;
	const float WCut = FMath::Sqrt(G * 2.f * PI / FMath::Max(MinWavelengthM, 0.5f));

	// swell first: long waves, narrow peak (gamma 7)
	const float SwellWp = 2.f * PI / FMath::Max(SwellPeriodS, 3.f);
	AddSystem(OutWaves, Slope, Rng, NumSwellWaves, SwellHeightM, SwellWp, 7.f, FMath::Min(1.6f * SwellWp, WCut),
		SwellAngleDeg, SwellSpreadDeg, HeightScale);

	// wind sea
	const float Hs = WindSeaHs();
	if (Hs > 0.f)
	{
		const float Wp = 2.f * PI / WindSeaTp();
		AddSystem(OutWaves, Slope, Rng, NumWindWaves, Hs, Wp, Gamma, FMath::Min(WindTailFactor * Wp, WCut), WindAngleDeg, WindSpreadDeg, HeightScale);
	}

	// Classic Gerstner: horizontal displacement = Q * amplitude with Q = Choppiness (0..1).
	// The water plugin's "Steepness" is Q * k * A (its horizontal offset is Steepness / k), so long low swells stay
	// gentle and short steep wind waves get the sharp crests. Choppiness 1 = every wave a full trochoid.
	for (int32 i = 0; i < OutWaves.Num(); ++i)
	{
		OutWaves[i].Steepness = FMath::Clamp(Choppiness * Slope[i], 0.f, 0.95f);
	}
	if (OutWaves.Num() == 0)
	{
		// the water plugin expects at least one wave
		FGerstnerWave& Flat = OutWaves.AddDefaulted_GetRef();
		Flat.Direction = FVector(1, 0, 0);
		Flat.WaveLength = 1000.f;
		Flat.Amplitude = 0.01f;
		Flat.Steepness = 0.f;
	}
}

FString UJonswapWaveGenerator::DescribeSea() const
{
	return FString::Printf(TEXT("wind sea Hs %.2f m Tp %.1f s (wind %.0f kn, fetch %.0f km) + swell Hs %.2f m Tp %.1f s"),
		WindSeaHs() * HeightScale, WindSeaTp(), WindSpeedKn, FetchKm, SwellHeightM * HeightScale, SwellPeriodS);
}
