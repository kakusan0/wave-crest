#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "GameFramework/SaveGame.h"
#include "VoyageSubsystem.generated.h"

namespace SeaPathMath { struct FGrid; }

/** A real port the player can sail from or to (Natural Earth / added by hand, see Content/CruiseShip/World/Data/SOURCES.md). */
USTRUCT(BlueprintType)
struct FVoyagePort
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") int32 Id = -1;
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") FString Name;
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") double Lon = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") double Lat = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") int32 Rank = 9;
	/** Phase 20h: a naval port where submarines can berth (ports.csv kind naval / both, phase20/p20_naval_ports.py). */
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") bool bNaval = false;
	/** A civilian port the cruise ship can call at (kind empty / both). Naval-only ports are left off the cruise ship's map. */
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") bool bCivil = true;
	int32 Node = -1;
	float SnapKm = 0.f;
};

/** A planned route: points (lon, lat) from the departure port to the arrival port and the length along it. */
USTRUCT(BlueprintType)
struct FVoyageRoute
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") int32 FromPort = -1;
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") int32 ToPort = -1;
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") TArray<FVector2D> Points;   // X = lon, Y = lat (deg)
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") TArray<double> CumKm;       // distance from the start to each point
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") double TotalKm = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") TArray<FString> Passages;   // canals / straits on the way (suez, panama, ...)
	bool IsValid() const { return Points.Num() >= 2; }
};

UENUM(BlueprintType)
enum class EVoyageState : uint8
{
	None,        // no voyage: the harbour game as before
	Planned,     // route chosen, still in port
	AtSea,       // sailing
	Arrived
};

UCLASS()
class MYPROJECT_API UVoyageSaveGame : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY() EVoyageState State = EVoyageState::None;
	UPROPERTY() int32 FromPort = -1;
	UPROPERTY() int32 ToPort = -1;
	UPROPERTY() double Lon = 0.0;
	UPROPERTY() double Lat = 0.0;
	UPROPERTY() double HeadingDeg = 0.0;
	UPROPERTY() double AlongKm = 0.0;
	UPROPERTY() FDateTime UtcNow;
	UPROPERTY() FDateTime UtcDeparted;
	UPROPERTY() double CruiseKn = 18.0;
	// Phase 17: multi-port itinerary, per-leg telemetry, and open-sea fuel persistence
	UPROPERTY() TArray<int32> ItineraryPorts;
	UPROPERTY() int32 CurrentLeg = 0;
	UPROPERTY() double PlannedLegHours = 0.0;
	UPROPERTY() double LegMaxWindKn = 0.0;
	UPROPERTY() double LegMaxWaveM = 0.0;
	UPROPERTY() bool bLegHadStorm = false;
	UPROPERTY() bool bLegHadFog = false;
	UPROPERTY() double LegComfortSum = 0.0;
	UPROPERTY() double LegComfortWeight = 0.0;
	UPROPERTY() float SavedFuelPct = 100.f;
};

/** Phase 20h: the submarine's home port and the port it lies in (by name, so new ports in ports.csv do not break it). */
UCLASS()
class MYPROJECT_API USubHomeSaveGame : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY() FString HomePort;
	UPROPERTY() FString AtPort;
};

/** v0.27: where the player left off (the vessel, the cruise ship's port, a free-sailing submarine's position, the game clock). */
UCLASS()
class MYPROJECT_API ULocationSaveGame : public USaveGame
{
	GENERATED_BODY()
public:
	UPROPERTY() bool bInSub = false;
	UPROPERTY() FString ShipPort;
	UPROPERTY() bool bFreeSail = false;
	UPROPERTY() double Lon = 0.0;
	UPROPERTY() double Lat = 0.0;
	UPROPERTY() double HeadingDeg = 0.0;
	UPROPERTY() FDateTime UtcNow;
};

/**
 * Phase 16: the ship's real position on the globe while the 3D world stays a local patch of sea.
 *  - loads the sea-lane graph and the ports baked by SourceArt/Tools/phase16/build_world.py
 *  - plans routes with A* (great-circle lengths), keeps latitude / longitude / UTC date-time
 *  - two ways to advance: Live (integrates the 3D ship's speed and heading, x1..x8 with the existing time warp)
 *    and Skip (x10..x1000: moves along the route at the cruise speed without simulating the 3D sea)
 *  - sun elevation / azimuth for the position and time (NOAA solar position, accurate to ~0.1 deg)
 * Game axes: +X = true north, +Y = east, so a yaw of 90 deg is a course of 090.
 * Console: Voyage.Ports [filter], Voyage.Plan <from> <to>, Voyage.Depart, Voyage.Warp <x>, Voyage.Status, Voyage.Save, Voyage.Load
 */
