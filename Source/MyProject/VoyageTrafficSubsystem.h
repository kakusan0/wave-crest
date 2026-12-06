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

	/** Ships kept on the player's route near the player (radar / 3D); the design target is 10-12 within 30 km. */
	static constexpr int32 kLocalShipCount = 11;

	/** Phase 20: a ship hit by the submarine's weapons sinks and leaves the sea (its id never comes back). */
	void SinkShip(int32 ShipId) { SunkIds.Add(ShipId); }
	bool IsSunk(int32 ShipId) const { return SunkIds.Contains(ShipId); }
	int32 NumSunk() const { return SunkIds.Num(); }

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

	/**
	 * Local traffic: the global fleet is far too thin to meet (about one ship per 10,000 km of sea lane), so a few
	 * ships are kept on the player's own route within ~30 km: same-direction ships (slower, overtaken) on the
	 * starboard side of the lane, opposite ships on the port side (keep right). Staying on the route keeps them at sea.
	 */
	struct FLocalShip
	{
		VoyageTrafficMath::FAIShipState S;
		double RouteKm = 0.0;    // position along the player's current route leg
		double OffsetKm = 0.0;   // + right of the route direction, - left
		bool bActive = false;
	};
	void UpdateLocalTraffic(const class UVoyageSubsystem* V, double SimHours);
	bool PlaceLocalShip(FLocalShip& L, const class UVoyageSubsystem* V, bool bInitial);
	void SampleLocalShip(FLocalShip& L, const class UVoyageSubsystem* V, double MaxTurnDeg) const;
	static bool SampleRoute(const struct FVoyageRoute& R, double Km, double& OutLon, double& OutLat, double& OutBearingDeg);

	TArray<FLocalShip> LocalShips;
	TSet<int32> SunkIds;
	FRandomStream LocalRng{ 170317 };
	int32 NextLocalId = 100001;
	FString LocalRouteKey;

	TArray<VoyageTrafficMath::FAIShipState> Fleet;
	TArray<FLaneCache> ActiveLanes;
	bool bInitializedFleet = false;
	FDateTime LastUtc;
	bool bHasLastUtc = false;
};
