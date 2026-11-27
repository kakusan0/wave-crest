#pragma once

#include "CoreMinimal.h"
#include "RouteTypes.generated.h"

/** A turning point of the planned route. Positions are Unreal world centimetres (X = north, Y = east). */
USTRUCT(BlueprintType)
struct FRouteWaypoint
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Route")
	FVector2D Pos = FVector2D::ZeroVector;

	/** Planned speed (knots) on the leg that starts at this waypoint. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Route")
	float SpeedKn = 15.f;

	/** Planned turning radius (m) when turning at this waypoint. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Route")
	float TurnRadiusM = 600.f;
};

/** Evaluated leg between two waypoints. Flag: 0 ok, 1 caution, 2 danger. */
USTRUCT(BlueprintType)
struct FRouteLeg
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Route") float DistM = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Route") float Bearing = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Route") float TimeS = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Route") float MinDepthM = 0.f;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Route") int32 Flag = 0;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Route") FString Message;
};
