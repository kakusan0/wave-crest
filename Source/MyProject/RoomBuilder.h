#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InteriorTypes.h"
#include "RoomBuilder.generated.h"

class UHierarchicalInstancedStaticMeshComponent;

/**
 * Builds one room from the modular kit: room type (shape + furnishing rules) x theme (materials, lights)
 * x seed (furniture layout). Every part is drawn as instances (one HISM per mesh/material combination).
 * The room occupies actor-local X 0..WidthM*100, Y 0..DepthM*100; walls stand outside that area.
 */
UCLASS(Blueprintable)
class MYPROJECT_API ARoomBuilder : public AActor
{
	GENERATED_BODY()

public:
	ARoomBuilder();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Room")
	TObjectPtr<UInteriorKitData> Kit = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Room")
	TObjectPtr<URoomTypeData> RoomType = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Room")
	TObjectPtr<URoomThemeData> Theme = nullptr;

	/** Change to get a different furniture layout and wall decoration. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Room")
	int32 Seed = 1;

	/** Keep the current furniture layout (seed changes no longer move furniture; theme still applies). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Room")
	bool bLockFurniture = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Room")
	bool bShowCeiling = true;

	/** Leave out the south and west walls so the room can be seen from outside (showcase). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Room")
	bool bCutaway = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Room")
	bool bLights = true;

	/** Walls to leave out, one bit per side (1 = south, 2 = east, 4 = north, 8 = west). Used where rooms share a wall
	 *  with their neighbour or open onto a corridor (the ship's deck layout). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Room")
	int32 OmitWalls = 0;

	/** Movable parts, for rooms attached to the moving ship. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Room")
	bool bMovable = false;

	/** Instances and lights further than this from the camera are not drawn (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Room")
	float CullDistance = 6000.f;

	/** Last generated (or locked) furniture layout. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Room")
	TArray<FPlacedFurniture> Layout;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Room")
	int32 InstanceCount = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Room")
	int32 ComponentCount = 0;

	/** Furniture sets that did not fit (for tuning rules). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Room")
	int32 SkippedFurniture = 0;

	/** Test aid: average frames per second while playing (only when bMeasureFps). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Room|Debug")
	bool bMeasureFps = false;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Room|Debug")
	float MeasuredFps = 0.f;

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Room")
	void Rebuild();

	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Room")
	void NextSeed();

	UFUNCTION(BlueprintCallable, Category = "Room")
	FText Describe() const;

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	enum ECellKind : uint8 { Plain, Decor, Window, Glass, DoorL, DoorR };

	struct FWallSide
	{
		TArray<uint8> Kind;   // per 1 m cell
		TArray<bool> Tall;    // a tall item stands in front
		TArray<bool> Hung;    // a painting hangs here
		bool bDecor = false;
	};

	void Build();
	UHierarchicalInstancedStaticMeshComponent* Hism(UStaticMesh* Mesh, int32 Accent);
	void Add(UStaticMesh* Mesh, const FTransform& Xf, int32 Accent = -1);
	void PlaceModule(UStaticMesh* Mesh, float X, float Y, float Z, float Yaw);
	void BuildShell();
	void GenerateFurniture();
	void AddLights();

	int32 SideLen(int32 Side) const;
	bool SkipSide(int32 Side) const { return (bCutaway && (Side == 0 || Side == 3)) || (OmitWalls & (1 << Side)) != 0; }
	FVector2D SidePoint(int32 Side, float T) const;
	static float SideYaw(int32 Side) { return 90.f * Side; }
	FVector2D Inward(int32 Side) const;

	// occupancy grid (25 cm cells)
	bool Free(const FBox2D& B, bool bAisle) const;
	void Mark(const FBox2D& B);
	FBox2D Footprint(UStaticMesh* Mesh, const FVector2D& Origin, float Yaw, float Margin) const;
	UStaticMesh* PickItem(const UInteriorFurnitureSet* Set, FRandomStream& Rng) const;
	int32 PickAccent(UStaticMesh* Mesh, FRandomStream& Rng) const;
	bool TryWall(UStaticMesh* Mesh, const UInteriorFurnitureSet* Set, FRandomStream& Rng, bool bCorner);
	bool TryCenter(UStaticMesh* Mesh, const UInteriorFurnitureSet* Set, FRandomStream& Rng);
	bool TryHang(UStaticMesh* Mesh, FRandomStream& Rng);

	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<UHierarchicalInstancedStaticMeshComponent>> HismMap;

	int32 W = 0, D = 0, Floors = 1;
	float CeilZ = 300.f;
	TArray<FWallSide> Sides;
	TArray<uint8> Occ;      // 1 = furniture/pillar, 2 = aisle (free-standing items avoid it)
	int32 GX = 0, GY = 0;
	TArray<FVector2D> CenterSpots;   // free-standing sets placed (for rugs and chandeliers)
	TArray<float> CenterYaw;
	FBox2D StairBox = FBox2D(ForceInit);
	double FpsTime = 0.0;
	int32 FpsFrames = 0;
};
