#include "OceanFFTSubsystem.h"
#include "JonswapWaveGenerator.h"
#include "VoyageSubsystem.h"
#include "OceanFFTRender.h"
#include "Async/ParallelFor.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GerstnerWaterWaves.h"
#include "Math/RandomStream.h"
#include "RenderingThread.h"
#include "TextureResource.h"
#include "UObject/UObjectIterator.h"
#include "WaterBodyActor.h"
#include "WaterBodyComponent.h"
#include "WaterBodyTypes.h"
#include "WaterWaves.h"

const float UOceanFFTSubsystem::PatchM[UOceanFFTSubsystem::NumCascades] = { 1000.f, 180.f, 32.f };

namespace
{
	constexpr float G = 9.81f;
	constexpr float KnToMs = 0.514444f;
	constexpr float MaxDimFetch = 1.72e4f;

	float Shape(float W, float Wp, float Gamma)
	{
		if (W <= 1e-4f)
		{
			return 0.f;
		}
		const float Sigma = W <= Wp ? 0.07f : 0.09f;
		const float R = FMath::Exp(-FMath::Square(W - Wp) / (2.f * Sigma * Sigma * Wp * Wp));
		return FMath::Pow(W, -5.f) * FMath::Exp(-1.25f * FMath::Pow(Wp / W, 4.f)) * FMath::Pow(Gamma, R);
	}

	/** Scale that turns Shape() into a spectrum with significant height Hs. */
	float AlphaFor(float Hs, float Wp, float Gamma)
	{
		double E = 0.0;
		const float W0 = 0.3f * Wp, W1 = 8.f * Wp;
		const int32 Steps = 600;
		for (int32 i = 0; i < Steps; ++i)
		{
			const float W = FMath::Lerp(W0, W1, (i + 0.5f) / Steps);
			E += Shape(W, Wp, Gamma) * (W1 - W0) / Steps;
		}
		return E > 0.0 ? float(FMath::Square(Hs / 4.0) / E) : 0.f;
	}

	/** Directional spreading cos^2s(dθ/2), normalised over -pi..pi; s from a half-width in degrees. */
	struct FSpread
	{
		float S = 4.f, Norm = 1.f;
		explicit FSpread(float SpreadDeg)
		{
			const float Sig = FMath::Max(FMath::DegreesToRadians(SpreadDeg), 0.05f);
			S = FMath::Clamp(2.f / (Sig * Sig) - 1.f, 0.5f, 200.f);
			Norm = float(FMath::Exp(std::lgamma(S + 1.0) - std::lgamma(S + 0.5)) / (2.0 * FMath::Sqrt(PI)));
		}
		float operator()(float DTheta) const { return Norm * FMath::Pow(FMath::Abs(FMath::Cos(DTheta * 0.5f)), 2.f * S); }
	};

	float WindHs(const FOceanSeaParams& P)
	{
		const float U = P.WindKn * KnToMs;
		if (U < 0.5f)
		{
			return 0.f;
		}
		const float DimF = FMath::Min(G * P.FetchKm * 1000.f / (U * U), MaxDimFetch);
		return 0.0016f * FMath::Sqrt(DimF) * U * U / G;
	}

	float WindWp(const FOceanSeaParams& P)
	{
		const float U = FMath::Max(P.WindKn * KnToMs, 0.5f);
		const float DimF = FMath::Min(G * P.FetchKm * 1000.f / (U * U), MaxDimFetch);
		return 22.f * G / U * FMath::Pow(DimF, -1.f / 3.f);
	}

	/** In-place radix-2 complex FFT with the + sign (inverse, unnormalised). */
	void Fft1D(FVector2f* Data, int32 N, int32 Stride)
	{
		for (int32 i = 1, j = 0; i < N; ++i)
		{
			int32 Bit = N >> 1;
			for (; j & Bit; Bit >>= 1)
			{
				j ^= Bit;
			}
			j ^= Bit;
			if (i < j)
			{
				Swap(Data[i * Stride], Data[j * Stride]);
			}
		}
		for (int32 Len = 2; Len <= N; Len <<= 1)
		{
			const float Ang = 2.f * PI / Len;
			const FVector2f WLen(FMath::Cos(Ang), FMath::Sin(Ang));
			for (int32 i = 0; i < N; i += Len)
			{
				FVector2f W(1.f, 0.f);
				for (int32 k = 0; k < Len / 2; ++k)
				{
					FVector2f& A = Data[(i + k) * Stride];
					FVector2f& B = Data[(i + k + Len / 2) * Stride];
					const FVector2f T(B.X * W.X - B.Y * W.Y, B.X * W.Y + B.Y * W.X);
					B = A - T;
					A = A + T;
					W = FVector2f(W.X * WLen.X - W.Y * WLen.Y, W.X * WLen.Y + W.Y * WLen.X);
				}
			}
		}
	}

