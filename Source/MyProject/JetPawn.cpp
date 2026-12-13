#include "JetPawn.h"
#include "AssaultShip.h"
#include "JetShowcase.h"
#include "JetView.h"
#include "JetOverlay.h"
#include "JetStovlRig.h"
#include "JetFx.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"

namespace
{
	JetMath::V3 ToFlight(const FVector& V)
	{
		return {float(V.X * .01), float(-V.Y * .01), float(V.Z * .01)};
	}
	FVector ToWorldCm(const JetMath::V3& V)
	{
		return FVector(V.X, -V.Y, V.Z) * 100.;
	}
}

AJetPawn::AJetPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Airframe")));
	Rig = CreateDefaultSubobject<UJetStovlRigComponent>(TEXT("Rig"));
	View = CreateDefaultSubobject<UJetViewComponent>(TEXT("View"));
	Fx = CreateDefaultSubobject<UJetFxComponent>(TEXT("Fx"));
}

void AJetPawn::StartOnDeck(AAssaultShipActor* Deck)
{
	Carrier = Deck;
	LoadObstacles();
#if WITH_EDITOR
	if (FParse::Param(FCommandLine::Get(),TEXT("JetObstacleTest")))
	{
		auto Probe = [this](FTransform Frame,FVector A,FVector B,FName Expected)
		{
			float T = 1;
			const auto Hit = SweepObstacles(FTransform(Frame.GetRotation(),Frame.TransformPosition(A)),
				FTransform(Frame.GetRotation(),Frame.TransformPosition(B)),T);
			return Hit == Expected && (Hit.IsNone() || (T > 0 && T < 1));
		};
		bool Land = false;
		for (auto& Weak : Shores)
		{
			const auto* M = Weak.Get();
			if (M && !M->GetOwner()->IsHidden() && M->GetStaticMesh()->GetName().EndsWith(TEXT("_Land")))
			{
				const FVector Centre = M->GetStaticMesh()->GetBoundingBox().GetCenter();
				Land |= Probe(M->GetComponentTransform(),{0,Centre.Y,50000},{0,Centre.Y,0},TEXT("LAND"));
			}
		}
		const bool Bridge = Probe(LastDeck,{-5000,1260,2300},{6000,1260,2300},TEXT("BRIDGE"));
		const bool Wing = Probe(LastDeck,{-5000,500,2300},{6000,500,2300},TEXT("BRIDGE"));
		const bool Clear = Probe(LastDeck,{-11200,-400,2185},{12000,-400,2185},NAME_None)
			&& Probe(LastDeck,{-5000,1260,6000},{6000,1260,6000},NAME_None);
		UE_LOG(LogTemp,Log,TEXT("Jet obstacles: land=%d bridge=%d wing=%d clear=%d"),Land,Bridge,Wing,Clear);
	}
#endif
	AddTickPrerequisiteActor(Deck);
	const FVector Start = Deck->GetActorTransform().TransformPosition(FVector(
		Deck->StartXCm, Deck->LaneYCm, Deck->DeckZCm + JetMath::GearHeightM * 100.f));
	SetActorLocationAndRotation(Start, Deck->GetActorRotation());
	State.Pos = ToFlight(Start);
	State.Vel = ToFlight(Deck->DeckVelocity());
	State.Att = JetMath::Q4::FromHPB(Deck->GetActorRotation().Yaw, 0, 0);
	State.bStovl = true;
	State.DoorsOpen = 1;
	State.NozzleDeg = 90;
	bOnDeck = true;
	TMap<FName,UStaticMeshComponent*> Parts;
	auto Pivots = AJetShowcaseActor::BuildAirframe(this, RootComponent, Rig, Parts);
	Stick = Parts.FindRef(TEXT("Stick"));
	Throttle = Parts.FindRef(TEXT("Throttle"));
	PedalL = Parts.FindRef(TEXT("PedalL"));
	PedalR = Parts.FindRef(TEXT("PedalR"));
	ThrottleBase = Pivots.FindRef(TEXT("Throttle"));
	if (auto* PC = Cast<APlayerController>(GetController()))
	{
		Overlay = CreateWidget<UJetOverlay>(PC, UJetOverlay::StaticClass());
		if (Overlay)
		{
			Overlay->AddToViewport(12);
			Overlay->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
	}
	View->Init(RootComponent, Pivots.FindRef(TEXT("Eye")));
	View->SetMode(TEXT("chase"));
	auto* End = Parts.FindRef(TEXT("NozzleC"));
	Fx->Init(End ? End : Parts.FindRef(TEXT("NozzleB")), Parts.FindRef(TEXT("FanDoor")), RootComponent);
	Rig->STOVL_Blend = 1;
	UE_LOG(LogTemp, Log, TEXT("JetPawn: deck ready, parts=%d deck speed=%.1f"), Parts.Num(), Deck->SpeedMs);
}

void AJetPawn::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Overlay) Overlay->RemoveFromParent();
	if (Reason == EEndPlayReason::Destroyed && IsValid(Carrier)) Carrier->Destroy();
	Super::EndPlay(Reason);
}

