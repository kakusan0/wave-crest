#include "SubEscort.h"
#include "SubmarineMath.h"
#include "SubmarinePawn.h"
#include "SeaStateDirector.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"

ASubEscortActor::ASubEscortActor()
{
	PrimaryActorTick.bCanEverTick = true;
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Mesh->SetCollisionResponseToAllChannels(ECR_Block);
	Mesh->SetMobility(EComponentMobility::Movable);
	if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/CruiseShip/Meshes/Submarine/SM_Sub_Escort.SM_Sub_Escort")))
	{
		Mesh->SetStaticMesh(M);
	}
}

void ASubEscortActor::Setup(const FString& InLabel, float InHeadingDeg)
{
	Label = InLabel;
	HeadingDeg = InHeadingDeg;
	SetActorRotation(FRotator(0.f, HeadingDeg, 0.f));
}

void ASubEscortActor::SinkBy(const FVector& At, ESubWeapon By)
{
	if (bSinking) { return; }
	bSinking = true;
	UWorld* W = GetWorld();
	if (W)
	{
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ASubTargetActor* Wreck = W->SpawnActor<ASubTargetActor>(ASubTargetActor::StaticClass(), GetActorTransform(), SP))
		{
			Wreck->Label = Label;
			Wreck->MakeWreckOf(Mesh ? Mesh->GetStaticMesh() : nullptr, GetActorScale3D());
			if (By == ESubWeapon::Missile) { Wreck->StartFire(At); }
			Wreck->Sink(By != ESubWeapon::Missile);
		}
	}
	UE_LOG(LogTemp, Log, TEXT("SubHit: escort %s sunk"), *Label);
	Destroy();
}

