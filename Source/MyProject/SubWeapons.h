#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SubWeapons.generated.h"

class UStaticMeshComponent;
class UStaticMesh;
class UNiagaraComponent;
class UPointLightComponent;
class UAudioComponent;
class USoundBase;
class USceneComponent;

/** Phase 20e: weapons of the fictional submarine SSN-01 (all names and shapes are fictional). */
UENUM(BlueprintType)
enum class ESubWeapon : uint8
{
	Torpedo,   // heavyweight, 533 mm: runs at 8 m depth, homes on the chosen target after 200 m
	Missile,   // vertical-launch cruise missile: climbs, turns, skims the sea, hits the target
	Mine,      // tube-laid: sinks to 15 m, arms after 20 s, fires on a ship within 80 m
	Decoy,     // launched acoustic decoy: bubbles for 60 s (no enemy torpedoes yet)
};

namespace SubWeapons
{
	/** Sea surface height at a world point (FFT ocean if running, else the water body). */
	float WaterZAt(const UObject* Ctx, const FVector& P);
	/** Everything the submarine can shoot at: practice targets and the 3D AI ships on the open sea. */
	void GatherTargets(const UWorld* World, TArray<AActor*>& Out);
	/**
	 * A hit: the target sinks (AI ships also leave the traffic simulation). Torpedoes and mines go off under the keel:
	 * a water column, and the ship breaks in two. A missile hits above the water: a fireball, and the ship burns.
	 */
	void HitTarget(AActor* Target, const FVector& At, ESubWeapon By);
	/** Apply underwater shockwave blast damage to the player's submarine if within MaxRadiusM of At. */
	void ApplyUnderwaterBlast(UWorld* World, const FVector& At, float MaxRadiusM, float MaxDamagePct, const TCHAR* Reason);
	FString TargetName(const AActor* Target);
	/** a sound under /Game/CruiseShip/Audio/Sub/ (cached) */
	USoundBase* FindSound(const TCHAR* Name);

	/** Phase 20 look. A Niagara system from /Game/CruiseShip/FX by name (falls back to NS_BowSpray), stopped after StopAfterS. */
	UNiagaraComponent* SpawnFx(UWorld* World, const TCHAR* Name, const FVector& At, float Scale, float Intensity, float Plunge, float StopAfterS);
	/** Underwater explosion: a white dome, a 60-100 m column that falls back as spray and a spreading base surge; foam slick. */
	void SpawnWaterColumn(UWorld* World, const FVector& AtSurface, float Scale);
	/** Explosion above the water: a flash, a fireball rolling up into black smoke. */
	void SpawnFireball(UWorld* World, const FVector& At, float Scale);
	/** A ragged patch of foam on the sea (Count random strokes inside RadiusCm). */
	void FoamPatch(UWorld* World, const FVector& Center, float RadiusCm, float Strength, int32 Count);
	/** A short point light (explosion flash) that fades out over DecayS. */
	void SpawnFlash(UWorld* World, const FVector& At, const FLinearColor& Color, float PeakCandela, float RadiusCm, float DecayS);

	/** Plays one of the submarine's sounds (/Game/CruiseShip/Audio/Sub/<Name>, p20_sub_sounds.py) at a world point, or
	 *  attached to AttachTo. Heard fully within 7% of RangeCm (default: 30 m), gone at RangeCm (450 m); far sounds lose
	 *  their top. bInBoat: heard as in the sonar room (never muffled by the sea surface). Null when the sound is missing. */
	UAudioComponent* PlaySound(UObject* Ctx, const TCHAR* Name, const FVector& At, float Volume = 1.f, USceneComponent* AttachTo = nullptr, float RangeCm = 45000.f, bool bInBoat = false);
	/** A loud sound far away (explosions): arrives after the time sound takes to reach the camera (343 m/s in air,
	 *  1500 m/s when both are under the sea; at most 20 s), plus ExtraDelayS. */
	void PlaySoundFar(UObject* Ctx, const TCHAR* Name, const FVector& At, float Volume, float RangeCm, float ExtraDelayS = 0.f);
	/** Sound crossing the sea surface (source under water, listener above it or the other way) is muffled: low-pass and quieter. */
	void MuffleSound(UAudioComponent* Audio, float Volume);
}

/** A point light that fades out (explosion flash) or flickers (a fire); destroys itself at the end. */
UCLASS()
class MYPROJECT_API ASubFlashActor : public AActor
{
	GENERATED_BODY()

public:
	ASubFlashActor();
	virtual void Tick(float DeltaSeconds) override;
	void Setup(const FLinearColor& Color, float PeakCandela, float RadiusCm, float DecayS, bool bFlicker, float LifeS);
	/** Fade out over DecayS from now (a fire going out). */
	void FadeOut(float DecayS);

	UPROPERTY(VisibleAnywhere, Category = "SubFlash") TObjectPtr<UPointLightComponent> Light;

private:
	float Peak = 0.f;
	float Decay = 0.3f;
	float Age = 0.f;
	float Life = 1.f;
	float FadeStart = -1.f;
	bool bFlicker = false;
};