void AJetPawn::ShiftWithShip(const FVector& Delta)
{
	if (!IsValid(Carrier)) return;
	Carrier->AddActorWorldOffset(Delta);
	LastDeck.AddToTranslation(Delta);
	CourseOrigin.AddToTranslation(Delta);
	AddActorWorldOffset(Delta);
	State.Pos = ToFlight(GetActorLocation());
}

bool AJetPawn::CanLeave() const
{
	return !IsValid(Carrier) || State.bCrashed || (bOnDeck && RelativeSpeed < 0.5f);
}

FString AJetPawn::Status() const
{
	if (State.bCrashed) return Impact.IsNone() ? FString(TEXT("F-35B   |   END   |   F4")) :
		FString::Printf(TEXT("F-35B   |   %s   |   F4"),*Impact.ToString());
	return FString::Printf(TEXT("F-35B   %s   %.0f kn   %.0f m   %s   %s   |   F1"),
		State.bStovl ? TEXT("STOVL") : TEXT("CRUISE"), RelativeSpeed / JetMath::KnToMs,
		State.Pos.Z, State.bGearDown ? TEXT("GEAR DOWN") : TEXT("GEAR UP"),
		bOnDeck ? TEXT("DECK") : TEXT("AIR"));
}

void AJetPawn::UpdateCourse(bool bToggle)
{
	if (!Overlay) return;
	if (bToggle)
	{
		if (Course.Active) Course.Active = false;
		else if (bOnDeck)
		{
			CourseOrigin = FTransform(Carrier->GetActorRotation(),GetActorLocation()-FVector(0,0,State.Pos.Z*100.f));
			Course.Start({0,0,State.Pos.Z});
		}
	}
	Overlay->ShowCourse = Course.Active && !State.bCrashed;
	if (!Overlay->ShowCourse) return;
	const FVector Local = CourseOrigin.InverseTransformPosition(GetActorLocation()) * .01;
	const int Before = Course.Next;
	Course.Advance({float(Local.X),float(Local.Y),float(Local.Z)});
	Overlay->CourseScore = Course.Score;
	Overlay->GateIndex = Course.Next;
	if (Before != Course.Next)
		UE_LOG(LogTemp,Log,TEXT("JetRings: gate=%d score=%d"),Course.Next,Course.Score);
	if (Course.Next < FJetRings::Count)
	{
		const auto G = FJetRings::Gates[Course.Next];
		Overlay->Gate = CourseOrigin.TransformPosition(FVector(G.X,G.Y,G.Z)*100.);
		Overlay->Across = CourseOrigin.GetUnitAxis(EAxis::Y);
	}
}

