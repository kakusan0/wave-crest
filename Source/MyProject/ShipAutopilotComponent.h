#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ShipAutopilotComponent.generated.h"

class ARoutePlanner;

/**
 * Autopilot for BP_CruiseShip (Phase 11).
 * It only writes the same inputs the player uses (telegraph order, rudder order, bow thruster), so the ship
 * moves exactly as under manual control. Any player input on a channel takes that channel back at once.
 */
UCLASS(ClassGroup = (CruiseShip), meta = (BlueprintSpawnableComponent))
class MYPROJECT_API UShipAutopilotComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UShipAutopilotComponent();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// ---------------------------------------------------------------- tuning
	/** Turn rate commanded per degree of heading error (deg/s per deg). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Autopilot|Tuning") float HeadingGain = 0.06f;
	/** Rudder degrees per deg/s of turn-rate error (damping, stops overshoot). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Autopilot|Tuning") float RateGain = 25.f;
	/** Fraction of the ship's max turn rate the autopilot may use. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Autopilot|Tuning") float MaxTurnShare = 0.8f;
	/** Speed band (kn) inside which the telegraph is not changed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Autopilot|Tuning") float SpeedBandKn = 0.4f;
	/** Look-ahead distance (m) of the line-of-sight track guidance. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Autopilot|Tuning") float LookAheadM = 700.f;
	/** Integral gain on cross-track error (wind/current correction), deg per m*s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Autopilot|Tuning") float CrossTrackIGain = 0.0006f;
	/** Distance to the berth (m) at which automatic docking takes over from route following. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Autopilot|Tuning") float DockStartM = 900.f;
	/** Distance before the berth (m) of the approach point on the berth line. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Autopilot|Tuning") float ApproachPointM = 450.f;
	/** Seconds of predicted track checked for shoals. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Autopilot|Tuning") float LookAheadS = 120.f;
	/** Steer away from shoals automatically (otherwise only warn and suggest). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Autopilot|Tuning") bool bAutoAvoid = false;
	/** Cross-track error (m) at which route following gives up and asks for manual control. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Autopilot|Tuning") float GiveUpXteM = 600.f;

	// ---------------------------------------------------------------- state
	/** 0 all manual, 1 heading+speed, 2 + route, 3 + docking. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Autopilot") int32 AssistLevel = 3;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Autopilot") bool bHeadingHold = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Autopilot") bool bSpeedHold = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Autopilot") bool bRouteFollow = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Autopilot") bool bAutoDock = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Autopilot") bool bEtaMode = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Autopilot") float TargetHeading = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Autopilot") float TargetSpeedKn = 0.f;
	/** 0 none, 1 approach, 2 slow and align, 3 final, 4 stopped. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Autopilot") int32 DockStage = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Autopilot") float TimeWarp = 1.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Autopilot") bool bDebugDraw = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Autopilot") FString StatusText;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Autopilot") FString WarnText;
	/** Reward multiplier for this voyage: manual docking pays more, automatic docking less. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Autopilot") float RewardMul = 1.1f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Autopilot") bool bAutoDockUsed = false;

	// ---------------------------------------------------------------- commands
	UFUNCTION(BlueprintCallable, Category = "Autopilot") void ToggleHeadingHold();
	UFUNCTION(BlueprintCallable, Category = "Autopilot") void ToggleSpeedHold();
	UFUNCTION(BlueprintCallable, Category = "Autopilot") void ToggleRouteFollow();
	UFUNCTION(BlueprintCallable, Category = "Autopilot") void ToggleAutoDock();
	UFUNCTION(BlueprintCallable, Category = "Autopilot") void ToggleEtaMode();
	UFUNCTION(BlueprintCallable, Category = "Autopilot") void AllOff();
	UFUNCTION(BlueprintCallable, Category = "Autopilot") void CycleAssistLevel();
	UFUNCTION(BlueprintCallable, Category = "Autopilot") void CycleTimeWarp();
	UFUNCTION(BlueprintCallable, Category = "Autopilot") void ToggleDebug();

private:
	float Num(FName Prop, float Default = 0.f) const;
	void SetNum(FName Prop, float Value);
	FVector VecProp(FName Prop) const;
	UObject* ObjProp(FName Prop) const;
	ARoutePlanner* Route() const;
	float HeadingDeg() const;
	float SpeedKn() const { return Num(TEXT("SpeedKnots")); }
	int32 MissionState() const { return FMath::RoundToInt(Num(TEXT("MissionState"))); }

	void DetectOverride();
	void SteerTo(float CourseDeg, float DeltaTime);
	void HoldSpeed(float Kn);
	void FollowRoute(float DeltaTime);
	void Dock(float DeltaTime);
	void CheckShoals();
	void UpdateWarp();
	void UpdateHud();
	void DrawDebug(float CourseDeg) const;
	void ReleaseRudder();
	void SetTelegraph(int32 Step);

	int32 AutoLeg = 1;
	float XteIntegral = 0.f;
	float LastCourse = 0.f;
	int32 WrittenOrder = -1;
	float WrittenRudder = 0.f;
	float WrittenThruster = 0.f;
	bool bWroteRudder = false;
	float WarnTimer = 0.f;
	FString Msg;
	float MsgTimer = 0.f;
};