UCLASS()
class MYPROJECT_API UVoyageSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return bLoaded && !IsTemplate(); }
	virtual ETickableTickType GetTickableTickType() const override { return IsTemplate() ? ETickableTickType::Never : ETickableTickType::Conditional; }

	static UVoyageSubsystem* Get(const UObject* WorldContext);

	// ---- data
	UFUNCTION(BlueprintCallable, Category = "Voyage") bool IsLoaded() const { return bLoaded; }
	UFUNCTION(BlueprintCallable, Category = "Voyage") const TArray<FVoyagePort>& GetPorts() const { return Ports; }
	UFUNCTION(BlueprintCallable, Category = "Voyage") int32 FindPort(const FString& Name) const;

	// ---- planning & multi-port itinerary (Phase 17: 2..7 ports = 1..6 legs)
	/** Shortest sea route between two ports (A* on the lane graph). Returns false if none. */
	UFUNCTION(BlueprintCallable, Category = "Voyage") bool PlanRoute(int32 FromPort, int32 ToPort, FVoyageRoute& OutRoute) const;
	/** Plan a multi-port itinerary (2..7 ports) without mutating subsystem state. */
	UFUNCTION(BlueprintCallable, Category = "Voyage") bool PlanItinerary(const TArray<int32>& PortIndices, TArray<FVoyageRoute>& OutLegs, double& OutTotalKm) const;
	/** Plan and make a multi-port itinerary (2..7 ports) the current voyage. */
	UFUNCTION(BlueprintCallable, Category = "Voyage") bool SetItinerary(const TArray<int32>& PortIndices);
	/** Plan and make it the current voyage (2-port backwards-compatible wrapper around SetItinerary). */
	UFUNCTION(BlueprintCallable, Category = "Voyage") bool SetVoyage(int32 FromPort, int32 ToPort);
	UFUNCTION(BlueprintCallable, Category = "Voyage") bool HasNextLeg() const;
	UFUNCTION(BlueprintCallable, Category = "Voyage") bool AdvanceToNextLeg();
	UFUNCTION(BlueprintCallable, Category = "Voyage") double TotalItineraryKm() const;
	UFUNCTION(BlueprintCallable, Category = "Voyage") double ItineraryRemainingKm() const;
	UFUNCTION(BlueprintCallable, Category = "Voyage") void Depart();

	// ---- free sailing (the submarine left port with no voyage: the open sea off that port, no destination)
	/** At sea with no route. Not saved; a voyage chosen on the world map (SetItineraryFromSea) ends it. */
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") bool bFreeSail = false;
	/** Start free sailing OffsetKm out from Port on YawDeg. */
	bool StartFreeSail(int32 Port, double YawDeg, double OffsetKm);
	/** A voyage from the ship's position at sea to Dest (1..6 ports): through the best of the nearby ports' routes,
	 *  the first leg starting at the ship. OutPorts = the start port + Dest. Does not change the voyage. */
	bool PlanFromSea(const TArray<int32>& Dest, TArray<int32>& OutPorts, TArray<FVoyageRoute>& OutLegs, double& OutTotalKm) const;
	/** Make PlanFromSea's voyage the current one (stays at sea). */
	bool SetItineraryFromSea(const TArray<int32>& Dest);

	// ---- v0.31: the set course (設定針路)
	/** A point at sea set on the submarine's map while sailing free. v0.31.1: the way to it keeps off the land
	 *  (SeaPathMath: A* over the 1:50m land of the world map); the set course runs to the next waypoint of it. */
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") bool bHasSeaMark = false;
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") double MarkLon = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") double MarkLat = 0.0;
	/** Only while sailing free (false otherwise). */
	bool SetSeaMark(double InLon, double InLat);
	void ClearSeaMark() { bHasSeaMark = false; MarkPath.Reset(); MarkPathIdx = 0; }
	/** the way to the set point: waypoints (lon, lat; the last one the point), the one steered for now */
	const TArray<FVector2D>& GetMarkPath(int32& OutIdx) const { OutIdx = MarkPathIdx; return MarkPath; }
	/** how the last SetSeaMark went: 0 straight, 1 round the land, 2 the point was on land (moved to the water next
	 *  to it), 3 no way found (straight, as before) */
	int32 SeaMarkResult = 0;
	/** The course to steer for the destination set on the world map, from where the vessel is now: along a route the
	 *  bearing of the point CrewMath::CourseLookAheadKm ahead on it (OutKm = the rest of the leg), sailing free to a
	 *  point at sea the great-circle bearing and distance to it. Aim = the point steered for. False with neither. */
	bool CourseToSteer(double& OutDeg, double& OutKm, double& OutAimLon, double& OutAimLat) const;
