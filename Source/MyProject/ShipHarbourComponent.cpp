#include "ShipHarbourComponent.h"
#include "Misc/App.h"
#include "OceanFFTSubsystem.h"
#include "ShipWaveMotionComponent.h"
#include "ShipWalkComponent.h"
#include "RoutePlanner.h"
#include "ShipAutopilotComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextBlock.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "WaterBodyActor.h"
#include "WaterBodyComponent.h"
#include "WaterBodyTypes.h"

// ------------------------------------------------------------------ tug actor
ATugBoat::ATugBoat()
{
	PrimaryActorTick.bCanEverTick = false;
	Hull = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Hull"));
	RootComponent = Hull;
	Hull->SetMobility(EComponentMobility::Movable);
	Hull->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Line = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Line"));
	Line->SetupAttachment(Hull);
	Line->SetUsingAbsoluteLocation(true);
	Line->SetUsingAbsoluteRotation(true);
	Line->SetUsingAbsoluteScale(true);
	Line->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Line->SetCastShadow(false);
	Line->SetVisibility(false);
}

void ATugBoat::ShowLine(bool bShow, const FVector& From, const FVector& To)
{
	Line->SetVisibility(bShow);
	if (!bShow)
	{
		return;
	}
	// the engine cylinder is 100 cm tall and 100 cm across, centred: stretch it between the two points (sagging a little)
	const FVector D = To - From;
	const float Len = D.Size();
	Line->SetWorldLocation((From + To) * 0.5f - FVector(0.f, 0.f, Len * 0.03f));
	Line->SetWorldRotation(FRotationMatrix::MakeFromZ(D.GetSafeNormal()).Rotator());
	Line->SetWorldScale3D(FVector(0.12f, 0.12f, Len / 100.f));
}

// ------------------------------------------------------------------ notice line
TSharedRef<SWidget> UHarbourNoticeWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;
		Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("Notice"));
		FSlateFontInfo F = Text->GetFont();
		F.Size = 20;
		Text->SetFont(F);
		Text->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.86f, 0.55f)));
		Text->SetShadowOffset(FVector2D(1.5f, 1.5f));
		Text->SetShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.8f));
		Text->SetJustification(ETextJustify::Center);
		if (UCanvasPanelSlot* S = Root->AddChildToCanvas(Text))
		{
			S->SetAnchors(FAnchors(0.5f, 0.f));
			S->SetAlignment(FVector2D(0.5f, 0.f));
			S->SetPosition(FVector2D(0.f, 205.f));
			S->SetAutoSize(true);
		}
	}
	return Super::RebuildWidget();
}