	FVector2f CMul(const FVector2f& A, const FVector2f& B) { return FVector2f(A.X * B.X - A.Y * B.Y, A.X * B.Y + A.Y * B.X); }
	FVector2f Pack(const FVector2f& X, const FVector2f& Y) { return FVector2f(X.X - Y.Y, X.Y + Y.X); }
}

// ------------------------------------------------------------------ params
bool FOceanSeaParams::NearlyEquals(const FOceanSeaParams& O) const
{
	return FMath::Abs(WindKn - O.WindKn) < 0.2f && FMath::Abs(FMath::FindDeltaAngleDegrees(WindDeg, O.WindDeg)) < 1.f
		&& FMath::Abs(FetchKm - O.FetchKm) < 2.f && FMath::Abs(SwellHeightM - O.SwellHeightM) < 0.03f
		&& FMath::Abs(SwellPeriodS - O.SwellPeriodS) < 0.1f && FMath::Abs(FMath::FindDeltaAngleDegrees(SwellDeg, O.SwellDeg)) < 1.f
		&& FMath::Abs(HeightScale - O.HeightScale) < 0.01f && FMath::Abs(Choppiness - O.Choppiness) < 0.01f
		&& FMath::Abs(SpreadDeg - O.SpreadDeg) < 1.f && FMath::Abs(Gamma - O.Gamma) < 0.05f;
}

FOceanSeaParams FOceanSeaParams::Lerp(const FOceanSeaParams& A, const FOceanSeaParams& B, float T)
{
	FOceanSeaParams R;
	R.WindKn = FMath::Lerp(A.WindKn, B.WindKn, T);
	R.WindDeg = A.WindDeg + FMath::FindDeltaAngleDegrees(A.WindDeg, B.WindDeg) * T;
	R.FetchKm = FMath::Lerp(A.FetchKm, B.FetchKm, T);
	R.Gamma = FMath::Lerp(A.Gamma, B.Gamma, T);
	R.SpreadDeg = FMath::Lerp(A.SpreadDeg, B.SpreadDeg, T);
	R.SwellHeightM = FMath::Lerp(A.SwellHeightM, B.SwellHeightM, T);
	R.SwellPeriodS = FMath::Lerp(A.SwellPeriodS, B.SwellPeriodS, T);
	R.SwellDeg = A.SwellDeg + FMath::FindDeltaAngleDegrees(A.SwellDeg, B.SwellDeg) * T;
	R.SwellSpreadDeg = FMath::Lerp(A.SwellSpreadDeg, B.SwellSpreadDeg, T);
	R.HeightScale = FMath::Lerp(A.HeightScale, B.HeightScale, T);
	R.Choppiness = FMath::Lerp(A.Choppiness, B.Choppiness, T);
	return R;
}

// ------------------------------------------------------------------ life cycle
bool UOceanFFTSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* W = Cast<UWorld>(Outer);
	return W && W->IsGameWorld() && Super::ShouldCreateSubsystem(Outer);
}

TStatId UOceanFFTSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UOceanFFTSubsystem, STATGROUP_Tickables);
}

UOceanFFTSubsystem* UOceanFFTSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* W = WorldContext ? WorldContext->GetWorld() : nullptr;
	return W ? W->GetSubsystem<UOceanFFTSubsystem>() : nullptr;
}

void UOceanFFTSubsystem::Deinitialize()
{
	if (bActive)
	{
		SuppressGerstner(false);
	}
	bActive = false;
	// the render thread may still hold the cascade states for a frame
	FlushRenderingCommands();
	Super::Deinitialize();
}

