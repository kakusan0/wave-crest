#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "InteriorTypes.generated.h"

class UStaticMesh;
class UMaterialInterface;

/** Where a furniture set may stand in a room. */
UENUM(BlueprintType)
enum class EFurniturePlacement : uint8
{
	Center,       // free-standing, keeps an aisle around it
	AgainstWall,  // back to a wall (beds, shelves, wardrobes, bar)
	Corner,       // in a room corner (plants, lamps)
	WallHang,     // on a wall at eye height (paintings)
	Ceiling,      // hangs from the ceiling (chandeliers, lamps)
	Rug           // under a free-standing set, never blocks anything
};

/** One mesh variant inside a furniture set. */
USTRUCT(BlueprintType)
struct FFurnitureItem
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interior")
	TObjectPtr<UStaticMesh> Mesh = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interior")
	float Weight = 1.f;

	/** Empty = any theme. Otherwise only used with a theme whose ThemeTag matches (and then preferred). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interior")
	FName ThemeTag;
};

/** A family of interchangeable furniture (DA_FurnitureSet_*). */
UCLASS(BlueprintType)
class MYPROJECT_API UInteriorFurnitureSet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior")
	EFurniturePlacement Placement = EFurniturePlacement::Center;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior")
	TArray<FFurnitureItem> Items;

	/** Free space (cm) kept around the set so people can walk past. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior")
	float ClearanceCm = 60.f;
};

/** How many of one furniture set a room type gets. */
USTRUCT(BlueprintType)
struct FRoomFurnitureRule
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interior")
	TObjectPtr<UInteriorFurnitureSet> Set = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interior")
	int32 Min = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interior")
	int32 Max = 1;
};

/** A piece placed at a fixed spot in the room (casino tables, slot banks): placed before the random furniture. */
USTRUCT(BlueprintType)
struct FRoomFixedFurniture
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interior")
	TObjectPtr<UStaticMesh> Mesh = nullptr;

	/** Room-local position of the mesh origin (cm; X along the width, Y along the depth, Z above the floor). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interior")
	FVector Location = FVector::ZeroVector;

	/** Room-local yaw (degrees). 0 = the mesh front (Unreal +Y) faces the room's +Y. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interior")
	float Yaw = 0.f;
};

/** Room shape and furnishing rules (DA_RoomType_*). Sizes are in 1 m grid cells; one storey is 3 m. */
UCLASS(BlueprintType)
class MYPROJECT_API URoomTypeData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior", meta = (ClampMin = 2, ClampMax = 40))
	int32 WidthM = 4;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior", meta = (ClampMin = 2, ClampMax = 40))
	int32 DepthM = 6;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior", meta = (ClampMin = 1, ClampMax = 3))
	int32 Floors = 1;

	/** Wall with the entrance: 0 south (Y = 0), 1 east, 2 north, 3 west. -1 = no door. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior")
	int32 DoorWall = 0;

	/** Outer (sea side) wall that gets windows, or -1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior")
	int32 WindowWall = 2;

	/** A window every N wall cells (0 = no windows). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior")
	int32 WindowEvery = 2;

	/** The window wall becomes glass doors with a private balcony outside. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior")
	bool bBalcony = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior")
	int32 BalconyDepthM = 2;

	/** Pillar grid spacing in cells (0 = no pillars). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior")
	int32 PillarSpacingM = 0;

	/** Rooms with 2+ storeys: gallery ring width (cells) on the upper floors, reached by a staircase. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior")
	int32 GalleryM = 0;

	/** Walking aisle from the door into the room, kept free of free-standing furniture (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior")
	float AisleCm = 120.f;

	/** One ceiling light per this many square metres. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior")
	float LightAreaM2 = 16.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior")
	TArray<FRoomFurnitureRule> Furniture;

	/** Pieces at fixed spots (placed first; the random furniture keeps clear of them). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior")
	TArray<FRoomFixedFurniture> Fixed;
};

/** Materials and lighting of a decoration style (DA_Theme_*). */
UCLASS(BlueprintType)
class MYPROJECT_API URoomThemeData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior")
	FText DisplayName;

	/** Matches FFurnitureItem::ThemeTag (e.g. Japanese, Tropical). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior")
	FName ThemeTag;

	/** Material per mesh slot name (Int_Floor, Int_Wall, Int_WallAccent, Int_Ceiling, Int_Trim, Int_Wood, Int_Fabric, Int_Stone, ...). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior")
	TMap<FName, TObjectPtr<UMaterialInterface>> SlotMaterials;

	/** Picked per item for the Int_Accent slot (paintings, rugs, cushions, bedspreads). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior")
	TArray<TObjectPtr<UMaterialInterface>> AccentMaterials;

	/** Decorated wall part used on some walls (panelled, shoji...). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior")
	TObjectPtr<UStaticMesh> DecorWall = nullptr;

	/** Chance (0-1) that a whole wall uses DecorWall. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior")
	float DecorWallChance = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior")
	TObjectPtr<UStaticMesh> DoorMesh = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior")
	TObjectPtr<UStaticMesh> PillarMesh = nullptr;

	/** Perimeter ceiling with indirect light strips. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior")
	bool bCoveCeiling = false;

	/** Round floor inlay in the middle of larger rooms. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior")
	bool bFloorMedallion = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior")
	FLinearColor LightColor = FLinearColor(1.f, 0.85f, 0.65f);

	/** Ceiling light intensity (candela). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior")
	float LightIntensity = 60.f;
};

/** The module parts of the kit (DA_InteriorKit). Themes can override some of them. */
UCLASS(BlueprintType)
class MYPROJECT_API UInteriorKitData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior") TObjectPtr<UStaticMesh> Floor = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior") TObjectPtr<UStaticMesh> FloorMedallion = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior") TObjectPtr<UStaticMesh> Ceiling = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior") TObjectPtr<UStaticMesh> CeilingCove = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior") TObjectPtr<UStaticMesh> Wall = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior") TObjectPtr<UStaticMesh> WallWindow = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior") TObjectPtr<UStaticMesh> WallGlass = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior") TObjectPtr<UStaticMesh> Door = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior") TObjectPtr<UStaticMesh> Corner = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior") TObjectPtr<UStaticMesh> Pillar = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior") TObjectPtr<UStaticMesh> Stair = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior") TObjectPtr<UStaticMesh> Railing = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior") TObjectPtr<UStaticMesh> BalconyDeck = nullptr;
	/** Set placed on balconies. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interior") TObjectPtr<UStaticMesh> BalconyFurniture = nullptr;
};

/** A furniture piece as placed by the builder (room-local transform). Kept when the layout is locked. */
USTRUCT(BlueprintType)
struct FPlacedFurniture
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interior")
	TObjectPtr<UStaticMesh> Mesh = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interior")
	FTransform Xform;

	/** Index into the theme's AccentMaterials, or -1. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Interior")
	int32 Accent = -1;
};
