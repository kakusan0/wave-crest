#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VoyageTrafficMath.h"
#include "RadarWidget.generated.h"

/**
 * Phase 17: toggleable marine PPI radar HUD drawn with Slate NativePaint.
 * Shows concentric range rings (10 / 20 / 30 km), heading line, nearby AI ships with course vectors,
 * and CPA/TCPA readout. Radar operates independently of fog/night visual lookout range.
 */
UCLASS()
class MYPROJECT_API URadarWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void Toggle();
	void SetRadarVisible(bool bInVisible);
	bool IsRadarVisible() const { return bRadarVisible; }
	/** The ship's voyage component: the scope is drawn only while it sails the open sea (not in a harbour). */
	void SetVoyage(class UShipVoyageComponent* InVoyage) { Voyage = InVoyage; }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Radar")
	float MaxRangeKm = float(VoyageTrafficMath::kSpawnRadiusKm);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	FSlateFontInfo MakeFont(int32 Size, bool bBold = false) const;
	bool bRadarVisible = true;
	TWeakObjectPtr<class UShipVoyageComponent> Voyage;
};