void ASubEscortActor::Tick(float Dt)
{
	Super::Tick(Dt);
	if (bSinking || Dt <= 0.f) { return; }
	UWorld* W = GetWorld();
	if (!W) { return; }

	// find the player's submarine (if active)
	ASubmarinePawn* Sub = nullptr;
	for (TActorIterator<ASubmarinePawn> It(W); It; ++It)
	{
		if (!It->IsHidden() && It->GetController())
		{
			Sub = *It;
			break;
		}
	}

	FVector Loc = GetActorLocation();
	float TargetSpeedKn = 14.f;
	float WantHeading = HeadingDeg;

	if (Sub)
	{
		const FVector SubLoc = Sub->GetActorLocation();
		const FVector ToSub = SubLoc - Loc;
		const float DistM = float(ToSub.Size2D()) / 100.f;
		const float DetectM = SubmarineMath::EscortDetectRangeM(
			FMath::Abs(Sub->SpeedKn()), Sub->DepthM, Sub->IsActiveSonarOn(), Sub->FiredRecently());

		if (DistM <= DetectM)
		{
			if (!bAlert)
			{
				bAlert = true;
				PingTimer = 1.f;
				Sub->CrewSay(TEXT("ソナー員"), FString::Printf(TEXT("%s のアクティブソナーを探知！距離 %.1f km"), *Label, DistM / 1000.f));
				UE_LOG(LogTemp, Log, TEXT("SubEscort: %s detected sub at %.0f m (range %.0f m)"), *Label, DistM, DetectM);
			}
			AlertMemory = 45.f;
		}
		else if (bAlert)
		{
			AlertMemory -= Dt;
			if (AlertMemory <= 0.f)
			{
				bAlert = false;
				Sub->CrewSay(TEXT("ソナー員"), FString::Printf(TEXT("%s の探知圏から離脱しました"), *Label));
				UE_LOG(LogTemp, Log, TEXT("SubEscort: %s lost contact"), *Label);
			}
		}

		if (bAlert)
		{
			TargetSpeedKn = 22.f;
			const float BearingToSub = FMath::RadiansToDegrees(FMath::Atan2(ToSub.Y, ToSub.X));
			// close in to ~1.2 km, then circle to maintain sonar contact
			WantHeading = DistM > 1200.f ? BearingToSub : BearingToSub + 65.f;

			PingTimer -= Dt;
			if (PingTimer <= 0.f)
			{
				PingTimer = 12.f;
				SubWeapons::PlaySoundFar(W, TEXT("SW_Sub_SonarPing"), Loc, 0.7f, 600000.f);
			}

			FireCooldown -= Dt;
			if (FireCooldown <= 0.f && DistM <= 5500.f && !ActiveTorpedo.IsValid())
			{
				FireCooldown = 28.f;
				FVector Dir = FVector(ToSub.X, ToSub.Y, 0.f).GetSafeNormal();
				if (Dir.IsNearlyZero()) { Dir = GetActorForwardVector(); }
				const FVector LaunchAt = Loc + Dir * 2200.f + FVector(0.f, 0.f, -500.f);
				FActorSpawnParameters SP;
				SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				if (ASubWeaponActor* Torp = W->SpawnActor<ASubWeaponActor>(ASubWeaponActor::StaticClass(), LaunchAt, Dir.Rotation(), SP))
				{
					Torp->LaunchEnemyTorpedo(Sub, Dir);
					ActiveTorpedo = Torp;
					SubWeapons::PlaySoundFar(W, TEXT("SW_Sub_TubeFire"), LaunchAt, 0.9f, 500000.f);
					Sub->CrewSay(TEXT("ソナー員"), FString::Printf(TEXT("敵魚雷発射音！%s から接近中！3 でデコイ発射か深く潜れ！"), *Label));
					UE_LOG(LogTemp, Log, TEXT("SubEscort: %s fired ASW torpedo at %.0f m"), *Label, DistM);
				}
			}
		}
		else if (DistM > 18000.f)
		{
			// keep patrolling ahead of the submarine on the open sea
			const FVector Fwd = FRotator(0.f, Sub->GetActorRotation().Yaw, 0.f).Vector();
			const FVector Side(-Fwd.Y, Fwd.X, 0.f);
			Loc = SubLoc + Fwd * 850000.f + Side * FMath::FRandRange(-350000.f, 350000.f);
			HeadingDeg = FMath::Fmod(Sub->GetActorRotation().Yaw + 180.f + FMath::FRandRange(-35.f, 35.f), 360.f);
		}
	}

	// turn and advance
	const float DeltaYaw = FMath::FindDeltaAngleDegrees(HeadingDeg, WantHeading);
	HeadingDeg = FMath::Fmod(HeadingDeg + FMath::Clamp(DeltaYaw, -5.f * Dt, 5.f * Dt) + 360.f, 360.f);
	const float TargetMs = TargetSpeedKn * SubmarineMath::KnToMs;
	SpeedMs = FMath::FInterpTo(SpeedMs, TargetMs, Dt, 0.15f);

	const FVector Fwd = FRotator(0.f, HeadingDeg, 0.f).Vector();
	Loc += Fwd * (SpeedMs * 100.f * Dt);
	const float Sea = SubWeapons::WaterZAt(this, Loc);
	const float BowZ = SubWeapons::WaterZAt(this, Loc + Fwd * 5500.f);
	const float SternZ = SubWeapons::WaterZAt(this, Loc - Fwd * 5500.f);
	const float Pitch = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(BowZ - SternZ, 11000.f)) * 0.55f, -5.f, 5.f);
	Loc.Z = Sea;
	SetActorLocationAndRotation(Loc, FRotator(Pitch, HeadingDeg, 0.f));

	// surface wake foam
	FoamTimer += Dt;
	if (FoamTimer >= 0.45f)
	{
		FoamTimer = 0.f;
		const FVector Stern = Loc - Fwd * 7000.f;
		ASeaStateDirector::AddFoam(this, Stern, Stern - Fwd * 2000.f, 950.f, 0.6f);
	}
}
