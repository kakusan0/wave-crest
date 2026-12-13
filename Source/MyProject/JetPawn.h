#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "JetMath.h"
#include "JetRings.h"
#if WITH_EDITOR
#include "JetCircuitTest.h"
#endif
#include "JetPawn.generated.h"

UCLASS()
class MYPROJECT_API AJetPawn : public APawn
{
	GENERATED_BODY()
public:
	AJetPawn();
	void StartOnDeck(class AAssaultShipActor* Deck);
	void ShiftWithShip(const FVector& Delta);
	bool CanLeave() const;
	FString Status() const;
	virtual void Tick(float Dt) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
#if WITH_EDITOR
	bool bRunCircuit = false;
	FJetCircuitTest Circuit;
#endif
	UPROPERTY() TObjectPtr<class UStaticMeshComponent> Stick;
	UPROPERTY() TObjectPtr<class UStaticMeshComponent> Throttle;
	UPROPERTY() TObjectPtr<class UStaticMeshComponent> PedalL;
	UPROPERTY() TObjectPtr<class UStaticMeshComponent> PedalR;
	UPROPERTY() TObjectPtr<class UJetOverlay> Overlay;
	FVector ThrottleBase = FVector::ZeroVector;
	float ThrottleTravel = 0.f;
	bool bHelmet = true;
	FJetRings Course;
	FTransform CourseOrigin;
	void UpdateCourse(bool bToggle);
	void UpdateCockpit(float Dt);
	UPROPERTY() TObjectPtr<class UJetViewComponent> View;
	UPROPERTY() TObjectPtr<class UJetFxComponent> Fx;
	UPROPERTY() TObjectPtr<class UJetStovlRigComponent> Rig;
	UPROPERTY() TObjectPtr<class AAssaultShipActor> Carrier;
	JetMath::FState State;
	JetMath::FInput Command;
	float RelativeSpeed = 0;
	bool bOnDeck = false;
};
