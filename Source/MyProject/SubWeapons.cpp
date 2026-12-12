#include "SubWeapons.h"
#include "SubEscort.h"
#include "SubmarineMath.h"
#include "SubmarinePawn.h"
#include "AIShipActor.h"
#include "SeaStateDirector.h"
#include "Components/PointLightComponent.h"
#include "OceanFFTSubsystem.h"
#include "VoyageTrafficSubsystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"
#include "Components/AudioComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "UObject/StrongObjectPtr.h"
#include "WaterBodyActor.h"
#include "WaterBodyComponent.h"
#include "WaterBodyTypes.h"

namespace
{
	UStaticMesh* WeaponMesh(const TCHAR* Name)
	{
		static TMap<FName, TWeakObjectPtr<UStaticMesh>> Cache;
		const FName Key(Name);
		if (TWeakObjectPtr<UStaticMesh>* Found = Cache.Find(Key); Found && Found->IsValid())
		{
			return Found->Get();
		}
		UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/CruiseShip/Meshes/Submarine/%s.%s"), Name, Name));
		if (M) { Cache.Add(Key, M); }
		return M;
	}

	UNiagaraSystem* CachedSubFx(const TCHAR* Name)
	{
		static TMap<FName, TWeakObjectPtr<UNiagaraSystem>> Cache;
		const FName Key(Name);
		if (TWeakObjectPtr<UNiagaraSystem>* Found = Cache.Find(Key); Found && Found->IsValid())
		{
			return Found->Get();
		}
		UNiagaraSystem* Sys = LoadObject<UNiagaraSystem>(nullptr, *FString::Printf(TEXT("/Game/CruiseShip/FX/%s.%s"), Name, Name));
		if (Sys) { Cache.Add(Key, Sys); }
		return Sys;
	}

	USoundBase* CachedSubSound(const TCHAR* Name)
	{
		static TMap<FName, TWeakObjectPtr<USoundBase>> Cache;
		const FName Key(Name);
		if (TWeakObjectPtr<USoundBase>* Found = Cache.Find(Key); Found && Found->IsValid())
		{
			return Found->Get();
		}
		USoundBase* S = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/CruiseShip/Audio/Sub/%s.%s"), Name, Name));
		if (S) { Cache.Add(Key, S); }
		return S;
	}

	TWeakObjectPtr<UWaterBodyComponent> GWater;
	TWeakObjectPtr<UWorld> GWaterWorld;

	constexpr float KnCms = 51.4444f;           // 1 kn in cm/s
	constexpr float TorpedoKn = 50.f;           // typical heavyweight top speed (50-55 kn)
	constexpr float TorpedoRangeCm = 2000000.f; // 20 km in the game (the real ones reach ~50 km at low speed)
	constexpr float TorpedoDepthCm = 800.f;
	constexpr float TorpedoTurnDegS = 6.f;
	constexpr float MissileCruiseCms = 24000.f; // 240 m/s, high subsonic
	constexpr float MissileSkimCm = 1500.f;
	constexpr float MineDepthCm = 1500.f;
	constexpr float MineArmS = 20.f;
	constexpr float MineReachCm = 8000.f;
	constexpr float DecoyLifeS = 60.f;
	constexpr float TorpedoClimbDeg = 12.f;     // steepest climb / dive of a running torpedo

	/** Move Z toward Want smoothly (Interp, 1/s) but never faster than MaxCms (cm/s): a weapon launched deep climbs to
	 *  its running depth on a slope instead of jumping up. */
	float ApproachZ(float Z, float Want, float Dt, float Interp, float MaxCms)
	{
		const float Step = FMath::FInterpTo(Z, Want, Dt, Interp) - Z;
		return Z + FMath::Clamp(Step, -MaxCms * Dt, MaxCms * Dt);
	}
}

// ---------------------------------------------------------------------------------------------- helpers

float SubWeapons::WaterZAt(const UObject* Ctx, const FVector& P)
{
	UWorld* World = Ctx ? Ctx->GetWorld() : nullptr;
	if (World && (GWaterWorld.Get() != World || !GWater.IsValid()))
	{
		GWaterWorld = World;
		GWater = nullptr;
		for (TActorIterator<AWaterBody> It(World); It; ++It)
		{
			if (UWaterBodyComponent* C = It->GetWaterBodyComponent())
			{
				GWater = C;
				if (It->GetWaterBodyType() == EWaterBodyType::Ocean)
				{
					break;
				}
			}
		}
	}
	if (const UOceanFFTSubsystem* Fft = UOceanFFTSubsystem::Get(Ctx))
	{
		if (Fft->IsActive())
		{
			return Fft->SurfaceZ(P, 20000.f);
		}
	}
	return GWater.IsValid() ? float(GWater->GetComponentLocation().Z) : 0.f;
}

namespace
{
	USoundAttenuation* SubAttenuation(float RangeCm)
	{
		// one attenuation per range (tube noises carry a few hundred metres, explosions kilometres), spatialised
		static TMap<int32, TStrongObjectPtr<USoundAttenuation>> Cache;
		const int32 Key = FMath::RoundToInt(RangeCm / 100.f);
		if (TStrongObjectPtr<USoundAttenuation>* Found = Cache.Find(Key))
		{
			return Found->Get();
		}
		USoundAttenuation* A = NewObject<USoundAttenuation>(GetTransientPackage());
		FSoundAttenuationSettings& S = A->Attenuation;
		S.bAttenuate = true;
		S.bSpatialize = true;
		S.AttenuationShape = EAttenuationShape::Sphere;
		S.AttenuationShapeExtents = FVector(RangeCm * 0.07f, 0.f, 0.f);
		S.FalloffDistance = RangeCm * 0.93f;
		S.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
		S.bAttenuateWithLPF = true;   // far sounds lose their top
		S.LPFRadiusMin = RangeCm * 0.13f;
		S.LPFRadiusMax = RangeCm * 0.9f;
		S.LPFFrequencyAtMin = 20000.f;
		S.LPFFrequencyAtMax = 1500.f;
		Cache.Add(Key, TStrongObjectPtr<USoundAttenuation>(A));
		return A;
	}
}

void SubWeapons::MuffleSound(UAudioComponent* Audio, float Volume)
{
	if (!Audio)
	{
		return;
	}
	const UWorld* World = Audio->GetWorld();
	const APlayerCameraManager* Cam = World ? UGameplayStatics::GetPlayerCameraManager(World, 0) : nullptr;
	const FVector Src = Audio->GetComponentLocation();
	bool bCross = false;
	if (Cam)
	{
		const FVector Ear = Cam->GetCameraLocation();
		const bool bSrcUnder = Src.Z < SubWeapons::WaterZAt(Audio, Src) - 50.f;
		const bool bEarUnder = Ear.Z < SubWeapons::WaterZAt(Audio, Ear);
		bCross = bSrcUnder != bEarUnder;
	}
	// sound hardly crosses the sea surface: through it you hear a dull thud, not the hiss
	Audio->SetLowPassFilterEnabled(bCross);
	Audio->SetLowPassFilterFrequency(bCross ? 500.f : 20000.f);
	Audio->SetVolumeMultiplier(Volume * (bCross ? 0.45f : 1.f));
}

