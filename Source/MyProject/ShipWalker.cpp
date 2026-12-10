#include "ShipWalker.h"
#include "ShipWalkComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

AShipWalker::AShipWalker()
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(34.f, 88.f);
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(GetCapsuleComponent());
	Camera->SetRelativeLocation(FVector(0.f, 0.f, 70.f)); // eye height ~1.6 m
	Camera->bUsePawnControlRotation = true;
	Camera->SetFieldOfView(80.f);
	bUseControllerRotationYaw = true;
	UCharacterMovementComponent* M = GetCharacterMovement();
	M->MaxWalkSpeed = WalkSpeed;
	M->JumpZVelocity = 320.f;
	M->MaxStepHeight = 30.f;
	M->SetWalkableFloorAngle(50.f);
	// stay on the ship while grounded (UpdateBasedMovement); while airborne, UShipWalkComponent carries the walker
	// by the exact ship frame delta so jumping never inherits inflated base/pitch velocity and lands on the exact spot
	M->bImpartBaseVelocityX = M->bImpartBaseVelocityY = M->bImpartBaseVelocityZ = false;
	M->bImpartBaseAngularVelocity = false;
	// ignore ShipBody's wave pitch/roll rotation so Euler coupling cannot jitter camera yaw;
	// UShipWalkComponent applies the ship's pure steering DeltaYaw each frame instead
	M->bIgnoreBaseRotation = true;
	M->bUseFlatBaseForFloorChecks = true;
	M->bCanWalkOffLedges = true;
	M->bMaintainHorizontalGroundVelocity = true;
}

void AShipWalker::BuildInput()
{
	if (Mapping)
	{
		return;
	}
	auto MakeAction = [this](const TCHAR* Name, EInputActionValueType Type)
	{
		UInputAction* A = NewObject<UInputAction>(this, Name);
		A->ValueType = Type;
		return A;
	};
	MoveAction = MakeAction(TEXT("IA_WalkMove"), EInputActionValueType::Axis2D);
	LookAction = MakeAction(TEXT("IA_WalkLook"), EInputActionValueType::Axis2D);
	RunAction = MakeAction(TEXT("IA_WalkRun"), EInputActionValueType::Boolean);
	JumpAction = MakeAction(TEXT("IA_WalkJump"), EInputActionValueType::Boolean);
	UseAction = MakeAction(TEXT("IA_WalkUse"), EInputActionValueType::Boolean);
	BetUpAction = MakeAction(TEXT("IA_WalkBetUp"), EInputActionValueType::Boolean);
	BetDownAction = MakeAction(TEXT("IA_WalkBetDown"), EInputActionValueType::Boolean);
	SideLeftAction = MakeAction(TEXT("IA_WalkSideLeft"), EInputActionValueType::Boolean);
	SideRightAction = MakeAction(TEXT("IA_WalkSideRight"), EInputActionValueType::Boolean);
	ClearAction = MakeAction(TEXT("IA_WalkClear"), EInputActionValueType::Boolean);

	Mapping = NewObject<UInputMappingContext>(this, TEXT("IMC_Walk"));
	auto Map = [this](UInputAction* A, const FKey& Key, bool bSwizzle, bool bNegate)
	{
		FEnhancedActionKeyMapping& KM = Mapping->MapKey(A, Key);
		if (bSwizzle)
		{
			UInputModifierSwizzleAxis* S = NewObject<UInputModifierSwizzleAxis>(Mapping);
			S->Order = EInputAxisSwizzle::YXZ;
			KM.Modifiers.Add(S);
		}
		if (bNegate)
		{
			KM.Modifiers.Add(NewObject<UInputModifierNegate>(Mapping));
		}
	};
	// X = right, Y = forward
	Map(MoveAction, EKeys::W, true, false);
	Map(MoveAction, EKeys::S, true, true);
	Map(MoveAction, EKeys::D, false, false);
	Map(MoveAction, EKeys::A, false, true);
	Map(MoveAction, EKeys::Up, true, false);
	Map(MoveAction, EKeys::Down, true, true);
	Map(LookAction, EKeys::Mouse2D, false, false);
	Map(RunAction, EKeys::LeftShift, false, false);
	Map(JumpAction, EKeys::SpaceBar, false, false);
	Map(UseAction, EKeys::E, false, false);
	// seated at a slot machine (Phase 19b): the arrows change the bet (walking, they still walk)
	Map(BetUpAction, EKeys::Up, false, false);
	Map(BetDownAction, EKeys::Down, false, false);
	// at the roulette (Phase 19d): the place of the bet and taking it back
	Map(SideLeftAction, EKeys::Left, false, false);
	Map(SideRightAction, EKeys::Right, false, false);
	Map(ClearAction, EKeys::BackSpace, false, false);
}