bool UOceanFFTSubsystem::Init()
{
	bTriedInit = true;
	for (int32 C = 0; C < NumCascades; ++C)
	{
		const FString D = FString::Printf(TEXT("/Game/CruiseShip/Ocean/RT_OceanDisp%d.RT_OceanDisp%d"), C, C);
		const FString Nn = FString::Printf(TEXT("/Game/CruiseShip/Ocean/RT_OceanNorm%d.RT_OceanNorm%d"), C, C);
		UTextureRenderTarget2D* Dt = LoadObject<UTextureRenderTarget2D>(nullptr, *D);
		UTextureRenderTarget2D* Nt = LoadObject<UTextureRenderTarget2D>(nullptr, *Nn);
		if (!Dt || !Nt)
		{
			UE_LOG(LogTemp, Warning, TEXT("OceanFFT: render targets missing (%s), FFT ocean off"), *D);
			return false;
		}
		DispRT.Add(Dt);
		NormRT.Add(Nt);
	}
	for (TActorIterator<AWaterBody> It(GetWorld()); It; ++It)
	{
		if (It->GetWaterBodyType() == EWaterBodyType::Ocean)
		{
			Ocean = It->GetWaterBodyComponent();
			break;
		}
	}
	if (!Ocean.IsValid())
	{
		return false;
	}
	for (int32 C = 0; C < NumCascades; ++C)
	{
		FRandomStream Rng(9137 + C * 101);
		Xi[C].SetNumUninitialized(OceanFFTSize * OceanFFTSize);
		for (FVector2f& X : Xi[C])
		{
			// complex gaussian, unit variance (Box-Muller)
			const float U1 = FMath::Max(Rng.FRand(), 1e-6f), U2 = Rng.FRand();
			const float R = FMath::Sqrt(-2.f * FMath::Loge(U1));
			X = FVector2f(R * FMath::Cos(2.f * PI * U2), R * FMath::Sin(2.f * PI * U2)) * UE_INV_SQRT_2;
		}
		Gpu[C] = MakeShared<FOceanCascadeGPU, ESPMode::ThreadSafe>();
	}
	ReadTarget();
	Current = Target;
	BuildSpectra();
	SuppressGerstner(true);
	UE_LOG(LogTemp, Display, TEXT("OceanFFT: running (%d cascades of %d^2)"), NumCascades, OceanFFTSize);
	return true;
}

void UOceanFFTSubsystem::SuppressGerstner(bool bSuppress)
{
	UJonswapWaveGenerator::bSuppressForFFT = bSuppress;
	for (TObjectIterator<UGerstnerWaterWaves> It; It; ++It)
	{
		if (Cast<UJonswapWaveGenerator>(It->GerstnerWaveGenerator))
		{
			It->RecomputeWaves(false);
		}
	}
}

float UOceanFFTSubsystem::FetchForHs(float WindKn, float HsM)
{
	FOceanSeaParams P;
	P.WindKn = WindKn;
	float Lo = 5.f, Hi = 2000.f;
	P.FetchKm = Hi;
	if (WindHs(P) <= HsM)
	{
		return Hi;   // even a long fetch gives less: the rest is swell
	}
	for (int32 i = 0; i < 30; ++i)
	{
		P.FetchKm = FMath::Sqrt(Lo * Hi);
		(WindHs(P) < HsM ? Lo : Hi) = P.FetchKm;
	}
	return P.FetchKm;
}

void UOceanFFTSubsystem::ReadTarget()
{
	if (bExternal)
	{
		Target = External;
		return;
	}
	UWaterWavesBase* WB = Ocean.IsValid() ? Ocean->GetWaterWaves() : nullptr;
	const UGerstnerWaterWaves* GW = WB ? Cast<UGerstnerWaterWaves>(WB->GetWaterWaves()) : nullptr;
	const UJonswapWaveGenerator* J = GW ? Cast<UJonswapWaveGenerator>(GW->GerstnerWaveGenerator) : nullptr;
	if (!J)
	{
		return;
	}
	Target.WindKn = J->WindSpeedKn;
	Target.WindDeg = J->WindAngleDeg;
	Target.FetchKm = J->FetchKm;
	Target.Gamma = J->Gamma;
	Target.SpreadDeg = J->WindSpreadDeg;
	Target.SwellHeightM = J->SwellHeightM;
	Target.SwellPeriodS = J->SwellPeriodS;
	Target.SwellDeg = J->SwellAngleDeg;
	Target.SwellSpreadDeg = FMath::Max(J->SwellSpreadDeg, 6.f);
	// the wave assets' HeightScale boosted the old Gerstner set to be visible; the FFT spectrum is already a real sea
	Target.HeightScale = FMath::Clamp(J->HeightScale, 0.7f, 1.15f);
	Target.Choppiness = FMath::Clamp(J->Choppiness, 0.3f, 0.9f);
}