/** One fired weapon. Moves itself every tick; destroys itself when it hits, misses or runs out. */
UCLASS()
class MYPROJECT_API ASubWeaponActor : public AActor
{
	GENERATED_BODY()

public:
	ASubWeaponActor();
	void Launch(ESubWeapon InKind, AActor* InTarget, const FVector& Dir);
	/** Phase 20i: enemy ASW lightweight torpedo launched by an escort destroyer against the player's submarine. */
	void LaunchEnemyTorpedo(AActor* InSub, const FVector& Dir);
	bool IsEnemy() const { return bEnemy; }
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SubWeapon") TObjectPtr<UStaticMeshComponent> Mesh;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SubWeapon") ESubWeapon Kind = ESubWeapon::Torpedo;
	TWeakObjectPtr<AActor> Target;
	float GetSpeedCms() const { return SpeedCms; }
	/** Fired at a point instead of a target (an order by bearing and range): the torpedo runs there and searches,
	 *  the missile flies there (and takes a ship near the point), the mine swims there and lies in wait. */
	void SetAimPoint(const FVector& P) { AimPoint = P; bAim = true; }
	bool HasAim() const { return bAim; }
	const FVector& GetAimPoint() const { return AimPoint; }
	/** fired at a point and no ship taken there yet: the guide line, marker and readout point at the aim point */
	bool IsGoingToPoint() const { return bAim && !Target.IsValid(); }
	/** The voyage moved the world (and this weapon) by Move: move the aim point with it. */
	void ShiftAim(const FVector& Move) { AimPoint += Move; }

private:
	void TickTorpedo(float Dt);
	void TickEnemyTorpedo(float Dt);
	void TickMissile(float Dt);
	void TickMine(float Dt);
	void TickDecoy(float Dt);
	bool Touches(const AActor* A, float MarginCm) const;
	void Detonate(AActor* Victim);
	void UpdateTrail();
	void IgniteBooster();
	/** Missile: the solid booster burns out a few seconds after ignition, is dropped, and the small turbofan
	 *  cruises on with almost no visible exhaust (like a real sea-launched cruise missile). */
	void BoosterBurnout();
	float BoostLeft = 0.f;
	bool bBoosterDone = false;

	/** Missile: booster flame + smoke trail. Spawned in the world (not attached) so the smoke stays after the hit. */
	UPROPERTY(Transient) TObjectPtr<UNiagaraComponent> Trail;
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> Glow;
	/** torpedo: the running pump-jet (a loop that rises in pitch with speed) */
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> RunSound;
	/** missile: the booster's roar, then the turbofan */
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> BoostSound;
	FVector Heading = FVector::ForwardVector;
	FVector AimPoint = FVector::ZeroVector;
	bool bAim = false;
	bool bEnemy = false;
	/** Near the aim point: the nearest ship within ReachCm becomes the target (nullptr if none). */
	AActor* ShipNearAim(float ReachCm) const;
	FVector LastFoam = FVector::ZeroVector;
	float Age = 0.f;
	float Run = 0.f;          // distance travelled (cm)
	float SpeedCms = 0.f;
	int32 Phase = 0;
	float BubbleTimer = 0.f;
	float FoamTimer = 0.f;
};

/** Practice target ship (fictional, unmanned, orange) floating in the harbour basin; also used as a sinking wreck. */
UCLASS()
class MYPROJECT_API ASubTargetActor : public AActor
{
	GENERATED_BODY()

public:
	ASubTargetActor();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;
	/** Start sinking. bBreak: broken in two by an explosion under the keel (bow and stern rise in a V and go down). */
	void Sink(bool bBreak = false);
	/** Set the ship on fire at a world point (a missile hit): flames, a black smoke column and a flickering light. */
	void StartFire(const FVector& WorldAt);
	/** A sinking copy of another ship's look (the AI ships leave the traffic simulation at once). */
	void MakeWreckOf(UStaticMesh* LookMesh, const FVector& Scale);
	bool IsSinking() const { return bSinking; }

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SubTarget") TObjectPtr<UStaticMeshComponent> Mesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SubTarget") FString Label = TEXT("標的船");
	/** v0.32 tests (Sub.SpawnShip): the ship steams on at this velocity (cm/s, world), facing it */
	FVector2D DriftCmS = FVector2D::ZeroVector;

private:
	void UpdateBreak(float Dt, const FVector& P, float Sea);

	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> BowHalf;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> SternHalf;
	UPROPERTY(Transient) TArray<TObjectPtr<UNiagaraComponent>> Fires;
	/** the fire's roar and crackle while it burns */
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> FireSound;
	bool bGroaned = false;
	TWeakObjectPtr<ASubFlashActor> FireLight;
	bool bSinking = false;
	bool bBroken = false;
	bool bWreckOnly = false;
	bool bFiresOut = false;
	float SinkTime = 0.f;
	float Heading = 0.f;
	float FoamTimer = 0.f;
	float HalfLengthCm = 3000.f;
};
