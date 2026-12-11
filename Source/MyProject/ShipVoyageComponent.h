#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Blueprint/UserWidget.h"
#include "VoyageMath.h"
#include "ShipVoyageComponent.generated.h"

class UTextBlock;

/** One line of voyage status at the top of the screen. */
UCLASS()
class MYPROJECT_API UVoyageBannerWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	void SetText(const FString& Line1, const FString& Line2);
private:
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Text1;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Text2;
	FString Last1, Last2;
};

UENUM()
enum class EVoyageStage : uint8
{
	Off,         // no voyage: the harbour game as before
	Leaving,     // voyage planned, still in the departure harbour
	OpenSea,     // harbour hidden, the ship sails the open sea
	Arriving,    // harbour shown again, the ship comes in through the gates to the terminal
	PortCall,    // Phase 17: docked at an intermediate port; subtotal paid, refuelled, preparing next leg
	Done
};

/**
 * Phase 16e / 17: ties the 3D ship to UVoyageSubsystem (added at run time by UShipKeyGuideComponent; the ship Blueprint is unchanged).
 *  - Leaving: with a voyage planned, sail out of the harbour; past DepartRadiusCm the voyage starts (Depart), the harbour is hidden
 *    and the ship is moved to the open-sea area (SeaCentre), turned to the route's first course.
 *  - OpenSea: the ship's speed and heading advance the voyage (Live, below the skip warp); in Skip mode (Warp >= SkipThreshold) the 3D ship
 *    smoothly steers to the route heading at a steady cruise speed. Fuel burns by the cubic propeller law scaled by engine FuelUsePerMin.
 *    When it is RecentreCm from SeaCentre it is moved back; FFT waves, clouds and wake map shift with it (UVoyageSubsystem::ShiftOrigin).
 *  - Arriving: ArriveKm from the arrival port the harbour is shown again and the ship placed outside gate 1, heading in;
 *    docking at the terminal (Blueprint MissionState 2) triggers leg evaluation/reward and either PortCall (next leg) or Done.
 * Game axes: +X = north, +Y = east (so the ship's yaw is its true course).
 */
UCLASS(ClassGroup = (Ship), meta = (BlueprintSpawnableComponent))
class MYPROJECT_API UShipVoyageComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UShipVoyageComponent();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Phase 17: evaluate the active voyage leg (distance, ETA, worst weather, comfort) for ARoutePlanner::FinishVoyage(). */
	bool EvaluateCurrentLeg(VoyageMath::FLegEvaluation& OutEval, FString& OutSummary) const;
	/** True while sailing the open sea in Skip mode (Warp >= SkipThreshold). */
	bool IsSkipping() const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voyage") float DepartRadiusCm = 200000.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voyage") FVector SeaCentre = FVector(-300000.0, -500000.0, 0.0);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voyage") float RecentreCm = 200000.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voyage") double ArriveKm = 20.0;
	/** Where the ship is put when it arrives (outside gate 1, heading ArrivalYaw into the harbour). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voyage") FVector ArrivalStart = FVector(30000.0, 0.0, 0.0);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voyage") float ArrivalYaw = 0.f;
	/** Seconds paused at an intermediate port call after subtotal reward before moving to the departure berth. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voyage") float PortCallPauseSec = 6.f;
	/** Baseline FuelUsePerMin of the stock engine (used to scale open-sea fuel burn with engine upgrades). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voyage|Fuel") float BaseFuelUsePerMin = 9.9f;
	/** Full-tank open-sea range (nm) at reference 18 kn cruise with stock engine (8,000-10,000 nm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voyage|Fuel") double FullTankRangeNm = VoyageMath::kDefaultFullTankRangeNm;
	/** Max visual turn rate (deg/s) for the 3D ship while aligning to route heading in Skip mode. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voyage|Skip") float SkipMaxTurnDegPerSec = 12.f;
	/** Fallback cruise speed (kn) for the 3D ship during Skip mode. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voyage|Skip") float SkipCruiseKn = 18.f;
	/** How fast the 3D ship eases to the cruise speed in Skip mode (kn per real second). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voyage|Skip") float SkipAccelKnPerSec = 0.3f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Voyage") EVoyageStage Stage = EVoyageStage::Off;

	/** Phase 20f: the submarine sails the voyage instead of the cruise ship (nullptr = the ship). Set by UShipKeyGuideComponent. */
	void SetVessel(class ASubmarinePawn* Sub);
	class ASubmarinePawn* GetSubmarine() const { return Vessel.Get(); }
	/** The actor that moves on the voyage: the submarine while it is in use, otherwise the ship (the owner). */
	AActor* Mover() const;
	/** Its speed through the water (kn). */
	float MoverSpeedKn() const;
	/** Show a line on the voyage banner for a while. */
	void Say(const FString& Text, float Seconds = 10.f) { Notice = Text; NoticeTime = Seconds; }
	/** Phase 20h: in a naval port, other submarines lie along the quay (removed elsewhere and at sea). */
	void UpdateMooredSubs(int32 Port);
	/** Phase 20h: the submarine was just put in the water in port (F2): where it lies and the boats moored there. */
	void SubReady();
	/** v0.27: where F2 put the submarine in this harbour (a jump to a port puts it back there). */
	void SetSubBerth(const FVector& Loc, float Yaw) { SubBerthLoc = Loc; SubBerthYaw = Yaw; bHasSubBerth = true; }
	/** v0.27: the world map's jump. False with the reason in OutWhy when it cannot (in combat). */
	bool JumpToPort(int32 Port, FString& OutWhy);
	bool JumpToSea(double Lon, double Lat, FString& OutWhy);
	/** v0.27: save where we are (the vessel, the port, a free-sailing position). */
	void SaveLocationNow() const;

