#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "JetView.generated.h"

class UCameraComponent;

/**
 * Phase 22: the cameras around the F-35B and their look (exposure, cockpit fill light).
 * Modes: chase (behind and above), hover (low front-left three-quarter, for the STOVL pose), cockpit (the pilot's eye),
 * deck (from the deck ahead of the aircraft). The owner calls Init with the pilot's eye (aircraft frame, cm).
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class MYPROJECT_API UJetViewComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UJetViewComponent();

	void Init(USceneComponent* InAirframe, const FVector& InEyeLocal);
	/** chase | hover | cockpit | deck; makes the first local player look through this camera */
	void SetMode(FName InMode);
	FName GetMode() const { return Mode; }
	UCameraComponent* GetCamera() const { return Cam; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	void Place();

	UPROPERTY(Transient)
	TObjectPtr<UCameraComponent> Cam;
	TWeakObjectPtr<USceneComponent> Airframe;
	FVector EyeLocal = FVector(162.f, 0.f, 47.f);
	FName Mode = TEXT("chase");
};
