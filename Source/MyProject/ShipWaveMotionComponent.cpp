#include "ShipWaveMotionComponent.h"
#include "OceanFFTSubsystem.h"
#include "EngineUtils.h"
#include "WaterBodyActor.h"
#include "WaterBodyComponent.h"
#include "WaterBodyTypes.h"
#include "NiagaraComponent.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"

UShipWaveMotionComponent::UShipWaveMotionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

float UShipWaveMotionComponent::Num(FName Prop, float Default) const
{
	const UObject* O = GetOwner();
	if (const FNumericProperty* N = CastField<FNumericProperty>(O ? O->GetClass()->FindPropertyByName(Prop) : nullptr))
	{
		const void* Ptr = N->ContainerPtrToValuePtr<void>(O);
		return N->IsFloatingPoint() ? float(N->GetFloatingPointPropertyValue(Ptr)) : float(N->GetSignedIntPropertyValue(Ptr));
	}
	return Default;
}

void UShipWaveMotionComponent::SetNum(FName Prop, float Value)
{
	UObject* O = GetOwner();
	if (FNumericProperty* N = CastField<FNumericProperty>(O ? O->GetClass()->FindPropertyByName(Prop) : nullptr))
	{
		if (N->IsFloatingPoint())
		{
			N->SetFloatingPointPropertyValue(N->ContainerPtrToValuePtr<void>(O), double(Value));
		}
	}
}

void UShipWaveMotionComponent::FindWater()
{
	Water.Reset();
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	UWaterBodyComponent* Fallback = nullptr;
	for (TActorIterator<AWaterBody> It(W); It; ++It)
	{
		UWaterBodyComponent* C = It->GetWaterBodyComponent();
		if (!C)
		{
			continue;
		}
		if (It->GetWaterBodyType() == EWaterBodyType::Ocean)
		{
			Water = C;
			return;
		}
		Fallback = Fallback ? Fallback : C;
	}
	Water = Fallback;
}

void UShipWaveMotionComponent::BeginPlay()
{
	Super::BeginPlay();
	if (AActor* Owner = GetOwner())
	{
		// run after the ship Blueprint has written its own rotation for this frame
		PrimaryComponentTick.AddPrerequisite(Owner, Owner->PrimaryActorTick);
		for (UActorComponent* C : Owner->GetComponents())
		{
			if (C && C->GetFName() == BodyComponent)
			{
				Body = Cast<USceneComponent>(C);
			}
			if (C && C->GetFName() == TEXT("BowSpray"))
			{
				BowSpray = C;
			}
		}
	}
	if (Body.IsValid())
	{
		BodyBaseLocation = Body->GetRelativeLocation();
	}
	// which sign of FRotator roll lifts the starboard (+Y) side
	RollSign = FRotator(0.f, 0.f, 10.f).RotateVector(FVector::RightVector).Z > 0.f ? 1.f : -1.f;
	FindWater();
}

float UShipWaveMotionComponent::WaterDepthAt(const FVector& World) const
{
	// same depth the water zone captures from the seabed (WaterTerrain), so shallow water damps the waves identically
	const UWorld* W = GetWorld();
	const float Surface = Water.IsValid() ? float(Water->GetComponentLocation().Z) : 0.f;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ShipWaveDepth), true, GetOwner()); // complex: the seabed mesh has no simple collision
	// the water body has its own collision: skip it (and anything else that is water) to reach the seabed
	if (Water.IsValid())
	{
		Q.AddIgnoredActor(Water->GetOwner());
	}
	// Step down through anything that is not seabed geometry (water collision, volumes, things we start inside).
	FHitResult Hit;
	for (int32 Try = 0; W && Try < 6; ++Try)
	{
		if (!W->LineTraceSingleByChannel(Hit, FVector(World.X, World.Y, Surface - 50.f), FVector(World.X, World.Y, Surface - 20000.f), ECC_WorldStatic, Q))
		{
			break;
		}
		const AActor* A = Hit.GetActor();
		if (A && !A->IsA<AWaterBody>() && !Hit.bStartPenetrating && Cast<UStaticMeshComponent>(Hit.GetComponent()))
		{
			return FMath::Max(Surface - float(Hit.ImpactPoint.Z), 0.f);
		}
		Q.AddIgnoredComponent(Hit.GetComponent());
	}
	return 20000.f;
}

float UShipWaveMotionComponent::SampleHeight(const FVector& World, float Depth) const
{
	if (const UOceanFFTSubsystem* Fft = UOceanFFTSubsystem::Get(this))
	{
		if (Fft->IsActive())
		{
			return Fft->SurfaceZ(World, Depth) - (Water.IsValid() ? float(Water->GetComponentLocation().Z) : 0.f);
		}
	}
	FWaveInfo Info;
	if (Water.IsValid() && Water->GetWaveInfoAtPosition(World, Depth, false, Info))
	{
		return Info.Height;
	}
	return 0.f;
}

void UShipWaveMotionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	AActor* Owner = GetOwner();
	if (!bWaveDriven || !Owner || !Body.IsValid() || DeltaTime <= 0.f)
	{
		return;
	}
	if (!Water.IsValid())
	{
		RetryTimer -= DeltaTime;
		if (RetryTimer <= 0.f)
		{
			RetryTimer = 2.f;
			FindWater();
		}
		bHasWater = Water.IsValid();
		if (!bHasWater)
		{
			return;
		}
	}
	bHasWater = true;

	// ---- fit a plane h = h0 + a*x + b*y to the surface under the hull (x along the keel, y to starboard)
	const FVector Loc = Owner->GetActorLocation();
	const FRotator Yaw(0.f, Owner->GetActorRotation().Yaw, 0.f);
	const FVector Fwd = Yaw.Vector();
	const FVector Right = FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y);
	double SumH = 0, SumXH = 0, SumYH = 0, SumXX = 0, SumYY = 0;
	int32 N = 0;
	// water depth under each sample, refreshed once a second (the ship moves a few metres per second at most)
	static constexpr int32 kBowSampleCount = 5;
	DepthTimer -= DeltaTime;
	const int32 NumSamples = SamplesAlong * SamplesAcross;
	const bool bRefreshDepth = DepthTimer <= 0.f || Depths.Num() != NumSamples + kBowSampleCount;
	if (bRefreshDepth)
	{
		DepthTimer = 1.f;
		Depths.SetNum(NumSamples + kBowSampleCount);
	}
	for (int32 i = 0; i < SamplesAlong; ++i)
	{
		const float X = (float(i) / (SamplesAlong - 1) - 0.5f) * HullLengthCm;
		for (int32 j = 0; j < SamplesAcross; ++j)
		{
			const float Y = (float(j) / (SamplesAcross - 1) - 0.5f) * HullBeamCm;
			const FVector P = Loc + Fwd * X + Right * Y;
			if (bRefreshDepth)
			{
				Depths[N] = WaterDepthAt(P);
			}
			const float H = SampleHeight(P, Depths[N]);
			SumH += H; SumXH += X * H; SumYH += Y * H; SumXX += X * X; SumYY += Y * Y;
			++N;
		}
	}
	SurfaceHeave = float(SumH / FMath::Max(N, 1));
	const float SlopeX = SumXX > 0 ? float(SumXH / SumXX) : 0.f;
	const float SlopeY = SumYY > 0 ? float(SumYH / SumYY) : 0.f;
	SurfacePitch = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan(SlopeX)) * PitchGain, -MaxPitchDeg, MaxPitchDeg);
	SurfaceRoll = FMath::Clamp(RollSign * FMath::RadiansToDegrees(FMath::Atan(SlopeY)) * RollGain, -MaxRollDeg, MaxRollDeg);
	const float TargetHeave = SurfaceHeave * HeaveGain;

	// ---- hull response: damped springs at the ship's natural periods (sub-stepped for stability)
	if (!bPrimed)
	{
		WaveRoll = SurfaceRoll; WavePitch = SurfacePitch; WaveHeave = TargetHeave;
		bPrimed = true;
	}
	const int32 Steps = FMath::Clamp(FMath::CeilToInt(DeltaTime / (1.f / 60.f)), 1, 8);
	const float Dt = DeltaTime / Steps;
	auto Spring = [Dt](float& X, float& V, float Target, float Period, float Zeta)
	{
		const float W = 2.f * PI / FMath::Max(Period, 0.5f);
		V += (W * W * (Target - X) - 2.f * Zeta * W * V) * Dt;
		X += V * Dt;
	};
	// fin stabilisers: cut the roll the waves would cause and damp it, more as the ship gathers way
	const float StabKn = FMath::Abs(Num(TEXT("SpeedKnots"), 0.f));
	StabiliserEffect = bStabilisers ? FMath::Lerp(StabiliserAtRest, StabiliserMax, FMath::Clamp((StabKn - 3.f) / 9.f, 0.f, 1.f)) : 0.f;
	const float RollTarget = SurfaceRoll * (1.f - StabiliserEffect);
	const float RollZeta = RollDamping + 0.35f * StabiliserEffect;
	for (int32 s = 0; s < Steps; ++s)
	{
		Spring(WaveRoll, RollVel, RollTarget, RollPeriodS, RollZeta);
		Spring(WavePitch, PitchVel, SurfacePitch, PitchPeriodS, PitchDamping);
		Spring(WaveHeave, HeaveVel, TargetHeave, HeavePeriodS, HeaveDamping);
	}
	WaveRoll = FMath::Clamp(WaveRoll, -MaxRollDeg, MaxRollDeg);
	WavePitch = FMath::Clamp(WavePitch, -MaxPitchDeg, MaxPitchDeg);

	// ---- keep the Blueprint's turn heel, drop its sine swell, and apply the wave motion to the hull
	const float Phase = Num(TEXT("SwellTime"), 0.f) * 360.f / FMath::Max(Num(TEXT("SwellPeriod"), 9.f), 0.1f);
	const float BpRoll = Num(TEXT("CurRoll"), 0.f);
	const float TurnHeel = BpRoll - Num(TEXT("RollAmplitude"), 0.f) * FMath::Sin(FMath::DegreesToRadians(Phase));
	const float Roll = WaveRoll + TurnHeel;
	Body->SetRelativeRotation(FRotator(WavePitch, 0.f, Roll));
	Body->SetRelativeLocation(BodyBaseLocation + FVector(0.f, 0.f, WaveHeave));
	SetNum(TEXT("CurRoll"), Roll);

	// Comfort: the Blueprint charged this frame's discomfort with its own sine roll (BpRoll). Re-charge the roll part
	// with the roll the passengers actually feel, using the Blueprint's formula (0.8 per degree above 1.2, x RComfortW).
	if (FMath::RoundToInt(Num(TEXT("MissionState"), 0.f)) == 1)
	{
		auto RollTerm = [](float R) { return FMath::Max(FMath::Abs(R) - 1.2f, 0.f) * 0.8f; };
		const float Delta = Num(TEXT("RComfortW"), 1.f) * (RollTerm(Roll) - RollTerm(BpRoll)) * DeltaTime;
		if (!FMath::IsNearlyZero(Delta))
		{
			SetNum(TEXT("Comfort"), FMath::Clamp(Num(TEXT("Comfort"), 100.f) - Delta, 0.f, 100.f));
		}
	}

	// 5-point bow immersion relative to the moving hull (stem, port/starboard flare, port/starboard bow shoulders)
	static constexpr float BowFracX[kBowSampleCount] = { 0.50f, 0.44f, 0.44f, 0.36f, 0.36f };
	static constexpr float BowFracY[kBowSampleCount] = { 0.00f, 0.22f, -0.22f, 0.42f, -0.42f };
	const float SinPitch = FMath::Sin(FMath::DegreesToRadians(WavePitch));
	const float SinRoll = FMath::Sin(FMath::DegreesToRadians(Roll));
	const float Kn = FMath::Abs(Num(TEXT("SpeedKnots"), 0.f));
	const float SpeedWaveFactor = FMath::Clamp(0.3f + Kn / 8.f, 0.f, 1.f);
	const float SafeImmScale = FMath::Max(BowSprayImmersionCm, 1.f);

	HullWaterDepth = Depths[NumSamples / 2];
	float MaxBowImm = -1e9f;
	float MaxFromWaves = 0.f;
	float MaxPlungeTarget = 0.f;
	for (int32 k = 0; k < kBowSampleCount; ++k)
	{
		const float BX = BowFracX[k] * HullLengthCm;
		const float BY = BowFracY[k] * HullBeamCm;
		const FVector BP = Loc + Fwd * BX + Right * BY;
		if (bRefreshDepth)
		{
			Depths[NumSamples + k] = WaterDepthAt(BP);
		}
		const float HullZ = WaveHeave + SinPitch * BX + RollSign * SinRoll * BY;
		const float Imm = SampleHeight(BP, Depths[NumSamples + k]) - HullZ;
		const float Sinking = (bBowPrimed && DeltaTime > 0.f) ? (Imm - LastBowImmersions[k]) / DeltaTime : 0.f;
		LastBowImmersions[k] = Imm;
		MaxBowImm = FMath::Max(MaxBowImm, Imm);
		const float PtWaves = FMath::Clamp(Imm / SafeImmScale, 0.f, 1.f) * SpeedWaveFactor;
		MaxFromWaves = FMath::Max(MaxFromWaves, PtWaves);
		const float PtTarget = PtWaves * FMath::Clamp(0.5f + Sinking / 300.f, 0.f, 1.5f);
		MaxPlungeTarget = FMath::Max(MaxPlungeTarget, PtTarget);
	}
	bBowPrimed = true;
	BowImmersion = MaxBowImm;
	LastBowImmersion = BowImmersion;

	// bow spray: the Blueprint sets it from speed; add the spray thrown when the bow buries into a crest
	if (UNiagaraComponent* Spray = Cast<UNiagaraComponent>(BowSpray.Get()))
	{
		const float FromSpeed = FMath::Clamp((Kn - 2.f) * 0.05f, 0.f, 1.f);
		BowSprayIntensity = FMath::Max(FromSpeed, MaxFromWaves);
		Spray->SetVariableFloat(TEXT("Intensity"), BowSprayIntensity);
		// plunge: the burst of water masses when the bow digs in. Rises at once, dies over ~1 s; stronger while still going down.
		BowPlunge = MaxPlungeTarget > BowPlunge ? FMath::Min(MaxPlungeTarget, 1.f) : FMath::FInterpTo(BowPlunge, MaxPlungeTarget, DeltaTime, 1.2f);
		Spray->SetVariableFloat(TEXT("Plunge"), BowPlunge);
	}

	PeakRoll = FMath::Max(PeakRoll, FMath::Abs(WaveRoll));
	PeakPitch = FMath::Max(PeakPitch, FMath::Abs(WavePitch));
}