void UHarbourNoticeWidget::SetLine(const FString& S)
{
	if (Text)
	{
		Text->SetText(FText::FromString(S));
		Text->SetVisibility(S.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
}

// ------------------------------------------------------------------ helpers
UShipHarbourComponent::UShipHarbourComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

float UShipHarbourComponent::Num(FName Prop, float Default) const
{
	const AActor* O = GetOwner();
	const FProperty* P = O ? O->GetClass()->FindPropertyByName(Prop) : nullptr;
	if (const FNumericProperty* N = CastField<FNumericProperty>(P))
	{
		const void* Ptr = N->ContainerPtrToValuePtr<void>(O);
		return N->IsFloatingPoint() ? float(N->GetFloatingPointPropertyValue(Ptr)) : float(N->GetSignedIntPropertyValue(Ptr));
	}
	if (const FBoolProperty* B = CastField<FBoolProperty>(P))
	{
		return B->GetPropertyValue_InContainer(O) ? 1.f : 0.f;
	}
	return Default;
}

FVector UShipHarbourComponent::VecProp(FName Prop) const
{
	const AActor* O = GetOwner();
	if (const FStructProperty* S = CastField<FStructProperty>(O ? O->GetClass()->FindPropertyByName(Prop) : nullptr))
	{
		if (S->Struct == TBaseStructure<FVector>::Get())
		{
			return *S->ContainerPtrToValuePtr<FVector>(O);
		}
	}
	return FVector::ZeroVector;
}

bool UShipHarbourComponent::UiBlocked() const
{
	if (Num(TEXT("InWorkshop")) > 0.5f)
	{
		return true;
	}
	for (TActorIterator<ARoutePlanner> It(GetWorld()); It; ++It)
	{
		if (It->bOpen)
		{
			return true;
		}
	}
	const UShipWalkComponent* W = GetOwner()->FindComponentByClass<UShipWalkComponent>();
	return W && W->bWalking;
}

void UShipHarbourComponent::Hull(FVector& Center, FVector& Fwd, FVector& Right) const
{
	const AActor* Ship = GetOwner();
	Center = Ship->GetActorLocation();
	TArray<UPrimitiveComponent*> Prims;
	Ship->GetComponents(Prims);
	for (const UPrimitiveComponent* Pc : Prims)
	{
		if (Pc->GetFName() == FName(TEXT("ShipBody")))
		{
			Center = Pc->Bounds.Origin;
			break;
		}
	}
	Center.Z = Ship->GetActorLocation().Z;
	Fwd = Ship->GetActorForwardVector();
	Fwd.Z = 0.f;
	Fwd = Fwd.GetSafeNormal();
	Right = FVector::CrossProduct(FVector::UpVector, Fwd);
}

float UShipHarbourComponent::QuaySide() const
{
	FVector C, F, R;
	Hull(C, F, R);
	const UShipWaveMotionComponent* WM = GetOwner()->FindComponentByClass<UShipWaveMotionComponent>();
	const float HB = WM ? WM->HullBeamCm * 0.5f : 1800.f;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(QuaySide), true, GetOwner());
	for (const float S : { 1.f, -1.f })
	{
		for (const float X : { -6000.f, 0.f, 6000.f })
		{
			FHitResult Hit;
			const FVector A = C + F * X + FVector(0, 0, 300.f) + R * S * (HB * 0.5f);
			if (GetWorld()->LineTraceSingleByChannel(Hit, A, A + R * S * (HB + 6000.f), ECC_Visibility, Q) && Hit.GetActor()
				&& !Hit.GetActor()->IsA<AWaterBody>() && Cast<UStaticMeshComponent>(Hit.GetComponent()))
			{
				return S;
			}
		}
	}
	return 0.f;
}

float UShipHarbourComponent::WaveZ(const FVector& P) const
{
	if (!Water.IsValid())
	{
		return 0.f;
	}
	const UShipWaveMotionComponent* WM = GetOwner()->FindComponentByClass<UShipWaveMotionComponent>();
	FWaveInfo Info;
	const float Depth = WM && WM->HullWaterDepth > 0.f ? WM->HullWaterDepth : 20000.f;
	if (const UOceanFFTSubsystem* Fft = UOceanFFTSubsystem::Get(this))
	{
		if (Fft->IsActive())
		{
			return Fft->SurfaceZ(P, Depth);
		}
	}
	return Water->GetComponentLocation().Z + (Water->GetWaveInfoAtPosition(P, Depth, false, Info) ? Info.Height : 0.f);
}

float UShipHarbourComponent::GripFactor() const
{
	const float Kn = FMath::Abs(Num(TEXT("SpeedKnots")));
	return 1.f - FMath::Clamp((Kn - LowSpeedKn) / (LowSpeedKn * 0.6f), 0.f, 1.f);
}

void UShipHarbourComponent::Say(const FString& S, float Secs)
{
	Notice = S;
	NoticeTimer = Secs;
}

void UShipHarbourComponent::Slot(int32 I, bool bPull, FVector& Pos, float& Yaw) const
{
	FVector C, F, R;
	Hull(C, F, R);
	const UShipWaveMotionComponent* WM = GetOwner()->FindComponentByClass<UShipWaveMotionComponent>();
	const float HL = WM ? WM->HullLengthCm : 28000.f;
	const float HB = WM ? WM->HullBeamCm * 0.5f : 1800.f;
	const float X = (I == 0 ? 0.3f : -0.3f) * HL;
	const FVector Out = R * TugSide;
	// pushing: bow fender on the hull; pulling: standing off on a tow line, bow pointing away
	Pos = C + F * X + Out * (HB + 1600.f + (bPull ? 3500.f : 0.f));
	Yaw = (bPull ? Out : -Out).Rotation().Yaw;
}

// ------------------------------------------------------------------ life cycle
void UShipHarbourComponent::BeginPlay()
{
	Super::BeginPlay();
	if (!GetWorld() || !GetWorld()->IsGameWorld())
	{
		return;
	}
	UWaterBodyComponent* Fallback = nullptr;
	for (TActorIterator<AWaterBody> It(GetWorld()); It; ++It)
	{
		if (UWaterBodyComponent* Wc = It->GetWaterBodyComponent())
		{
			if (It->GetWaterBodyType() == EWaterBodyType::Ocean)
			{
				Water = Wc;
				break;
			}
			Fallback = Fallback ? Fallback : Wc;
		}
	}
	if (!Water.IsValid())
	{
		Water = Fallback;
	}
	SpawnTugs();
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		NoticeUi = CreateWidget<UHarbourNoticeWidget>(PC, UHarbourNoticeWidget::StaticClass());
		if (NoticeUi)
		{
			NoticeUi->AddToViewport(30);
			NoticeUi->SetLine(TEXT(""));
		}
	}
}

