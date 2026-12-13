#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "JetOverlay.generated.h"

UCLASS()
class MYPROJECT_API UJetOverlay : public UUserWidget
{
	GENERATED_BODY()
public:
	bool bShowHelmet = false;
	bool ShowCourse = false;
	int32 CourseScore = 0, GateIndex = 0;
	FVector Gate = FVector::ZeroVector, Across = FVector::RightVector;
	float Speed = 0, Height = 0, Vertical = 0, Heading = 0;
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& Cull,
		FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
};
