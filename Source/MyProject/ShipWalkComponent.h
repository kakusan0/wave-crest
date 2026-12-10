#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Blueprint/UserWidget.h"
#include "ShipWalkComponent.generated.h"

class ARoomBuilder;
class AShipWalker;
class URoomTypeData;
class URoomThemeData;
class UInteriorKitData;
class UInputAction;
class UInputMappingContext;
class UTextBlock;
class UCasinoSlotWidget;
class ACasinoNpc;
class ACasinoRoulette;
class ACasinoBlackjack;
class ACasinoBaccarat;
class ACasinoPoker;

/** One room of the ship's interior deck, in the ship's local space (cm). Origin = the room's corner (see ARoomBuilder). */
USTRUCT(BlueprintType)
struct FShipRoomSpec
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Room") TSoftObjectPtr<URoomTypeData> Type;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Room") TSoftObjectPtr<URoomThemeData> Theme;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Room") FVector Origin = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Room") float Yaw = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Room") int32 Seed = 1;
	/** ARoomBuilder::OmitWalls (1 south, 2 east, 4 north, 8 west, in the room's own frame). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Room") int32 OmitWalls = 0;
};

/** A door between two walkable places (ship-local cm). Press E within reach of either end to move to the other. */
USTRUCT(BlueprintType)
struct FShipWalkLink
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Walk") FVector A = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Walk") float YawA = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Walk") FText ToA;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Walk") FVector B = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Walk") float YawB = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Walk") FText ToB;
};

/** On-screen help while walking (built in code, no widget asset). */
UCLASS()
class MYPROJECT_API UWalkHintWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	void SetLines(const FText& Help, const FText& Prompt);
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
private:
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HelpText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PromptText;
};

/**
 * Walk mode for BP_CruiseShip: builds deck 7 of the superstructure (only while walking) (cabins, suite, library, cafe-bar, dining room,
 * lobby and corridors) with ARoomBuilder, attaches it to the hull so it rolls with the waves, and lets the player
 * leave the bridge as a passenger (V) while the ship keeps its course and speed.
 */