void AShipWalker::PawnClientRestart()
{
	Super::PawnClientRestart();
	BuildInput();
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Sub->AddMappingContext(Mapping, 50);
		}
	}
}

void AShipWalker::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	BuildInput();
	if (UEnhancedInputComponent* EI = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		EI->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AShipWalker::Move);
		EI->BindAction(LookAction, ETriggerEvent::Triggered, this, &AShipWalker::Look);
		EI->BindAction(RunAction, ETriggerEvent::Started, this, &AShipWalker::RunOn);
		EI->BindAction(RunAction, ETriggerEvent::Completed, this, &AShipWalker::RunOff);
		EI->BindAction(JumpAction, ETriggerEvent::Started, this, &AShipWalker::JumpOrSpin);
		EI->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
		EI->BindAction(UseAction, ETriggerEvent::Started, this, &AShipWalker::Use);
		EI->BindAction(BetUpAction, ETriggerEvent::Started, this, &AShipWalker::BetUp);
		EI->BindAction(BetDownAction, ETriggerEvent::Started, this, &AShipWalker::BetDown);
		EI->BindAction(SideLeftAction, ETriggerEvent::Started, this, &AShipWalker::SideLeft);
		EI->BindAction(SideRightAction, ETriggerEvent::Started, this, &AShipWalker::SideRight);
		EI->BindAction(ClearAction, ETriggerEvent::Started, this, &AShipWalker::ClearBets);
	}
}

void AShipWalker::Move(const FInputActionValue& V)
{
	if (WalkOwner.IsValid() && WalkOwner->IsSeated())
	{
		return;   // seated at a slot machine
	}
	const FVector2D In = V.Get<FVector2D>();
	const FRotator Yaw(0.f, GetControlRotation().Yaw, 0.f);
	AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::X), In.Y);
	AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y), In.X);
}

void AShipWalker::Look(const FInputActionValue& V)
{
	const FVector2D In = V.Get<FVector2D>();
	AddControllerYawInput(In.X * LookRate);
	AddControllerPitchInput(-In.Y * LookRate);
}

void AShipWalker::RunOn(const FInputActionValue&)
{
	GetCharacterMovement()->MaxWalkSpeed = RunSpeed;
}

void AShipWalker::RunOff(const FInputActionValue&)
{
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
}

void AShipWalker::Use(const FInputActionValue&)
{
	if (UShipWalkComponent* C = WalkOwner.Get())
	{
		C->UseNearestLink(this);
	}
}

void AShipWalker::JumpOrSpin(const FInputActionValue&)
{
	if (WalkOwner.IsValid() && WalkOwner->IsSeated())
	{
		WalkOwner->SlotSpin();
		return;
	}
	Jump();
}

void AShipWalker::BetUp(const FInputActionValue&)
{
	if (WalkOwner.IsValid()) { WalkOwner->SlotBet(+1); }
}

void AShipWalker::BetDown(const FInputActionValue&)
{
	if (WalkOwner.IsValid()) { WalkOwner->SlotBet(-1); }
}

void AShipWalker::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!TestMove.IsNearlyZero())
	{
		const FRotator Yaw(0.f, GetControlRotation().Yaw, 0.f);
		AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::X), TestMove.Y);
		AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y), TestMove.X);
	}
	if (TestTurnRate != 0.f && Controller)
	{
		Controller->SetControlRotation(GetControlRotation() + FRotator(0.f, TestTurnRate * DeltaSeconds, 0.f));
	}
}

void AShipWalker::SideLeft(const FInputActionValue&)
{
	if (WalkOwner.IsValid()) { WalkOwner->SlotSide(-1); }
}

void AShipWalker::SideRight(const FInputActionValue&)
{
	if (WalkOwner.IsValid()) { WalkOwner->SlotSide(+1); }
}

void AShipWalker::ClearBets(const FInputActionValue&)
{
	if (WalkOwner.IsValid()) { WalkOwner->SlotClear(); }
}
