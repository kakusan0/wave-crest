#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VoyageSubsystem.h"
#include "WorldMapWidget.generated.h"

class UTexture2D;

/**
 * Phase 16c: the world map. Drawn entirely in NativePaint (no Blueprint):
 *  - the baked map (T_WorldMap, equirectangular), zoom with the wheel, drag to pan
 *  - ports as dots; hover shows the name; click = departure, click again = arrival -> the route and its length / time
 *  - Enter sets the voyage (UVoyageSubsystem::SetVoyage); the ship's position and the route travelled are drawn on it
 *  - 1..4 = time warp x1 / x10 / x100 / x1000 while at sea; O or Esc closes
 */
UCLASS()
class MYPROJECT_API UWorldMapWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual void NativeConstruct() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& Cull, FSlateWindowElementList& Out,
		int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& Geo, const FPointerEvent& E) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& Geo, const FPointerEvent& E) override;
	virtual FReply NativeOnMouseMove(const FGeometry& Geo, const FPointerEvent& E) override;
	virtual FReply NativeOnMouseWheel(const FGeometry& Geo, const FPointerEvent& E) override;
	virtual FReply NativeOnKeyDown(const FGeometry& Geo, const FKeyEvent& E) override;
	virtual bool NativeSupportsKeyboardFocus() const override { return true; }

	/** Called by the component to close the map (O / Esc). */
	DECLARE_DELEGATE(FOnClose);
	FOnClose OnClose;

	/** Centre the view on a lon / lat (deg) at a zoom (1 = whole world). */
	void FocusOn(double Lon, double Lat, float NewZoom);

private:
	FVector2D LonLatToLocal(const FVector2D& LonLat, const FVector2D& Size) const;
	FVector2D LocalToLonLat(const FVector2D& P, const FVector2D& Size) const;
	int32 PortAt(const FVector2D& Local, const FVector2D& Size) const;
	void UpdatePreview();
	void DrawPolyline(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const TArray<FVector2D>& LonLat,
		const FLinearColor& Color, float Thickness, int32 First = 0, int32 Last = -1) const;

	UPROPERTY(Transient) TObjectPtr<UTexture2D> MapTex;
	FSlateBrush MapBrush;
	UVoyageSubsystem* Voy() const;

	// view: Centre in normalised map coordinates (0..1), Zoom 1 = fit the width
	FVector2D Centre = FVector2D(0.5, 0.5);
	float Zoom = 1.f;
	bool bDragging = false;
	bool bDragMoved = false;
	FVector2D DragStart, CentreAtDrag;
	FVector2D LastSize = FVector2D(1920, 1080);

	int32 Hover = INDEX_NONE;
	int32 SelFrom = INDEX_NONE;
	int32 SelTo = INDEX_NONE;
	FVoyageRoute Preview;
	FString Message;
};
