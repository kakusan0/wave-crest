#include "SeaStateDirector.h"
#include "OceanFFTSubsystem.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "WaterBodyActor.h"
#include "WaterBodyComponent.h"
#include "WaterBodyTypes.h"
#include "ShipWaveMotionComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "VoyageSubsystem.h"
#include "Engine/DirectionalLight.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/SkyLight.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/PostProcessVolume.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "RenderCore.h"
#include "RHI.h"

namespace
{
	float Smooth01(float A, float B, float X)
	{
		const float T = FMath::Clamp((X - A) / FMath::Max(B - A, 0.001f), 0.f, 1.f);
		return T * T * (3.f - 2.f * T);
	}
}

ASeaStateDirector::ASeaStateDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ASeaStateDirector::FindTargets()
{
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	if (!Weather.IsValid())
	{
		for (TActorIterator<AActor> It(W); It; ++It)
		{
			if (It->GetClass()->GetName().Contains(TEXT("WeatherManager")))
			{
				Weather = *It;
				break;
			}
		}
	}
	if (!Water.IsValid())
	{
		for (TActorIterator<AWaterBody> It(W); It; ++It)
		{
			if (It->GetWaterBodyType() == EWaterBodyType::Ocean && It->GetWaterBodyComponent())
			{
				Water = It->GetWaterBodyComponent();
				break;
			}
		}
	}
	if (!Ship.IsValid())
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
	{
		for (TActorIterator<AExponentialHeightFog> It(W); It; ++It)
		{
			Fog = It->GetComponent();
			break;
		}
	}
}

void ASeaStateDirector::BeginPlay()
{
	Super::BeginPlay();
	FindTargets();
	if (StormSprayFX)
	{
		FRandomStream Rng(31);
		for (int32 i = 0; i < SprayPatches; ++i)
		{
			UNiagaraComponent* C = UNiagaraFunctionLibrary::SpawnSystemAttached(StormSprayFX, RootComponent, NAME_None, FVector::ZeroVector,
				FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, false, false);
			if (C)
			{
				C->SetAbsolute(true, true, true);
				C->SetVariableFloat(TEXT("Intensity"), 0.f);
				C->Activate(true);
				SprayComps.Add(C);
				const float Ang = Rng.FRandRange(0.f, 2.f * PI);
				const float R = Rng.FRandRange(0.25f, 1.f) * SprayRadiusCm;
				SprayOffsets.Add(FVector(FMath::Cos(Ang) * R, FMath::Sin(Ang) * R, 0.f));
			}
		}
	}
}

bool ASeaStateDirector::ReadWind(FVector2D& OutWindKn) const
{
	const AActor* Wx = Weather.Get();
	if (!Wx)
	{
		return false;
	}
	const FNumericProperty* NX = CastField<FNumericProperty>(Wx->GetClass()->FindPropertyByName(TEXT("CWindX")));
	const FNumericProperty* NY = CastField<FNumericProperty>(Wx->GetClass()->FindPropertyByName(TEXT("CWindY")));
	if (!NX || !NY)
	{
		return false;
	}
	OutWindKn = FVector2D(NX->GetFloatingPointPropertyValue(NX->ContainerPtrToValuePtr<void>(Wx)),
		NY->GetFloatingPointPropertyValue(NY->ContainerPtrToValuePtr<void>(Wx)));
	return true;
}

float ASeaStateDirector::WaterHeight(const FVector& At) const
{
	if (!Water.IsValid())
	{
		return 0.f;
	}
	FWaveInfo Info;
	Water->GetWaveInfoAtPosition(At, 100000.f, true, Info);
	return float(Water->GetComponentLocation().Z) + Info.Height;
}

void ASeaStateDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UWorld* W = GetWorld();
	const bool bGame = W && W->IsGameWorld();
	if (!bGame && !bPreviewInEditor)
	{
		return;
	}
	RetryTimer -= DeltaSeconds;
	if (RetryTimer <= 0.f && (!Weather.IsValid() || !Water.IsValid() || !Fog.IsValid()))
	{
		RetryTimer = 2.f;
		FindTargets();
	}

	// ---- wind (knots, vector pointing where the wind blows toward)
	FVector2D Wind;
	if (!bGame || !ReadWind(Wind))
	{
		const float A = FMath::DegreesToRadians(PreviewWindTowardDeg);
		Wind = FVector2D(FMath::Cos(A), FMath::Sin(A)) * PreviewWindKn;
	}
	const float Alpha = Smoothing > 0.f ? FMath::Clamp(DeltaSeconds / Smoothing, 0.f, 1.f) : 1.f;
	SmoothWind = bGame ? FMath::Lerp(SmoothWind, Wind, Alpha) : Wind;
	WindKn = SmoothWind.Size();
	SeaState = FMath::Clamp(WindKn / FMath::Max(StormWindKn, 1.f), 0.f, 1.f);
	// whitecaps grow quickly from Beaufort 3-4 and saturate in a gale
	Whitecaps = FMath::Pow(FMath::Clamp((WindKn - WhitecapStartKn) / FMath::Max(StormWindKn - WhitecapStartKn, 1.f), 0.f, 1.f), 0.7f);
	Mist = Smooth01(MistStartKn, StormWindKn, WindKn);
	Spray = Smooth01(SprayStartKn, StormWindKn, WindKn);

	// ---- ocean material
	if (Water.IsValid())
	{
		if (UMaterialInstanceDynamic* M = Water->GetWaterMaterialInstance())
		{
			auto L = [](const FVector2D& R, float T) { return float(FMath::Lerp(R.X, R.Y, T)); };
			// with the FFT ocean the real wave shapes carry the normals and the foam; the older layers (detail normals,
			// crest-height whitecaps made for the Gerstner set) only add a little texture on top
			const UOceanFFTSubsystem* Fft = UOceanFFTSubsystem::Get(this);
			const bool bFft = Fft && Fft->IsActive();
			const float Old = bFft ? 0.15f : 1.f;
			M->SetScalarParameterValue(TEXT("FFT Foam"), FMath::Lerp(0.25f, 0.9f, Whitecaps));
			M->SetScalarParameterValue(TEXT("Default Near Normal Strength"), L(NearNormal, SeaState) * (bFft ? 0.5f : 1.f));
			M->SetScalarParameterValue(TEXT("Default Distant Normal Strength"), L(DistantNormal, SeaState) * (bFft ? 0.5f : 1.f));
			M->SetScalarParameterValue(TEXT("Water Roughness"), L(Roughness, SeaState));
			M->SetScalarParameterValue(TEXT("Height Bias"), L(FoamHeightBias, Whitecaps));
			M->SetScalarParameterValue(TEXT("Foam Boost"), L(FoamBoost, Whitecaps) * (bFft ? 0.3f : 1.f));
			// the crest-height whitecaps read the interpolated vertex height: on the coarse far water mesh they turn into angular
			// white polygons, so with the FFT ocean (which has its own Jacobian foam) they are switched off
			M->SetScalarParameterValue(TEXT("Whitecap Amount"), bFft ? 0.f : L(WhitecapAmount, Whitecaps));
			M->SetScalarParameterValue(TEXT("Whitecap Height"), L(WhitecapHeightCm, Whitecaps));
			// rain rings on the water: the weather manager's current rain (CRain, 0..1)
			float RainNow = 0.f;
			if (const AActor* Wx = Weather.Get())
			{
				if (const FNumericProperty* R = CastField<FNumericProperty>(Wx->GetClass()->FindPropertyByName(TEXT("CRain"))))
				{
					RainNow = FMath::Clamp(float(R->GetFloatingPointPropertyValue(R->ContainerPtrToValuePtr<void>(Wx))), 0.f, 1.f);
				}
			}
			M->SetScalarParameterValue(TEXT("Rain Ripples"), RainNow * RainRipples);
			// Phase 16e: open-sea re-centring keeps the FFT waves continuous
			if (const UVoyageSubsystem* Voy = UVoyageSubsystem::Get(this))
			{
				M->SetVectorParameterValue(TEXT("FFT Origin"), FLinearColor(Voy->FftOriginM.X, Voy->FftOriginM.Y, 0.f, 0.f));
			}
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
				// the water is clipped inside the hull footprint (so it does not show inside the ship). While the ship is
				// hidden (the player took the submarine) that clip would leave a ship-shaped hole in the sea: close it.
				if (HullHalfBeamCm < 0.f)
				{
					float Beam = 1900.f;
					M->GetScalarParameterValue(FHashedMaterialParameterInfo(TEXT("Wake Half Beam")), Beam);
					HullHalfBeamCm = Beam;
				}
				M->SetScalarParameterValue(TEXT("Wake Half Beam"), S->IsHidden() ? 0.f : HullHalfBeamCm);
				float WakeLen = FMath::Max(15000.f, FMath::Max(Kn, 4.f) * 51.44f * WakeLifeS);
				if (bWakeTrail && bGame)
				{
					// the analytic arms and wash assume a straight course; the trail map draws the long, curving part.
					// In a turn, keep only the stretch sailed while the heading changed by less than ~20 degrees.
					const float Yaw = S->GetActorRotation().Yaw;
					if (bHaveLastYaw && DeltaSeconds > 0.f)
					{
						const float Rate = FMath::Abs(FMath::FindDeltaAngleDegrees(LastYaw, Yaw)) / DeltaSeconds;
						YawRate = FMath::FInterpTo(YawRate, Rate, DeltaSeconds, 2.f);
					}
					LastYaw = Yaw;
					bHaveLastYaw = true;
					const float Straight = FMath::Max(Kn, 1.f) * 51.44f * 20.f / FMath::Max(YawRate, 0.01f);
					WakeLen = FMath::Clamp(FMath::Min(WakeLen, Straight), 15000.f, WakeAnalyticMaxCm);
					UpdateWakeTrail(DeltaSeconds, M, Pos, Dir);
				}
				M->SetScalarParameterValue(TEXT("Wake Length"), WakeLen);
			}
		}
	}

	// ---- sea mist: a thin dense layer just above the water
	if (Fog.IsValid())
	{
		Fog->SetSecondFogDensity(MistDensity * Mist);
		Fog->SetSecondFogHeightFalloff(MistHeightFalloff);
		Fog->SetSecondFogHeightOffset(0.f);
	}

	if (bGame)
	{
		FpsTime += DeltaSeconds;
		++FpsFrames;
		WorstDt = FMath::Max(WorstDt, DeltaSeconds);
		if (FpsTime >= 2.f)
		{
			MeasuredFps = FpsFrames / FpsTime;
			MinFps = WorstDt > 0.f ? 1.f / WorstDt : 0.f;
			GameMs = FPlatformTime::ToMilliseconds(GGameThreadTime);
			DrawMs = FPlatformTime::ToMilliseconds(GRenderThreadTime);
			GpuMs = FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0));
			FpsTime = 0.f;
			FpsFrames = 0;
			WorstDt = 0.f;
		}
		UpdateSpray(DeltaSeconds, WindKn > 0.1f ? SmoothWind / WindKn : FVector2D(1, 0));
		if (bSkyDirector && Weather.IsValid())
		{
			UpdateSky(DeltaSeconds);
		}
	}
}