// ------------------------------------------------------------------ spectrum
void UOceanFFTSubsystem::BuildSpectra()
{
	const FOceanSeaParams P = Current;
	const int32 N = OceanFFTSize;
	const float Hs = WindHs(P);
	const float Wp = WindWp(P);
	const float WindAlpha = Hs > 0.f ? AlphaFor(Hs, Wp, P.Gamma) : 0.f;
	const float SwellWp = 2.f * PI / FMath::Max(P.SwellPeriodS, 3.f);
	const float SwellAlpha = P.SwellHeightM > 0.f ? AlphaFor(P.SwellHeightM, SwellWp, 7.f) : 0.f;
	const FSpread WindSpread(P.SpreadDeg), SwellSpread(P.SwellSpreadDeg);
	const float WindTh = FMath::DegreesToRadians(P.WindDeg), SwellTh = FMath::DegreesToRadians(P.SwellDeg);
	const float Amp = P.HeightScale * GlobalHeight;
	float KCut[NumCascades + 1];
	KCut[0] = 0.f;
	for (int32 C = 1; C < NumCascades; ++C)
	{
		KCut[C] = 2.f * PI / PatchM[C] * 6.f;
	}
	KCut[NumCascades] = PI * N / PatchM[NumCascades - 1] * 0.9f;

	for (int32 C = 0; C < NumCascades; ++C)
	{
		const float Dk = 2.f * PI / PatchM[C];
		TArray<float> Amps;
		Amps.SetNumZeroed(N * N);
		ParallelFor(N, [&](int32 Y)
		{
			for (int32 X = 0; X < N; ++X)
			{
				const FVector2f K(float(X - N / 2) * Dk, float(Y - N / 2) * Dk);
				const float KL = K.Size();
				if (KL <= 1e-6f || KL < KCut[C] || KL >= KCut[C + 1])
				{
					continue;
				}
				const float W = FMath::Sqrt(G * KL);
				const float DwDk = G / (2.f * W);
				const float Th = FMath::Atan2(K.Y, K.X);
				const float Sw = WindAlpha * Shape(W, Wp, P.Gamma) * WindSpread(FMath::FindDeltaAngleRadians(WindTh, Th));
				const float Ss = SwellAlpha * Shape(W, SwellWp, 7.f) * SwellSpread(FMath::FindDeltaAngleRadians(SwellTh, Th));
				const float Sk = (Sw + Ss) * DwDk / KL;           // per unit area of k
				Amps[Y * N + X] = FMath::Sqrt(FMath::Max(Sk, 0.f) * Dk * Dk * 0.5f) * Amp;
			}
		});
		H0[C].SetNumUninitialized(N * N);
		for (int32 Y = 0; Y < N; ++Y)
		{
			for (int32 X = 0; X < N; ++X)
			{
				const int32 I = Y * N + X;
				const int32 Mi = ((N - Y) % N) * N + ((N - X) % N);   // -k
				const FVector2f A = Xi[C][I] * Amps[I];
				const FVector2f Bm = Xi[C][Mi] * Amps[Mi];
				H0[C][I] = FVector4f(A.X, A.Y, Bm.X, -Bm.Y);           // h0(k), conj(h0(-k))
			}
		}
	}
	bUpload = true;
}

