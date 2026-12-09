#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Blueprint/UserWidget.h"
#include "ShipHarbourComponent.generated.h"

class UStaticMeshComponent;
class UTextBlock;
class UWaterBodyComponent;

/** A harbour tug (visual + positioning only; the assist forces are applied to the ship by UShipHarbourComponent). */
UCLASS(NotBlueprintable)
class MYPROJECT_API ATugBoat : public AActor
{
	GENERATED_BODY()
public:
	ATugBoat();
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Hull;
	/** Tow line (a thin stretched cylinder), shown while pulling. */
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> Line;
	void ShowLine(bool bShow, const FVector& From = FVector::ZeroVector, const FVector& To = FVector::ZeroVector);
	FVector Velocity = FVector::ZeroVector;
	float BobPhase = 0.f;
};

/** One line of text at the top of the screen for harbour notices. */
UCLASS()
class MYPROJECT_API UHarbourNoticeWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	void SetLine(const FString& S);
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
private:
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Text;
};

UENUM()
enum class ETugPhase : uint8
{
	Home,        // waiting near the terminal
	Departure,   // made fast at the start, pulling the ship off the quay
	Returning,   // sailing back home
	Coming,      // called for the arrival, sailing to the ship
	Assist       // pushing the ship onto the berth
};

/**
 * Harbour handling for BP_CruiseShip, like a real large cruise ship:
 *  - Two tugs pull the ship off the quay when it sails, and come out to push it onto the berth on arrival
 *    (they square the ship up to the berth heading and close the gap at walking pace). H calls / releases them.
 *  - ←/→ move the ship straight sideways (bow + stern thrusters, "crabbing"), only at low speed.
 * Added at run time by UShipKeyGuideComponent, so the Blueprint needs no change.
 */
UCLASS(ClassGroup = (CruiseShip), meta = (BlueprintSpawnableComponent))
class MYPROJECT_API UShipHarbourComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UShipHarbourComponent();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** H: call the tugs (under way, slow) or let them go. */
	UFUNCTION(BlueprintCallable, Category = "Harbour") void ToggleTugs();
	/** ←/→ held: -1 .. 1 (port .. starboard). */
	UFUNCTION(BlueprintCallable, Category = "Harbour") void SetCrabInput(float Value);
	/** Phase 17: reset harbour arrival/departure flags and tug state for the next leg of a multi-port voyage. */
	UFUNCTION(BlueprintCallable, Category = "Harbour") void ResetForNextLeg();
	/** Open sea (world voyage): the tugs stay home, hidden, and cannot be called. Back in a harbour they show again at home. */
	void SetAtSea(bool bInAtSea);
	/** Phase 20: the tugs keep out of the way (hidden, no collision) while the player has the submarine */
	void SetTugsAway(bool bAway);
	/** Phase 18: move tug home positions near a custom harbour's arrival berth (open-water side). */
	void RelocateTugHomeNearBerth(const FVector& BerthCm, float BerthHeadingDeg, float OpenWaterSideSign);
	bool IsAtSea() const { return bAtSea; }

	/** Sideways speed from the bow + stern thrusters at zero speed (m/s). Real large ships: about 0.3-0.5 kn. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Harbour") float CrabMaxMs = 0.25f;
	/** Sideways speed the tugs add (m/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Harbour") float TugLateralMs = 0.5f;
	/** Thrusters and tugs lose grip above this speed (kn); nothing above 1.6x it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Harbour") float LowSpeedKn = 4.f;
	/** Tugs come out when the berth is closer than this (m) and the ship is slow. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Harbour") float CallDistanceM = 900.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Harbour") float DepartureDistanceM = 45.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Harbour") float TugSpeedKn = 11.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Harbour") bool bAutoTugs = true;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Harbour|State") ETugPhase Phase = ETugPhase::Home;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Harbour|State") float LateralMs = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Harbour|State") float MovedOffM = 0.f;
	/** The tugs' side of the ship: +1 starboard, -1 port (the open-water side). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Harbour|State") float TugSide = 1.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Harbour|State") FString Notice;

private:
	float Num(FName Prop, float Default = 0.f) const;
	FVector VecProp(FName Prop) const;
	bool UiBlocked() const;
	void Hull(FVector& Center, FVector& Fwd, FVector& Right) const;
	float QuaySide() const;
	float WaveZ(const FVector& P) const;
	void SpawnTugs();
	void Say(const FString& S, float Secs = 8.f);
	/** Where tug I (0 bow, 1 stern) should be, and its yaw. Pull = standing off on a line; otherwise bow on the hull. */
	void Slot(int32 I, bool bPull, FVector& Pos, float& Yaw) const;
	void MoveTugs(float DeltaTime);
	float GripFactor() const;

	bool bAtSea = false;
	bool bTugsAway = false;
	UPROPERTY(Transient) TArray<TObjectPtr<ATugBoat>> Tugs;
	UPROPERTY(Transient) TObjectPtr<UHarbourNoticeWidget> NoticeUi;
	TWeakObjectPtr<UWaterBodyComponent> Water;
	FVector HomePos[2];
	float HomeYaw = 0.f;
	float Crab = 0.f;
	float NoticeTimer = 0.f;
	int32 LastMission = -1;
	bool bArrivalDone = false;
	bool bDepartureDone = false;
	float AssistTime = 0.f;
	float FpsAvg = 60.f;
	float DockedTimer = 0.f;
	FVector DepartStart = FVector::ZeroVector;
};