namespace
{
	ASeaStateDirector* FindDirectorCached(UWorld* W)
	{
		if (!W)
		{
			return nullptr;
		}
		static TWeakObjectPtr<ASeaStateDirector> Cached;
		if (!Cached.IsValid() || Cached->GetWorld() != W)
		{
			Cached = nullptr;
			for (TActorIterator<ASeaStateDirector> It(W); It; ++It)
			{
				Cached = *It;
				break;
			}
		}
		return Cached.Get();
	}
}

float ASeaStateDirector::CurrentRain(const UObject* WorldContext)
{
	UWorld* W = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (const ASeaStateDirector* D = FindDirectorCached(W))
	{
		return FMath::Clamp(D->WeatherNum(TEXT("CRain"), 0.f), 0.f, 1.f);
	}
	return 0.f;
}

float ASeaStateDirector::CurrentSeaState(const UObject* WorldContext)
{
	UWorld* W = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (const ASeaStateDirector* D = FindDirectorCached(W))
	{
		return FMath::Clamp(D->SeaState, 0.f, 1.f);
	}
	return 0.f;
}

float ASeaStateDirector::WeatherNum(const TCHAR* Name, float Default) const
{
	const AActor* Wx = Weather.Get();
	const FNumericProperty* P = Wx ? CastField<FNumericProperty>(Wx->GetClass()->FindPropertyByName(Name)) : nullptr;
	return P ? float(P->GetFloatingPointPropertyValue(P->ContainerPtrToValuePtr<void>(Wx))) : Default;
}