void UShipHarbourComponent::SpawnTugs()
{
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/CruiseShip/Tug/SM_Tug.SM_Tug"));
	UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UMaterialInterface* LineMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/CruiseShip/Tug/MI_Tug_Fender.MI_Tug_Fender"));
	if (!Mesh)
	{
		return;
	}
	const float Q = QuaySide();
	TugSide = Q != 0.f ? -Q : 1.f;
	FVector C, F, R;
	Hull(C, F, R);
	for (int32 I = 0; I < 2; ++I)
	{
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ATugBoat* T = GetWorld()->SpawnActor<ATugBoat>(ATugBoat::StaticClass(), FTransform::Identity, SP);
		if (!T)
		{
			continue;
		}
		T->Hull->SetStaticMesh(Mesh);
		T->Line->SetStaticMesh(Cyl);
		if (LineMat)
		{
			T->Line->SetMaterial(0, LineMat);
		}
		T->BobPhase = I * 1.7f;
		// where they wait between jobs: off the end of the terminal, out of the fairway
		HomePos[I] = C + F * (16000.f + I * 6000.f) + R * TugSide * 9000.f;
		FVector P;
		float Yaw;
		Slot(I, true, P, Yaw);
		T->SetActorLocationAndRotation(P, FRotator(0.f, Yaw, 0.f));
		Tugs.Add(T);
	}
	HomeYaw = F.Rotation().Yaw;
	// a ship lying at a quay waits for the tugs to pull it off; in open water they wait at home
	Phase = Q != 0.f ? ETugPhase::Departure : ETugPhase::Home;
	if (Phase == ETugPhase::Home)
	{
		for (int32 I = 0; I < Tugs.Num(); ++I)
		{
			Tugs[I]->SetActorLocationAndRotation(HomePos[I], FRotator(0.f, HomeYaw, 0.f));
		}
	}
}

void UShipHarbourComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	for (ATugBoat* T : Tugs)
	{
		if (IsValid(T))
		{
			T->Destroy();
		}
	}
	Tugs.Reset();
	if (NoticeUi)
	{
		NoticeUi->RemoveFromParent();
	}
	Super::EndPlay(Reason);
}

void UShipHarbourComponent::SetCrabInput(float Value)
{
	Crab = FMath::Clamp(Value, -1.f, 1.f);
}

