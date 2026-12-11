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

void ASubEscortActor::ShiftBy(const FVector& Move)
{
	AddActorWorldOffset(Move);
	PatrolCentre += Move;
	LastKnown += Move;
}

void ASubEscortActor::StartHunting(const FVector& SubAt)
{
	Mode = EMode::Contact;
	LastKnown = SubAt;
	ContactAge = 0.f;
	PingTimer = 1.f;
}

void ASubEscortActor::OnDetect(ASubmarinePawn* Sub, const FVector& SubAt, float DistM, const TCHAR* How)
{
	// the fix is rough: a few hundred metres off, more at range
	const float ErrCm = FMath::Clamp(DistM * 0.06f, 80.f, 900.f) * 100.f;
	LastKnown = SubAt + FVector(FMath::FRandRange(-ErrCm, ErrCm), FMath::FRandRange(-ErrCm, ErrCm), 0.f);
	ContactAge = 0.f;
	if (Mode != EMode::Contact)
	{
		const bool bWasSearching = Mode == EMode::Datum;
		Mode = EMode::Contact;
		PingTimer = 1.5f;
		SprintT = 0.f;
		if (Sub)
		{
			// the boat hears it: the escort speeds up and turns toward us
			Sub->CrewSay(TEXT("ソナー員"), bWasSearching
				? FString::Printf(TEXT("%s、再びこちらに向かう！また探知された模様"), *Label)
				: FString::Printf(TEXT("%s が増速、こちらに転針！探知された模様。距離 %.1f km"), *Label, DistM / 1000.f));
		}
		UE_LOG(LogTemp, Log, TEXT("SubEscort: %s detected sub at %.0f m (%s)"), *Label, DistM, How);
	}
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
	if (PatrolCentre.IsZero()) { PatrolCentre = Loc; }
	float TargetSpeedKn = 11.f;          // patrol: slow enough to hear (self-noise from 12 kn)
	float WantHeading = HeadingDeg;
	const float OwnKn = SpeedMs / SubmarineMath::KnToMs;

	if (Sub)
	{
		const FVector SubLoc = Sub->GetActorLocation();
		const FVector ToSub = SubLoc - Loc;
		const float DistM = float(ToSub.Size2D()) / 100.f;
		const float Sea = ASeaStateDirector::CurrentSeaState(this);
		const float Rain = ASeaStateDirector::CurrentRain(this);
		const float SubDepth = Sub->DepthM;
		const float Layer = Sub->LayerDepthM;

		// --- listening: a chance each second from the passive sonar equation and what gives the boat away
		RollT += Dt;
		if (RollT >= 1.f)
		{
			RollT -= 1.f;
			const float Excess = SubmarineMath::PassiveExcessDb(DistM, FMath::Abs(Sub->SpeedKn()), SubDepth, Layer, OwnKn, Sea, Rain);
			const float Expo = SubmarineMath::ExposureHazardPerS(DistM, SubDepth, Sea, Sub->IsActiveSonarOn(), Sub->FiredRecently());
			const float H = SubmarineMath::DetectHazardPerS(Excess) + Expo;
			if ((LogT -= 1.f) <= 0.f)
			{
				LogT = 10.f;
				UE_LOG(LogTemp, Log, TEXT("SubEscort: %s %s, %.0f m, %.0f kn; sub %.0f kn %.0f m (layer %.0f): %+.1f dB, exposure %.2f/s, %.1f%%/s"),
					*Label, Mode == EMode::Patrol ? TEXT("patrol") : (Mode == EMode::Contact ? TEXT("contact") : TEXT("datum")),
					DistM, OwnKn, FMath::Abs(Sub->SpeedKn()), SubDepth, Layer, Excess, Expo, 100.f * SubmarineMath::ChanceIn(H, 1.f));
			}
			if (FMath::FRand() < SubmarineMath::ChanceIn(H, 1.f))
			{
				OnDetect(Sub, SubLoc, DistM, Expo > 0.f ? TEXT("exposed") : *FString::Printf(TEXT("passive %+.1f dB"), Excess));
			}
		}

		// --- hunting: active pings (they find the boat more surely, but it hears them far away)
		if (Mode != EMode::Patrol)
		{
			PingTimer -= Dt;
			if (PingTimer <= 0.f)
			{
				PingTimer = Mode == EMode::Contact ? 10.f : 15.f;
				SubWeapons::PlaySoundFar(W, TEXT("SW_Sub_SonarPing"), Loc, 0.7f, 600000.f);
				const float ActiveR = SubmarineMath::ActiveRangeM(SubDepth > Layer + 10.f, Sea);
				if (FMath::FRand() < SubmarineMath::PingChance(DistM, ActiveR))
				{
					OnDetect(Sub, SubLoc, DistM, TEXT("active ping"));
				}
				if (!bPingHeardSaid && DistM < ActiveR * SubmarineMath::PingHeardFactor)
				{
					bPingHeardSaid = true;
					const float Brg = FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(-ToSub.Y, -ToSub.X)) + 360.f, 360.f);
					Sub->CrewSay(TEXT("ソナー員"), FString::Printf(TEXT("%s の探信音、方位 %03.0f、距離 %.1f km"), *Label, Brg, DistM / 1000.f));
				}
			}
		}

		const FVector ToLast = LastKnown - Loc;
		const float LastM = float(ToLast.Size2D()) / 100.f;
		const float BearingToLast = FMath::RadiansToDegrees(FMath::Atan2(ToLast.Y, ToLast.X));

		if (Mode == EMode::Contact)
		{
			ContactAge += Dt;
			if (ContactAge > SubmarineMath::ContactHoldS)
			{
				Mode = EMode::Datum;
				DatumT = 0.f;
				Sub->CrewSay(TEXT("ソナー員"), FString::Printf(TEXT("%s が減速、探信音の間隔が変わった。最後の位置を捜索している模様"), *Label));
				UE_LOG(LogTemp, Log, TEXT("SubEscort: %s lost contact, searching the datum"), *Label);
			}
			// sprint and drift toward the last fix: fast it hears nothing, slow it listens
			if (LastM > 2500.f)
			{
				SprintT += Dt;
				const bool bSprint = FMath::Fmod(SprintT, 65.f) < 45.f;
				TargetSpeedKn = bSprint ? 24.f : 9.f;
				WantHeading = BearingToLast;
			}
			else
			{
				TargetSpeedKn = 14.f;
				WantHeading = BearingToLast + 65.f;   // circle the fix to keep the contact
			}

			FireCooldown -= Dt;
			if (FireCooldown <= 0.f && ContactAge < 20.f && DistM <= 5500.f && !ActiveTorpedo.IsValid())
			{
				FireCooldown = 28.f;
				FVector Dir = FVector(ToLast.X, ToLast.Y, 0.f).GetSafeNormal();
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
		else if (Mode == EMode::Datum)
		{
			// an expanding circle round the datum
			DatumT += Dt;
			TargetSpeedKn = 12.f;
			const float SearchR = 1500.f + 6.f * DatumT;
			WantHeading = LastM > SearchR ? BearingToLast : BearingToLast + 90.f;
			if (DatumT > SubmarineMath::DatumSearchS)
			{
				Mode = EMode::Patrol;
				bPingHeardSaid = false;
				Sub->CrewSay(TEXT("ソナー員"), FString::Printf(TEXT("%s の探信音が止みました。捜索をあきらめた模様"), *Label));
				UE_LOG(LogTemp, Log, TEXT("SubEscort: %s gave up the search"), *Label);
			}
		}
		else
		{
			// patrol round the station, a new leg now and then
			WanderT -= Dt;
			const FVector ToCentre = PatrolCentre - Loc;
			if (ToCentre.Size2D() > 600000.f)
			{
				WantHeading = FMath::RadiansToDegrees(FMath::Atan2(ToCentre.Y, ToCentre.X));
			}
			else if (WanderT <= 0.f)
			{
				WanderT = FMath::FRandRange(60.f, 150.f);
				HeadingDeg = FMath::Fmod(HeadingDeg + FMath::FRandRange(-70.f, 70.f) + 360.f, 360.f);
				WantHeading = HeadingDeg;
			}
			// far behind the boat and not hunting: it has left this stretch of sea
			if (DistM > 45000.f)
			{
				UE_LOG(LogTemp, Log, TEXT("SubEscort: %s left the area (%.0f km)"), *Label, DistM / 1000.f);
				Destroy();
				return;
			}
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