UCLASS(ClassGroup = (CruiseShip), meta = (BlueprintSpawnableComponent))
class MYPROJECT_API UShipWalkComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UShipWalkComponent();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION(BlueprintCallable, Category = "Walk") void ToggleWalk();
	void UseNearestLink(AShipWalker* Walker);

	/** Phase 19b: seated at a slot machine (E sits at the nearest of the 48 stools, E again stands up) */
	bool IsSeated() const { return Seat != INDEX_NONE; }
	void SlotSpin();
	void SlotBet(int32 Dir);
	/** at the roulette (Phase 19d): ←→ the bet's place, BackSpace takes this round's chips back */
	void SlotSide(int32 Dir);
	void SlotClear();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Walk") FName AttachTo = TEXT("ShipBody");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Walk") TSoftObjectPtr<UInteriorKitData> Kit;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Walk") TArray<FShipRoomSpec> Rooms;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Walk") TArray<FShipWalkLink> Links;
	/** Where the passenger appears (ship-local cm) and which way they face. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Walk") FVector SpawnPoint = FVector(3700, 1200, 2200);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Walk") float SpawnYaw = 90.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Walk") float LinkReach = 220.f;
	/** Rooms and their lights are not drawn beyond this distance (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Walk") float RoomCullDistance = 4000.f;
	/** Rooms closer than this (m, to the room's edge) are built; further than StreamOutM they are removed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Walk") float StreamInM = 22.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Walk") float StreamOutM = 32.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Walk|State") bool bWalking = false;
	/** Test aids (automation without keyboard focus): set true to toggle the walk mode / use the nearest door once. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Walk|Test") bool bTestToggle = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Walk|Test") bool bTestUse = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Walk|State") int32 RoomsBuilt = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Walk|State") FVector WalkerLocal = FVector::ZeroVector;
	/** The room the passenger is in gets shadows from its nearest lights (other rooms stay unshadowed for speed). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Walk|Lighting") bool bRoomShadows = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Walk|Lighting", meta = (ClampMin = 0, ClampMax = 8)) int32 MaxShadowLights = 3;
	/** Screen-space contact shadows of the lit room's lights (fraction of the screen; small objects sit on surfaces). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Walk|Lighting") float ContactShadowLength = 0.03f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Walk|State") FString Prompt;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Walk|State") int32 TickCount = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Walk|State") float LastTickMs = 0.f;
	/** Frames per second while walking (shown in the help line when the game is started with -walkfps). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Walk|State") float WalkFps = 0.f;

private:
	ARoomBuilder* BuildRoom(int32 Index);
	void StreamRooms(bool bAll);
	float DistanceToRoom(int32 Index, const FVector& Local) const;
	void ClearRooms();
	void UpdateRoomCollision(bool bForce);
	void SetRoomLit(ARoomBuilder* R, bool bLit);
	TWeakObjectPtr<ARoomBuilder> LitRoom;
	void SetupToggleInput();
	void ShowHint(bool bShow);
	/** Under way: route following + auto docking (or course/speed hold) while the player walks. */
	void EngageAutopilot();
	USceneComponent* Body() const;
	FTransform BodyXf() const;
	void PlaceWalker(AShipWalker* W, const FVector& Local, float Yaw);
	int32 NearestLinkEnd(const FVector& Local, bool& bAtA) const;

	UPROPERTY(Transient) TArray<TObjectPtr<ARoomBuilder>> Built;
	UPROPERTY(Transient) TObjectPtr<AShipWalker> Walker;
	UPROPERTY(Transient) TObjectPtr<UInputAction> ToggleAction;
	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> ToggleMapping;
	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> ShipMapping;
	UPROPERTY(Transient) TObjectPtr<UWalkHintWidget> Hint;
	FTimerHandle InputTimer;
	bool bInputReady = false;
	float CollisionTimer = 0.f;
	bool bHintSet = false;
	FString AutoNotice;
	float NoticeTimer = 0.f;
	float FpsAccum = 0.f;
	int32 FpsFrames = 0;
	FTransform PrevShipXf = FTransform::Identity;
	bool bHasPrevShipXf = false;
	bool bWasFalling = false;

	// ---- slot machines (Phase 19b)
	void BuildSlotSeats();
	int32 NearestSeat(const FVector& Local) const;
	void SitAt(int32 Index);
	void StandUp();
	void UpdateSlot(float Dt);
	TArray<FVector> SlotSeats;      // ship-local stand point in front of each machine
	TArray<float> SlotSeatYaw;      // facing the machine
	bool bSeatsBuilt = false;
	int32 Seat = INDEX_NONE;
	int32 BetIdx = 0;
	float SpinT = -1.f;
	float ReelPos[3] = { 0.f, 0.f, 0.f };
	int32 SpinStops[3] = { 0, 0, 0 };
	int32 SpinBet = 0;
	int32 SpinWin = 0;
	int64 ChipsShown = 0;
	UPROPERTY(Transient) TObjectPtr<UCasinoSlotWidget> SlotUi;
	// ---- the casino's people (Phase 19c): only while the casino room stands
	void UpdateCrowd();
	void DespawnCrowd();
	TArray<TWeakObjectPtr<ACasinoNpc>> Crowd;
	TSet<int32> SlotTaken;
	int32 CasinoRoom = INDEX_NONE;
	// ---- the roulette (Phase 19d): seats StoolBase + i are its stools
	static constexpr int32 StoolBase = 1000;
	bool AtRoulette() const { return Seat >= StoolBase && Seat < BjBase; }
	// ---- blackjack (Phase 19e): seats BjBase + k are the blackjack table's chairs
	static constexpr int32 BjBase = 2000;
	bool AtBlackjack() const { return Seat >= BjBase && Seat < BacBase; }
	// ---- baccarat (Phase 19f): seats BacBase + k are the baccarat table's 6 chairs
	static constexpr int32 BacBase = 3000;
	bool AtBaccarat() const { return Seat >= BacBase && Seat < StudBase; }
	// ---- stud poker (Phase 19g): seats StudBase + k are the stud table's 5 chairs
	static constexpr int32 StudBase = 4000;
	bool AtPoker() const { return Seat >= StudBase; }
	TWeakObjectPtr<ACasinoPoker> Poker;
	TArray<FVector> StudSeats;
	TArray<float> StudSeatYaw;
	TSet<int32> StudTaken;
	FTransform StudXf;
	bool bHasStud = false;
	TWeakObjectPtr<ACasinoBaccarat> Baccarat;
	TArray<FVector> BacSeats;
	TArray<float> BacSeatYaw;
	TSet<int32> BacTaken;
	FTransform BaccaratXf;
	bool bHasBaccarat = false;
	TWeakObjectPtr<ACasinoBlackjack> Blackjack;
	TArray<FVector> BjSeats;
	TArray<float> BjSeatYaw;
	TSet<int32> BjTaken;
	FTransform BlackjackXf;
	bool bHasBlackjack = false;
	TWeakObjectPtr<ACasinoRoulette> Roulette;
	TArray<FVector> StoolSeats;
	TArray<float> StoolSeatYaw;
	TSet<int32> StoolTaken;
	FTransform RouletteXf;
	bool bHasRoulette = false;
};