void AJetPawn::UpdateCockpit(float Dt)
{
	const float LeverTarget = State.bStovl ? Command.SpeedCmdKn / JetMath::StovlMaxKn : Command.Throttle / 1.15f;
	ThrottleTravel = FMath::FInterpTo(ThrottleTravel, LeverTarget, Dt, 9.f);
	if (Throttle) Throttle->SetRelativeLocation(ThrottleBase + FVector(ThrottleTravel * 9.f,0,0));
	auto Move = [Dt](UStaticMeshComponent* Part, const FRotator& Target)
	{
		if (Part) Part->SetRelativeRotation(FMath::RInterpTo(Part->GetRelativeRotation(),Target,Dt,14.f));
	};
	Move(Stick, FRotator(12.f * Command.Pitch,0,11.f * Command.Roll));
	Move(PedalL, FRotator(-7.f * Command.Yaw,0,0));
	Move(PedalR, FRotator(7.f * Command.Yaw,0,0));
	if (Overlay)
	{
		Overlay->bShowHelmet = bHelmet && View->GetMode() == TEXT("cockpit") && !State.bCrashed;
		Overlay->Speed = RelativeSpeed / JetMath::KnToMs;
		Overlay->Height = State.Pos.Z;
		Overlay->Vertical = State.Vel.Z;
		Overlay->Heading = State.HeadingDeg();
		Overlay->InvalidateLayoutAndVolatility();
	}
	View->UpdateInstruments(State.FuelKg / JetMath::FuelMaxKg, LeverTarget, State.bStovl, State.bGearDown);
}

