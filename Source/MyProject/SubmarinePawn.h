#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "Blueprint/UserWidget.h"
#include "SubWeapons.h"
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

/** Bottom-left instrument panel of the submarine (speed, order, heading, rudder, depth). Built in C++. */
UCLASS()
class MYPROJECT_API USubmarineHudWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetLines(const FString& Big, const FString& Small);
	/** top centre: the weapon in flight (target, distance to go, time to impact) */
	void SetWeaponLine(const FString& Line);
	/** a marker over the target on screen, with its name and distance */
	void SetMarker(bool bShow, const FVector2D& Pos, const FString& Label);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UPROPERTY(Transient) TObjectPtr<UTextBlock> BigText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SmallText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> WeaponText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> MarkText;
	UPROPERTY(Transient) TObjectPtr<class UCanvasPanelSlot> MarkSlot;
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
	/** the harbour's practice targets go with the harbour (hidden on the open sea) */
	void SetHarbourShown(bool bShown);
	/** Phase 20h: other (fictional) submarines lying along the quay of a naval port. Berth / Quay = the harbour's berth and
	 *  QuayB (berth x, quay face y, quay half length; cm). bShow false removes them. */
	void SetMooredBoats(bool bShow, const FVector& Berth, const FVector& Quay);
	int32 NumMooredBoats() const { return MooredBoats.Num(); }
	/** the voyage moved the boat (open-sea re-centring or arrival): weapons in flight, wrecks and the weapon camera move too */
	void ShiftWithBoat(const FVector& Move, bool bTurned);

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
	/** 20c: ordered depth (R deeper / F shallower through SubmarineMath::DepthStop), dive angle (positive = bow down),
	 *  emergency blow (Z), and the sea floor under the boat (m below mean sea level, or a large number when none). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Submarine|State") float DepthOrderM = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Submarine|State") float DivePitchDeg = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Submarine|State") bool bEmergencyBlow = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Submarine|State") float SeabedDepthM = 10000.f;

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
	void FireFromTube(ESubWeapon Kind);
	void UpdateWeapons(float Dt);
	void UpdateSonar();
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
	UPROPERTY(Transient) TObjectPtr<UInputAction> DecoyAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> MineAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> NextTargetAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> PingAction;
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
};