// ------------------------------------------------------------------ CPU copy of the long waves
void UOceanFFTSubsystem::UpdateCpu(float Time)
{
	const int32 N = OceanFFTSize, M = CpuN;
	for (int32 C = 0; C < 2; ++C)
	{
		const float Dk = 2.f * PI / PatchM[C];
		TArray<FVector2f> A, B;
		A.SetNumZeroed(M * M);
		B.SetNumZeroed(M * M);
		for (int32 Y = 0; Y < M; ++Y)
		{
			for (int32 X = 0; X < M; ++X)
			{
				const int32 Kx = X - M / 2, Ky = Y - M / 2;
				const FVector4f& H = H0[C][(Ky + N / 2) * N + (Kx + N / 2)];
				const FVector2f K(Kx * Dk, Ky * Dk);
				const float KL = K.Size();
				const float W = FMath::Sqrt(G * KL);
				const FVector2f E(FMath::Cos(W * Time), FMath::Sin(W * Time));
				const FVector2f Hk = CMul(FVector2f(H.X, H.Y), E) + CMul(FVector2f(H.Z, H.W), FVector2f(E.X, -E.Y));
				const FVector2f Dir = KL > 1e-6f ? K / KL : FVector2f::ZeroVector;
				const FVector2f IH(-Hk.Y, Hk.X);
				A[Y * M + X] = Pack(-IH * Dir.X, Hk);
				B[Y * M + X] = Pack(-IH * Dir.Y, FVector2f::ZeroVector);
			}
		}
		for (TArray<FVector2f>* Arr : { &A, &B })
		{
			for (int32 R = 0; R < M; ++R)
			{
				Fft1D(Arr->GetData() + R * M, M, 1);
			}
			for (int32 Col = 0; Col < M; ++Col)
			{
				Fft1D(Arr->GetData() + Col, M, M);
			}
		}
		CpuGrid[C].SetNumUninitialized(M * M);
		const float L = Current.Choppiness;
		for (int32 Y = 0; Y < M; ++Y)
		{
			for (int32 X = 0; X < M; ++X)
			{
				const float S = ((X + Y) & 1) ? -1.f : 1.f;
				const FVector2f a = A[Y * M + X] * S, b = B[Y * M + X] * S;
				CpuGrid[C][Y * M + X] = FVector3f(a.X * L, b.X * L, a.Y);
			}
		}
	}
}

FVector UOceanFFTSubsystem::SampleDisp(float Xm, float Ym) const
{
	Xm += float(OriginM.X);
	Ym += float(OriginM.Y);
	FVector Sum = FVector::ZeroVector;
	const int32 M = CpuN;
	for (int32 C = 0; C < 2; ++C)
	{
		if (CpuGrid[C].Num() != M * M)
		{
			continue;
		}
		const float U = Xm / PatchM[C] * M, V = Ym / PatchM[C] * M;
		const int32 X0 = FMath::FloorToInt(U), Y0 = FMath::FloorToInt(V);
		const float Fx = U - X0, Fy = V - Y0;
		auto At = [&](int32 X, int32 Y) -> FVector3f
		{
			return CpuGrid[C][((Y % M + M) % M) * M + ((X % M + M) % M)];
		};
		const FVector3f S = FMath::Lerp(FMath::Lerp(At(X0, Y0), At(X0 + 1, Y0), Fx), FMath::Lerp(At(X0, Y0 + 1), At(X0 + 1, Y0 + 1), Fx), Fy);
		Sum += FVector(S);
	}
	return Sum;
}

float UOceanFFTSubsystem::SurfaceZ(const FVector& WorldPos, float WaterDepthCm) const
{
	if (!bActive || !Ocean.IsValid())
	{
		return 0.f;
	}
	// the surface point that ends up above WorldPos started a little upwind: undo the horizontal displacement
	const FVector2D T(WorldPos.X / 100.0, WorldPos.Y / 100.0);
	FVector2D P = T;
	for (int32 i = 0; i < 3; ++i)
	{
		const FVector D = SampleDisp(float(P.X), float(P.Y));
		P = T - FVector2D(D.X, D.Y);
	}
	const float H = float(SampleDisp(float(P.X), float(P.Y)).Z);
	// the water plugin's shallow-water attenuation: 1 - exp(-depth / (mask depth / 2))
	static const FProperty* MaskP = UWaterBodyComponent::StaticClass()->FindPropertyByName(TEXT("TargetWaveMaskDepth"));
	const FNumericProperty* MaskN = CastField<FNumericProperty>(MaskP);
	const float Mask = MaskN ? float(MaskN->GetFloatingPointPropertyValue(MaskN->ContainerPtrToValuePtr<void>(Ocean.Get()))) : 0.f;
	const float Att = Mask > 0.f ? 1.f - FMath::Exp(-FMath::Max(WaterDepthCm, 0.f) / (Mask * 0.5f)) : 1.f;
	return Ocean->GetComponentLocation().Z + H * 100.f * Att;
}