UAudioComponent* SubWeapons::PlaySound(UObject* Ctx, const TCHAR* Name, const FVector& At, float Volume, USceneComponent* AttachTo, float RangeCm, bool bInBoat)
{
	UWorld* World = Ctx ? Ctx->GetWorld() : nullptr;
	if (!World || World->GetNetMode() == NM_DedicatedServer)
	{
		return nullptr;
	}
	USoundBase* Sound = CachedSubSound(Name);
	if (!Sound)
	{
		UE_LOG(LogTemp, Warning, TEXT("SubSound: missing %s"), Name);
		return nullptr;
	}
	UAudioComponent* A = AttachTo
		? UGameplayStatics::SpawnSoundAttached(Sound, AttachTo, NAME_None, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, false, Volume, 1.f, 0.f, SubAttenuation(RangeCm), nullptr, true)
		: UGameplayStatics::SpawnSoundAtLocation(World, Sound, At, FRotator::ZeroRotator, Volume, 1.f, 0.f, SubAttenuation(RangeCm), nullptr, true);
	if (!bInBoat)
	{
		MuffleSound(A, Volume);
	}
	UE_LOG(LogTemp, Log, TEXT("SubSound: %s%s"), Name, A ? TEXT("") : TEXT(" (not played)"));
	return A;
}

void SubWeapons::PlaySoundFar(UObject* Ctx, const TCHAR* Name, const FVector& At, float Volume, float RangeCm, float ExtraDelayS)
{
	UWorld* World = Ctx ? Ctx->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}
	float Delay = ExtraDelayS;
	if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(World, 0))
	{
		const FVector Ear = Cam->GetCameraLocation();
		const bool bBothUnder = Ear.Z < WaterZAt(World, Ear) && At.Z < WaterZAt(World, At) - 50.f;
		Delay += FMath::Min(FVector::Dist(Ear, At) / (bBothUnder ? 150000.f : 34300.f), 20.f);
	}
	if (Delay < 0.03f)
	{
		PlaySound(World, Name, At, Volume, nullptr, RangeCm);
		return;
	}
	const FString N(Name);
	TWeakObjectPtr<UWorld> WeakWorld(World);
	FTimerHandle H;
	World->GetTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([WeakWorld, N, At, Volume, RangeCm]()
	{
		if (UWorld* W = WeakWorld.Get())
		{
			PlaySound(W, *N, At, Volume, nullptr, RangeCm);
		}
	}), Delay, false);
	UE_LOG(LogTemp, Log, TEXT("SubSound: %s in %.1f s"), Name, Delay);
}

void SubWeapons::GatherTargets(const UWorld* World, TArray<AActor*>& Out)
{
	Out.Reset();
	if (!World)
	{
		return;
	}
	for (TActorIterator<ASubTargetActor> It(const_cast<UWorld*>(World)); It; ++It)
	{
		if (!It->IsSinking() && !It->IsHidden())   // the harbour's practice targets are hidden on the open sea
		{
			Out.Add(*It);
		}
	}
	for (TActorIterator<AAIShipActor> It(const_cast<UWorld*>(World)); It; ++It)
	{
		if (It->IsTracked())   // sonar hears ships the lookout cannot see (fog, night)
		{
			Out.Add(*It);
		}
	}
	for (TActorIterator<ASubEscortActor> It(const_cast<UWorld*>(World)); It; ++It)
	{
		if (!It->IsSinking() && !It->IsHidden())
		{
			Out.Add(*It);
		}
	}
}

USoundBase* SubWeapons::FindSound(const TCHAR* Name)
{
	return CachedSubSound(Name);
}

FString SubWeapons::TargetName(const AActor* Target)
{
	if (const ASubTargetActor* T = Cast<ASubTargetActor>(Target))
	{
		return T->Label;
	}
	if (const ASubEscortActor* E = Cast<ASubEscortActor>(Target))
	{
		return E->Label;
	}
	if (const AAIShipActor* S = Cast<AAIShipActor>(Target))
	{
		switch (S->GetShipClass())
		{
		case VoyageTrafficMath::EShipClass::Container: return TEXT("コンテナ船");
		case VoyageTrafficMath::EShipClass::Tanker: return TEXT("タンカー");
		default: return TEXT("客船");
		}
	}
	return TEXT("目標");
}

UNiagaraComponent* SubWeapons::SpawnFx(UWorld* World, const TCHAR* Name, const FVector& At, float Scale, float Intensity, float Plunge, float StopAfterS)
{
	if (!World)
	{
		return nullptr;
	}
	UNiagaraSystem* Sys = CachedSubFx(Name);
	if (!Sys)
	{
		Sys = CachedSubFx(TEXT("NS_BowSpray"));   // look assets not made yet
	}
	if (!Sys)
	{
		return nullptr;
	}
	UNiagaraComponent* C = UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, Sys, At, FRotator::ZeroRotator, FVector(Scale), true);
	if (!C)
	{
		return nullptr;
	}
	C->SetVariableFloat(TEXT("Intensity"), Intensity);
	C->SetVariableFloat(TEXT("Plunge"), Plunge);
	if (StopAfterS > 0.f)
	{
		TWeakObjectPtr<UNiagaraComponent> Weak(C);
		FTimerHandle H;
		World->GetTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([Weak]() { if (Weak.IsValid()) { Weak->Deactivate(); } }), StopAfterS, false);
	}
	return C;
}

void SubWeapons::SpawnFlash(UWorld* World, const FVector& At, const FLinearColor& Color, float PeakCandela, float RadiusCm, float DecayS)
{
	if (!World)
	{
		return;
	}
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ASubFlashActor* F = World->SpawnActor<ASubFlashActor>(ASubFlashActor::StaticClass(), At, FRotator::ZeroRotator, SP))
	{
		F->Setup(Color, PeakCandela, RadiusCm, DecayS, false, 0.f);
	}
}

void SubWeapons::SpawnWaterColumn(UWorld* World, const FVector& AtSurface, float Scale)
{
	if (!World)
	{
		return;
	}
	// the gas bubble breaks the surface as a white dome, throws up a column (60-100 m) that falls back as spray,
	// and a ring of mist (base surge) rolls outward; the rates of the emitters scale with Intensity / Plunge
	SpawnFx(World, TEXT("NS_SubWaterColumn"), AtSurface, 1.f, Scale, Scale, 1.4f);   // lifted over ~1.4 s: one continuous column
	// the slick: patchy white water where the column came down, spreading and fading with the wake map
	FoamPatch(World, AtSurface, 1500.f * Scale, 0.5f, 8);
	TWeakObjectPtr<UWorld> W(World);
	auto Later = [W, AtSurface](float Delay, float Radius, float Strength, int32 Count)
	{
		if (!W.IsValid())
		{
			return;
		}
		FTimerHandle H;
		W->GetTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([W, AtSurface, Radius, Strength, Count]()
		{
			if (W.IsValid())
			{
				FoamPatch(W.Get(), AtSurface, Radius, Strength, Count);
			}
		}), Delay, false);
	};
	Later(2.0f, 3000.f * Scale, 0.4f, 12);
	Later(4.5f, 4500.f * Scale, 0.3f, 14);
	Later(8.0f, 5500.f * Scale, 0.2f, 14);
}

void SubWeapons::FoamPatch(UWorld* World, const FVector& Center, float RadiusCm, float Strength, int32 Count)
{
	// short random strokes inside the circle: a ragged slick instead of a uniform disc
	for (int32 i = 0; i < Count; ++i)
	{
		const FVector2D A2 = FMath::RandPointInCircle(RadiusCm);
		const FVector2D D2 = FVector2D(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f)).GetSafeNormal() * FMath::FRandRange(0.2f, 0.6f) * RadiusCm;
		const FVector A = Center + FVector(A2.X, A2.Y, 0.f);
		ASeaStateDirector::AddFoam(World, A, A + FVector(D2.X, D2.Y, 0.f), FMath::FRandRange(0.12f, 0.3f) * RadiusCm,
			Strength * FMath::FRandRange(0.5f, 1.f));
	}
}