void UShipHarbourComponent::ToggleTugs()
{
	if (UiBlocked())
	{
		return;
	}
	if (bAtSea)
	{
		Say(TEXT("外洋ではタグボートは呼べません（入港すると呼べます）"));
		return;
	}
	const int32 M = FMath::RoundToInt(Num(TEXT("MissionState")));
	if (Phase == ETugPhase::Departure || Phase == ETugPhase::Assist || Phase == ETugPhase::Coming)
	{
		Phase = ETugPhase::Returning;
		bDepartureDone = true;
		Say(TEXT("タグボートを離しました（H でもう一度呼べます）"));
		return;
	}
	if (M != 1)
	{
		return;
	}
	if (FMath::Abs(Num(TEXT("SpeedKnots"))) > LowSpeedKn * 2.f)
	{
		Say(FString::Printf(TEXT("速すぎてタグボートを付けられません（%.0f kn 以下に落としてください）"), LowSpeedKn * 2.f));
		return;
	}
	Phase = ETugPhase::Coming;
	bArrivalDone = true;
	Say(TEXT("タグボートを呼びました。まもなく船に付きます"));
}

void UShipHarbourComponent::SetAtSea(bool bInAtSea)
{
	if (bAtSea == bInAtSea)
	{
		return;
	}
	bAtSea = bInAtSea;
	if (bAtSea)
	{
		Phase = ETugPhase::Home;
		bDepartureDone = true;
		bArrivalDone = false;   // the tugs come out again on arrival
		LateralMs = 0.f;
	}
	for (int32 I = 0; I < Tugs.Num(); ++I)
	{
		ATugBoat* T = Tugs[I];
		if (!IsValid(T))
		{
			continue;
		}
		T->ShowLine(false);
		T->Velocity = FVector::ZeroVector;
		T->SetActorHiddenInGame(bAtSea || bTugsAway);
		T->SetActorEnableCollision(!(bAtSea || bTugsAway));
		if (!bAtSea && I < 2)
		{
			FVector Pos = HomePos[I];
			Pos.Z = WaveZ(Pos);
			T->SetActorLocationAndRotation(Pos, FRotator(0.f, HomeYaw, 0.f));
		}
	}
}

void UShipHarbourComponent::SetTugsAway(bool bAway)
{
	bTugsAway = bAway;
	if (bAway)
	{
		Phase = ETugPhase::Home;
		LateralMs = 0.f;
	}
	for (ATugBoat* T : Tugs)
	{
		if (IsValid(T))
		{
			T->ShowLine(false);
			T->Velocity = FVector::ZeroVector;
			T->SetActorHiddenInGame(bAtSea || bTugsAway);
			T->SetActorEnableCollision(!(bAtSea || bTugsAway));
		}
	}
}

void UShipHarbourComponent::RelocateTugHomeNearBerth(const FVector& BerthCm, float BerthHeadingDeg, float OpenWaterSideSign)
{
	const FRotator YawRot(0.f, BerthHeadingDeg, 0.f);
	const FVector Fwd = YawRot.Vector();
	const FVector Right = FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y);
	const float Side = OpenWaterSideSign >= 0.f ? 1.f : -1.f;
	for (int32 I = 0; I < 2; ++I)
	{
		HomePos[I] = BerthCm + Fwd * (-14000.f - I * 6000.f) + Right * Side * 11000.f;
		HomePos[I].Z = WaveZ(HomePos[I]);
	}
	HomeYaw = BerthHeadingDeg;
	if (!bAtSea && Phase == ETugPhase::Home)
	{
		for (int32 I = 0; I < Tugs.Num() && I < 2; ++I)
		{
			if (IsValid(Tugs[I]))
			{
				Tugs[I]->ShowLine(false);
				Tugs[I]->Velocity = FVector::ZeroVector;
				Tugs[I]->SetActorLocationAndRotation(HomePos[I], FRotator(0.f, HomeYaw, 0.f));
			}
		}
	}
}

