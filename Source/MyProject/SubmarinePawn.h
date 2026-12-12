#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "Blueprint/UserWidget.h"
#include "SubWeapons.h"
#include "CrewMath.h"
#include "SubmarineMath.h"
#include "SubmarinePawn.generated.h"

class UCameraComponent;
class UPointLightComponent;
class USpringArmComponent;
class UStaticMeshComponent;
class UInputAction;
class UInputMappingContext;
class UTextBlock;
class UWaterBodyComponent;
struct FInputActionValue;

/** Modern multi-card CIC HUD for the submarine (helm, sonar contacts, hull/tubes, weapon/alert, mode, crew log, toast). Built in C++. */
UCLASS()
class MYPROJECT_API USubmarineHudWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Helm instrument card (bottom-left): speed/order, heading/rudder, depth/seabed, hull integrity, tubes & kills. */
	void SetHelm(const FString& SpeedStr, const FString& OrderStr, const FString& NavLine, const FString& DepthLine,
		const FString& WeaponStatus, float HullPct, int32 HitsTaken, bool bAlert);
	/** Sonar & contacts card (above helm): sonar header, active ping flag, and up to 4 contact lines (SelectedIdx highlighted). */
	void SetSonar(const FString& Header, bool bActive, const TArray<FString>& Lines, int32 SelectedIdx);
	/** Bottom-centre transient toast notification (hidden when empty). */
	void SetToast(const FString& Text);
	/** Top-centre: weapon in flight or enemy ASW torpedo alert (hidden when empty). */
	void SetWeaponLine(const FString& Line, bool bDanger = false);
	/** Screen-space marker over the selected target / weapon target. */
	void SetMarker(bool bShow, const FVector2D& Pos, const FString& Label);
	/** Bottom-right: the crew's last lines (auto-wrapped inside a glass card). */
	void SetCrewLog(const FString& Text);
	/** Top-right: who commands (AI captain or player XO) and current task. */
	void SetModeLine(const FString& Text, bool bCaptain);
	/** v0.31: the set course line in the helm card (hidden when empty) */
	void SetCourseLine(const FString& Text, bool bKept);
	/** v0.31: screen-space marker where the set course leads on the sea */
	void SetCourseMarker(bool bShow, const FVector2D& Pos, const FString& Label);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UPROPERTY(Transient) TObjectPtr<class UBorder> HelmAccent;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SpeedText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> OrderText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HullText;
	UPROPERTY(Transient) TObjectPtr<class UProgressBar> HullBar;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> NavText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> DepthText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> CourseText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> CourseMarkText;
	UPROPERTY(Transient) TObjectPtr<class UCanvasPanelSlot> CourseMarkSlot;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TubeText;

	UPROPERTY(Transient) TObjectPtr<class UBorder> SonarAccent;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SonarHeaderText;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> ContactTexts;

	UPROPERTY(Transient) TObjectPtr<class UBorder> WeaponCard;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> WeaponText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> MarkText;
	UPROPERTY(Transient) TObjectPtr<class UCanvasPanelSlot> MarkSlot;

	UPROPERTY(Transient) TObjectPtr<class UBorder> CrewCard;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> CrewText;

	UPROPERTY(Transient) TObjectPtr<class UBorder> ModeAccent;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ModeText;

	UPROPERTY(Transient) TObjectPtr<class UBorder> ToastCard;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ToastText;
};

/**
 * Phase 20: the fictional nuclear attack submarine SSN-01 "Abyss", the second vessel the player can command.
 * A pawn of its own (the cruise ship Blueprint is not reused). F2 in port swaps ship <-> submarine
 * (UShipKeyGuideComponent). 20b: surface handling in the harbour; diving, underwater view and weapons come next.
 * Meshes come from SourceArt/Tools/build_submarine.py (/Game/CruiseShip/Meshes/Submarine).
 */
UCLASS()
class MYPROJECT_API ASubmarinePawn : public APawn
{
	GENERATED_BODY()

public:
	ASubmarinePawn();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PawnClientRestart() override;
	virtual void UnPossessed() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/** Phase 20e: fill the weapons (called when the boat is taken over in port). */
	void Replenish();