void SubWeapons::SpawnFireball(UWorld* World, const FVector& At, float Scale)
{
	if (!World)
	{
		return;
	}
	SpawnFx(World, TEXT("NS_SubFireball"), At, 1.f, Scale, Scale, 0.3f);
	SpawnFlash(World, At + FVector(0.f, 0.f, 400.f), FLinearColor(1.f, 0.55f, 0.22f), 1.2e6f * Scale, 80000.f, 0.6f);
	const float Sea = WaterZAt(World, At);
	if (At.Z - Sea < 1500.f)
	{
		FoamPatch(World, FVector(At.X, At.Y, Sea), 1200.f * Scale, 0.4f, 6);
	}
}

void SubWeapons::ApplyUnderwaterBlast(UWorld* World, const FVector& At, float MaxRadiusM, float MaxDamagePct, const TCHAR* Reason)
{
	if (!World || MaxRadiusM <= 0.f || MaxDamagePct <= 0.f)
	{
		return;
	}
	for (TActorIterator<ASubmarinePawn> It(World); It; ++It)
	{
		ASubmarinePawn* Sub = *It;
		if (!Sub || Sub->IsHidden())
		{
			continue;
		}
		const float DistM = float(FVector::Dist(At, Sub->GetActorLocation())) / 100.f;
		const float Dmg = SubmarineMath::BlastDamagePct(DistM, MaxRadiusM, MaxDamagePct, Sub->DepthM);
		if (Dmg >= 1.f)
		{
			UE_LOG(LogTemp, Log, TEXT("SubHit: underwater blast (%s) at %.0f m -> %.1f%% damage"), Reason, DistM, Dmg);
			Sub->ApplyHullDamage(Dmg, Reason, false, true);
		}
	}
}

void SubWeapons::HitTarget(AActor* Target, const FVector& At, ESubWeapon By)
{
	if (!Target)
	{
		return;
	}
	UWorld* World = Target->GetWorld();
	const bool bUnderKeel = By != ESubWeapon::Missile;
	if (bUnderKeel)
	{
		// the column rises under the ship, at the point of the keel nearest the hit
		FVector Origin, Extent;
		Target->GetActorBounds(!Target->IsA<AAIShipActor>(), Origin, Extent);   // AI ships carry no collision: use the hull mesh
		const FVector Loc = Target->GetActorLocation();
		const FVector Fwd = FRotator(0.f, Target->GetActorRotation().Yaw, 0.f).Vector();
		const float Half = FMath::Max(Extent.X, Extent.Y);
		const float Along = FMath::Clamp(float(FVector::DotProduct(At - Loc, Fwd)), -Half * 0.4f, Half * 0.4f);
		FVector P = Loc + Fwd * Along;
		P.Z = WaterZAt(World, P);
		SpawnWaterColumn(World, P, By == ESubWeapon::Mine ? 1.2f : 1.f);
		PlaySoundFar(World, TEXT("SW_Sub_ExplosionWater"), P + FVector(0.f, 0.f, 100.f), 1.f, 900000.f);
		ApplyUnderwaterBlast(World, P, 160.f, By == ESubWeapon::Mine ? 35.f : 30.f,
			By == ESubWeapon::Mine ? TEXT("至近機雷爆発") : TEXT("至近魚雷爆発"));
	}
	else
	{
		SpawnFireball(World, At, 1.f);
		PlaySoundFar(World, TEXT("SW_Sub_ExplosionAir"), At, 1.f, 1000000.f);
	}
	ASubTargetActor* Victim = Cast<ASubTargetActor>(Target);
	if (ASubEscortActor* E = Cast<ASubEscortActor>(Target))
	{
		E->SinkBy(At, By);
		return;
	}
	if (AAIShipActor* S = Cast<AAIShipActor>(Target))
	{
		// leave the traffic simulation now, and leave a sinking copy of the ship behind
		if (UGameInstance* GI = World ? World->GetGameInstance() : nullptr)
		{
			if (UVoyageTrafficSubsystem* Traffic = GI->GetSubsystem<UVoyageTrafficSubsystem>())
			{
				Traffic->SinkShip(S->GetAssignedShipId());
			}
		}
		const UStaticMeshComponent* Look = S->FindComponentByClass<UStaticMeshComponent>();
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Victim = World->SpawnActor<ASubTargetActor>(ASubTargetActor::StaticClass(), S->GetActorTransform(), SP);
		if (Victim)
		{
			Victim->Label = SubWeapons::TargetName(S);
			Victim->MakeWreckOf(Look ? Look->GetStaticMesh() : nullptr, Look ? Look->GetComponentScale() : FVector::OneVector);
		}
		S->Untrack();
		UE_LOG(LogTemp, Log, TEXT("SubHit: AI ship %s sunk by %s at (%.0f, %.0f) m"), *GetNameSafe(S), By == ESubWeapon::Missile ? TEXT("missile") : By == ESubWeapon::Mine ? TEXT("mine") : TEXT("torpedo"), At.X / 100.f, At.Y / 100.f);
	}
	if (Victim)
	{
		if (!bUnderKeel)
		{
			Victim->StartFire(At);
		}
		Victim->Sink(bUnderKeel);
	}
}

// ---------------------------------------------------------------------------------------------- flash / fire light

ASubFlashActor::ASubFlashActor()
{
	PrimaryActorTick.bCanEverTick = true;
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	RootComponent = Light;
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetCastShadows(false);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(0.f);
}

void ASubFlashActor::Setup(const FLinearColor& Color, float PeakCandela, float RadiusCm, float DecayS, bool bInFlicker, float LifeS)
{
	Light->SetLightColor(Color);
	Light->SetAttenuationRadius(RadiusCm);
	Light->SetSourceRadius(FMath::Min(RadiusCm * 0.02f, 800.f));
	Peak = PeakCandela;
	Decay = FMath::Max(DecayS, 0.05f);
	bFlicker = bInFlicker;
	Life = LifeS;
	Age = 0.f;
	Light->SetIntensity(Peak);
}

void ASubFlashActor::FadeOut(float DecayS)
{
	FadeStart = Age;
	Decay = FMath::Max(DecayS, 0.05f);
}

void ASubFlashActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	float K = bFlicker ? 0.7f + 0.2f * FMath::Sin(Age * 23.f) + 0.1f * FMath::Sin(Age * 7.3f + 1.f) : FMath::Exp(-Age / Decay);
	if (FadeStart >= 0.f)
	{
		const float F = 1.f - (Age - FadeStart) / Decay;
		if (F <= 0.f)
		{
			Destroy();
			return;
		}
		K *= F;
	}
	if ((!bFlicker && FadeStart < 0.f && K < 0.01f) || (Life > 0.f && Age > Life))
	{
		Destroy();
		return;
	}
	Light->SetIntensity(Peak * K);
}

// ---------------------------------------------------------------------------------------------- weapon

ASubWeaponActor::ASubWeaponActor()
{
	PrimaryActorTick.bCanEverTick = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetMobility(EComponentMobility::Movable);
}

