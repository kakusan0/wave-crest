import os
os.chdir(r"C:\UnrealProjects\MyProject\Source\MyProject")


def rd(p):
    return open(p, encoding="utf-8-sig").read()


def wr(p, t):
    open(p, "w", encoding="utf-8").write(t)


def rep(t, old, new):
    assert old in t, old[:80]
    return t.replace(old, new, 1)


# ---------------- WaveMotion: depth + comfort
p = "ShipWaveMotionComponent.cpp"
t = rd(p)
t = rep(t, '''float UShipWaveMotionComponent::SampleHeight(const FVector& World) const
{
	FWaveInfo Info;
	if (Water.IsValid() && Water->GetWaveInfoAtPosition(World, 100000.f, false, Info))''', '''float UShipWaveMotionComponent::WaterDepthAt(const FVector& World) const
{
	// same depth the water zone captures from the seabed (WaterTerrain), so shallow water damps the waves identically
	const UWorld* W = GetWorld();
	const float Surface = Water.IsValid() ? float(Water->GetComponentLocation().Z) : 0.f;
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ShipWaveDepth), false, GetOwner());
	if (W && W->LineTraceSingleByChannel(Hit, FVector(World.X, World.Y, Surface - 50.f), FVector(World.X, World.Y, Surface - 20000.f), ECC_WorldStatic, Q))
	{
		return FMath::Max(Surface - float(Hit.ImpactPoint.Z), 0.f);
	}
	return 20000.f;
}

float UShipWaveMotionComponent::SampleHeight(const FVector& World, float Depth) const
{
	FWaveInfo Info;
	if (Water.IsValid() && Water->GetWaveInfoAtPosition(World, Depth, false, Info))''')
t = rep(t, '''	double SumH = 0, SumXH = 0, SumYH = 0, SumXX = 0, SumYY = 0;
	int32 N = 0;''', '''	double SumH = 0, SumXH = 0, SumYH = 0, SumXX = 0, SumYY = 0;
	int32 N = 0;
	// water depth under each sample, refreshed once a second (the ship moves a few metres per second at most)
	DepthTimer -= DeltaTime;
	const int32 NumSamples = SamplesAlong * SamplesAcross;
	const bool bRefreshDepth = DepthTimer <= 0.f || Depths.Num() != NumSamples + 1;
	if (bRefreshDepth)
	{
		DepthTimer = 1.f;
		Depths.SetNum(NumSamples + 1);
	}''')
t = rep(t, '''			const float H = SampleHeight(Loc + Fwd * X + Right * Y);''', '''			const FVector P = Loc + Fwd * X + Right * Y;
			if (bRefreshDepth)
			{
				Depths[N] = WaterDepthAt(P);
			}
			const float H = SampleHeight(P, Depths[N]);''')
t = rep(t, '''	BowImmersion = SampleHeight(Loc + Fwd * HullLengthCm * 0.5f) - (WaveHeave + StemRise);''', '''	const FVector Stem = Loc + Fwd * HullLengthCm * 0.5f;
	if (bRefreshDepth)
	{
		Depths[NumSamples] = WaterDepthAt(Stem);
	}
	BowImmersion = SampleHeight(Stem, Depths[NumSamples]) - (WaveHeave + StemRise);''')
t = rep(t, '''	SetNum(TEXT("CurRoll"), Roll);''', '''	SetNum(TEXT("CurRoll"), Roll);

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
	}''')
t = rep(t, '#include "NiagaraComponent.h"\n', '#include "NiagaraComponent.h"\n#include "Engine/World.h"\n')
wr(p, t)
h = "ShipWaveMotionComponent.h"
t = rd(h)
t = rep(t, '''	float SampleHeight(const FVector& World) const;''', '''	float SampleHeight(const FVector& World, float Depth) const;
	float WaterDepthAt(const FVector& World) const;''')
t = rep(t, '''	float RetryTimer = 0.f;''', '''	float RetryTimer = 0.f;
	float DepthTimer = 0.f;
	TArray<float> Depths;''')