	// Phase 20f: the world voyage (UShipVoyageComponent drives these while the submarine sails it)
	float SpeedKn() const;
	/** time warp: hold full ahead and turn toward the route's course */
	void VoyageSkipSteer(float Dt, float WantHeadingDeg, float MaxTurnDegS);
	/** entering a harbour (it is shallow): come up to the surface at once and slow down */
	void SurfaceForHarbour();
	/** v0.27: after a jump from the world map: surfaced, stopped, heading Yaw */
	void StopAfterJump(float Yaw);
	/** v0.27: why the boat may not jump now (an enemy torpedo running, an escort hunting it); empty = free */
	FString CombatReason() const;
	/** the harbour's practice targets go with the harbour (hidden on the open sea) */
	void SetHarbourShown(bool bShown);
	/** Phase 20h: other (fictional) submarines lying along the quay of a naval port. Berth / Quay = the harbour's berth and
	 *  QuayB (berth x, quay face y, quay half length; cm). bShow false removes them. */
	void SetMooredBoats(bool bShow, const FVector& Berth, const FVector& Quay);
	int32 NumMooredBoats() const { return MooredBoats.Num(); }
	/** the voyage moved the boat (open-sea re-centring or arrival): weapons in flight, wrecks and the weapon camera move too */
	void ShiftWithBoat(const FVector& Move, bool bTurned);

	// Phase 20i: escort destroyers & enemy ASW torpedo counter-attack
	bool IsActiveSonarOn() const { return PingTimer > 0.f; }
	bool FiredRecently() const { return RecentFireTimer > 0.f; }
	void OnEnemyTorpedoHit(const FVector& At);
	/** Apply hull damage from any source (torpedo hit, nearby underwater blast, deep water pressure, high-speed collision). */
	void ApplyHullDamage(float Pct, const TCHAR* Reason, bool bQuiet = false, bool bCountHit = true);
	void SpawnEscorts(int32 Count = 2, float BaseDistM = 4500.f, bool bHunting = false);
	void ClearEscorts();

	// Phase 21a: the crew's orders (the keys, Crew.Say / Crew.Cmd and later the local AI all come in here)
	/** Checks one order against the boat's state and carries it out. Returns what the crew says back (the readback, or why
	 *  it cannot be done); the line is also shown and logged as "Crew:". */
	FString ExecuteCrewCommand(const CrewMath::FCmd& C);
	CrewMath::FBoatState CrewState() const;
	/** the captain's sentence to the local AI; its orders are checked and carried out like any other */
	void AskCrewAI(const FString& Text, const FString& Heard = FString());
	/** the captain's order as text (typed with Crew.Say, or heard): set phrases first, the local AI for the rest.
	 *  Heard: what speech recognition wrote, when Text is that with misheard order words put back */
	void CaptainOrder(const FString& Text, const FString& Heard = FString());
	/** 21e: what the ears made of the captain's voice (Q, or Crew.Hear) */
	void OnCaptainHeard(bool bOk, const FString& Heard, const FString& Fixed, double Ms);
	/** starts the local AI (llama-server) and gives it the crew's prompt to read ahead */
	void StartCrewAI();
	/** 「針路 090、速力 12 ノット、深さ 150 m …」 */
	FString StatusReport() const;
	/** a line from a crew member: shown on screen and logged (21b puts it in the crew log panel) */
	void CrewSay(const TCHAR* Who, const FString& Line);
	/** the helmsman is holding a heading (an order to a heading; cleared by the A / D / X keys) */
	bool IsHoldingHeading() const { return bHeadingHold; }
	float HeldHeadingDeg() const { return HoldHeadingDeg; }
	/** for the AI's relative orders: the heading now (0..360), the ordered depth, and the bearing of contact S<No> (-1 if none) */
	float CrewHeadingNow() const { return FMath::Fmod(HeadingDeg + 360.f, 360.f); }
	/** v0.31: the set course (設定針路) now: the world map's destination (the route or a point at sea), else the heading the
	 *  captain made the set course by voice. OutKm < 0 = no distance (a heading only). OutName: the port, 「設定地点」, or empty. */
	bool SetCourseNow(float& OutDeg, float& OutKm, FString& OutName) const;
	/** whether the helmsman keeps the set course (on with a new destination or 「設定針路をとれ」, off with the A / D keys) */
	bool IsKeepingSetCourse() const { return bKeepSetCourse; }
	float CrewOrderedDepth() const { return DepthOrderM; }
	float CrewContactBearing(int32 No) const;