void ASubWeaponActor::Launch(ESubWeapon InKind, AActor* InTarget, const FVector& Dir)
{
	Kind = InKind;
	Target = InTarget;
	Heading = FVector(Dir.X, Dir.Y, 0.f).GetSafeNormal();
	if (Heading.IsNearlyZero())
	{
		Heading = FVector::ForwardVector;
	}
	const TCHAR* MeshName = TEXT("SM_Sub_Torpedo");
	switch (Kind)
	{
	case ESubWeapon::Missile: MeshName = TEXT("SM_Sub_Missile"); SpeedCms = 3000.f; break;
	case ESubWeapon::Mine: MeshName = TEXT("SM_Sub_Mine"); SpeedCms = 300.f; break;
	case ESubWeapon::Decoy: MeshName = TEXT("SM_Sub_Decoy"); SpeedCms = 400.f; break;
	default: SpeedCms = 600.f; break;   // the torpedo leaves the tube slowly and runs up to speed
	}
	Mesh->SetStaticMesh(WeaponMesh(MeshName));
	SetActorRotation(Kind == ESubWeapon::Missile ? FRotator(90.f, Heading.Rotation().Yaw, 0.f) : Heading.Rotation());
	UWorld* World = GetWorld();
	const FVector P = GetActorLocation();
	const float Sea = SubWeapons::WaterZAt(this, P);
	if (Kind == ESubWeapon::Missile)
	{
		// the gas generator throws the missile out of the cell in a cloud of steam; then the booster lights
		// (cold launch: the booster lights only when the missile is clear of the boat, IgniteBooster)
		SubWeapons::SpawnFx(World, TEXT("NS_SubLaunchSteam"), FVector(P.X, P.Y, Sea + 200.f), 1.f, 1.f, 1.f, 0.9f);
		SubWeapons::PlaySound(this, TEXT("SW_Sub_VlsEject"), P, 1.f, nullptr, 150000.f);
	}
	else if (Kind == ESubWeapon::Torpedo || Kind == ESubWeapon::Mine)
	{
		// the tube's water ram: a boil of bubbles over the bow
		SubWeapons::SpawnFx(World, TEXT("NS_BowSpray"), FVector(P.X, P.Y, Sea), 0.6f, 0.6f, 0.f, 0.4f);
		ASeaStateDirector::AddFoam(this, FVector(P.X, P.Y, Sea), FVector(P.X, P.Y, Sea) + Heading * 300.f, 500.f, 0.7f);
	}
	else if (Kind == ESubWeapon::Decoy)
	{
		// a small charge of air throws the decoy out; then it plays a submarine's noise until it runs down
		SubWeapons::PlaySound(this, TEXT("SW_Sub_DecoyLaunch"), P, 0.9f);
		RunSound = SubWeapons::PlaySound(this, TEXT("SW_Sub_DecoyLoop"), P, 0.6f, Mesh, 150000.f);
	}
	LastFoam = P;
}

void ASubWeaponActor::IgniteBooster()
{
	if (Trail)
	{
		return;
	}
	if (UNiagaraSystem* Sys = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/CruiseShip/FX/NS_SubMissileTrail.NS_SubMissileTrail")))
	{
		Trail = UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Sys, GetActorLocation(), GetActorRotation(), FVector(1.f), true);
	}
	Glow = NewObject<UPointLightComponent>(this, TEXT("BoosterGlow"));
	Glow->SetupAttachment(Mesh);
	Glow->RegisterComponent();
	Glow->SetRelativeLocation(FVector(-450.f, 0.f, 0.f));
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetLightColor(FLinearColor(1.f, 0.6f, 0.3f));
	Glow->SetIntensity(3e5f);
	Glow->SetAttenuationRadius(20000.f);
	Glow->SetCastShadows(false);
	BoostLeft = 4.f;   // real boosters burn ~10 s; shortened to the short ranges of the game
	// the booster lights with a crack, then roars (a loop that follows the missile until burnout)
	SubWeapons::PlaySound(this, TEXT("SW_Sub_MissileIgnite"), GetActorLocation(), 1.f, Mesh, 400000.f);
	BoostSound = SubWeapons::PlaySound(this, TEXT("SW_Sub_MissileBoost"), GetActorLocation(), 0.9f, Mesh, 400000.f);
	UpdateTrail();
}

void ASubWeaponActor::BoosterBurnout()
{
	bBoosterDone = true;
	if (BoostSound)
	{
		BoostSound->FadeOut(0.6f, 0.f);
	}
	// the small turbofan: a whine and a rush, heard only nearby
	BoostSound = SubWeapons::PlaySound(this, TEXT("SW_Sub_MissileCruise"), GetActorLocation(), 0.6f, Mesh, 150000.f);
	if (Trail)
	{
		Trail->Deactivate();   // the smoke already in the sky stays and drifts
		Trail = nullptr;
	}
	if (Glow)
	{
		// turbofan cruise: no flame. A faint warm glow is kept so the missile can still be followed at night.
		Glow->SetIntensity(1.5e4f);
		Glow->SetAttenuationRadius(6000.f);
	}
	// booster separation: a small puff where the spent booster falls away
	SubWeapons::SpawnFx(GetWorld(), TEXT("NS_SubLaunchSteam"), GetActorLocation() - GetActorForwardVector() * 300.f, 0.35f, 0.f, 0.6f, 0.2f);
}

void ASubWeaponActor::UpdateTrail()
{
	if (Trail)
	{
		Trail->SetWorldLocationAndRotation(GetActorLocation() - GetActorForwardVector() * 340.f, GetActorRotation());
	}
}

void ASubWeaponActor::EndPlay(const EEndPlayReason::Type Reason)
{
	// let the smoke trail stay in the air and fade on its own
	if (Trail)
	{
		Trail->Deactivate();
		Trail = nullptr;
	}
	Super::EndPlay(Reason);
}

bool ASubWeaponActor::Touches(const AActor* A, float MarginCm) const
{
	if (!A)
	{
		return false;
	}
	FVector Origin, Extent;
	A->GetActorBounds(!A->IsA<AAIShipActor>(), Origin, Extent);   // AI ships carry no collision: use the hull mesh
	const FVector P = GetActorLocation();
	return FMath::Abs(P.X - Origin.X) < Extent.X + MarginCm && FMath::Abs(P.Y - Origin.Y) < Extent.Y + MarginCm
		&& FMath::Abs(P.Z - Origin.Z) < Extent.Z + MarginCm + 1500.f;
}

void ASubWeaponActor::Detonate(AActor* Victim)
{
	const FVector P = GetActorLocation();
	if (Victim)
	{
		SubWeapons::HitTarget(Victim, P, Kind);
	}
	else if (Kind == ESubWeapon::Missile)
	{
		// into the sea: a smaller fireball and a splash
		const FVector S(P.X, P.Y, SubWeapons::WaterZAt(this, P));
		SubWeapons::SpawnFireball(GetWorld(), S + FVector(0.f, 0.f, 200.f), 0.6f);
		SubWeapons::SpawnFx(GetWorld(), TEXT("NS_BowSpray"), S, 2.f, 6.f, 20.f, 0.5f);
		SubWeapons::PlaySoundFar(GetWorld(), TEXT("SW_Sub_ExplosionAir"), S + FVector(0.f, 0.f, 200.f), 0.6f, 700000.f);
	}
	else
	{
		const FVector S(P.X, P.Y, SubWeapons::WaterZAt(this, P));
		SubWeapons::SpawnWaterColumn(GetWorld(), S, 0.6f);
		SubWeapons::PlaySoundFar(GetWorld(), TEXT("SW_Sub_ExplosionWater"), S + FVector(0.f, 0.f, 100.f), 0.6f, 600000.f);
		SubWeapons::ApplyUnderwaterBlast(GetWorld(), P, 140.f, 25.f, TEXT("至近水中爆発"));
	}
	Destroy();
}