private:
	TArray<FVector2D> MarkPath;
	int32 MarkPathIdx = 0;
	TSharedPtr<SeaPathMath::FGrid> MarkGrid;
	TSharedPtr<SeaPathMath::FGrid> MarkGridClear;   // the land grown by a cell: legs keep off the coast
	double MarkCheckKm = 0.0;
	/** plan the way to the mark from where the vessel is now (keeps MarkLon/Lat, unless on land) */
	int32 PlanMarkPath();
	/** as the vessel sails: on to the next waypoint once it is in clear sight, plan again if the land is in the way */
	void UpdateMarkPath(double SailedKm);
	bool MarkLineClear(double FromLon, double FromLat, const FVector2D& To) const;
public:
	// ---- v0.32: the log of a voyage (航海の記録) from setting the destination to getting there, a text file
	//      Saved/VoyageLogs/voyage_<local time>.txt (Shipping too: %LOCALAPPDATA%\WaveCrest\Saved\VoyageLogs)
	/** start a new log (the one open is closed); the destination set */
	void TripBegin(const FString& What);
	/** one line into the open log (stamped with the real time and the voyage's UTC); nothing with none open */
	void TripLog(const FString& Line);
	/** close the open log with why */
	void TripEnd(const FString& Why);
	bool IsTripLogging() const { return !TripPath.IsEmpty(); }
	/** v0.32: how far the nearest land (the world map's 1:50m) is from the vessel, km; MaxKm + 1 when none that close */
	double NearestLandKm(double MaxKm) const;
	/** the open log's full path (empty with none) and the last one written */
	const FString& GetTripPath() const { return TripPath; }
	const FString& GetLastTripPath() const { return LastTripPath; }
	/** the vessel's own figures for the log's lines (speed, order, depth), set by UShipVoyageComponent every tick */
	FString TripVessel;
private:
	FString TripPath, LastTripPath;
	double TripSampleT = 0.0;       // real seconds of the last position line
	double TripSampleLon = 0.0, TripSampleLat = 0.0;
	EVoyageState TripState = EVoyageState::None;
	int32 TripLeg = -1, TripMarkIdx = -1;
	float TripWarp = 1.f;
	bool bTripMark = false;
	double TripMarkLon = 0.0, TripMarkLat = 0.0;
	FString TripPositionLine() const;
	void TripWatch();