void ASeaStateDirector::UpdateSky(float DeltaSeconds)
{
	UWorld* W = GetWorld();
	if (!bSkyInit)
	{
		bSkyInit = true;
		for (TActorIterator<ADirectionalLight> It(W); It; ++It)
		{
			UDirectionalLightComponent* L = Cast<UDirectionalLightComponent>(It->GetLightComponent());
			if (L && L->IsUsedAsAtmosphereSunLight() && L->GetAtmosphereSunLightIndex() == 0)
			{
				Sun = L;
				break;
			}
		}
		for (TActorIterator<AActor> It(W); It; ++It)
		{
			if (USkyAtmosphereComponent* A = It->FindComponentByClass<USkyAtmosphereComponent>())
			{
				Atmosphere = A;
				BaseMie = A->MieScatteringScale;
				BaseRayleigh = A->RayleighScatteringScale;
			}
		}
		for (TActorIterator<APostProcessVolume> It(W); It; ++It)
		{
			if (It->bUnbound && It->Settings.bOverride_AutoExposureMinBrightness)
			{
				ExposurePPV = *It;
				DayMinEV = It->Settings.AutoExposureMinBrightness;
				DayBias = It->Settings.bOverride_AutoExposureBias ? It->Settings.AutoExposureBias : 0.f;
				It->Settings.bOverride_AutoExposureBias = true;
				break;
			}
		}
		// moon: a second atmosphere light (index 1), so the atmosphere draws its disk and a faint moonlit sky
		FActorSpawnParameters SP;
		SP.ObjectFlags |= RF_Transient;
		Moon = W->SpawnActor<ADirectionalLight>(FVector::ZeroVector, FRotator(-MoonElevationDeg, 0.f, 0.f), SP);
		if (Moon)
		{
			UDirectionalLightComponent* ML = Cast<UDirectionalLightComponent>(Moon->GetLightComponent());
			ML->SetMobility(EComponentMobility::Movable);
			ML->SetAtmosphereSunLight(true);
			ML->SetAtmosphereSunLightIndex(1);
			ML->SetIntensity(0.f);
			ML->SetLightColor(FLinearColor(0.72f, 0.8f, 1.f));
			ML->SetCastShadows(true);
			ML->SetDynamicShadowDistanceMovableLight(20000.f);
			// the sun stays the main light for forward-shaded translucency (else the engine warns every frame)
			ML->SetForwardShadingPriority(0);
			if (UDirectionalLightComponent* S = Sun.Get())
			{
				S->SetForwardShadingPriority(1);
			}
			ML->LightSourceAngle = 0.52f;
			ML->MarkRenderStateDirty();
		}
		// stars: a 50 km sphere around the camera with an additive star material
		UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
		UMaterialInterface* StarMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/CruiseShip/Sky/M_NightStars.M_NightStars"));
		if (Sphere && StarMat)
		{
			StarDome = NewObject<UStaticMeshComponent>(this, TEXT("StarDome"));
			StarDome->SetStaticMesh(Sphere);
			StarDome->SetAbsolute(true, true, true);
			StarDome->SetWorldScale3D(FVector(100000.f));
			StarDome->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			StarDome->SetCastShadow(false);
			StarDome->bVisibleInRealTimeSkyCaptures = false;
			StarDome->bVisibleInReflectionCaptures = false;
			StarDome->SetTranslucentSortPriority(-100);
			StarMID = UMaterialInstanceDynamic::Create(StarMat, this);
			StarDome->SetMaterial(0, StarMID);
			StarDome->RegisterComponent();
		}
	}

	// ---- how dark and how overcast
	const float CloudCov = WeatherNum(TEXT("CCloud"), -0.4f);         // clear -0.4 .. storm 1.0
	const float FogD = WeatherNum(TEXT("CFog"), 0.005f);              // clear 0.005 .. fog 0.4
	const float RainNow = FMath::Clamp(WeatherNum(TEXT("CRain"), 0.f), 0.f, 1.f);
	Overcast = FMath::Clamp((CloudCov + 0.4f) / 1.4f, 0.f, 1.f);
	const float Foggy = FMath::Clamp((FogD - 0.01f) / 0.1f, 0.f, 1.f);
	float SunElev = 30.f, SunYaw = 0.f;
	if (const UDirectionalLightComponent* S = Sun.Get())
	{
		const FVector ToSun = -S->GetForwardVector();
		SunElev = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(ToSun.Z, -1.0, 1.0)));
		SunYaw = S->GetComponentRotation().Yaw;
	}
	Night = Smooth01(-2.f, 10.f, -SunElev);   // 0 with the sun 2 deg up, 1 at 10 deg below the horizon

	// ---- moon (opposite the sun) and stars
	if (Moon)
	{
		UDirectionalLightComponent* ML = Cast<UDirectionalLightComponent>(Moon->GetLightComponent());
		Moon->SetActorRotation(FRotator(-MoonElevationDeg, SunYaw + 180.f, 0.f));
		ML->SetIntensity(MoonLux * Night * (1.f - 0.6f * Overcast) * (1.f - 0.6f * Foggy));
		ML->SetVisibility(Night > 0.01f);
	}
	if (StarDome)
	{
		if (APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
		{
			StarDome->SetWorldLocation(Cam->GetCameraLocation());
		}
		const float Clear = (1.f - FMath::Clamp(Overcast * 1.3f, 0.f, 1.f)) * (1.f - Foggy);
		StarMID->SetScalarParameterValue(TEXT("Night"), Night * Clear);
		StarMID->SetScalarParameterValue(TEXT("StarBrightness"), StarBrightness);
		StarDome->SetVisibility(Night * Clear > 0.01f);
	}

	// ---- lightning inside the storm clouds (the weather manager flashes the sun and sky light itself)
	{
		if (!CloudComp.IsValid())
		{
			for (TActorIterator<AActor> It(W); It; ++It)
			{
				if (UVolumetricCloudComponent* C = It->FindComponentByClass<UVolumetricCloudComponent>())
				{
					CloudComp = C;
					break;
				}
			}
		}
		// follow the weather manager's own flash (Flash: 1 at a strike, decays at 4/s) so the cloud glow and the light flash match
		const float BpFlash = FMath::Clamp(WeatherNum(TEXT("Flash"), 0.f), 0.f, 1.f);
		static FRandomStream LRng(907);
		if (BpFlash > LastBpFlash + 0.5f)
		{
			StrikeAge = 0.f;
			// somewhere 3..14 km from the camera, inside the cloud layer
			FVector Eye = GetActorLocation();
			if (APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
			{
				Eye = Cam->GetCameraLocation();
			}
			const float A = LRng.FRandRange(0.f, 2.f * PI), R = LRng.FRandRange(3.f, 14.f);
			StrikePosKm = FVector(Eye.X / 100000.0 + FMath::Cos(A) * R, Eye.Y / 100000.0 + FMath::Sin(A) * R, LRng.FRandRange(2.f, 6.f));
		}
		LastBpFlash = BpFlash;
		StrikeAge += DeltaSeconds;

		// a strike flickers: three pulses over ~0.7 s
		auto Pulse = [](float T, float At, float Len) { const float X = (T - At) / Len; return X > 0.f && X < 1.f ? FMath::Sin(X * PI) : 0.f; };
		LightningFlash = FMath::Max3(Pulse(StrikeAge, 0.f, 0.12f), 0.6f * Pulse(StrikeAge, 0.2f, 0.1f), 0.9f * Pulse(StrikeAge, 0.42f, 0.25f));
		const float SunTwilightFade = (bFadeSunBelowHorizon && SunElev < 0.f)
			? (1.f - Smooth01(0.f, FMath::Max(TwilightEndDeg, 1.f), -SunElev))
			: 1.f;
		// the weather manager adds Flash^2 x FlashLux to the sun and Flash^2 x 2 to the sky light. With the eye adapted to a
		// dark night that whites out the whole screen; redo it after the Blueprint (this ticks later) with less at night.
		if (BpFlash > 0.f && WeatherNum(TEXT("CLight"), 0.f) > 0.5f)
		{
			const float Fl = BpFlash * BpFlash, Damp = FMath::Lerp(1.f, 0.12f, Night);
			if (UDirectionalLightComponent* S = Sun.Get())
			{
				S->SetIntensity(WeatherNum(TEXT("CSun"), S->Intensity) * SunTwilightFade + Fl * WeatherNum(TEXT("FlashLux"), 0.f) * Damp);
			}
			for (TActorIterator<ASkyLight> It(W); It; ++It)
			{
				It->GetLightComponent()->SetIntensity(WeatherNum(TEXT("CSky"), 1.f) + Fl * 2.f * Damp);
				break;
			}
		}
		else if (SunTwilightFade < 1.f && Weather.IsValid())
		{
			if (UDirectionalLightComponent* S = Sun.Get())
			{
				S->SetIntensity(WeatherNum(TEXT("CSun"), S->Intensity) * SunTwilightFade);
			}
		}
		if (UVolumetricCloudComponent* C = CloudComp.Get())
		{
			if (UMaterialInstanceDynamic* CM = Cast<UMaterialInstanceDynamic>(C->GetMaterial()))
			{
				CM->SetScalarParameterValue(TEXT("LightningFlash"), LightningFlash);
				const FVector Org = UVoyageSubsystem::Get(this) ? UVoyageSubsystem::Get(this)->CloudOriginKm : FVector::ZeroVector;
				CM->SetVectorParameterValue(TEXT("LightningPos"), FLinearColor(StrikePosKm.X + Org.X, StrikePosKm.Y + Org.Y, StrikePosKm.Z, 0.f));
				CM->SetVectorParameterValue(TEXT("CloudOriginKm"), FLinearColor(Org.X, Org.Y, 0.f, 0.f));
			}
		}
	}

	// ---- exposure: let the eye adapt down in daytime storms and at night
	if (APostProcessVolume* V = ExposurePPV.Get())
	{
		const float WetDay = FMath::Clamp(FMath::Max(Overcast * 0.75f + RainNow * 0.45f, Foggy * 0.65f), 0.f, 1.f);
		const float EffectiveDayMinEV = FMath::Lerp(DayMinEV, FMath::Min(DayMinEV, StormDayMinEV), WetDay);
		const float EffectiveDayBias = DayBias + StormDayExposureBias * WetDay;
		V->Settings.AutoExposureMinBrightness = FMath::Lerp(EffectiveDayMinEV, NightMinEV, Night);
		// the eye adapts, but a night should still read as night: keep it darker than mid-grey
		V->Settings.AutoExposureBias = FMath::Lerp(EffectiveDayBias, DayBias + NightExposureBias, Night);
	}

	// ---- atmosphere: overcast and fog scatter more (grey, hazy) and leave less blue
	if (USkyAtmosphereComponent* A = Atmosphere.Get())
	{
		const float Haze = FMath::Max(Overcast * 0.7f, Foggy);
		A->SetMieScatteringScale(BaseMie * (1.f + OvercastMie * Haze));
		A->SetRayleighScatteringScale(BaseRayleigh * (1.f - OvercastRayleighCut * Overcast));
	}

	// ---- volumetric fog in wet weather
	if (UExponentialHeightFogComponent* F = Fog.Get())
	{
		// the weather manager's fog colour is a fixed luminance; at night (eye adapted to the dark) it would glow, so dim it
		if (const AActor* Wx = Weather.Get())
		{
			if (const FStructProperty* CP = CastField<FStructProperty>(Wx->GetClass()->FindPropertyByName(TEXT("CFogCol"))))
			{
				if (CP->Struct == TBaseStructure<FLinearColor>::Get())
				{
					const FLinearColor C = *CP->ContainerPtrToValuePtr<FLinearColor>(Wx);
					F->SetFogInscatteringColor(C * FMath::Lerp(1.f, 0.03f, Night));
				}
			}
		}
		const float Wet = FMath::Max3(RainNow, Foggy, Smooth01(0.6f, 0.9f, Overcast));
		const bool bOn = bWetVolumetricFog && Wet > 0.05f;
		if (F->bEnableVolumetricFog != bOn)
		{
			F->SetVolumetricFog(bOn);
		}
		if (bOn)
		{
			F->SetVolumetricFogScatteringDistribution(0.6f);
			F->SetVolumetricFogExtinctionScale(FMath::Lerp(1.f, 2.5f, Wet));
		}
	}
}

void ASeaStateDirector::UpdateWakeTrail(float DeltaSeconds, UMaterialInstanceDynamic* WaterMID, const FVector& ShipPos, const FVector& ShipDir)
{
	if (!WakeUpdateMID)
	{
		WakeRT0 = LoadObject<UTextureRenderTarget2D>(nullptr, TEXT("/Game/CruiseShip/Ocean/RT_WakeA.RT_WakeA"));
		WakeRT1 = LoadObject<UTextureRenderTarget2D>(nullptr, TEXT("/Game/CruiseShip/Ocean/RT_WakeB.RT_WakeB"));
		UMaterialInterface* Update = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/CruiseShip/Ocean/M_WakeUpdate.M_WakeUpdate"));
		if (!WakeRT0 || !WakeRT1 || !Update)
		{
			bWakeTrail = false;   // assets missing (p23_wake_rt.py not run): keep the analytic wake only
			return;
		}
		WakeUpdateMID = UMaterialInstanceDynamic::Create(Update, this);
	}
	const float Size = FMath::Max(WakeMapSizeCm, 10000.f);
	const float Texel = Size / FMath::Max(WakeRT0->SizeX, 1);
	const FVector2D Dir2(ShipDir.X, ShipDir.Y);
	const FVector2D Stern = FVector2D(ShipPos.X, ShipPos.Y) - Dir2.GetSafeNormal() * HullHalfLengthCm;
	// the map follows the stern in whole texels, so the old foam is moved exactly and does not blur when shifted
	const FVector2D NewCenter(FMath::GridSnap(Stern.X, Texel), FMath::GridSnap(Stern.Y, Texel));
	if (!bWakeInit || FVector2D::Distance(NewCenter, WakeCenter) > Size * 0.25f)
	{
		// first frame, or the ship was moved (a new voyage, a reset): start with clean water
		UKismetRenderingLibrary::ClearRenderTarget2D(this, WakeRT0, FLinearColor::Black);
		UKismetRenderingLibrary::ClearRenderTarget2D(this, WakeRT1, FLinearColor::Black);
		WakeCenter = NewCenter;
		WakeLastStern = Stern;
		bWakeInit = true;
	}
	auto ToUV = [&](const FVector2D& P) { return (P - NewCenter) / Size + FVector2D(0.5, 0.5); };
	const FVector2D Shift = (NewCenter - WakeCenter) / Size;
	const FVector2D A = ToUV(Stern), B = ToUV(WakeLastStern);
	UTextureRenderTarget2D* Front = bWakeFront0 ? WakeRT0 : WakeRT1;
	UTextureRenderTarget2D* Back = bWakeFront0 ? WakeRT1 : WakeRT0;
	const float Steps60 = FMath::Clamp(DeltaSeconds * 60.f, 0.f, 4.f);
	WakeUpdateMID->SetTextureParameterValue(TEXT("Prev"), Front);
	WakeUpdateMID->SetVectorParameterValue(TEXT("Shift"), FLinearColor(Shift.X, Shift.Y, 0.f, 0.f));
	WakeUpdateMID->SetVectorParameterValue(TEXT("Segment"), FLinearColor(A.X, A.Y, B.X, B.Y));
	WakeUpdateMID->SetScalarParameterValue(TEXT("Decay"), FMath::Exp(-DeltaSeconds / FMath::Max(WakeLifeS, 1.f)));
	WakeUpdateMID->SetScalarParameterValue(TEXT("Blur"), 1.f - FMath::Pow(1.f - FMath::Clamp(WakeTrailSpread, 0.f, 0.9f), Steps60));
	WakeUpdateMID->SetScalarParameterValue(TEXT("Radius"), WakeTrailRadiusCm / Size);
	WakeUpdateMID->SetScalarParameterValue(TEXT("Strength"), WakeStrength);
	UKismetRenderingLibrary::DrawMaterialToRenderTarget(this, Back, WakeUpdateMID);
	// extra foam (AddFoam): one more ping-pong pass per stamp, without decay, blur or shift
	UTextureRenderTarget2D* Cur = Back;
	for (const FFoamStamp& F : FoamQueue)
	{
		UTextureRenderTarget2D* Dst = Cur == WakeRT0 ? WakeRT1 : WakeRT0;
		const FVector2D FA = ToUV(F.A), FB = ToUV(F.B);
		WakeUpdateMID->SetTextureParameterValue(TEXT("Prev"), Cur);
		WakeUpdateMID->SetVectorParameterValue(TEXT("Shift"), FLinearColor(0.f, 0.f, 0.f, 0.f));
		WakeUpdateMID->SetVectorParameterValue(TEXT("Segment"), FLinearColor(FA.X, FA.Y, FB.X, FB.Y));
		WakeUpdateMID->SetScalarParameterValue(TEXT("Decay"), 1.f);
		WakeUpdateMID->SetScalarParameterValue(TEXT("Blur"), 0.f);
		WakeUpdateMID->SetScalarParameterValue(TEXT("Radius"), F.RadiusCm / Size);
		WakeUpdateMID->SetScalarParameterValue(TEXT("Strength"), FMath::Clamp(F.Strength, 0.f, 1.f));
		UKismetRenderingLibrary::DrawMaterialToRenderTarget(this, Dst, WakeUpdateMID);
		Cur = Dst;
	}
	FoamQueue.Reset();
	Back = Cur;
	bWakeFront0 = Cur == WakeRT0;
	WakeCenter = NewCenter;
	WakeLastStern = Stern;
	WaterMID->SetTextureParameterValue(TEXT("Wake Map"), Back);
	WaterMID->SetVectorParameterValue(TEXT("Wake Map Origin"), FLinearColor(NewCenter.X, NewCenter.Y, Size, 0.f));
}

void ASeaStateDirector::UpdateSpray(float DeltaSeconds, const FVector2D& Toward)
{
	if (SprayComps.Num() == 0)
	{
		return;
	}
	FVector Eye = GetActorLocation();
	if (APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		Eye = Cam->GetCameraLocation();
	}
	const FVector Dir(Toward.X, Toward.Y, 0.f);
	// patches drift downwind with the gusts and are reborn upwind, so the spray keeps sweeping past the camera
	const float Drift = WindKn * 51.44f * 0.5f * DeltaSeconds;
	// fountain "up" tilted downwind: the spray is torn off the crest and carried along the wind
	const FRotator Rot = FRotationMatrix::MakeFromZ((Dir * 1.4f + FVector::UpVector).GetSafeNormal()).Rotator();
	static FRandomStream Rng(77);
	for (int32 i = 0; i < SprayComps.Num(); ++i)
	{
		FVector& O = SprayOffsets[i];
		O += Dir * Drift;
		const UOceanFFTSubsystem* Fft = UOceanFFTSubsystem::Get(this);
		const bool bFft = Fft && Fft->IsActive();
		if (FVector::DotProduct(O, Dir) > SprayRadiusCm)
		{
			// reborn upwind; with the FFT ocean, on the most breaking crest of a few candidates (where the foam is)
			const FVector Side(-Dir.Y, Dir.X, 0.f);
			float Best = -1e9f;
			for (int32 k = 0; k < (bFft ? 6 : 1); ++k)
			{
				const FVector Cand = -Dir * SprayRadiusCm * Rng.FRandRange(0.6f, 1.f) + Side * Rng.FRandRange(-SprayRadiusCm, SprayRadiusCm);
				const float Fold = bFft ? Fft->Folding(Eye + Cand) : 0.f;
				if (Fold > Best)
				{
					Best = Fold;
					O = Cand;
				}
			}
		}
		FVector P = Eye + O;
		P.Z = WaterHeight(P);
		UNiagaraComponent* C = SprayComps[i];
		C->SetWorldLocationAndRotation(P, Rot);
		// stronger on a breaking crest (FFT folding) or, without the FFT ocean, on water above mean level
		const float Crest = bFft ? FMath::Clamp(Fft->Folding(P) * 3.f + 0.35f, 0.f, 1.f)
			: FMath::Clamp((P.Z - (Water.IsValid() ? Water->GetComponentLocation().Z : 0.0)) / 150.f + 0.4f, 0.f, 1.f);
		C->SetVariableFloat(TEXT("Intensity"), Spray * Crest);
	}
}

void ASeaStateDirector::AddFoam(const UObject* WorldContext, const FVector& A, const FVector& B, float RadiusCm, float Strength)
{
	UWorld* W = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!W || Strength <= 0.f || RadiusCm <= 0.f)
	{
		return;
	}
	ASeaStateDirector* D = FindDirectorCached(W);
	if (D && D->FoamQueue.Num() < 48)   // the queue is drawn (and emptied) by the next wake update
	{
		D->FoamQueue.Add({ FVector2D(A.X, A.Y), FVector2D(B.X, B.Y), RadiusCm, Strength });
	}
}