AActor* ASubWeaponActor::ShipNearAim(float ReachCm) const
{
	TArray<AActor*> Targets;
	SubWeapons::GatherTargets(GetWorld(), Targets);
	AActor* Best = nullptr;
	float BestD = ReachCm;
	for (AActor* A : Targets)
	{
		const float D = FVector::Dist2D(A->GetActorLocation(), AimPoint);
		if (D < BestD)
		{
			BestD = D;
			Best = A;
		}
	}
	return Best;
}

void ASubWeaponActor::LaunchEnemyTorpedo(AActor* InSub, const FVector& Dir)
{
	bEnemy = true;
	Launch(ESubWeapon::Torpedo, InSub, Dir);
	SetActorScale3D(FVector(0.75f));
}

void ASubWeaponActor::TickEnemyTorpedo(float Dt)
{
	const float MaxCms = SubmarineMath::EnemyTorpSpeedKn * KnCms;
	SpeedCms = FMath::Min(SpeedCms + 1100.f * Dt, MaxCms);
	const FVector P = GetActorLocation();
	ASubmarinePawn* Sub = Cast<ASubmarinePawn>(Target.Get());

	// check active player decoys: acoustic homing prefers a nearby decoy
	ASubWeaponActor* BestDecoy = nullptr;
	float BestDecoyM = 1e9f;
	for (TActorIterator<ASubWeaponActor> It(GetWorld()); It; ++It)
	{
		if (*It != this && It->Kind == ESubWeapon::Decoy && !It->IsEnemy())
		{
			const float D = float(FVector::Dist(P, It->GetActorLocation())) / 100.f;
			if (D < BestDecoyM)
			{
				BestDecoyM = D;
				BestDecoy = *It;
			}
		}
	}

	const float DistSubM = Sub ? float(FVector::Dist(P, Sub->GetActorLocation())) / 100.f : 1e9f;
	const float SubKn = Sub ? FMath::Abs(Sub->SpeedKn()) : 0.f;
	const bool bChasingDecoy = BestDecoy && SubmarineMath::EnemyTorpPrefersDecoy(DistSubM, BestDecoyM, SubKn);
	const FVector Goal = bChasingDecoy ? BestDecoy->GetActorLocation() : (Sub ? Sub->GetActorLocation() : P + Heading * 10000.f);

	// deep water (> 350 m) degrades lightweight torpedo turning, giving the player a chance to evade
	const float TurnRate = (Sub && Sub->DepthM > 350.f && !bChasingDecoy) ? (TorpedoTurnDegS * 0.45f) : (TorpedoTurnDegS * 1.1f);
	if (Run > 8000.f)
	{
		const FVector To = FVector(Goal - P).GetSafeNormal2D();
		if (!To.IsNearlyZero())
		{
			const float Want = FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X));
			const float Have = FMath::RadiansToDegrees(FMath::Atan2(Heading.Y, Heading.X));
			const float Turn = FMath::Clamp(FMath::FindDeltaAngleDegrees(Have, Want), -TurnRate * Dt, TurnRate * Dt);
			Heading = FRotator(0.f, Have + Turn, 0.f).Vector();
		}
	}
	FVector N = P + Heading * SpeedCms * Dt;
	const float Sea = SubWeapons::WaterZAt(this, N);
	const float TargetZ = FMath::Clamp(float(Goal.Z), Sea - 45000.f, Sea - 400.f);
	const float ClimbCms = FMath::Max(SpeedCms, 300.f) * FMath::Sin(FMath::DegreesToRadians(18.f));
	N.Z = ApproachZ(P.Z, TargetZ, Dt, 1.8f, ClimbCms);
	Run += SpeedCms * Dt;

	FRotator R = Heading.Rotation();
	R.Pitch = FMath::RadiansToDegrees(FMath::Atan2((N.Z - P.Z) / FMath::Max(Dt, 1e-3f), FMath::Max(SpeedCms, 100.f)));
	SetActorLocationAndRotation(N, R);

	if (!Trail)
	{
		if (UNiagaraSystem* Sys = CachedSubFx(TEXT("NS_SubBubbles")))
		{
			Trail = UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Sys, N, GetActorRotation(), FVector(0.8f), true);
			if (Trail)
			{
				Trail->SetVariableFloat(TEXT("User.Intensity"), 1.f);
				Trail->SetVariableFloat(TEXT("User.Plunge"), 1.f);
			}
		}
	}
	UpdateTrail();

	// decoy hit: enemy torpedo explodes on the decoy; if too close (< 120 m) the shockwave still damages the hull
	if (BestDecoy && FVector::Dist(N, BestDecoy->GetActorLocation()) < 3000.f)
	{
		SubWeapons::SpawnWaterColumn(GetWorld(), FVector(N.X, N.Y, Sea), 0.45f);
		SubWeapons::PlaySoundFar(GetWorld(), TEXT("SW_Sub_ExplosionWater"), N, 0.8f, 600000.f);
		if (Sub) { Sub->CrewSay(TEXT("ソナー員"), TEXT("デコイが敵魚雷をそらしました！爆発確認！")); }
		UE_LOG(LogTemp, Log, TEXT("SubEscort: enemy torpedo decoyed at %.0f m from sub"), DistSubM);
		SubWeapons::ApplyUnderwaterBlast(GetWorld(), N, 120.f, 22.f, TEXT("至近デコイ誘爆"));
		BestDecoy->Destroy();
		Destroy();
		return;
	}
	// submarine hit
	if (Sub && !Sub->IsHidden() && FVector::Dist(N, Sub->GetActorLocation()) < 2400.f)
	{
		SubWeapons::SpawnWaterColumn(GetWorld(), FVector(N.X, N.Y, Sea), 0.85f);
		SubWeapons::PlaySoundFar(GetWorld(), TEXT("SW_Sub_ExplosionWater"), N, 1.f, 800000.f);
		Sub->OnEnemyTorpedoHit(N);
		Destroy();
		return;
	}
	// out of fuel
	if (Run > SubmarineMath::EnemyTorpRangeM * 100.f || Age > 180.f)
	{
		UE_LOG(LogTemp, Log, TEXT("SubEscort: enemy torpedo ran out of fuel"));
		Destroy();
	}
}