public:
	/** What the set course leads to, for the displays: the port's name or 「設定地点」 (empty with no set course). */
	FString CourseTargetName() const;

	// ---- read-only sea-lane graph API (Phase 17: used by UVoyageTrafficSubsystem)
	UFUNCTION(BlueprintCallable, Category = "Voyage") int32 GetSeaNodeCount() const { return Nodes.Num(); }
	UFUNCTION(BlueprintCallable, Category = "Voyage") int32 GetSeaEdgeCount() const { return Edges.Num(); }
	UFUNCTION(BlueprintCallable, Category = "Voyage") int32 GetPortCount() const { return Ports.Num(); }
	bool GetSeaEdgeEndpoints(int32 EdgeIndex, FVector2D& OutLonLatA, FVector2D& OutLonLatB, double& OutKm, FString& OutPassage) const;
	bool GetSeaEdgePolyline(int32 EdgeIndex, TArray<FVector2D>& OutLonLatPts) const;

	// ---- sailing
	/** Live mode: advance by the 3D ship's motion. SpeedKn through the water, YawDeg = the actor's yaw. */
	UFUNCTION(BlueprintCallable, Category = "Voyage") void IntegrateLive(float GameSeconds, float SpeedKn, float YawDeg);
	/** Skip mode: advance along the route at CruiseKn by GameHours of voyage time. Returns true on arrival. */
	UFUNCTION(BlueprintCallable, Category = "Voyage") bool AdvanceAlongRoute(double Hours);
	/** v0.31.2: free sailing to the point at sea, the time warp runs along the way round the land; true = the warp's stop near the point */
	bool AdvanceAlongMark(double Hours);
	/** what is left of the way to the point at sea (km, along the waypoints); -1 = no point */
	double MarkRemainingKm() const;
	/** the time warp of free sailing stops this far from the point (the helmsman brings the boat in) */
	double MarkSkipStopKm = 5.0;
	/** Time warp: 1 = real time. Above SkipThreshold the subsystem advances the voyage by itself (Skip mode). */
	UFUNCTION(BlueprintCallable, Category = "Voyage") void SetWarp(float NewWarp);
	UFUNCTION(BlueprintCallable, Category = "Voyage") float GetWarp() const { return Warp; }

	// ---- state
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") EVoyageState State = EVoyageState::None;
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") FVoyageRoute Route;
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") TArray<int32> ItineraryPorts;
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") TArray<FVoyageRoute> Legs;
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") int32 CurrentLeg = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") double Lon = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") double Lat = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") double HeadingDeg = 0.0;
	/** Distance made good along the route (km). */
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") double AlongKm = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") FDateTime UtcNow;
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") FDateTime UtcDeparted;
	/** Speed used in Skip mode (kn). */
	UPROPERTY(BlueprintReadWrite, Category = "Voyage") double CruiseKn = 18.0;
	/** Warp at and above which the voyage is advanced along the route instead of by the 3D ship. */
	UPROPERTY(BlueprintReadWrite, Category = "Voyage") float SkipThreshold = 10.f;
	/** Skip mode drops back to x1 this far (km) from the arrival port. */
	UPROPERTY(BlueprintReadWrite, Category = "Voyage") double ApproachKm = 20.0;

	// ---- per-leg telemetry & open-sea fuel persistence (Phase 17)
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") double PlannedLegHours = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") double LegMaxWindKn = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") double LegMaxWaveM = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") bool bLegHadStorm = false;
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") bool bLegHadFog = false;
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") double LegComfortSum = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") double LegComfortWeight = 0.0;
	UPROPERTY(BlueprintReadWrite, Category = "Voyage") float SavedFuelPct = 100.f;
	/** Development: `Voyage.Fuel <pct>` sets the open-sea fuel; the ship component applies it once and resets this to -1. */
	float PendingFuelPct = -1.f;
	void ResetLegTelemetry();

	/** Open-sea re-centring (Phase 16e): the "real" sea position of a world point is world + origin.
	 *  FFT origin in metres, kept modulo 36 km (a whole number of every FFT patch: 1000, 180 and 32 m) so floats stay exact;
	 *  cloud origin in km, unbounded. */
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") FVector2D FftOriginM = FVector2D::ZeroVector;
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") FVector CloudOriginKm = FVector::ZeroVector;
	/** The world was moved by -DeltaCm (the ship sent back toward the middle of the sea): keep the sea and the sky continuous. */
	void ShiftOrigin(const FVector& DeltaCm)
	{
		FftOriginM.X = FMath::Fmod(FftOriginM.X + DeltaCm.X / 100.0, 36000.0);
		FftOriginM.Y = FMath::Fmod(FftOriginM.Y + DeltaCm.Y / 100.0, 36000.0);
		CloudOriginKm += FVector(DeltaCm.X, DeltaCm.Y, 0.0) / 100000.0;
	}

	UFUNCTION(BlueprintCallable, Category = "Voyage") double RemainingKm() const { return FMath::Max(0.0, Route.TotalKm - AlongKm); }
	/** Hours to arrival at CruiseKn. */
	UFUNCTION(BlueprintCallable, Category = "Voyage") double EtaHours() const { return RemainingKm() / (FMath::Max(CruiseKn, 1.0) * 1.852); }
	/** Sun elevation and azimuth (deg, azimuth clockwise from north) at the current position and UTC. */
	UFUNCTION(BlueprintCallable, Category = "Voyage") void GetSun(double& OutElevationDeg, double& OutAzimuthDeg) const;
	UFUNCTION(BlueprintCallable, Category = "Voyage") FString StatusString() const;

	UFUNCTION(BlueprintCallable, Category = "Voyage") bool SaveVoyage(const FString& Slot = TEXT("Voyage"));
	/** A voyage left at sea in an earlier session (found at start-up; R in the world map resumes it). */
	UFUNCTION(BlueprintCallable, Category = "Voyage") bool HasSavedVoyage() const { return bHasSaved; }
	UFUNCTION(BlueprintCallable, Category = "Voyage") FString SavedVoyageText() const { return SavedText; }
	UFUNCTION(BlueprintCallable, Category = "Voyage") bool ResumeSavedVoyage();
	/** Forget the saved voyage (arrival, or a new voyage chosen). */
	UFUNCTION(BlueprintCallable, Category = "Voyage") void ClearSavedVoyage();
	UFUNCTION(BlueprintCallable, Category = "Voyage") bool LoadVoyage(const FString& Slot = TEXT("Voyage"));

	// ---- Phase 20h: the submarine's home port (a naval port, chosen on the world map with H; Yokosuka at first)
	/** The home port, and the port the submarine lies in when not at sea (its voyages start there). */
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") int32 SubHomePort = -1;
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") int32 SubAtPort = -1;
	/** Make a naval port the home port (saved). bMoveThere: the submarine is moved there too (it lay at the old home). */
	bool SetSubHome(int32 Port, bool bMoveThere);
	/** The submarine came into a port (saved). */
	void SetSubAtPort(int32 Port);
	bool IsNavalPort(int32 Port) const { return Ports.IsValidIndex(Port) && Ports[Port].bNaval; }

	// ---- v0.27: where we left off, and jumping to a port (or, for the submarine, a point at sea) from the world map
	/** The port the cruise ship lies in (-1: the harbour as built, no real port). Saved in the Location slot. */
	UPROPERTY(BlueprintReadOnly, Category = "Voyage") int32 ShipAtPort = -1;
	/** From the Location save at start: were we in the submarine, and was it free sailing (and where). */
	bool bSavedInSub = false;
	bool bSavedFreeSail = false;
	double SavedLon = 0.0, SavedLat = 0.0, SavedHeadingDeg = 0.0;
	bool bHasLocation = false;
	void SaveLocation(bool bInSub) const;
	void SetShipAtPort(int32 Port, bool bSave = true);
	/** Free sailing from any point at sea (no port), keeping the clock. */
	bool StartFreeSailAt(double InLon, double InLat, double InHeadingDeg);
	/** The point of the sea-lane network nearest to a point (false when none is within MaxKm: on land, far inland). */
	bool NearestSeaPoint(double InLon, double InLat, double MaxKm, double& OutLon, double& OutLat) const;
	/** Where the vessel is now (lon / lat); false when unknown (the harbour as built). */
	bool CurrentLonLat(bool bSub, double& OutLon, double& OutLat) const;
	/** Sea distance (km, along the sea lanes when there is a route) from where we are to a port / a point. */
	double JumpKmToPort(bool bSub, int32 Port) const;
	double JumpKmToPoint(bool bSub, double InLon, double InLat) const;
	/** The jump: ends any voyage, puts the vessel in the port, and moves the clock on by the sailing time (km at CruiseKn). */
	bool JumpToPort(bool bSub, int32 Port, double& OutHours);
	/** The submarine only: free sailing at a point at sea, the clock moved on. */
	bool JumpToPoint(double InLon, double InLat, double& OutHours);

	// ---- maths (static, unit tested through Voyage.SelfTest)
	static double GreatCircleKm(double Lon1, double Lat1, double Lon2, double Lat2);
	static double InitialBearingDeg(double Lon1, double Lat1, double Lon2, double Lat2);
	static void Destination(double Lon, double Lat, double BearingDeg, double Km, double& OutLon, double& OutLat);
	static void SunPosition(const FDateTime& Utc, double Lon, double Lat, double& OutElevationDeg, double& OutAzimuthDeg);

private:
	bool LoadData();
	void LoadSubHome();
	void SaveSubHome() const;
	void LoadLocation();
	void PointAlongRoute(double Km, double& OutLon, double& OutLat, double& OutBearing) const;
	void RegisterCommands();

	struct FEdge { int32 A, B; float Km; int32 FirstPt, NumPts; int32 Pass; };
	TArray<FVector2D> Nodes;             // lon, lat
	TArray<FEdge> Edges;
	TArray<FVector2D> EdgePts;           // all edges' points, (lon, lat)
	TArray<FString> PassNames;
	TArray<TArray<TPair<int32, int32>>> Adj;   // per node: (edge, other node)
	TSet<FString> SkipPasses;
	UPROPERTY() TArray<FVoyagePort> Ports;
	bool bLoaded = false;
	bool bHasSaved = false;
	FString SavedText;
	double AutoSaveTimer = 60.0;
	float Warp = 1.f;
	TArray<IConsoleObject*> Commands;
};
