#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HarbourVarietyMath.h"
#include "HarbourSceneryActor.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

/**
 * Runtime-swappable fictional harbour scenery for Phase 18 (Harbour Variety).
 * Inherits from AActor (not AStaticMeshActor) so UShipVoyageComponent::ShowHarbour()
 * does not collide with it; visibility and collision are driven by UHarbourVarietyComponent.
 */
UCLASS(NotBlueprintable)
class MYPROJECT_API AHarbourSceneryActor : public AActor
{
	GENERATED_BODY()

public:
	AHarbourSceneryActor();

	void ApplyLayout(const HarbourVarietyMath::FHarbourLayoutSpec& Layout);
	void SetSceneryVisible(bool bVisible);

private:
	static UStaticMesh* LoadMeshOrFallback(const FString& PrimaryPath, const TCHAR* FallbackPath);

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> LandMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> QuayMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> TerminalMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> PropsMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> BreakwaterMesh;
	UPROPERTY(VisibleAnywhere) TArray<TObjectPtr<UStaticMeshComponent>> BuoyMeshes;
};