void ASubWeaponActor::TickTorpedo(float Dt)
{
	if (bEnemy)
	{
		TickEnemyTorpedo(Dt);
		return;
	}
	SpeedCms = FMath::Min(SpeedCms + 900.f * Dt, TorpedoKn * KnCms);
	const FVector P = GetActorLocation();
	if (bAim && !Target.IsValid() && Run > 20000.f)
	{
		// fired at a point: run there, then search; a ship within 1.5 km of the point is taken, else it goes off there
		const float Left = FVector::Dist2D(P, AimPoint);
		if (Left < 30000.f)
		{
			if (AActor* Ship = ShipNearAim(150000.f))
			{
				Target = Ship;
				UE_LOG(LogTemp, Log, TEXT("SubHit: torpedo at the aim point took %s"), *SubWeapons::TargetName(Ship));
			}
			else if (Left < 2000.f)
			{
				UE_LOG(LogTemp, Log, TEXT("SubHit: torpedo reached the aim point, nothing there: detonates"));
				Detonate(nullptr);
				return;
			}
		}
		if (!Target.IsValid())
		{
			const FVector To = FVector(AimPoint - P).GetSafeNormal2D();
			const float Want = FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X));
			const float Have = FMath::RadiansToDegrees(FMath::Atan2(Heading.Y, Heading.X));
			const float Turn = FMath::Clamp(FMath::FindDeltaAngleDegrees(Have, Want), -TorpedoTurnDegS * Dt, TorpedoTurnDegS * Dt);
			Heading = FRotator(0.f, Have + Turn, 0.f).Vector();
		}
	}
	if (Run > 20000.f && Target.IsValid())
	{
		// homing after a 200 m straight run (wire / acoustic): turn toward the target at a limited rate
		const FVector To = FVector(Target->GetActorLocation() - P).GetSafeNormal2D();
		const float Want = FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X));
		const float Have = FMath::RadiansToDegrees(FMath::Atan2(Heading.Y, Heading.X));
		const float Turn = FMath::Clamp(FMath::FindDeltaAngleDegrees(Have, Want), -TorpedoTurnDegS * Dt, TorpedoTurnDegS * Dt);
		Heading = FRotator(0.f, Have + Turn, 0.f).Vector();
	}
	FVector N = P + Heading * SpeedCms * Dt;
	// a torpedo fired from depth climbs (or dives) to its running depth along a shallow slope
	const float ClimbCms = FMath::Max(SpeedCms, 300.f) * FMath::Sin(FMath::DegreesToRadians(TorpedoClimbDeg));
	N.Z = ApproachZ(P.Z, SubWeapons::WaterZAt(this, N) - TorpedoDepthCm, Dt, 1.5f, ClimbCms);
	Run += SpeedCms * Dt;
	FRotator R = Heading.Rotation();
	R.Pitch = FMath::RadiansToDegrees(FMath::Atan2((N.Z - P.Z) / FMath::Max(Dt, 1e-3f), FMath::Max(SpeedCms, 100.f)));
	SetActorLocationAndRotation(N, R);
	if (!Trail)
	{
		// bubbles from the propulsor (seen by the weapon camera under the sea)
		if (UNiagaraSystem* Sys = CachedSubFx(TEXT("NS_SubBubbles")))
		{
			Trail = UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Sys, N, GetActorRotation(), FVector(1.f), true);
			if (Trail)
			{
				Trail->SetVariableFloat(TEXT("User.Intensity"), 1.f);
				Trail->SetVariableFloat(TEXT("User.Plunge"), 1.f);
			}
		}
	}
	UpdateTrail();
	if (!RunSound && Age > 0.6f)
	{
		RunSound = SubWeapons::PlaySound(this, TEXT("SW_Sub_TorpedoRun"), N, 0.55f, Mesh);
	}
	if (RunSound)
	{
		// the pump-jet spins up with the torpedo's speed
		RunSound->SetPitchMultiplier(FMath::GetMappedRangeValueClamped(FVector2f(600.f, TorpedoKn * KnCms), FVector2f(0.6f, 1.1f), SpeedCms));
		SubWeapons::MuffleSound(RunSound, 0.55f);
	}
	FoamTimer -= Dt;
	if (FoamTimer <= 0.f)
	{
		// a faint line of bubbles on the surface above the run
		FoamTimer = 0.15f;
		if (FVector::DistSquared2D(LastFoam, N) < FMath::Square(5000.f))   // not across a jump of the voyage (2 km)
		{
			ASeaStateDirector::AddFoam(this, LastFoam, N, 160.f, 0.3f);
		}
		LastFoam = N;
	}
	if (Target.IsValid() && Touches(Target.Get(), 300.f))
	{
		Detonate(Target.Get());
		return;
	}
	if (Run > TorpedoRangeCm)
	{
		Destroy();   // end of run: the torpedo scuttles itself
	}
}

void ASubWeaponActor::TickMissile(float Dt)
{
	FVector P = GetActorLocation();
	const float Sea = SubWeapons::WaterZAt(this, P);
	if (Phase == 0)
	{
		// boost straight up out of the tube
		SpeedCms = FMath::Min(SpeedCms + 6000.f * Dt, 9000.f);
		P.Z += SpeedCms * Dt;
		SetActorLocationAndRotation(P, FRotator(90.f, Heading.Rotation().Yaw, 0.f));
		if (!Trail && !bBoosterDone && P.Z > Sea + 4000.f)   // 40 m: the growing smoke trail stays clear of the sail-top camera
		{
			IgniteBooster();
		}
		UpdateTrail();
		if (P.Z > Sea + 6000.f)
		{
			Phase = 1;
		}
		return;
	}
	if (bAim && !Target.IsValid() && FVector::Dist2D(P, AimPoint) < 500000.f)
	{
		// fired at a point: the seeker opens 5 km out and takes a ship within 2 km of the point
		if (AActor* Ship = ShipNearAim(200000.f))
		{
			Target = Ship;
			UE_LOG(LogTemp, Log, TEXT("SubHit: missile seeker took %s near the aim point"), *SubWeapons::TargetName(Ship));
		}
	}
	if (Target.IsValid())
	{
		Heading = FVector(Target->GetActorLocation() - P).GetSafeNormal2D();
	}
	else if (bAim)
	{
		Heading = FVector(AimPoint - P).GetSafeNormal2D();
		if (FVector::Dist2D(P, AimPoint) < 3000.f)
		{
			UE_LOG(LogTemp, Log, TEXT("SubHit: missile reached the aim point, nothing there"));
			Detonate(nullptr);
			return;
		}
	}
	SpeedCms = FMath::Min(SpeedCms + 6000.f * Dt, MissileCruiseCms);
	FVector N = P + Heading * SpeedCms * Dt;
	const float Dist = Target.IsValid() ? FVector::Dist2D(P, Target->GetActorLocation()) : (bAim ? FVector::Dist2D(P, AimPoint) : 1e9f);
	// pitch over to sea-skimming height, then a final pop-down onto the target (or the sea at the aim point)
	const float WantZ = Dist < 30000.f && Target.IsValid() ? Target->GetActorLocation().Z + 800.f
		: (Dist < 30000.f && bAim ? Sea + 300.f : Sea + MissileSkimCm);
	N.Z = FMath::FInterpTo(P.Z, WantZ, Dt, Phase == 1 ? 1.2f : 3.f);
	if (Phase == 1 && FMath::Abs(N.Z - WantZ) < 500.f)
	{
		Phase = 2;
	}
	Run += SpeedCms * Dt;
	const FVector V = N - P;
	SetActorLocationAndRotation(N, V.Rotation());
	if (Trail && (BoostLeft -= Dt) <= 0.f)
	{
		BoosterBurnout();
	}
	UpdateTrail();
	if (Target.IsValid() && Touches(Target.Get(), 200.f))
	{
		Detonate(Target.Get());
		return;
	}
	if (N.Z < Sea - 200.f || Run > 3000000.f)
	{
		Detonate(nullptr);   // into the sea, or out of fuel after 30 km
	}
}

