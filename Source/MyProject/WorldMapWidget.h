#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VoyageSubsystem.h"
#include "WorldMapWidget.generated.h"

class UTexture2D;

/**
 * Phase 16c / 17: the world map. Drawn entirely in NativePaint (no Blueprint):
 *  - the baked map (T_WorldMap, equirectangular), zoom with the wheel, drag to pan
 *  - ports as dots; hover shows the name; sequential click adds departure -> up to 5 waypoints -> arrival (max 7 ports)
 *  - right-click / BackSpace removes last port; Shift+right-click / Delete clears all
 *  - Enter / Space sets the itinerary (UVoyageSubsystem::SetItinerary); ship position and leg progress are drawn on it
 *  - 1..4 = time warp x1 / x10 / x100 / x1000 while at sea; R resumes saved voyage; Home centres; O or Esc closes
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

	/** Phase 20h: the submarine's map. Naval ports are shown (the cruise ship's map leaves naval-only ports off), the
	 *  voyage starts at the port the boat lies in (locked as the first port), H makes a naval port the home port. */
	void SetSubMode(bool bSub);

private:
	bool bSubMode = false;
	/** a port drawn / clickable on this map */
	bool ShowsPort(const FVoyagePort& P) const { return bSubMode || P.bCivil; }
	/** the submarine plans a new voyage (no voyage under way): the first port is fixed to where it lies */
	bool SubStartLocked() const;
	void ResetToSubStart();
	FVector2D LonLatToLocal(const FVector2D& LonLat, const FVector2D& Size) const;
	FVector2D LocalToLonLat(const FVector2D& P, const FVector2D& Size) const;
	int32 PortAt(const FVector2D& Local, const FVector2D& Size) const;
	bool UpdatePreview();
	void SyncFromSubsystem(const UVoyageSubsystem* V);
	bool MatchesActiveItinerary(const UVoyageSubsystem* V) const;
	void DrawPolyline(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const TArray<FVector2D>& LonLat,
		const FLinearColor& Color, float Thickness, int32 First = 0, int32 Last = -1) const;
	/** v0.26: zoomed in, the land is drawn as triangles and coastlines (land_50m.bin) so it stays sharp */
	void DrawLand(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo) const;
	/** v0.26: latitude / longitude lines with labels when zoomed in */
	void DrawGrid(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo) const;
	/** v0.26: where we are now (lon, lat) and the heading of the ship / submarine; false when not known */
	bool OwnPosition(const UVoyageSubsystem* V, double& Lon, double& Lat, double& HeadingDeg) const;

	UPROPERTY(Transient) TObjectPtr<UTexture2D> MapTex;
	FSlateBrush MapBrush;
	UVoyageSubsystem* Voy() const;

	// view: Centre in normalised map coordinates (0..1), Zoom 1 = fit the width
	FVector2D Centre = FVector2D(0.5, 0.5);
	float Zoom = 1.f;
	static constexpr float MaxZoom = 80.f;
	bool bDragging = false;
	bool bDragMoved = false;
	FVector2D DragStart, CentreAtDrag;
	FVector2D LastSize = FVector2D(1920, 1080);

	int32 Hover = INDEX_NONE;
	TArray<int32> SelPorts;
	TArray<FVoyageRoute> PreviewLegs;
	double PreviewTotalKm = 0.0;
	FString Message;

	// v0.27: J moves the vessel to a port (the submarine also to a point at sea); J twice to confirm
	FVector2D LastMouse = FVector2D(-1, -1);
	int32 JumpPort = INDEX_NONE;
	bool bJumpSea = false;
	double JumpLon = 0.0, JumpLat = 0.0;
	double JumpAskedAt = -100.0;
	void OnJumpKey(class UVoyageSubsystem* V);

	// v0.31: sailing free, a click on the sea picks a point (Enter makes it the set point: the set course runs to it)
	bool bPendingMark = false;
	double PendingLon = 0.0, PendingLat = 0.0;
	/** the predicted track: from the vessel along the set course to the point steered for, and the point itself */
	void DrawSetCourse(FSlateWindowElementList& Out, int32 Layer, const FGeometry& Geo, const UVoyageSubsystem* V) const;
};