	// Phase 21f: two modes and tasks (SubmarineCrew.cpp). K: the AI captain commands / the player commands (the XO mode).
	bool IsCaptainMode() const { return bCaptainMode; }
	void SetCaptainMode(bool bOn);
	CrewMath::ETask CurrentCrewTask() const { return CrewTask; }
	/** 「哨戒」「S3 を追尾」…, empty when no task */
	FString CrewTaskText() const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Submarine") TObjectPtr<UStaticMeshComponent> Hull;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Submarine") TObjectPtr<USpringArmComponent> Arm;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Submarine") TObjectPtr<UCameraComponent> ChaseCam;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Submarine") TObjectPtr<UCameraComponent> SailCam;
	/** Film fill light for the dark sea: a soft moonlight-coloured light some 30 m above the boat, on only while a camera
	 *  of the boat is under the sea and the light from the surface is weak, so the hull's back and shoulders still read. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Submarine") TObjectPtr<UPointLightComponent> NightFill;
	/** Brightest the fill light gets (candela), in a moonless night. Sub.NightFill scales it (0 = off). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Submarine") float NightFillCandela = 30000.f;

	/** Height of the hull axis below the water surface when surfaced (cm): the deck stays about 2.4 m above the water. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Submarine") float SurfacedAxisDepthCm = 300.f;
	/** How much of the wave slope the hull follows (0..1; a long heavy hull smooths the short waves). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Submarine") float WaveFollow = 0.6f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Submarine") float LookSensitivity = 0.2f;

	/** Engine order -3..+3 (full astern .. full ahead). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Submarine|State") int32 Order = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Submarine|State") float SpeedMs = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Submarine|State") float RudderDeg = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Submarine|State") float RudderOrderDeg = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Submarine|State") bool bSailView = false;
	/** Depth of the hull axis below the mean sea level (m); 20c drives it, 20b keeps the boat surfaced. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Submarine|State") float DepthM = 0.f;
	/** 20j: the thermal layer of this stretch of open sea (m); below it the escorts' hull sonar hears far less */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Submarine|State") float LayerDepthM = 120.f;
	/** 20j: on the open sea, where escort patrols come and go */
	bool IsOnPatrolSea() const { return bPatrolSea; }
	/** dev / tests (Sub.Patrol): the next escort patrol comes now */
	void PatrolNow() { EscortPatrolT = 0.f; }
	/** 20c: ordered depth (R deeper / F shallower through SubmarineMath::DepthStop), dive angle (positive = bow down),
	 *  emergency blow (Z), and the sea floor under the boat (m below mean sea level, or a large number when none). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Submarine|State") float DepthOrderM = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Submarine|State") float DivePitchDeg = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Submarine|State") bool bEmergencyBlow = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Submarine|State") float SeabedDepthM = 10000.f;
	/** 20i: hull integrity (100% -> 0% on enemy torpedo hits; auto emergency blow & field repair at 0%). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Submarine|State") float HullIntegrity = 100.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Submarine|State") int32 HitsTaken = 0;
	float RecentFireTimer = 0.f;
	// 20j: escort patrols on the open sea (a group now and then, far off; not one waiting at every harbour mouth)
	bool bPatrolSea = false;
	float EscortPatrolT = 0.f;
	int32 EscortGroups = 0;
	void UpdateEscortPatrols(float Dt);

	// ---- Phase 20e: weapons and sensors (fictional; see Prompts/Phase20_Submarine.md 1.2)
	/** Reload torpedoes / mines in the torpedo room (the 4 tubes are loaded on top of this). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Submarine|Weapons") int32 TorpedoStock = 16;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Submarine|Weapons") int32 MissilesLeft = 12;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Submarine|Weapons") int32 DecoysLeft = 8;
	/** Ammunition never runs out (user's decision, 12-06): torpedoes, missiles and decoys are not counted down. The tubes
	 *  still take TubeReloadS to reload, and the twelve VLS hatches are used in turn. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Submarine|Weapons") bool bUnlimitedAmmo = true;
	int32 MissileShots = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Submarine|Weapons") float TubeReloadS = 20.f;
	/** Passive sonar range (km): bow + flank arrays, and the towed array below 12 kn. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Submarine|Sensors") float PassiveRangeKm = 15.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Submarine|Sensors") float TowedArrayRangeKm = 30.f;

private:
	void BuildParts();
	void BuildInput();
	float WaterZAt(const FVector& P) const;
	void Float(float Dt);
	void AnimateParts(float Dt);
	void UpdateHud();

	void OnOrderUp(const FInputActionValue& V);
	void OnOrderDown(const FInputActionValue& V);
	void OnRudder(const FInputActionValue& V);
	void OnRudderCentre(const FInputActionValue& V);
	void OnCamera(const FInputActionValue& V);
	void OnLook(const FInputActionValue& V);
	/** 20c: R / F / Z */
	void OnDeeper(const FInputActionValue& V);
	void OnShallower(const FInputActionValue& V);
	void OnEmergencyBlow(const FInputActionValue& V);
	/** depth of the sea floor below mean sea level (m) at P; a large number where there is none */
	float FloorDepthM(const FVector& P, float SeaZ) const;
	void TraceForTest(float Dt);
	bool TestLookPitch(float& OutPitch) const;
	void UpdateNightFill(bool bUnder);
	float NightDark = 0.f;
	/** Rain and snow do not fall under the sea: the weather's NS_Rain / NS_Snow are hidden while a boat camera is under. */
	void HideWeatherUnderwater(bool bUnder);
	bool bWeatherHidden = false;   // 0 = daylight under the sea .. 1 = a moonless night (set by UpdateNightFill)
	TArray<TWeakObjectPtr<class UNiagaraComponent>> CachedWeatherFx;
	double WeatherFxScanT = -10.0;
	mutable TArray<TWeakObjectPtr<class UDirectionalLightComponent>> CachedDirLights;
	mutable double DirLightsScanT = -10.0;
	mutable TArray<TWeakObjectPtr<AActor>> CachedWaterBodies;
	void AddIgnoredWaterBodies(struct FCollisionQueryParams& Q) const;
	TArray<float> HullClearanceNow;
	TArray<float> HullClearanceNext;
	float ShipCollisionScanT = 0.f;
	float TraceTimer = 0.f;
	/** underwater post-process on the boat's own cameras (chase / sail) when they are below the surface */
	void UpdateBoatUnderwater();
	class UMaterialInstanceDynamic* GetUnderwaterMID();
	/** sea surface above Eye and the light left at its depth, for M_PP_Underwater */
	void SetUnderwaterParams(const FVector& Eye);
	/** let the camera's exposure open up under the sea (darker with depth); cleared above it */
	void SetUnderwaterExposure(struct FPostProcessSettings& PP, bool bUnder, const FVector& Eye) const;
	bool bBoatUnderLogged = false;
	int32 SavedWaterUnderwaterPP = -1;   // r.Water.EnableUnderwaterPostProcess before the boat took over (restored in EndPlay)
	UPROPERTY(Transient) TObjectPtr<UInputAction> DeeperAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> ShallowerAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> BlowAction;
	float FloorWarnCooldown = 0.f;
	float DepthWarnCooldown = 0.f;
	float PressureWarnCooldown = 0.f;
	float GroundingCooldown = 0.f;
	float ShipCollisionCooldown = 0.f;
	/** hull probes against quays, land, the sea floor and ships: how far (0..1) each probe line gets from the centreline
	 *  to the hull's outline, for the boat placed at Loc with heading HeadingDeg (1 = free) */
	void HullClearance(const FVector& Loc, float Heading, TArray<float>& Out) const;
	float ContactCooldown = 0.f;
	/** wheel press (middle mouse button) held: the mouse swings the chase camera all the way round the boat; released: it eases back astern */
	void OnOrbit(const FInputActionValue& V);
	void UpdateOrbit(float Dt);
	UPROPERTY(Transient) TObjectPtr<UInputAction> OrbitAction;
	bool bOrbitHeld = false;
	float OrbitYaw = 0.f;
	float OrbitPitch = -12.f;
	/** chase camera distance when nothing is in the way (cm); quays, land and ships pull it in (UpdateOrbit) */
	float ChaseArmLength = 17000.f;
	void OnTorpedo(const FInputActionValue& V);
	void OnMissile(const FInputActionValue& V);
	void OnDecoy(const FInputActionValue& V);
	void OnMine(const FInputActionValue& V);
	void OnNextTarget(const FInputActionValue& V);
	void OnPing(const FInputActionValue& V);
	void OnWarp(const FInputActionValue& V);
	/** 20k: L - the sonar operator's headphones on the chosen contact (SubmarineSonar.cpp) */
	void OnListen(const FInputActionValue& V);
	/** 9: fast-forward ×1/×2/×4/×8 like the cruise ship (global time dilation). Paused while an enemy torpedo is
	 *  running, an escort is hunting, past test depth or blowing, or while the world map fast-forwards the voyage. */
	void UpdateTimeWarp();
	float TimeWarp = 1.f;
	FString WarpPause;          // why it is paused (empty = running)
	/** Aim: fire at that point (an order by bearing and range) instead of the selected target. */
	void FireFromTube(ESubWeapon Kind, const FVector* Aim = nullptr);
	/** v0.31: shots waiting for the tube drill (「S3 と S5 に魚雷」): each keeps the target chosen when it was ordered */
	struct FTubeShot
	{
		ESubWeapon Kind = ESubWeapon::Torpedo;
		bool bAim = false;
		FVector Aim = FVector::ZeroVector;
		TWeakObjectPtr<AActor> Target;
	};
	TArray<FTubeShot> TubeQueue;
	/** loaded tubes not yet spoken for by the drill in progress or the queue */
	int32 TubesUnclaimed() const;
	void StartTubeDrill(const FTubeShot& Shot);
	/** Vertical launch: at the selected target, or at Aim when given. */
	void FireMissile(const FVector* Aim);
	/** The point BearingDeg (true) and Km from the boat, on the sea surface. */
	FVector AimPointAt(float BearingDeg, float Km) const;
	bool bPendingAim = false;
	FVector PendingAim = FVector::ZeroVector;
	void UpdateWeapons(float Dt);
	void UpdateSonar();
	// 20k: listening and identifying contacts by their sound (SubmarineSonar.cpp)
	/** signal excess (dB) of A on our passive sonar now */
	float SonarExcessDb(const AActor* A) const;
	/** what kind of noise A makes, and how fast it goes (kn) */
	static SubmarineMath::ESonarClass SonarClassOf(const AActor* A, float& OutKn);
	/** the contact's name as far as the sonar knows it: 不明 / 商船 / タンカー ... */
	FString ContactClassText(const AActor* A) const;
	void UpdateClassification(float IntervalS);
	/** 20l: bearings every 5 s, solved for range, course and speed (SubmarineMath::SolveTma) */
	void UpdateTma(float IntervalS);
	/** passive range: the TMA estimate, or "―" until our own leg change makes it solvable */
	FString PassiveRangeText(const AActor* A) const;
	/** the TMA estimate of A's range (m) now; false when not solved */
	bool TmaRangeM(const AActor* A, float& OutM, float* OutErr = nullptr) const;
	/** the plotted track of A now: position relative to us (m), velocity (m/s), quality; false when no plot */
	bool TmaPlot(const AActor* A, FVector2D& OutRel, FVector2D& OutVel, int32& OutQ) const;
	/** 20l: the captain's TMA legs - true (and the heading) while a leg across the line of sight is wanted for A */
	bool TmaLegHeadingFor(AActor* A, float BaseDeg, float OffsetDeg, float Dt, float& OutDeg);
	TWeakObjectPtr<AActor> TmaLegFor;
	int32 TmaLegNo = 0;
	float TmaLegLeftS = 0.f;
	float TmaLegBaseDeg = 0.f;
	/** contacts the boat has already weaved for on the way to port (it gives up after 4 legs) */
	TSet<int32> TmaWeaveDone;
	FVector2D TrackPos = FVector2D::ZeroVector;   // our own track (m) that does not jump with the voyage's re-centring
	FVector LastTrackLoc = FVector::ZeroVector;
	bool bHaveTrack = false;
	float TmaClock = 0.f;
	void UpdateListening(float Dt);
	void StopListening();
	bool bListening = false;
	float WhaleT = 60.f;
	float WhaleLeftS = 0.f;
	FName ListenSoundName;
	TMap<const AActor*, float> SonarExcess;
	UPROPERTY(Transient) TObjectPtr<class UAudioComponent> ListenTarget;
	UPROPERTY(Transient) TObjectPtr<class UAudioComponent> ListenSea;
	UPROPERTY(Transient) TObjectPtr<class UAudioComponent> ListenFlow;
	UPROPERTY(Transient) TObjectPtr<class UAudioComponent> ListenPlant;
	UPROPERTY(Transient) TObjectPtr<class UAudioComponent> ListenWhale;
	FName ListenSeaName;
	UPROPERTY(Transient) TObjectPtr<UInputAction> ListenAction;
	void SpawnPracticeTargets();
	bool IsOpenWater(const FVector& P) const;
	void Say(const FString& Msg);
	/** Dev / film (CVar Sub.Watch): look at the target from a camera near it. */
	void WatchTarget(AActor* T);
	/** Weapon camera (G, and automatically in Sub.Watch film mode): follows the last torpedo / missile in flight.
	 *  In film mode it cuts to the target camera ~2 s before the hit. After a hit it holds 4 s, then returns. */
	void StartFollow(AActor* Weapon, AActor* Tgt);
	void StopFollow(bool bBackToBoat);
	void UpdateFollowCam(float Dt);
	void OnFollow(const FInputActionValue& V);
	float WatchMeters() const;
	ACameraActor* EnsureWatchCam(const FVector& At);
	TWeakObjectPtr<AActor> LastWeapon;
	TWeakObjectPtr<AActor> FollowWeapon;
	TWeakObjectPtr<AActor> FollowTarget;
	FVector FollowPrev = FVector::ZeroVector;
	FVector FollowDir = FVector::ForwardVector;
	FVector FollowLast = FVector::ZeroVector;
	float FollowHold = 0.f;
	bool bFollowing = false;
	bool bFollowTorpedo = false;
	/** G turns the weapon camera on: from then on each torpedo / missile is followed. */
	bool bWeaponCam = false;
	/** Torpedo with the weapon camera: the tube door opens first (camera under the sea by the bow), then it fires. */
	void LaunchFromTube(int32 Tube, ESubWeapon Kind);
	int32 PendingTube = INDEX_NONE;
	float PendingT = 0.f;
	/** The firing drill of a tube (FireFromTube): 0 flood, 1 equalise, 2 open the muzzle door, then fire.
	 *  Each step plays its sound at the tube; PendingT counts down to the next step. */
	int32 PendingStage = 0;
	void AdvanceTubeDrill();
	/** after the shot: the muzzle door shuts and the tube drains (counts down per tube) */
	float DrainT[4] = { 0.f, 0.f, 0.f, 0.f };
	/** tube sounds play at the muzzle door */
	FVector TubeDoorWorld(int32 Tube) const;
	ESubWeapon PendingKind = ESubWeapon::Torpedo;
	TWeakObjectPtr<AActor> PendingTarget;
	/** door shot / torpedo run under the sea, rising out of the water near the target */
	bool bDoorShot = false;
	bool bUnderwaterRun = false;
	float RiseT = 0.f;
	float DoorAmt[4] = { 0.f, 0.f, 0.f, 0.f };
	void SetUnderwaterLook(bool bOn);
	/** target marker and the weapon line (every frame) */
	void UpdateTargetMarker();
	/** guide line in the scene: weapon -> its target while one runs, else bow -> the selected contact (N hides it) */
	void UpdateGuideLine();
	void OnGuide(const FInputActionValue& V);
	bool bGuide = true;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> GuideSegs;
	UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> GuideMID;
	UPROPERTY(Transient) TObjectPtr<UInputAction> GuideAction;
	FString RangeText(float Cm, bool bExact) const;
	float WaterLightLux() const;
	UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> UnderwaterMID;
	/** Deep or dark sea: the boat's lines are drawn in colour (M_PP_SubOutline, after tonemapping, from custom depth). */
	UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> OutlineMID;
	/** film look: the hull wets on surfacing and in rain, then dries (M_SubHull "Wetness", "SeaLevelZ") */
	UPROPERTY(Transient) TArray<TObjectPtr<class UMaterialInstanceDynamic>> HullMIDs;
	bool bHullMIDsMade = false;
	float HullWetness = 0.f;
	float HullWetT = 0.f;
	void UpdateHullWetness(float Dt);
	bool bOutlineMeshes = false;
	/** How dark the water around the camera is (0 day near the surface .. 1 no light), from SetUnderwaterParams. */
	float DeepDark = 0.f;
	void UpdateOutline(bool bUnder);
	UPROPERTY(Transient) TObjectPtr<UInputAction> FollowAction;
	UPROPERTY(Transient) TObjectPtr<class ACameraActor> WatchCam;

	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> SailPlanes;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Fins;
	UPROPERTY(Transient) TObjectPtr<UStaticMeshComponent> Rotor;
	UPROPERTY(Transient) TObjectPtr<USubmarineHudWidget> Hud;
	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> Mapping;
	UPROPERTY(Transient) TObjectPtr<UInputAction> OrderUpAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> OrderDownAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> RudderAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> RudderCentreAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> CameraAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> LookAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> TorpedoAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> MissileAction;
	/** 21e: Q held = the captain speaks (push to talk) */
	UPROPERTY(Transient) TObjectPtr<UInputAction> TalkAction;
	bool bTalking = false;
	void OnTalk(const FInputActionValue& V);
	UPROPERTY(Transient) TObjectPtr<UInputAction> DecoyAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> MineAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> NextTargetAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> PingAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> WarpAction;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> TubeDoors;
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Hatches;
	UPROPERTY(Transient) TArray<TObjectPtr<AActor>> PracticeTargets;
	UPROPERTY(Transient) TArray<TObjectPtr<AActor>> MooredBoats;
	/** after a voyage teleport the chase camera's lag is switched off for a frame (no 2 km swoop) */
	int32 SnapCameraFrames = 0;
	TArray<TWeakObjectPtr<AActor>> Contacts;
	TWeakObjectPtr<AActor> Selected;
	float TubeReload[4] = { 0.f, 0.f, 0.f, 0.f };
	float DoorOpen[4] = { 0.f, 0.f, 0.f, 0.f };
	float HatchOpen[12] = { 0.f };
	float PingTimer = 0.f;
	/** while the active sonar is on (PingTimer) it pings every few seconds; each contact echoes after the round trip */
	float NextPingT = 0.f;
	void SendPing();
	float SonarTimer = 0.f;
	float MsgTimer = 0.f;
	FString Msg;
	bool bTargetsSpawned = false;
	TWeakObjectPtr<UWaterBodyComponent> Water;
	/** Phase 20 look: bow spray (NS_BowSpray) and the wake drawn into the sea's foam map. */
	UPROPERTY(Transient) TObjectPtr<class UNiagaraComponent> BowSpray;
	/** film look: water running off the deck and the sail as the boat comes up (NS_BowSpray along the hull edges) */
	UPROPERTY(Transient) TArray<TObjectPtr<class UNiagaraComponent>> DeckWash;
	float DeckDrainT = 0.f;
	/** after coming up the chase camera holds a close quarter view (deck wash, wet hull) before easing out to ChaseArmLength */
	float SurfaceViewT = 0.f;
	bool bWasUnder = false;
	float WashFoamT = 0.f;
	void UpdateDeckWash(float Dt, const FVector& P, const FVector& Fwd, const FVector& Right);
	FVector LastStern = FVector::ZeroVector;
	bool bHaveWake = false;
	float WakeTimer = 0.f;
	float HeadingDeg = 0.f;
	float PitchDeg = 0.f;
	float RollDeg = 0.f;
	float RotorAngle = 0.f;
	float LookYaw = 0.f;
	float LookPitch = -5.f;
	float HudTimer = 0.f;
	bool bRudderHeld = false;
	// Phase 21a: the helmsman's heading hold
	bool bHeadingHold = false;
	float HoldHeadingDeg = 0.f;
	int32 HoldTurn = 0;
	bool bHoldReported = true;
	void SteerToHeld(float Dt);
	// v0.31: the set course (設定針路) and the helmsman's turn on the rudder for a voice order
	bool bKeepSetCourse = false;
	float ManualCourseDeg = -1.f;
	bool bHelmTurn = false;          // turning on the rudder taken (the readback named it), until steady
	float HelmTurnRudderDeg = 0.f;
	bool bCourseLeft = false;        // a task took the boat off the set course: 「…にもどします」 when it ends
	// v0.32: the passage to a destination: on the surface by the coast / among ships, dived in open empty water
	bool bTransitSurfaced = false;
	bool bTransitSaid = false;
	float TransitCheckT = 0.f;
	float TransitLandKm = 1e9f;
	int32 TransitShipsNear = 0;
	float AvoidOffDeg = 0.f;
	int32 AvoidContactNo = 0;
	float AvoidMinRangeM = 1e9f;   // how close the ship kept clear of came
	float AvoidHeadDeg = 0.f;      // the heading an alteration holds
	static constexpr float ShipStrikeDepthM = 22.f;   // shallower than this a ship's hull can strike the boat
	/** v0.32/0.33: the heading that keeps clear of the ships seen (the set course when none comes near); speaks and logs */
	float AvoidShipsHeading(float CourseDeg);
	FString CourseKey;               // what the set course leads to: a new one makes the helmsman take it
	float CourseCheckT = 0.f;
	/** Order a turn to WantDeg on the rudder (the readback: 「面舵 15 度、針路 123 にもどします」). Turn: +1 right, -1 left, 0 shorter. */
	FString BeginHelmTurn(float WantDeg, int32 Turn, const TCHAR* Verb);
	void UpdateSetCourse(float Dt);
	void UpdateCourseLine();
	UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> CourseSegs;
	UPROPERTY(Transient) TObjectPtr<class UMaterialInstanceDynamic> CourseMID;

	// Phase 21b: numbered sonar contacts and the crew's own reports (SubmarineCrew.cpp)
	struct FCrewContact
	{
		TWeakObjectPtr<AActor> Actor;
		int64 Key = 0;
		int32 No = 0;            // S1, S2 ... never reused
		float LostS = 0.f;
		float LastRangeCm = 0.f;
		bool bClosingSaid = false;
		bool bSeen = false;
		/** 21f: the contact itself heads for us (its own motion, not ours), for the AI captain */
		FVector LastPos = FVector::ZeroVector;
		FVector2D VelMs = FVector2D::ZeroVector;   // v0.32: its own velocity (m/s), for keeping clear of it
		bool bApproaching = false;
		/** 20k: what the sonar has made of it (0 unknown, 1 kind, 2 type) and the listening it took */
		float ExcessDb = 0.f;
		float ClassS = 0.f;
		int32 Stage = 0;
		/** 20l: bearings for target motion analysis, the latest solution and what has been reported */
		TArray<SubmarineMath::FTmaObs> Tma;
		float TmaNextT = 0.f;
		SubmarineMath::FTmaSolution TmaSol;
		float TmaSolT = 0.f;
		int32 TmaQ = 0;
		int32 TmaQSaid = 0;
		float HeldS = 0.f;
		bool bLegHintSaid = false;
		FVector2D LastRel = FVector2D::ZeroVector;   // where it was from us at the last bearing (a jump resets the plot)
		float PrevRawRangeM = 0.f;
		int32 LowCount = 0;
	};
	struct FCrewLine
	{
		double T = 0.0;
		FString Text;
	};
	TArray<FCrewContact> CrewContacts;
	int32 NextContactNo = 1;
	/** the crew's lines (also what the local AI will read as the recent talk) */
	TArray<FCrewLine> CrewLog;
	static constexpr int32 CrewLogLines = 6;
	int32 ContactNo(const AActor* A) const;
	AActor* ContactByNo(int32 No) const;
	AActor* NextContact() const;
	/** 「S3 タンカー」 */
	FString ContactLabel(const AActor* A) const;
	FString CrewLogText() const;
	void UpdateCrewContacts(float IntervalS);
	void UpdateCrewReports(float Dt);
	/** time warp: the crew keeps quiet */
	bool CrewQuiet() const;
	float LastSkipSteerT = -100.f;
	float ReportedDepthOrderM = 0.f;
	bool bDepthReported = true;
	int32 ReportedOrder = 0;
	bool bSpeedReported = true;
	// Phase 21c: the local AI (UCrewAISubsystem) reads what the set phrases cannot
	/** the boat's state as compact JSON for the AI (heading, speed, depth, numbered contacts...) */
	FString CrewStateJson(bool bTactical = false) const;
	int32 LastCrewAIState = -1;
	// Phase 21f
	bool bCaptainMode = false;
	CrewMath::ETask CrewTask = CrewMath::ETask::None;
	TWeakObjectPtr<AActor> TaskTarget;
	bool bTaskByCaptain = false;
	FVector PatrolLegStart = FVector::ZeroVector;
	float PatrolFirstDeg = 0.f;
	int32 PatrolLeg = 0;
	bool bFollowReported = false;
	float CaptainThinkT = 0.f;
	/** after the player's own key or order the AI captain leaves the boat to them for a while */
	float CaptainPauseT = 0.f;
	/** 20i + 21f: AI captain automatic decoy cooldown and torpedo-evasion state */
	float CaptainDecoyCooldown = 0.f;
	bool bCaptainTorpEvading = false;
	float AutoFireCooldown = 0.f;
	TWeakObjectPtr<AActor> AskedFireAt;
	float TaskDiveDepthM = 40.f;
	float DiveOutHeadingDeg = 0.f;
	float DiveOutCheckT = 0.f;
	float ChooseOpenWaterHeading() const;
	void StartCrewTask(CrewMath::ETask Task, AActor* Target, bool bByCaptain);
	void StopCrewTask(const TCHAR* Why);
	void UpdateCrewTask(float Dt);
	void UpdateCaptain(float Dt);
	/** a key from the player: any task stops, and the AI captain waits */
	void PlayerTakesOver();
	AActor* NearestContact(float* OutKm = nullptr, bool* bOutClosing = nullptr) const;
	void OnCaptainModeKey(const FInputActionValue& V);
	UPROPERTY(Transient) TObjectPtr<UInputAction> ModeAction;

	// v0.24: the tactical layer (SubmarineCrew.cpp). Captain mode with standing orders: the local AI decides on events and
	// every 30 s, C++ checks each order and the reflexes (torpedo, crush depth, collisions, no unauthorised firing) always
	// win; without the AI, or after it fails, the rule captain above runs. XO mode: on events the XO proposes one plan
	// (checked orders, never free text) and waits ~20 s for 「よし、やれ」/「却下」; any key or new order withdraws it.
