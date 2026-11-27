#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ShipMarkingsComponent.generated.h"

class UDecalComponent;
class UMaterialInterface;

/** One painted marking on the hull (all positions in the ship's local space, cm). */
USTRUCT(BlueprintType)
struct FShipMarking
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Marking") FName Name;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Marking") TSoftObjectPtr<UMaterialInterface> Material;
	/** Centre of the marking on the hull surface. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Marking") FVector Location = FVector::ZeroVector;
	/** Direction from the hull toward the viewer (surface normal, roughly). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Marking") FVector Outward = FVector(0, 1, 0);
	/** Reading direction of the text as seen from outside (left to right). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Marking") FVector ReadDir = FVector(1, 0, 0);
	/** Width x height on the hull (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Marking") FVector2D Size = FVector2D(100, 100);
	/** Projection depth (cm); large enough to cover the hull's curvature. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Marking") float Depth = 200.f;
};

/**
 * Paints the fictional ship's hull markings with decals (Phase 13): name and port of registry, draft marks at
 * bow and stern, the bulbous-bow mark and lifeboat numbers. The decals are created when the component registers
 * (editor and game), attached to the hull component so they roll with the waves, and are never saved.
 */
UCLASS(ClassGroup = (CruiseShip), meta = (BlueprintSpawnableComponent))
class MYPROJECT_API UShipMarkingsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UShipMarkingsComponent();
	virtual void OnRegister() override;
	virtual void OnUnregister() override;
#if WITH_EDITOR
	/** Editing the Markings array in the Details panel rebuilds the decals at once. */
	virtual void PostEditChangeProperty(FPropertyChangedEvent& Event) override;
#endif

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Markings") FName AttachTo = TEXT("ShipBody");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Markings") TArray<FShipMarking> Markings;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Markings") int32 NumDecals = 0;

private:
	void Build();
	void Clear();

	UPROPERTY(Transient) TArray<TObjectPtr<UDecalComponent>> Decals;
};