void AJetPawn::Tick(float Dt)
{
	Super::Tick(Dt);
	auto* PC = Cast<APlayerController>(GetController());
	if (!PC || !IsValid(Carrier) || State.bCrashed || Dt <= 0) return;
	auto Axis = [PC](FKey Plus, FKey Minus) { return float(PC->IsInputKeyDown(Plus)) - float(PC->IsInputKeyDown(Minus)); };
	if (PC->WasInputKeyJustPressed(EKeys::H)) bHelmet = !bHelmet;
	if (PC->WasInputKeyJustPressed(EKeys::C))
	{
		View->SetMode(View->GetMode() == TEXT("chase") ? TEXT("cockpit") :
			View->GetMode() == TEXT("cockpit") ? TEXT("hover") : TEXT("chase"));
		UE_LOG(LogTemp, Log, TEXT("JetPawn: view=%s"), *View->GetMode().ToString());
	}
	if (!State.bOnGround && PC->WasInputKeyJustPressed(EKeys::G)) State.bGearDown = !State.bGearDown;
	const float Kn = RelativeSpeed / JetMath::KnToMs;
	if (PC->WasInputKeyJustPressed(EKeys::V))
	{
		if (State.bStovl && Kn >= JetMath::ConvertMinKn)
		{
			State.bStovl = false;
			Command.Throttle = .75f;
		}
		else if (!State.bStovl && Kn <= JetMath::StovlMaxKn)
		{
			State.bStovl = true;
			Command.SpeedCmdKn = Kn;
#if WITH_EDITOR
			bRunCircuit = FParse::Param(FCommandLine::Get(),TEXT("JetCircuitTest"));
#endif
		}
		UE_LOG(LogTemp, Log, TEXT("JetPawn: mode=%s"), State.bStovl ? TEXT("STOVL") : TEXT("cruise"));
	}
	const float Lever = Axis(EKeys::W,EKeys::S);
	Command.Pitch = Axis(EKeys::Down,EKeys::Up);
	Command.Roll = Axis(EKeys::Right,EKeys::Left);
	Command.Yaw = Axis(EKeys::D,EKeys::A);
	Command.bBrake = PC->IsInputKeyDown(EKeys::B);
	if (State.bStovl) Command.SpeedCmdKn = FMath::Clamp(Command.SpeedCmdKn + Lever*Dt*40.f,0.f,JetMath::StovlMaxKn);
	else Command.Throttle = FMath::Clamp(Command.Throttle + Lever*Dt*.4f,0.f,1.15f);
	if (Command.bBrake) Command.SpeedCmdKn = Command.Throttle = 0;

	FVector DeckPoint;
	const FVector Here = GetActorLocation();
	const bool Over = Carrier->DeckBelow(Here,DeckPoint) && Here.Z >= DeckPoint.Z;
	JetMath::FGround Ground;
	Ground.bHas = true;
	Ground.bWater = !Over;
	Ground.Z = float((Over ? DeckPoint.Z : Carrier->GetActorLocation().Z) * .01);
	const auto DeckVel = ToFlight(Carrier->DeckVelocity());
	if (Over) Ground.Vel = DeckVel;
	if (FVector::Dist2D(Here,Carrier->GetActorLocation()) < 40000.) Ground.RefVel = DeckVel;
#if WITH_EDITOR
	if (bRunCircuit)
	{
		const bool WasDescending = Circuit.Descending;
		Circuit.Input(State, Command, ToFlight(Carrier->SpotWorld(3)), Ground.RefVel, Dt);
		if (Circuit.Descending && !WasDescending)
			UE_LOG(LogTemp,Log,TEXT("JetCircuit: hover over deck"));
	}
#endif
	const bool WasGrounded = State.bOnGround;
	JetMath::Step(State, Command, Ground, Dt);
	RefreshTime -= Dt;
	if (RefreshTime <= 0) RefreshShores();
	float Fraction = 1;
	FTransform Next(FRotator(State.PitchDeg(),State.HeadingDeg(),State.BankDeg()),ToWorldCm(State.Pos));
	Impact = SweepObstacles(GetActorTransform(),Next,Fraction);
	LastDeck = Carrier->GetActorTransform();
	if (!Impact.IsNone())
	{
		const FTransform Target = Next;
		Next.Blend(GetActorTransform(),Target,Fraction);
		State.Pos = ToFlight(Next.GetLocation());
		State.bCrashed = true;
		State.bOnGround = false;
		State.ThrustN = 0;
		UE_LOG(LogTemp,Log,TEXT("JetPawn: impact=%s"),*Impact.ToString());
	}
	bOnDeck = Over && State.bOnGround;
#if WITH_EDITOR
	if (bRunCircuit && State.bOnGround)
	{
		const float ErrorM = FVector::Dist2D(ToWorldCm(State.Pos),Carrier->SpotWorld(3)) * 0.01f;
		const bool Passed = bOnDeck && Circuit.Descending && !State.bCrashed && ErrorM < 10.f;
		UE_LOG(LogTemp,Log,TEXT("JetCircuit: %s, spot error %.2f m"), Passed ? TEXT("PASS") : TEXT("FAIL"), ErrorM);
		bRunCircuit = false;
		Command = JetMath::FInput();
	}
#endif
	RelativeSpeed = (State.Vel - Ground.RefVel).Len();
	SetActorTransform(Next);
	Rig->GearUp = FMath::FInterpConstantTo(Rig->GearUp,State.bGearDown ? 0.f : 1.f,Dt,.5f);
	Rig->STOVL_Blend = State.DoorsOpen;
	Fx->HeightM = State.Pos.Z - Ground.Z;
	Fx->bOverWater = !Over;
	Fx->Heat = FMath::Clamp(State.ThrustN / JetMath::VertThrustN,0.f,1.f);
	UpdateCockpit(Dt);
	UpdateCourse(PC->WasInputKeyJustPressed(EKeys::K));
	if (WasGrounded != State.bOnGround || State.bCrashed)
		UE_LOG(LogTemp, Log, TEXT("JetPawn: grounded=%d crash=%d height=%.2f"), int(State.bOnGround), int(State.bCrashed), State.Pos.Z);
}
