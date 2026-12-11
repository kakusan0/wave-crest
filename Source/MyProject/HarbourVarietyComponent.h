#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HarbourVarietyMath.h"
#include "HarbourVarietyComponent.generated.h"

class AHarbourSceneryActor;
class AStaticMeshActor;
class IConsoleObject;

/**
 * Runtime harbour variety manager for Phase 18 (Stage 2).
 * Auto-attached to BP_CruiseShip by UShipKeyGuideComponent (Zero-BP-Edit).
 * Swaps fictional harbour scenery, channel buoys, approach gates, and berth heading
 * seamlessly inside L_Harbor based on the active World Voyage port.
 */
UCLASS(ClassGroup = (CruiseShip), meta = (BlueprintSpawnableComponent))
class MYPROJECT_API UHarbourVarietyComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHarbourVarietyComponent();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/** Apply the harbour style corresponding to a real port ID in UVoyageSubsystem. */
	void ApplyPortStyle(int32 PortId);
	/** Apply a specific harbour style directly (also callable from Harbour.Style console command). */
	void ApplyStyle(HarbourVarietyMath::EHarbourStyle Style);
	/** Restore the original L_Harbor default layout (used when no world voyage is active). */
	void RestoreDefaultHarbour();
	/** Hide custom harbour scenery while on the open sea, and show it again on harbour entry. */
	void SetAtSea(bool bInAtSea);

	bool IsCustomStyleActive() const { return bCustomActive; }
	/** v0.27: the ship lies at the berth of a styled harbour and will leave: the harbour route the other way round
	 *  (berth -> gates -> sea). No change in the harbour as built. */
	void UseDepartureRoute();
	/** Phase 20h: the berth (ship origin) and QuayB (berth x, quay face y, quay half length) now in use, in cm. */
	void GetBerthAndQuay(FVector& Berth, FVector& Quay) const
	{
		Berth = GetShipVec(TEXT("BerthLocation"), DefaultBerthLocation);
		Quay = GetShipVec(TEXT("QuayB"), DefaultQuayB);
	}
	HarbourVarietyMath::EHarbourStyle GetActiveStyle() const { return ActiveStyle; }
	FString GetActiveStyleNameJp() const;
	static FString StyleDisplayNameJp(HarbourVarietyMath::EHarbourStyle Style);

private:
	FVector GetShipVec(const TCHAR* Name, const FVector& Default) const;
	void SetShipVec(const TCHAR* Name, const FVector& Value);
	float GetShipNum(const TCHAR* Name, float Default) const;
	void SetShipNum(const TCHAR* Name, float Value);
	void HideDefaultPortB(bool bHide);
	void ApplyRoutePlannerLayout(const HarbourVarietyMath::FHarbourLayoutSpec& Layout);
	void RestoreRoutePlannerDefaults();
	void OnStyleConsoleCommand(const TArray<FString>& Args);

	UPROPERTY(Transient) TObjectPtr<AHarbourSceneryActor> SceneryActor;
	TArray<TWeakObjectPtr<AStaticMeshActor>> HiddenDefaultActors;

	bool bDefaultsCaptured = false;
	bool bCustomActive = false;
	bool bAtSea = false;
	HarbourVarietyMath::EHarbourStyle ActiveStyle = HarbourVarietyMath::EHarbourStyle::Metropolis;

	FVector DefaultGate1 = FVector(80000.0, 0.0, 0.0);
	FVector DefaultGate2 = FVector(170000.0, 40000.0, 0.0);
	FVector DefaultGate3 = FVector(240000.0, 110000.0, 0.0);
	FVector DefaultBerthLocation = FVector(300000.0, 150000.0, 0.0);
	FVector DefaultDestination = FVector(300000.0, 150000.0, 0.0);
	FVector DefaultQuayB = FVector(300000.0, 151990.0, 20000.0);
	float DefaultBerthHeading = 0.f;
	FVector DefaultArrivalStart = FVector(30000.0, 0.0, 0.0);
	float DefaultArrivalYaw = 0.f;
	TArray<FVector2D> DefaultSuggestHarbor;
	/** the styled harbour's arrival route (sea -> gates -> berth), for UseDepartureRoute */
	TArray<FVector2D> ArrivalRoutePts;

	IConsoleObject* StyleCmd = nullptr;
};