void UShipHarbourComponent::ResetForNextLeg()
{
	bArrivalDone = false;
	bDepartureDone = false;
	DockedTimer = 0.f;
	LastMission = -1;
	AssistTime = 0.f;
	MovedOffM = 0.f;
	LateralMs = 0.f;
	Crab = 0.f;
	DepartStart = FVector::ZeroVector;
	Notice.Reset();
	NoticeTimer = 0.f;
	if (NoticeUi)
	{
		NoticeUi->SetLine(TEXT(""));
	}

	if (!GetOwner() || !GetWorld())
	{
		Phase = ETugPhase::Home;
		return;
	}

	const float Q = QuaySide();
	TugSide = Q != 0.f ? -Q : 1.f;
	Phase = Q != 0.f ? ETugPhase::Departure : ETugPhase::Home;

	for (int32 I = 0; I < Tugs.Num(); ++I)
	{
		ATugBoat* T = Tugs[I];
		if (!IsValid(T))
		{
			continue;
		}
		T->ShowLine(false);
		T->Velocity = FVector::ZeroVector;
		FVector Pos = (I < 2) ? HomePos[I] : FVector::ZeroVector;
		float Yaw = HomeYaw;
		if (Phase == ETugPhase::Departure)
		{
			Slot(I, true, Pos, Yaw);
		}
		Pos.Z = WaveZ(Pos);
		T->SetActorLocationAndRotation(Pos, FRotator(0.f, Yaw, 0.f));
	}
}

