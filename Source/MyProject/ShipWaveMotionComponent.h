#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ShipWaveMotionComponent.generated.h"

class UWaterBodyComponent;

/**
 * Moves BP_CruiseShip's hull (the "ShipBody" component) with the waves that the ocean actually draws (Phase 13).
 * Every frame it samples the water body's Gerstner surface on a grid under the hull, fits a plane
 * (mean height, slope along and across the ship) and drives heave / pitch / roll toward it with
 * spring-damper responses tuned to a large ship's natural periods.
 * It ticks after the ship Blueprint, keeps the Blueprint's turn heel, and replaces the old sine swell.
 */
UCLASS(ClassGroup = (CruiseShip), meta = (BlueprintSpawnableComponent))
class MYPROJECT_API UShipWaveMotionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UShipWaveMotionComponent();
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Off = the Blueprint's original sine roll/pitch is left untouched. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveMotion") bool bWaveDriven = true;

	/** Name of the scene component that carries the hull and everything that rolls with it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveMotion") FName BodyComponent = TEXT("ShipBody");

	/** Sampled area: hull length / beam at the waterline (cm) and the sample grid. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveMotion|Hull") float HullLengthCm = 28000.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveMotion|Hull") float HullBeamCm = 3600.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveMotion|Hull", meta = (ClampMin = 2, ClampMax = 15)) int32 SamplesAlong = 7;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveMotion|Hull", meta = (ClampMin = 2, ClampMax = 7)) int32 SamplesAcross = 3;

	/** Natural periods (s) and damping ratios of the hull. A big cruise ship rolls slowly and lightly damped. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveMotion|Response") float RollPeriodS = 16.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveMotion|Response") float RollDamping = 0.18f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveMotion|Response") float PitchPeriodS = 7.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveMotion|Response") float PitchDamping = 0.5f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveMotion|Response") float HeavePeriodS = 7.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveMotion|Response") float HeaveDamping = 0.6f;
	/** Multipliers on the wave-plane targets (stabiliser fins, artistic control). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveMotion|Response") float RollGain = 2.5f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveMotion|Response") float PitchGain = 1.5f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveMotion|Response") float HeaveGain = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveMotion|Response") float MaxRollDeg = 15.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveMotion|Response") float MaxPitchDeg = 6.f;
	/** Fin stabilisers (cruise ships have them): reduce and damp the wave roll, fully from about 12 kn. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveMotion|Stabilisers") bool bStabilisers = true;
	/** Share of the wave roll removed at speed (0-1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveMotion|Stabilisers", meta = (ClampMin = 0, ClampMax = 0.95)) float StabiliserMax = 0.7f;
	/** Share removed when stopped or slow (zero-speed fins work less well). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveMotion|Stabilisers", meta = (ClampMin = 0, ClampMax = 0.95)) float StabiliserAtRest = 0.35f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WaveMotion|State") float StabiliserEffect = 0.f;

	// ---------------------------------------------------------------- outputs
	/** Wave part of the motion (deg / cm), after the hull response. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WaveMotion|State") float WaveRoll = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WaveMotion|State") float WavePitch = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WaveMotion|State") float WaveHeave = 0.f;
	/** Plane fitted to the water under the hull this frame (before the hull response). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WaveMotion|State") float SurfaceRoll = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WaveMotion|State") float SurfacePitch = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WaveMotion|State") float SurfaceHeave = 0.f;
	/** Water height at the stem relative to the moving hull (cm). Positive = bow digging into a crest (spray). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WaveMotion|State") float BowImmersion = 0.f;
	/** Largest roll seen since BeginPlay (deg), for tests. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WaveMotion|State") float PeakRoll = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WaveMotion|State") float PeakPitch = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WaveMotion|State") bool bHasWater = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WaveMotion|State") float BowSprayIntensity = 0.f;
	/** 0..1 burst of water masses when the stem digs into a crest (NS_BowSpray User.Plunge). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WaveMotion|State") float BowPlunge = 0.f;
	float LastBowImmersion = 0.f;
	/** Water depth (cm) under midships, as used to damp the waves in shallow water. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "WaveMotion|State") float HullWaterDepth = 0.f;
	/** Stem immersion (cm) that gives full bow spray. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "WaveMotion|Response") float BowSprayImmersionCm = 250.f;

	UFUNCTION(BlueprintCallable, Category = "WaveMotion") void ResetPeaks() { PeakRoll = PeakPitch = 0.f; }

private:
	float Num(FName Prop, float Default) const;
	void SetNum(FName Prop, float Value);
	void FindWater();
	float SampleHeight(const FVector& World, float Depth) const;
	float WaterDepthAt(const FVector& World) const;

	TWeakObjectPtr<UWaterBodyComponent> Water;
	TWeakObjectPtr<USceneComponent> Body;
	TWeakObjectPtr<UActorComponent> BowSpray;
	FVector BodyBaseLocation = FVector::ZeroVector;
	float RollSign = 1.f;
	float RollVel = 0.f, PitchVel = 0.f, HeaveVel = 0.f;
	float RetryTimer = 0.f;
	float DepthTimer = 0.f;
	TArray<float> Depths;
	float LastBowImmersions[5] = { 0.f, 0.f, 0.f, 0.f, 0.f };
	bool bBowPrimed = false;
	bool bPrimed = false;
};