void ASubWeaponActor::TickMine(float Dt)
{
	FVector P = GetActorLocation();
	const float Sea = SubWeapons::WaterZAt(this, P);
	if (bAim)
	{
		// laid at a point: a self-propelled mine runs there at 25 kn at its laying depth, then stops and arms
		const float Left = FVector::Dist2D(P, AimPoint);
		SpeedCms = FMath::Min(SpeedCms + 200.f * Dt, 25.f * KnCms);
		Heading = FVector(AimPoint - P).GetSafeNormal2D();
		P += Heading * FMath::Min(SpeedCms * Dt, Left);
		P.Z = ApproachZ(P.Z, Sea - MineDepthCm, Dt, 0.4f, 150.f);
		SetActorLocationAndRotation(P, Heading.Rotation());
		if (Left < 500.f)
		{
			bAim = false;
			SpeedCms = 0.f;
			Age = 0.f;   // arms MineArmS after it is in place
			UE_LOG(LogTemp, Log, TEXT("SubHit: mine in place at the aim point"));
		}
		return;
	}
	SpeedCms = FMath::FInterpTo(SpeedCms, 0.f, Dt, 0.5f);
	P += Heading * SpeedCms * Dt;
	P.Z = ApproachZ(P.Z, Sea - MineDepthCm, Dt, 0.4f, 150.f);   // floats up (or sinks) at about 1.5 m/s
	SetActorLocation(P);
	if (Age < MineArmS)
	{
		return;
	}
	BubbleTimer -= Dt;
	if (BubbleTimer > 0.f)
	{
		return;
	}
	BubbleTimer = 0.5f;
	TArray<AActor*> Targets;
	SubWeapons::GatherTargets(GetWorld(), Targets);
	for (AActor* A : Targets)
	{
		if (Touches(A, MineReachCm))
		{
			Detonate(A);
			return;
		}
	}
	// Armed mines do not distinguish friend from foe: approaching within 50 m triggers detonation against own sub.
	for (TActorIterator<ASubmarinePawn> It(GetWorld()); It; ++It)
	{
		ASubmarinePawn* Sub = *It;
		if (Sub && !Sub->IsHidden() && FVector::Dist(P, Sub->GetActorLocation()) < 5000.f)
		{
			const FVector S(P.X, P.Y, Sea);
			SubWeapons::SpawnWaterColumn(GetWorld(), S, 1.1f);
			SubWeapons::PlaySoundFar(GetWorld(), TEXT("SW_Sub_ExplosionWater"), S + FVector(0.f, 0.f, 100.f), 1.f, 800000.f);
			SubWeapons::ApplyUnderwaterBlast(GetWorld(), P, 160.f, 35.f, TEXT("自艦機雷への触雷"));
			Destroy();
			return;
		}
	}
}

void ASubWeaponActor::TickDecoy(float Dt)
{
	FVector P = GetActorLocation();
	const float Sea = SubWeapons::WaterZAt(this, P);
	SpeedCms = FMath::FInterpTo(SpeedCms, 50.f, Dt, 0.3f);
	P += Heading * SpeedCms * Dt;
	P.Z = ApproachZ(P.Z, Sea - 600.f, Dt, 0.5f, 150.f);
	SetActorLocation(P);
	BubbleTimer -= Dt;
	if (BubbleTimer <= 0.f)
	{
		// the noise maker's bubbles break the surface above it
		BubbleTimer = 1.2f;
		ASeaStateDirector::AddFoam(this, FVector(P.X, P.Y, Sea), FVector(P.X + 10.f, P.Y, Sea), 450.f, 0.5f);
		if (UNiagaraSystem* Sys = CachedSubFx(TEXT("NS_BowSpray")))
		{
			if (UNiagaraComponent* C = UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Sys, FVector(P.X, P.Y, Sea), FRotator::ZeroRotator, FVector(0.6f), true))
			{
				C->SetVariableFloat(TEXT("Intensity"), 1.5f);
				C->SetVariableFloat(TEXT("Plunge"), 0.f);
				TWeakObjectPtr<UNiagaraComponent> Weak(C);
				FTimerHandle H;
				GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([Weak]() { if (Weak.IsValid()) { Weak->Deactivate(); } }), 0.8f, false);
			}
		}
	}
	if (RunSound)
	{
		SubWeapons::MuffleSound(RunSound, 0.6f);
		if (Age > DecoyLifeS - 2.f)
		{
			RunSound->FadeOut(2.f, 0.f);   // the decoy runs down
			RunSound = nullptr;
		}
	}
	if (Age > DecoyLifeS)
	{
		Destroy();
	}
}

void ASubWeaponActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Dt = FMath::Min(DeltaSeconds, 0.1f);
	Age += Dt;
	if (Target.IsValid())
	{
		// the target left the scene: the harbour's practice targets are hidden on the open sea, an AI ship that falls
		// out of the 30 km picture no longer stands for anything. Run on straight instead of chasing it.
		const AAIShipActor* Ship = Cast<AAIShipActor>(Target.Get());
		if (Ship ? !Ship->IsTracked() : Target->IsHidden())
		{
			Target = nullptr;
		}
	}
	switch (Kind)
	{
	case ESubWeapon::Torpedo: TickTorpedo(Dt); break;
	case ESubWeapon::Missile: TickMissile(Dt); break;
	case ESubWeapon::Mine: TickMine(Dt); break;
	case ESubWeapon::Decoy: TickDecoy(Dt); break;
	}
}

// ---------------------------------------------------------------------------------------------- target

ASubTargetActor::ASubTargetActor()
{
	PrimaryActorTick.bCanEverTick = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
}

void ASubTargetActor::BeginPlay()
{
	Super::BeginPlay();
	if (!Mesh->GetStaticMesh())
	{
		Mesh->SetStaticMesh(WeaponMesh(TEXT("SM_Sub_TargetShip")));
	}
	Heading = GetActorRotation().Yaw;
	if (const UStaticMesh* SM = Mesh->GetStaticMesh())
	{
		HalfLengthCm = float(SM->GetBounds().BoxExtent.X) * float(Mesh->GetComponentScale().X);
	}
}

void ASubTargetActor::EndPlay(const EEndPlayReason::Type Reason)
{
	if (ASubFlashActor* L = FireLight.Get())
	{
		L->Destroy();
	}
	Super::EndPlay(Reason);
}

void ASubTargetActor::MakeWreckOf(UStaticMesh* LookMesh, const FVector& Scale)
{
	bWreckOnly = true;
	if (LookMesh)
	{
		Mesh->SetStaticMesh(LookMesh);
	}
	Mesh->SetWorldScale3D(Scale);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (const UStaticMesh* SM = Mesh->GetStaticMesh())
	{
		HalfLengthCm = float(SM->GetBounds().BoxExtent.X) * float(Scale.X);
	}
}

void ASubTargetActor::Sink(bool bBreak)
{
	if (bSinking)
	{
		return;
	}
	bSinking = true;
	SinkTime = 0.f;
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (!bBreak)
	{
		return;
	}
	// broken in two: two copies of the hull pivot about midships in a V; the half of each copy that points down is
	// under the water, so the bow and the stern are seen rising out of the sea on either side of the break
	bBroken = true;
	bGroaned = true;
	// the keel breaks: steel groans and snaps, water rushes in (after the blast)
	SubWeapons::PlaySoundFar(this, TEXT("SW_Sub_ShipBreak"), GetActorLocation(), 0.9f, 300000.f, 1.5f);
	auto MakeHalf = [this](const TCHAR* Name)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this, Name);
		C->SetStaticMesh(Mesh->GetStaticMesh());
		for (int32 i = 0; i < Mesh->GetNumMaterials(); ++i)
		{
			C->SetMaterial(i, Mesh->GetMaterial(i));
		}
		C->SetMobility(EComponentMobility::Movable);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetupAttachment(Mesh);
		C->RegisterComponent();
		return C;
	};
	BowHalf = MakeHalf(TEXT("BowHalf"));
	SternHalf = MakeHalf(TEXT("SternHalf"));
	Mesh->SetVisibility(false, false);
}

