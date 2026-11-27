#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Blueprint/UserWidget.h"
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
	Done
};

/**
 * Phase 16e: ties the 3D ship to UVoyageSubsystem (added at run time by UShipKeyGuideComponent; the ship Blueprint is unchanged).
 *  - Leaving: with a voyage planned, sail out of the harbour; past DepartRadiusCm the voyage starts (Depart), the harbour is hidden
 *    and the ship is moved to the open-sea area (SeaCentre), turned to the route's first course.
 *  - OpenSea: the ship's speed and heading advance the voyage (Live, below the skip warp); when it is RecentreCm from SeaCentre it
 *    is moved back. FFT waves, clouds and the wake map are shifted with it (UVoyageSubsystem::ShiftOrigin), so nothing jumps.
 *    Fuel is held while at sea (the harbour game's fuel is sized for a 4 km run).
 *  - Arriving: ArriveKm from the arrival port the harbour is shown again and the ship placed outside gate 1, heading in;
 *    docking at the terminal (Blueprint MissionState 2) completes the voyage.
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

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voyage") float DepartRadiusCm = 200000.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voyage") FVector SeaCentre = FVector(-300000.0, -500000.0, 0.0);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voyage") float RecentreCm = 200000.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voyage") double ArriveKm = 20.0;
	/** Where the ship is put when it arrives (outside gate 1, heading +X into the harbour). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voyage") FVector ArrivalStart = FVector(30000.0, 0.0, 0.0);
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Voyage") EVoyageStage Stage = EVoyageStage::Off;

private:
	void GoToSea();
	void EnterHarbour();
	void MoveShip(const FVector& NewLocation, const float* NewYaw);
	void ShowHarbour(bool bShow);
	float ShipNum(const TCHAR* Name, float Default) const;
	void SetShipNum(const TCHAR* Name, float Value);
	void UpdateBanner();

	UPROPERTY(Transient) TObjectPtr<UVoyageBannerWidget> Banner;
	TArray<TWeakObjectPtr<AActor>> Hidden;
	float FuelAtSea = 100.f;
	float BannerTimer = 0.f;
	FString Notice;
	float NoticeTime = 0.f;
};