// ------------------------------------------------------------------ every frame
void UShipHarbourComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	AActor* Ship = GetOwner();
	if (!Ship || Tugs.Num() < 2 || DeltaTime <= 0.f)
	{
		return;
	}
	const int32 M = FMath::RoundToInt(Num(TEXT("MissionState")));
	const float Kn = FMath::Abs(Num(TEXT("SpeedKnots")));
	const float G = GripFactor();
	FVector C, F, R;
	Hull(C, F, R);

	// the berth (arrival) and its open-water side
	const FVector Berth = VecProp(TEXT("BerthLocation"));
	const float BH = Num(TEXT("BerthHeading"));
	const FVector Dir(FMath::Cos(FMath::DegreesToRadians(BH)), FMath::Sin(FMath::DegreesToRadians(BH)), 0.f);
	const FVector N(-Dir.Y, Dir.X, 0.f);
	const FVector Rel = Ship->GetActorLocation() - Berth;
	const float AlongM = FVector::DotProduct(Rel, Dir) / 100.f;
	const float LatM = FVector::DotProduct(Rel, N) / 100.f;
	const float BerthDistM = FVector::Dist2D(Ship->GetActorLocation(), Berth) / 100.f;

	if (LastMission != M)
	{
		if (M == 1 && Phase == ETugPhase::Departure)
		{
			DepartStart = C;
			Say(TEXT("タグボートが船を岸壁から引き離しています（H で離す・←→ で横に動かせます）"), 12.f);
		}
		if (M == 2)
		{
			DockedTimer = 6.f;
		}
		LastMission = M;
	}

	float TargetLat = 0.f;   // m/s toward the ship's right
	if (M == 1 && !UiBlocked())
	{
		TargetLat += Crab * CrabMaxMs * G;
	}
	switch (bAtSea ? ETugPhase::Home : Phase)
	{
	case ETugPhase::Departure:
		if (M == 1)
		{
			MovedOffM = FMath::Abs(FVector::DotProduct(C - DepartStart, R)) / 100.f;
			TargetLat += TugSide * TugLateralMs * G;
			if (MovedOffM >= DepartureDistanceM || Kn > LowSpeedKn * 1.6f)
			{
				Phase = ETugPhase::Returning;
				bDepartureDone = true;
				Say(TEXT("タグボートが離れました。ここからは自力で進みます"));
			}
		}
		break;
	case ETugPhase::Coming:
	case ETugPhase::Assist:
		// tugs work on the side away from the quay
		TugSide = FVector::DotProduct(R, -N) >= 0.f ? 1.f : -1.f;
		if (Phase == ETugPhase::Assist)
		{
			AssistTime += DeltaTime;
			if (Kn > LowSpeedKn * 2.f)
			{
				Phase = ETugPhase::Returning;
				Say(TEXT("速すぎるためタグボートが離れました（H で呼び直せます）"));
				break;
			}
			if (FMath::Abs(AlongM) < 400.f)
			{
				// close the gap to the berth line (6 m off the quay) and square the ship up to the berth heading
				// push in only once the ship lies parallel to the quay and is close (angled, the bow would hit the quay first)
				const float HeadErr = FMath::Abs(FMath::UnwindDegrees(BH - Ship->GetActorRotation().Yaw));
				const float Parallel = 1.f - FMath::Clamp((HeadErr - 5.f) / 5.f, 0.f, 1.f);
				const float Near = 1.f - FMath::Clamp((FMath::Abs(AlongM) - 200.f) / 100.f, 0.f, 1.f);
				const float Err = -6.f - LatM;
				const float V = FMath::Clamp(Err * 0.03f, -TugLateralMs, TugLateralMs) * FMath::Min(1.f, AssistTime / 10.f) * G * Parallel * Near;
				TargetLat += V * FVector::DotProduct(N, R);
				// square up to the berth, unless the autopilot is already steering the approach (they would fight)
				const UShipAutopilotComponent* AP = Ship->FindComponentByClass<UShipAutopilotComponent>();
				if (!(AP && AP->bAutoDock))
				{
					const float HErr = FMath::UnwindDegrees(BH - Ship->GetActorRotation().Yaw);
					const float YawRate = FMath::Clamp(HErr * 0.08f, -0.8f, 0.8f) * G;
					Ship->AddActorWorldRotation(FRotator(0.f, YawRate * DeltaTime, 0.f));
				}
			}
		}
		if (M == 2)
		{
			DockedTimer -= DeltaTime;
			if (DockedTimer <= 0.f)
			{
				Phase = ETugPhase::Returning;
				Say(TEXT("着岸しました。タグボートが戻ります"));
			}
		}
		break;
	default:
		if (bAutoTugs && M == 1 && !bArrivalDone && BerthDistM < CallDistanceM && Kn < LowSpeedKn * 2.f)
		{
			Phase = ETugPhase::Coming;
			bArrivalDone = true;
			Say(TEXT("タグボートが着岸の手伝いに向かっています（H で断る）"));
		}
		break;
	}

	// one smooth sideways velocity for thrusters + tugs (a big hull takes a while to start and stop)
	LateralMs = FMath::FInterpTo(LateralMs, TargetLat, DeltaTime, 0.3f);
	if (FMath::Abs(LateralMs) > 0.001f)
	{
		Ship->AddActorWorldOffset(R * LateralMs * 100.f * DeltaTime);
	}
	if (!bAtSea)
	{
		MoveTugs(DeltaTime);
	}

	NoticeTimer -= DeltaTime;
	if (NoticeUi)
	{
		const UShipWalkComponent* W = Ship->FindComponentByClass<UShipWalkComponent>();
		FString Line = NoticeTimer > 0.f && !(W && W->bWalking) ? Notice : FString();
		// -walkfps also shows the frame rate here while sailing (smoothed)
		static const bool bFps = FParse::Param(FCommandLine::Get(), TEXT("walkfps"));
		if (bFps)
		{
			FpsAvg = FMath::Lerp(FpsAvg, 1.f / FMath::Max(float(FApp::GetDeltaTime()), 1e-3f), 0.05f);   // real time (not the fast-forward)
			Line = FString::Printf(TEXT("%s%s%.0f fps"), *Line, Line.IsEmpty() ? TEXT("") : TEXT("   |   "), FpsAvg);
		}
		NoticeUi->SetLine(Line);
	}
}