wr(h, t)

# ---------------- Markings: rebuild on edit
h = "ShipMarkingsComponent.h"
t = rd(h)
t = rep(t, '''	virtual void OnUnregister() override;''', '''	virtual void OnUnregister() override;
#if WITH_EDITOR
	/** Editing the Markings array in the Details panel rebuilds the decals at once. */
	virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override;
#endif''')
wr(h, t)
c = "ShipMarkingsComponent.cpp"
t = rd(c)
t = rep(t, '''void UShipMarkingsComponent::OnUnregister()''', '''#if WITH_EDITOR
void UShipMarkingsComponent::PostEditChangeProperty(FPropertyChangedEvent& Event)
{
	Super::PostEditChangeProperty(Event);
	if (IsRegistered())
	{
		Build();
	}
}
#endif

void UShipMarkingsComponent::OnUnregister()''')
wr(c, t)

# ---------------- Director: wake
h = "SeaStateDirector.h"
t = rd(h)
t = rep(t, '''	// ---- sea mist (second fog layer)''', '''	// ---- ship wake drawn by M_WaterWhitecap (Kelvin arms, propeller wash, foam along the hull)
	/** Speed (kn) at which the wake reaches full strength. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Wake") float WakeFullKn = 12.f;
	/** Seconds the foam stays visible behind the ship (sets the wake length from the speed). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Wake") float WakeLifeS = 70.f;
	/** Seconds for the wake to build up or die down after a speed change. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sea|Wake") float WakeResponseS = 12.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Sea|State") float WakeStrength = 0.f;

	// ---- sea mist (second fog layer)''')
t = rep(t, '''	TWeakObjectPtr<AActor> Weather;''', '''	TWeakObjectPtr<AActor> Weather;
	TWeakObjectPtr<AActor> Ship;''')
wr(h, t)
c = "SeaStateDirector.cpp"
t = rd(c)
t = rep(t, '#include "WaterBodyTypes.h"\n', '#include "WaterBodyTypes.h"\n#include "ShipWaveMotionComponent.h"\n')
t = rep(t, '''	if (!Fog.IsValid())
	{''', '''	if (!Ship.IsValid())
	{
		for (TActorIterator<AActor> It(W); It; ++It)
		{
			if (It->FindComponentByClass<UShipWaveMotionComponent>())
			{
				Ship = *It;
				break;
			}
		}
	}
	if (!Fog.IsValid())
	{''')
t = rep(t, '''			M->SetScalarParameterValue(TEXT("Whitecap Height"), L(WhitecapHeightCm, Whitecaps));''', '''			M->SetScalarParameterValue(TEXT("Whitecap Height"), L(WhitecapHeightCm, Whitecaps));
			if (AActor* S = Ship.Get())
			{
				float Kn = 0.f;
				if (const FNumericProperty* P = CastField<FNumericProperty>(S->GetClass()->FindPropertyByName(TEXT("SpeedKnots"))))
				{
					Kn = FMath::Abs(float(P->GetFloatingPointPropertyValue(P->ContainerPtrToValuePtr<void>(S))));
				}
				const float Target = FMath::Clamp(Kn / FMath::Max(WakeFullKn, 1.f), 0.f, 1.f);
				WakeStrength = bGame ? FMath::FInterpTo(WakeStrength, Target, DeltaSeconds, 1.f / FMath::Max(WakeResponseS, 0.1f)) : Target;
				const FVector Pos = S->GetActorLocation();
				const FVector Dir = FRotator(0.f, S->GetActorRotation().Yaw, 0.f).Vector();
				M->SetVectorParameterValue(TEXT("Wake Ship"), FLinearColor(Pos.X, Pos.Y, Dir.X, Dir.Y));
				M->SetScalarParameterValue(TEXT("Wake Strength"), WakeStrength);
				M->SetScalarParameterValue(TEXT("Wake Length"), FMath::Max(15000.f, FMath::Max(Kn, 4.f) * 51.44f * WakeLifeS));
			}''')
wr(c, t)
print("patched")
