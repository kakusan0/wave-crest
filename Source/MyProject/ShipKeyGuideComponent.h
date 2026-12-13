#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Blueprint/UserWidget.h"
#include "ShipKeyGuideComponent.generated.h"

class UInputAction;
class UInputMappingContext;
class UVerticalBox;
class UTextBlock;
class UShipWaveCamComponent;
class UShipDeckCamComponent;
class UShipHarbourComponent;
struct FInputActionValue;

/** One line of the guide: key caps on the left, what they do on the right. */
struct FKeyGuideLine
{
	TArray<FString> Keys;
	FString Text;
};

/** The on-screen key guide panel (built in code, no widget asset). */
UCLASS()
class MYPROJECT_API UKeyGuideWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	void Show(const FString& Title, const TArray<TPair<FString, TArray<FKeyGuideLine>>>& Groups);
protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
private:
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> List;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TitleText;
};

/**
 * Key guide for BP_CruiseShip (also lets Y change the weather under way): shows the keys that work right now (in port, under way, chart open, engine room,
 * walking, after docking) as key caps. F1 opens and closes it; it is open at the start of a game.
 */
UCLASS(ClassGroup = (CruiseShip), meta = (BlueprintSpawnableComponent))
class MYPROJECT_API UShipKeyGuideComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UShipKeyGuideComponent();
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION(BlueprintCallable, Category = "KeyGuide") void ToggleGuide();
	/** Y under way: next weather (clear ... snow), blending over the weather manager's BlendTime (about 40 s). */
	UFUNCTION(BlueprintCallable, Category = "KeyGuide") void CycleWeatherAtSea();
	/** O: the world map of real voyages (Phase 16). */
	UFUNCTION(BlueprintCallable, Category = "KeyGuide") void ToggleWorldMap();
	/** Tab: toggle the marine PPI radar HUD (Phase 17). */
	UFUNCTION(BlueprintCallable, Category = "KeyGuide") void ToggleRadar();
	/** F2 in port: command the submarine SSN-01 instead of the cruise ship, and back (Phase 20). */
	UFUNCTION(BlueprintCallable, Category = "KeyGuide") void ToggleVessel();
	/** Set cruise ship voyage destination from spoken/typed place name without opening the world map. */
	FString ApplyShipVoiceDestination(const FString& RawText);

	/** Shown when a game starts (F1 hides it). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KeyGuide") bool bOpenAtStart = true;
	/** Hide the HUD's one-line key list at the top of the screen (the guide replaces it). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KeyGuide") bool bHideHudKeyLine = true;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KeyGuide|State") bool bOpen = false;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "KeyGuide|State") FString Context;
	/** Test aid: set true to toggle the guide once. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KeyGuide|Test") bool bTestToggle = false;

private:
	void SetupInput();
	void AttachShipDetail();
	void OnCrab(const FInputActionValue& V);
	void OnCrabEnd(const FInputActionValue& V);
	FString CurrentContext() const;
	void Refresh();
	void HideHudKeyLine();
	float Num(FName Prop, float Default) const;

	UPROPERTY(Transient) TObjectPtr<UKeyGuideWidget> Panel;
	UPROPERTY(Transient) TObjectPtr<UInputAction> ToggleAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> WeatherAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> WaveCamAction;
	UPROPERTY(Transient) TObjectPtr<UShipWaveCamComponent> WaveCam;
	UPROPERTY(Transient) TObjectPtr<UShipDeckCamComponent> DeckCam;
	UPROPERTY(Transient) TObjectPtr<UInputAction> DeckCamAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> DeckLookAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> DeckZoomAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> OrbitAction;
	UPROPERTY(Transient) TObjectPtr<UShipHarbourComponent> Harbour;
	UPROPERTY(Transient) TObjectPtr<UInputAction> TugAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> WorldMapAction;
	UPROPERTY(Transient) TObjectPtr<class UWorldMapWidget> WorldMap;
	UPROPERTY(Transient) TObjectPtr<UInputAction> RadarAction;
	UPROPERTY(Transient) TObjectPtr<class URadarWidget> Radar;
	UPROPERTY(Transient) TObjectPtr<UInputAction> CrabAction;
	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> Mapping;
	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> VesselMapping;
	UPROPERTY(Transient) TObjectPtr<UInputAction> VesselAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> JetAction;
	UPROPERTY(Transient) TObjectPtr<class AJetPawn> Jet;
	void ToggleJet();
	UPROPERTY(Transient) TObjectPtr<class ASubmarinePawn> Submarine;
	/** O while commanding the submarine (the ship's mapping, which holds O, is off then) */
	UPROPERTY(Transient) TObjectPtr<class UInputAction> SubMapAction;
	void SubWorldMap();
	/** Y / T on the submarine: the ship Blueprint's own CycleWeather / CycleTimeOfDay (its keys are off while the
	 *  submarine is used) */
	UPROPERTY(Transient) TObjectPtr<class UInputAction> SubWeatherAction;
	UPROPERTY(Transient) TObjectPtr<class UInputAction> SubTimeAction;
	void SubWeather();
	void SubTime();
	/** F3: hide every on-screen guide and panel (filming); F3 again brings them back */
	void ToggleFilming();
	bool bFilming = false;
	UPROPERTY(Transient) TObjectPtr<class UInputAction> FilmAction;
	/** Q on cruise ship: push-to-talk microphone to set a voyage destination port by voice without opening the world map. */
	UPROPERTY(Transient) TObjectPtr<class UInputAction> VoicePortAction;
	bool bShipVoiceTalking = false;
	void OnVoicePortTalk(const FInputActionValue& V);
	void CallShipFunction(const TCHAR* Name);
	void SetShipHudVisible(bool bVisible);
	void SetShipShown(bool bShown);
	FTimerHandle InputTimer;
	float CheckTimer = 0.f;
	bool bHudLineHidden = false;
};
