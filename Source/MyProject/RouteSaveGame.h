#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "RouteTypes.h"
#include "RouteSaveGame.generated.h"

/** One saved route (slot names "Route1".."Route3"). */
UCLASS()
class MYPROJECT_API URouteSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY(VisibleAnywhere, Category = "Route")
	TArray<FRouteWaypoint> Waypoints;

	/** 0 = harbor run (gates), 1 = free voyage. */
	UPROPERTY(VisibleAnywhere, Category = "Route")
	int32 Mode = 0;
};
