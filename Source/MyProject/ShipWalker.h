#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ShipWalker.generated.h"

class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class UShipWalkComponent;
struct FInputActionValue;

/**
 * First-person passenger used by the walk mode (ship tour while under way).
 * Walks on the decks and rooms attached to the moving ship (the character movement follows its base).
 * Controls are created at runtime (no input assets): WASD walk, Shift run, mouse look, Space jump, E use door.
 */
UCLASS()
class MYPROJECT_API AShipWalker : public ACharacter
{
	GENERATED_BODY()

public:
	AShipWalker();
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PawnClientRestart() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Walk") TObjectPtr<UCameraComponent> Camera;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Walk") float WalkSpeed = 160.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Walk") float RunSpeed = 420.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Walk") float LookRate = 0.35f;
	/** Test aid: constant move input (X right, Y forward) and turn rate (deg/s), applied every frame while non-zero. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Walk|Test") FVector2D TestMove = FVector2D::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Walk|Test") float TestTurnRate = 0.f;
	virtual void Tick(float DeltaSeconds) override;

	/** The ship component that spawned this walker (doors and leaving the walk mode go through it). */
	TWeakObjectPtr<UShipWalkComponent> WalkOwner;

	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> Mapping;

private:
	void Move(const FInputActionValue& V);
	void Look(const FInputActionValue& V);
	void RunOn(const FInputActionValue& V);
	void RunOff(const FInputActionValue& V);
	void Use(const FInputActionValue& V);
	void JumpOrSpin(const FInputActionValue& V);
	void BetUp(const FInputActionValue& V);
	void BetDown(const FInputActionValue& V);
	void SideLeft(const FInputActionValue& V);
	void SideRight(const FInputActionValue& V);
	void ClearBets(const FInputActionValue& V);
	void BuildInput();

	UPROPERTY(Transient) TObjectPtr<UInputAction> MoveAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> LookAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> RunAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> JumpAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> UseAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> BetUpAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> BetDownAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> SideLeftAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> SideRightAction;
	UPROPERTY(Transient) TObjectPtr<UInputAction> ClearAction;
};