public:
	/** the captain's standing orders for the AI captain (「見つからないよう隠密で釜山へ」); empty = none */
	void SetMissionIntent(const FString& Text);
	/** something happened that the tactical layer should look at (also Crew.Event) */
	void RaiseTacticalEvent(const FString& What);
	bool HasProposal() const { return ProposalT > 0.f && ProposalCmds.Num() > 0; }
private:
	FString MissionIntent;
	TArray<CrewMath::FCmd> ProposalCmds;
	FString ProposalText;
	float ProposalT = 0.f;
	float ProposalCooldown = 0.f;
	float TacticalSinceS = 0.f;
	float TacticalFailT = 0.f;
	float TacticalScanT = 0.f;
	FString TacticalEvent;
	bool bTacticalBusy = false;
	bool bAICaptainIssuing = false;
	bool bExecutingProposal = false;
	bool bTorpProposed = false;
	bool bWasShallow = true;
	bool bTacticalScanInit = false;
	TSet<int32> EscortEventSaid;
	TSet<int32> InRangeEventSaid;
	TArray<FString> TacticalHistory;
	/** captain mode, standing orders, the AI ready and not in its pause after a failure */
	bool TacticalCaptainActive() const;
	void UpdateTactical(float Dt);
	void AskTactical(const FString& Event);
	void OnTacticalReply(const FString& Event, const FString& Content, bool bCaptainRole);
	void SetProposal(const FString& Text, const TArray<CrewMath::FCmd>& Cmds);
	void ClearProposal(const TCHAR* Why);
	void AnswerProposal(bool bYes);
};