void UShipHarbourComponent::MoveTugs(float DeltaTime)
{
	FVector C, F, R;
	Hull(C, F, R);
	const UShipWaveMotionComponent* WM = GetOwner()->FindComponentByClass<UShipWaveMotionComponent>();
	const float HB = WM ? WM->HullBeamCm * 0.5f : 1800.f;
	const float HL = WM ? WM->HullLengthCm : 28000.f;
	int32 Arrived = 0;
	for (int32 I = 0; I < Tugs.Num(); ++I)
	{
		ATugBoat* T = Tugs[I];
		if (!IsValid(T))
		{
			continue;
		}
		FVector Pos = T->GetActorLocation();
		float Yaw = T->GetActorRotation().Yaw;
		const bool bFast = Phase == ETugPhase::Departure || Phase == ETugPhase::Assist;
		if (bFast)
		{
			// made fast: keep station on the ship
			FVector P;
			float Y;
			Slot(I, Phase == ETugPhase::Departure, P, Y);
			Pos = FMath::VInterpTo(FVector(Pos.X, Pos.Y, P.Z), P, DeltaTime, 2.f);
			Yaw = FMath::FixedTurn(Yaw, Y, 30.f * DeltaTime);
		}
		else if (Phase == ETugPhase::Home)
		{
			Pos = FMath::VInterpTo(FVector(Pos.X, Pos.Y, HomePos[I].Z), HomePos[I], DeltaTime, 0.3f);
			Yaw = FMath::FixedTurn(Yaw, HomeYaw, 10.f * DeltaTime);
		}
		else
		{
			// under way to the ship (Coming) or home (Returning)
			FVector Target;
			float TY = HomeYaw;
			if (Phase == ETugPhase::Coming)
			{
				Slot(I, false, Target, TY);
				// a long way off (the ship sailed out of the harbour meanwhile): start just out of sight
				if (FVector::Dist2D(Pos, Target) > 150000.f)
				{
					Pos = Target + R * TugSide * 50000.f + F * (I == 0 ? 20000.f : -20000.f);
				}
			}
			else
			{
				Target = HomePos[I];
			}
			FVector D = Target - Pos;
			D.Z = 0.f;
			const float Dist = D.Size();
			const float V = TugSpeedKn * 51.444f * (Phase == ETugPhase::Coming ? 1.4f : 1.f);
			if (Dist < 2500.f)
			{
				++Arrived;
				Pos = FMath::VInterpTo(Pos, Target, DeltaTime, 1.f);
				Yaw = FMath::FixedTurn(Yaw, TY, 25.f * DeltaTime);
			}
			else
			{
				Pos += D / Dist * FMath::Min(V * DeltaTime, Dist);
				Yaw = FMath::FixedTurn(Yaw, D.Rotation().Yaw, 20.f * DeltaTime);
			}
		}
		// ride the waves
		T->BobPhase += DeltaTime;
		Pos.Z = WaveZ(Pos);
		const FRotator Rot(2.f * FMath::Sin(T->BobPhase * 0.9f), Yaw, 3.f * FMath::Sin(T->BobPhase * 0.7f + 1.f));
		T->SetActorLocationAndRotation(Pos, Rot);
		if (Phase == ETugPhase::Departure)
		{
			const FVector Stern = Pos - Rot.Vector() * 1150.f + FVector(0, 0, 450.f);
			const FVector Bitt = C + F * ((I == 0 ? 0.3f : -0.3f) * HL) + R * TugSide * HB + FVector(0, 0, 900.f);
			T->ShowLine(true, Stern, Bitt);
		}
		else
		{
			T->ShowLine(false);
		}
	}
	if (Arrived == Tugs.Num())
	{
		if (Phase == ETugPhase::Coming)
		{
			Phase = ETugPhase::Assist;
			AssistTime = 0.f;
			Say(TEXT("タグボートが付きました。船首の向きを岸壁にそろえ、ゆっくり岸壁へ押します"), 10.f);
		}
		else if (Phase == ETugPhase::Returning)
		{
			Phase = ETugPhase::Home;
		}
	}
}
