#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "VoyageTrafficMath.h"
#include "VoyageTrafficSubsystem.generated.h"

/**
 * Phase 17: simulates ~300 AI ships (container, tanker/bulker, mid-size cruise) along the global sea-lane
 * network owned by UVoyageSubsystem, and queries up to 12 nearby ships within 30 km of the player.
 */
UCLASS()
class MYPROJECT_API UVoyageTrafficSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return !IsTemplate(); }
	virtual ETickableTickType GetTickableTickType() const override { return IsTemplate() ? ETickableTickType::Never : ETickableTickType::Conditional; }

	static UVoyageTrafficSubsystem* Get(const UObject* WorldContext);

	/** Populate the global fleet if not already initialized and UVoyageSubsystem has loaded its graph. */
	void EnsureFleetInitialized();

	int32 GetFleetCount() const { return Fleet.Num(); }

	/**
	 * Find up to kMaxVisible3DShips (12) AI ships within kSpawnRadiusKm (30 km) of the player,
	 * sorted by ascending range. Computes local tangent projection, CPA/TCPA, and lookout visibility.
	 */
	void GetNearbyShips(
		double PlayerLon,
		double PlayerLat,
		double PlayerHeadingDeg,
		double PlayerSpeedKn,
		double VisibilityM,
		double SunElevDeg,
		TArray<VoyageTrafficMath::FNearbyShip>& OutShips) const;

private:
	struct FLaneCache
	{
		int32 EdgeIndex = -1;
		double TotalKm = 0.0;
		TArray<FVector2D> Points;
		TArray<double> CumKm;
	};

	void SampleEdge(const FLaneCache& Lane, double EdgeT, int8 Dir, double& OutLon, double& OutLat, double& OutHeadingDeg) const;

	TArray<VoyageTrafficMath::FAIShipState> Fleet;
	TArray<FLaneCache> ActiveLanes;
	bool bInitializedFleet = false;
	FDateTime LastUtc;
	bool bHasLastUtc = false;
};
