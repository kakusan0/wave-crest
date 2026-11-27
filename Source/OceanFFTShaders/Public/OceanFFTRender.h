#pragma once

#include "CoreMinimal.h"
#include "RenderGraphResources.h"

class FRHICommandListImmediate;
class FRHITexture;

/** Size of every FFT cascade grid (power of two, the FFT shaders are written for 256). */
static constexpr int32 OceanFFTSize = 256;

/** Render-thread state of one cascade: its initial spectrum and the foam history it accumulates. */
struct OCEANFFTSHADERS_API FOceanCascadeGPU
{
	TRefCountPtr<FRDGPooledBuffer> H0;
	TRefCountPtr<IPooledRenderTarget> Foam;
};

/** One frame of one cascade, as sent from the game thread. */
struct FOceanCascadeFrame
{
	/** New initial spectrum (N*N float4: h0(k).xy, conj(h0(-k)).xy), or empty to keep the uploaded one. */
	TArray<FVector4f> NewH0;
	float Time = 0.f;
	float PatchSizeM = 100.f;
	float Choppiness = 1.f;
	float FoamDecay = 0.9f;      // per-frame multiplier of last frame's foam
	float FoamBias = 0.6f;       // the surface folds (foam) where the Jacobian drops below this
	float FoamScale = 2.f;
	FRHITexture* DisplacementRT = nullptr;   // RGBA16F: Dx, Dy (Unreal X/Y), height, 0   (cm)
	FRHITexture* NormalRT = nullptr;         // RGBA16F: slope x, slope y, Jacobian, foam
};

/** Evolves the spectrum to Time, runs the inverse FFT and writes the cascade's render targets (render thread). */
OCEANFFTSHADERS_API void OceanFFT_RenderCascade(FRHICommandListImmediate& RHICmdList, FOceanCascadeGPU& State, const FOceanCascadeFrame& Frame);