void ASubTargetActor::StartFire(const FVector& WorldAt)
{
	if (Fires.Num() >= 3)
	{
		return;
	}
	UNiagaraSystem* Sys = LoadObject<UNiagaraSystem>(nullptr, TEXT("/Game/CruiseShip/FX/NS_SubShipFire.NS_SubShipFire"));
	if (!FireSound)
	{
		FireSound = SubWeapons::PlaySound(this, TEXT("SW_Sub_FireLoop"), WorldAt, 0.8f, Mesh, 250000.f);
	}
	const FVector Loc = GetActorLocation();
	const FVector Fwd = FRotator(0.f, Heading, 0.f).Vector();
	const float Sea = SubWeapons::WaterZAt(this, Loc);
	// on deck at the hit (clamped onto the hull), and a second, smaller fire spreading aft
	const float Along = FMath::Clamp(float(FVector::DotProduct(WorldAt - Loc, Fwd)), -HalfLengthCm * 0.6f, HalfLengthCm * 0.6f);
	const FVector Seat = Loc + Fwd * Along + FVector(0.f, 0.f, FMath::Max(float(WorldAt.Z - Loc.Z), 500.f));
	if (Sys)
	{
		for (const FVector& W : { Seat, Seat - Fwd * HalfLengthCm * 0.25f + FVector(0.f, 0.f, -150.f) })
		{
			if (UNiagaraComponent* C = UNiagaraFunctionLibrary::SpawnSystemAttached(Sys, Mesh, NAME_None, W, FRotator::ZeroRotator,
				EAttachLocation::KeepWorldPosition, false))
			{
				C->SetUsingAbsoluteRotation(true);
				C->SetUsingAbsoluteScale(true);
				C->SetVariableFloat(TEXT("Intensity"), Fires.Num() == 0 ? 1.f : 0.6f);
				C->SetVariableFloat(TEXT("Plunge"), 0.f);
				Fires.Add(C);
			}
		}
	}
	if (!FireLight.IsValid())
	{
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ASubFlashActor* L = GetWorld()->SpawnActor<ASubFlashActor>(ASubFlashActor::StaticClass(), Seat + FVector(0.f, 0.f, 600.f), FRotator::ZeroRotator, SP))
		{
			L->Setup(FLinearColor(1.f, 0.5f, 0.18f), 4e5f, 50000.f, 1.f, true, 0.f);
			L->AttachToComponent(Mesh, FAttachmentTransformRules::KeepWorldTransform);
			FireLight = L;
		}
	}
	(void)Sea;
}

void ASubTargetActor::UpdateBreak(float Dt, const FVector& Loc, float Sea)
{
	const float T = SinkTime;
	const FVector Fwd = FRotator(0.f, Heading, 0.f).Vector();
	float Down, Angle;
	if (T < 1.6f)
	{
		// the gas bubble lifts the hull (hogging) before the keel snaps
		Down = -180.f * FMath::Sin(PI * T / 1.6f);
		Angle = 0.f;
	}
	else
	{
		const float U = T - 1.6f;
		Down = 250.f + 0.75f * U * U;                                  // the break sinks; ~30 m down after a minute
		Angle = FMath::Min(30.f * (1.f - FMath::Exp(-U / 6.f)) + U * 0.15f, 42.f);
	}
	FVector P = Loc;
	P.Z = Sea - Down;
	SetActorLocationAndRotation(P, FRotator(0.f, Heading, 0.f));
	const float Gap = FMath::Min(Angle * 6.f, 250.f);                 // the halves part a little
	BowHalf->SetRelativeLocationAndRotation(FVector(Gap, 0.f, 0.f), FRotator(Angle, 0.f, Angle * 0.25f));
	SternHalf->SetRelativeLocationAndRotation(FVector(-Gap, 0.f, 0.f), FRotator(-Angle * 0.8f, 0.f, -Angle * 0.15f));
	FoamTimer -= Dt;
	if (FoamTimer <= 0.f && T < 40.f)
	{
		// air and fuel boiling up along the hull
		FoamTimer = 0.4f;
		const FVector S(P.X, P.Y, Sea);
		ASeaStateDirector::AddFoam(this, S - Fwd * HalfLengthCm * 0.7f, S + Fwd * HalfLengthCm * 0.7f, 900.f, T < 8.f ? 0.9f : 0.5f);
	}
}

void ASubTargetActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const float Dt = FMath::Min(DeltaSeconds, 0.1f);
	FVector P = GetActorLocation();
	const float Sea = SubWeapons::WaterZAt(this, P);
	if (!bSinking)
	{
		// afloat: ride the waves
		if (!DriftCmS.IsNearlyZero())
		{
			P.X += DriftCmS.X * DeltaSeconds;
			P.Y += DriftCmS.Y * DeltaSeconds;
			Heading = FMath::RadiansToDegrees(FMath::Atan2(float(DriftCmS.Y), float(DriftCmS.X)));
		}
		P.Z = FMath::FInterpTo(P.Z, Sea, Dt, 2.f);
		const float Pitch = 0.3f * FMath::Sin(GetWorld()->GetTimeSeconds() * 0.7f);
		SetActorLocationAndRotation(P, FRotator(Pitch, Heading, 0.8f * FMath::Sin(GetWorld()->GetTimeSeconds() * 0.5f)));
		return;
	}
	SinkTime += Dt;
	float Down = 0.f;
	if (bBroken)
	{
		UpdateBreak(Dt, P, Sea);
		Down = Sea - GetActorLocation().Z;
	}
	else
	{
		// burning: stays afloat for a while and lists, then settles by the stern and goes under
		const float U = FMath::Max(SinkTime - 12.f, 0.f);
		if (!bGroaned && U > 0.f)
		{
			// the burnt-out ship settles by the stern: the hull groans as it goes
			bGroaned = true;
			SubWeapons::PlaySoundFar(this, TEXT("SW_Sub_ShipBreak"), P, 0.7f, 300000.f);
		}
		Down = FMath::Min(SinkTime, 12.f) * 15.f + 4.5f * U * U;
		P.Z = Sea - Down;
		SetActorLocationAndRotation(P, FRotator(-FMath::Min(U * 0.6f, 16.f), Heading, FMath::Min(SinkTime * 0.9f, 28.f)));
		FoamTimer -= Dt;
		if (FoamTimer <= 0.f && U > 0.f && U < 30.f)
		{
			FoamTimer = 0.5f;
			const FVector Fwd = FRotator(0.f, Heading, 0.f).Vector();
			const FVector S(P.X, P.Y, Sea);
			ASeaStateDirector::AddFoam(this, S - Fwd * HalfLengthCm * 0.6f, S + Fwd * HalfLengthCm * 0.4f, 700.f, 0.5f);
		}
	}
	if (!bFiresOut && Fires.Num() > 0 && Down > 900.f)
	{
		// the sea puts the fires out; the smoke already in the air drifts away
		bFiresOut = true;
		if (FireSound)
		{
			FireSound->FadeOut(3.f, 0.f);
		}
		for (UNiagaraComponent* C : Fires)
		{
			if (C)
			{
				C->Deactivate();
			}
		}
		if (ASubFlashActor* L = FireLight.Get())
		{
			L->FadeOut(3.f);
		}
	}
	if (SinkTime > (bBroken ? 80.f : 75.f))
	{
		Destroy();
	}
}