float UOceanFFTSubsystem::Folding(const FVector& WorldPos) const
{
	if (!bActive)
	{
		return 0.f;
	}
	const float Xm = float(WorldPos.X / 100.0), Ym = float(WorldPos.Y / 100.0), H = 3.f;
	const FVector A = SampleDisp(Xm + H, Ym), B = SampleDisp(Xm - H, Ym), C = SampleDisp(Xm, Ym + H), D = SampleDisp(Xm, Ym - H);
	const float Dxx = float(A.X - B.X) / (2.f * H), Dyy = float(C.Y - D.Y) / (2.f * H);
	const float Dxy = float(C.X - D.X) / (2.f * H), Dyx = float(A.Y - B.Y) / (2.f * H);
	return 1.f - ((1.f + Dxx) * (1.f + Dyy) - Dxy * Dyx);
}

// ------------------------------------------------------------------ every frame
void UOceanFFTSubsystem::Tick(float DeltaTime)
{
	if (const UVoyageSubsystem* V = UVoyageSubsystem::Get(this))
	{
		OriginM = V->FftOriginM;
	}
	if (!bActive)
	{
		if (bTriedInit)
		{
			return;
		}
		bActive = Init();
		if (!bActive)
		{
			return;
		}
	}
	if (!Ocean.IsValid())
	{
		return;
	}
	// follow the weather: blend toward the ocean's current wave asset, rebuild the spectrum a few times a second
	ReadTarget();
	Current = FOceanSeaParams::Lerp(Current, Target, 1.f - FMath::Exp(-DeltaTime * 3.f / FMath::Max(BlendSeconds, 0.1f)));
	RebuildTimer -= DeltaTime;
	static FOceanSeaParams Built;
	if (RebuildTimer <= 0.f && !Current.NearlyEquals(Built))
	{
		BuildSpectra();
		Built = Current;
		RebuildTimer = 0.5f;
	}
	const float Time = Ocean->GetWaveReferenceTime();
	UpdateCpu(Time);

	const float Dt = PrevTime >= 0.f ? FMath::Max(Time - PrevTime, 0.f) : DeltaTime;
	PrevTime = Time;
	TArray<FOceanCascadeFrame> Frames;
	TArray<FTextureRenderTargetResource*> DRes, NRes;
	for (int32 C = 0; C < NumCascades; ++C)
	{
		FOceanCascadeFrame& F = Frames.AddDefaulted_GetRef();
		if (bUpload)
		{
			F.NewH0 = H0[C];
		}
		F.Time = Time;
		F.PatchSizeM = PatchM[C];
		F.Choppiness = Current.Choppiness;
		F.FoamDecay = FMath::Exp(-Dt / 2.5f);
		F.FoamBias = 0.45f;
		F.FoamScale = 2.5f;
		DRes.Add(DispRT[C]->GameThread_GetRenderTargetResource());
		NRes.Add(NormRT[C]->GameThread_GetRenderTargetResource());
	}
	bUpload = false;
	TArray<TSharedPtr<FOceanCascadeGPU, ESPMode::ThreadSafe>> States = { Gpu[0], Gpu[1], Gpu[2] };
	ENQUEUE_RENDER_COMMAND(OceanFFT)([Frames = MoveTemp(Frames), DRes, NRes, States](FRHICommandListImmediate& RHICmdList) mutable
	{
		for (int32 C = 0; C < Frames.Num(); ++C)
		{
			if (!DRes[C] || !NRes[C] || !States[C].IsValid())
			{
				continue;
			}
			Frames[C].DisplacementRT = DRes[C]->GetRenderTargetTexture();
			Frames[C].NormalRT = NRes[C]->GetRenderTargetTexture();
			OceanFFT_RenderCascade(RHICmdList, *States[C], Frames[C]);
		}
	});
}