private:
	FVector SubBerthLoc = FVector::ZeroVector;
	float SubBerthYaw = 0.f;
	bool bHasSubBerth = false;
	/** v0.27: back where we left off, once, shortly after the start */
	void RestoreLocation();
	float RestoreTimer = 1.5f;
	bool bRestoreDone = false;
	float LocationSaveTimer = 60.f;
	static FString JumpTimeText(double Hours);
	/** Phase 20f: the submarine reached the harbour (it counts as arrived): evaluate the leg, then the next leg or the end. */
	void FinishSubLeg();
	UPROPERTY(Transient) TWeakObjectPtr<class ASubmarinePawn> Vessel;
	void GoToSea();
	/** The submarine left port with no voyage: free sailing in the open sea off that port. */
	void GoFreeSail();
	/** The vessel has been inside the departure radius since it came into this harbour (free sailing starts only on the way out). */
	bool bInsideHarbour = false;
	void EnterHarbour();
	void MoveShip(const FVector& NewLocation, const float* NewYaw);
	void ShowHarbour(bool bShow);
	float ShipNum(const TCHAR* Name, float Default) const;
	void SetShipNum(const TCHAR* Name, float Value);
	bool ShipBool(const TCHAR* Name, bool Default) const;
	void SetShipBool(const TCHAR* Name, bool Value);
	void ResetShipForDeparture();
	void UpdateOpenSeaTelemetryAndFuel(float DeltaTime, class UVoyageSubsystem* V);
	void UpdateSkipSteering(float DeltaTime, class UVoyageSubsystem* V);
	void UpdateBanner();

	UPROPERTY(Transient) TObjectPtr<UVoyageBannerWidget> Banner;
	TArray<TWeakObjectPtr<AActor>> Hidden;
	float FuelAtSea = 100.f;
	float BannerTimer = 0.f;
	FString Notice;
	float NoticeTime = 0.f;
	/** Shown on the banner's first line for as long as the finished voyage stays on screen (Stage Done). */
	FString DoneText;

	// Phase 17: intermediate port-call departure reset & state
	FVector DepartStartLoc = FVector::ZeroVector;
	float DepartStartYaw = 0.f;
	bool bHasDepartStart = false;
	float PortCallTimer = 0.f;
	float RewardWaitTimer = 0.f;
	bool bPortCallAdvanced = false;
	FString PortCallPortName;
	int32 PortCallCompletedLeg = 0;
	int32 PortCallTotalLegs = 1;

	// Phase 17 M2: open-sea fuel, telemetry & skip steering state
	double LastAlongKm = 0.0;
	bool bLowFuelWarned = false;
	bool bEmptyFuelWarned = false;
	bool bWasSkipping = false;
};
