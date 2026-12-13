#include "ShipVoyageComponent.h"
#include "SubmarinePawn.h"
#include "JetPawn.h"
#include "ShipHarbourComponent.h"
#include "HarbourVarietyComponent.h"
#include "ShipAutopilotComponent.h"
#include "VoyageSubsystem.h"
#include "VoyageWeatherSubsystem.h"
#include "SeaStateDirector.h"
#include "CasinoSubsystem.h"
#include "ShipKeyGuideComponent.h"
#include "HAL/IConsoleManager.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/Border.h"

// ------------------------------------------------------------------ banner
TSharedRef<SWidget> UVoyageBannerWidget::RebuildWidget()
{
	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}
	if (!WidgetTree->RootWidget)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Root;
		UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UCanvasPanelSlot* S = Root->AddChildToCanvas(Col);
		S->SetAnchors(FAnchors(0.5f, 0.f));
		S->SetAlignment(FVector2D(0.5f, 0.f));
		S->SetPosition(FVector2D(0.f, 205.f));
		S->SetAutoSize(true);
		auto MakeText = [&](int32 Size, const FLinearColor& C)
		{
			UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			FSlateFontInfo F = T->GetFont();
			F.Size = Size;
			F.OutlineSettings.OutlineSize = 1;
			T->SetFont(F);
			T->SetColorAndOpacity(FSlateColor(C));
			T->SetJustification(ETextJustify::Center);
			UVerticalBoxSlot* VS = Col->AddChildToVerticalBox(T);
			VS->SetHorizontalAlignment(HAlign_Center);
			return T;
		};
		Text1 = MakeText(17, FLinearColor(0.55f, 0.9f, 1.f));
		Text2 = MakeText(13, FLinearColor(1.f, 0.96f, 0.86f));
	}
	return Super::RebuildWidget();
}

void UVoyageBannerWidget::SetText(const FString& Line1, const FString& Line2)
{
	if (Text1 && Line1 != Last1)
	{
		Text1->SetText(FText::FromString(Line1));
		Last1 = Line1;
	}
	if (Text2 && Line2 != Last2)
	{
		Text2->SetText(FText::FromString(Line2));
		Last2 = Line2;
	}
	SetVisibility(Line1.IsEmpty() && Line2.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

// ------------------------------------------------------------------ component
UShipVoyageComponent::UShipVoyageComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;   // after the ship Blueprint moved the ship this frame
}

void UShipVoyageComponent::BeginPlay()
{
	Super::BeginPlay();
	if (const AActor* S = GetOwner())
	{
		DepartStartLoc = S->GetActorLocation();
		DepartStartYaw = S->GetActorRotation().Yaw;
		bHasDepartStart = true;
	}
	if (APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0))
	{
		Banner = CreateWidget<UVoyageBannerWidget>(PC, UVoyageBannerWidget::StaticClass());
		if (Banner)
		{
			Banner->AddToViewport(35);
			Banner->SetText(TEXT(""), TEXT(""));
		}
	}
}

void UShipVoyageComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	if (bRestoreDone)
	{
		SaveLocationNow();   // v0.27: where we left off
	}
	ShowHarbour(true);
	Super::EndPlay(Reason);
}

float UShipVoyageComponent::ShipNum(const TCHAR* Name, float Default) const
{
	const AActor* S = GetOwner();
	const FNumericProperty* P = S ? CastField<FNumericProperty>(S->GetClass()->FindPropertyByName(Name)) : nullptr;
	if (!P)
	{
		return Default;
	}
	const void* V = P->ContainerPtrToValuePtr<void>(S);
	return P->IsFloatingPoint() ? float(P->GetFloatingPointPropertyValue(V)) : float(P->GetSignedIntPropertyValue(V));
}

void UShipVoyageComponent::SetShipNum(const TCHAR* Name, float Value)
{
	AActor* S = GetOwner();
	FNumericProperty* P = S ? CastField<FNumericProperty>(S->GetClass()->FindPropertyByName(Name)) : nullptr;
	if (!P)
	{
		return;
	}
	void* V = P->ContainerPtrToValuePtr<void>(S);
	if (P->IsFloatingPoint()) { P->SetFloatingPointPropertyValue(V, Value); }
	else { P->SetIntPropertyValue(V, int64(FMath::RoundToInt(Value))); }
}

bool UShipVoyageComponent::ShipBool(const TCHAR* Name, bool Default) const
{
	const AActor* S = GetOwner();
	const FBoolProperty* P = S ? CastField<FBoolProperty>(S->GetClass()->FindPropertyByName(Name)) : nullptr;
	return P ? P->GetPropertyValue_InContainer(S) : Default;
}

void UShipVoyageComponent::SetShipBool(const TCHAR* Name, bool Value)
{
	AActor* S = GetOwner();
	FBoolProperty* P = S ? CastField<FBoolProperty>(S->GetClass()->FindPropertyByName(Name)) : nullptr;
	if (P)
	{
		P->SetPropertyValue_InContainer(S, Value);
	}
}

void UShipVoyageComponent::ResetShipForDeparture()
{
	AActor* S = GetOwner();
	if (!S)
	{
		return;
	}
	if (UShipAutopilotComponent* AP = S->FindComponentByClass<UShipAutopilotComponent>())
	{
		AP->AllOff();
		AP->bAutoDockUsed = false;
		AP->RewardMul = 1.1f;
	}
	SetShipNum(TEXT("MissionState"), 0.f);
	SetShipBool(TEXT("Rewarded"), false);
	SetShipBool(TEXT("RewardDue"), false);
	SetShipNum(TEXT("NextGate"), 0.f);
	SetShipNum(TEXT("Fuel"), 100.f);
	SetShipNum(TEXT("Comfort"), 100.f);
	SetShipNum(TEXT("CurrentSpeed"), 0.f);
	SetShipNum(TEXT("SpeedKnots"), 0.f);
	SetShipNum(TEXT("OrderL"), 2.f);
	SetShipNum(TEXT("OrderR"), 2.f);
	SetShipNum(TEXT("ExecL"), 2.f);
	SetShipNum(TEXT("ExecR"), 2.f);
	SetShipNum(TEXT("RpmL"), 0.f);
	SetShipNum(TEXT("RpmR"), 0.f);
	SetShipNum(TEXT("YawRate"), 0.f);
	SetShipNum(TEXT("OrderRudder"), 0.f);
	SetShipNum(TEXT("ExecRudder"), 0.f);
	SetShipNum(TEXT("RudderAngle"), 0.f);
	SetShipNum(TEXT("RudderInput"), 0.f);
	SetShipNum(TEXT("ThrusterInput"), 0.f);
	FuelAtSea = 100.f;
	LastAlongKm = 0.0;
	bLowFuelWarned = false;
	bEmptyFuelWarned = false;
	bWasSkipping = false;

	ShowHarbour(true);
	if (bHasDepartStart)
	{
		// Teleport directly without wake-texel rounding so the hull never clips the quay wall
		S->SetActorLocationAndRotation(DepartStartLoc, FRotator(0.f, DepartStartYaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	}
	if (UShipHarbourComponent* Harbour = S->FindComponentByClass<UShipHarbourComponent>())
	{
		Harbour->ResetForNextLeg();
	}
	if (UHarbourVarietyComponent* Variety = S->FindComponentByClass<UHarbourVarietyComponent>())
	{
		Variety->UseDepartureRoute();   // v0.27: leaving a styled harbour: berth -> gates -> sea
	}
}

bool UShipVoyageComponent::IsSkipping() const
{
	if (Stage != EVoyageStage::OpenSea)
	{
		return false;
	}
	const UVoyageSubsystem* V = UVoyageSubsystem::Get(this);
	return V && V->State == EVoyageState::AtSea && V->GetWarp() >= V->SkipThreshold;
}

bool UShipVoyageComponent::EvaluateCurrentLeg(VoyageMath::FLegEvaluation& OutEval, FString& OutSummary) const
{
	const UVoyageSubsystem* V = UVoyageSubsystem::Get(this);
	if (!V || !V->Route.IsValid())
	{
		return false;
	}
	VoyageMath::FLegMetrics M;
	M.DistanceKm = V->Route.TotalKm;
	M.PlannedHours = V->PlannedLegHours > 0.0
		? V->PlannedLegHours
		: (V->Route.TotalKm / (FMath::Max(V->CruiseKn, 1.0) * VoyageMath::kKmPerNm));
	M.ActualHours = FMath::Max(0.0, (V->UtcNow - V->UtcDeparted).GetTotalHours());
	M.MaxWindKn = V->LegMaxWindKn;
	M.MaxWaveM = V->LegMaxWaveM;
	M.bHadStorm = V->bLegHadStorm;
	M.bHadFog = V->bLegHadFog;
	M.AvgComfort = V->LegComfortWeight > 1e-6
		? (V->LegComfortSum / V->LegComfortWeight)
		: double(ShipNum(TEXT("Comfort"), 100.f));

	OutEval = VoyageMath::EvaluateLeg(M);

	const FString FromName = V->GetPorts().IsValidIndex(V->Route.FromPort) ? V->GetPorts()[V->Route.FromPort].Name : TEXT("?");
	const FString ToName = V->GetPorts().IsValidIndex(V->Route.ToPort) ? V->GetPorts()[V->Route.ToPort].Name : TEXT("?");
	const double EtaDiffH = M.ActualHours - M.PlannedHours;
	const TCHAR* EtaLabel = FMath::Abs(EtaDiffH) < 0.5 ? TEXT("ほぼ定刻") : (EtaDiffH > 0.0 ? TEXT("遅れ") : TEXT("早着"));
	FString WxDesc = FString::Printf(TEXT("最大風 %.0f kn・波 %.1f m"), M.MaxWindKn, M.MaxWaveM);
	if (M.bHadStorm) { WxDesc += TEXT("（嵐）"); }
	else if (M.bHadFog) { WxDesc += TEXT("（霧）"); }
	const TCHAR* StarStr = OutEval.Stars >= 3 ? TEXT("★★★") : (OutEval.Stars == 2 ? TEXT("★★") : TEXT("★"));
	const FString LegTag = V->Legs.Num() > 1
		? FString::Printf(TEXT("区間 %d/%d "), V->CurrentLeg + 1, V->Legs.Num())
		: FString();

	OutSummary = FString::Printf(
		TEXT("%s%s → %s（%.0f 海里） 航海評価 %s  ETA %s %.1f h  %s  快適度 %.0f%% → 航海倍率 ×%.2f"),
		*LegTag, *FromName, *ToName, M.DistanceKm / VoyageMath::kKmPerNm, StarStr,
		EtaLabel, FMath::Abs(EtaDiffH), *WxDesc, M.AvgComfort, OutEval.CombinedRewardMul);
	return true;
}

void UShipVoyageComponent::UpdateOpenSeaTelemetryAndFuel(float DeltaTime, UVoyageSubsystem* V)
{
	if (!V || DeltaTime <= 0.f)
	{
		return;
	}
	if (V->PendingFuelPct >= 0.f)
	{
		// development (Voyage.Fuel): set the fuel and let the 15% / 0% warnings fire again
		FuelAtSea = V->PendingFuelPct;
		V->PendingFuelPct = -1.f;
		bLowFuelWarned = false;
		bEmptyFuelWarned = false;
	}
	const bool bSkip = V->GetWarp() >= V->SkipThreshold;
	const double AlongDeltaKm = FMath::Max(0.0, V->AlongKm - LastAlongKm);
	LastAlongKm = V->AlongKm;

	const bool bSub = Vessel.IsValid();
	if (!bSub)   // the submarine is nuclear: no fuel to burn or warn about
	{
	// Live mode measures actual ship speed through water; Skip mode uses distance progressed along the route
	const double LiveSpeedKn = FMath::Max(0.0, double(ShipNum(TEXT("SpeedKnots"), 0.f)));
	const double DistNm = bSkip
		? (AlongDeltaKm / VoyageMath::kKmPerNm)
		: (LiveSpeedKn * double(DeltaTime) / 3600.0);
	const double SpeedKn = bSkip
		? FMath::Max(1.0, V->CruiseKn)
		: LiveSpeedKn;

	const double EngineFuelFactor = FMath::Clamp(
		double(ShipNum(TEXT("FuelUsePerMin"), BaseFuelUsePerMin)) / FMath::Max(double(BaseFuelUsePerMin), 0.1),
		0.25, 3.0);
	const double BurnPct = VoyageMath::ComputeOpenSeaFuelBurnPct(
		DistNm, SpeedKn, VoyageMath::kDefaultRefCruiseKn, FullTankRangeNm, EngineFuelFactor);

	FuelAtSea = FMath::Clamp(FuelAtSea - float(BurnPct), 0.f, 100.f);
	SetShipNum(TEXT("Fuel"), FuelAtSea);
	V->SavedFuelPct = FuelAtSea;

	if (FuelAtSea <= 0.f && !bEmptyFuelWarned)
	{
		bEmptyFuelWarned = true;
		bLowFuelWarned = true;
		Notice = TEXT("警告：燃料が 0% になりました。非常低速（46%）で航行します。最寄りの寄港地で補給してください");
		NoticeTime = 12.f;
		UE_LOG(LogTemp, Log, TEXT("Voyage fuel: empty warning (fuel %.1f%%)"), FuelAtSea);
	}
	else if (FuelAtSea <= 15.f && !bLowFuelWarned)
	{
		bLowFuelWarned = true;
		Notice = TEXT("注意：燃料残り 15% 以下（速度上限 79%）。寄港地に着岸すると満タン補給されます");
		NoticeTime = 10.f;
		UE_LOG(LogTemp, Log, TEXT("Voyage fuel: low warning (fuel %.1f%%)"), FuelAtSea);
	}

	}

	// Per-leg telemetry: worst weather and time-weighted passenger comfort
	if (const UVoyageWeatherSubsystem* WS = UVoyageWeatherSubsystem::Get(this))
	{
		if (WS->Now.bValid)
		{
			V->LegMaxWindKn = FMath::Max(V->LegMaxWindKn, double(WS->Now.WindKn));
			V->LegMaxWaveM = FMath::Max(V->LegMaxWaveM, double(WS->Now.WaveHeightM));
			if (WS->Now.WindKn >= 34.f || WS->Now.WaveHeightM >= 4.f || WS->Now.WeatherCode >= 95)
			{
				V->bLegHadStorm = true;
			}
			if (WS->Now.VisibilityM > 0.f && WS->Now.VisibilityM <= 2000.f)
			{
				V->bLegHadFog = true;
			}
		}
	}
	const double Comfort = bSub ? 100.0 : FMath::Clamp(double(ShipNum(TEXT("Comfort"), 100.f)), 0.0, 100.0);
	const double Weight = double(DeltaTime) * double(FMath::Max(1.f, V->GetWarp()));
	V->LegComfortSum += Comfort * Weight;
	V->LegComfortWeight += Weight;
}

void UShipVoyageComponent::UpdateSkipSteering(float DeltaTime, UVoyageSubsystem* V)
{
	AActor* S = GetOwner();
	if (!S || !V || DeltaTime <= 0.f)
	{
		return;
	}
	if (ASubmarinePawn* Sub = Vessel.Get())
	{
		bWasSkipping = true;
		Sub->VoyageSkipSteer(DeltaTime, float(V->HeadingDeg), SkipMaxTurnDegPerSec);
		return;
	}
	if (!bWasSkipping)
	{
		if (UShipAutopilotComponent* AP = S->FindComponentByClass<UShipAutopilotComponent>())
		{
			AP->AllOff();
		}
		bWasSkipping = true;
	}

	FRotator Rot = S->GetActorRotation();
	const double NextYaw = VoyageMath::ComputeSkipYawDeg(
		double(Rot.Yaw), V->HeadingDeg, double(DeltaTime), double(SkipMaxTurnDegPerSec));
	Rot.Yaw = float(NextYaw);
	S->SetActorRotation(Rot, ETeleportType::None);

	// Zero manual/autopilot steering inputs so the ship tracks the route cleanly without fighting BP rudder physics
	SetShipNum(TEXT("YawRate"), 0.f);
	SetShipNum(TEXT("RudderInput"), 0.f);
	SetShipNum(TEXT("OrderRudder"), 0.f);
	SetShipNum(TEXT("ExecRudder"), 0.f);
	SetShipNum(TEXT("RudderAngle"), 0.f);
	SetShipNum(TEXT("ThrusterInput"), 0.f);

	const float MaxKn = FMath::Max(8.f, ShipNum(TEXT("MaxSpeedKnots"), 22.f));
	const float FuelCap = FuelAtSea <= 0.f ? 0.46f : (FuelAtSea <= 15.f ? 0.79f : 1.f);
	const float TargetKn = FMath::Clamp(
		float(V->CruiseKn > 1.0 ? V->CruiseKn : double(SkipCruiseKn)),
		4.f, MaxKn * FuelCap);
	const float CruiseOrder = (TargetKn >= MaxKn * 0.75f) ? 5.f : 4.f;
	SetShipNum(TEXT("OrderL"), CruiseOrder);
	SetShipNum(TEXT("OrderR"), CruiseOrder);
	SetShipNum(TEXT("ExecL"), CruiseOrder);
	SetShipNum(TEXT("ExecR"), CruiseOrder);
	// ease to the cruise speed (a sudden 0 -> 18 kn jump reads as a violent surge and wrecks passenger comfort)
	const float NowKn = ShipNum(TEXT("SpeedKnots"), TargetKn);
	const float Kn = FMath::FInterpConstantTo(NowKn, TargetKn, DeltaTime, SkipAccelKnPerSec);
	SetShipNum(TEXT("SpeedKnots"), Kn);
	SetShipNum(TEXT("CurrentSpeed"), Kn * 51.444f);
}

void UShipVoyageComponent::ShowHarbour(bool bShow)
{
	// the tugs belong to the harbour: hidden at home while the ship is on the open sea
	if (UShipHarbourComponent* Harbour = GetOwner() ? GetOwner()->FindComponentByClass<UShipHarbourComponent>() : nullptr)
	{
		Harbour->SetAtSea(!bShow);
	}
	if (UHarbourVarietyComponent* Variety = GetOwner() ? GetOwner()->FindComponentByClass<UHarbourVarietyComponent>() : nullptr)
	{
		Variety->SetAtSea(!bShow);
	}
	if (ASubmarinePawn* Sub = Vessel.Get())
	{
		Sub->SetHarbourShown(bShow);
	}
	if (bShow)
	{
		for (const TWeakObjectPtr<AActor>& A : Hidden)
		{
			if (AActor* X = A.Get())
			{
				X->SetActorHiddenInGame(false);
				X->SetActorEnableCollision(true);
			}
		}
		Hidden.Reset();
		return;
	}
	// every placed static mesh actor of the harbour level is harbour scenery (land, quays, terminals, gates, lighthouses, seabed)
	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
	{
		if (It->GetClass() == AStaticMeshActor::StaticClass() && !It->IsHidden())
		{
			It->SetActorHiddenInGame(true);
			It->SetActorEnableCollision(false);
			Hidden.Add(*It);
		}
	}
}

void UShipVoyageComponent::MoveShip(const FVector& NewLocation, const float* NewYaw)
{
	AActor* S = Mover();
	UVoyageSubsystem* V = UVoyageSubsystem::Get(this);
	if (!S || !V)
	{
		return;
	}
	const FVector Old = S->GetActorLocation();
	FVector Move = FVector(NewLocation.X, NewLocation.Y, Old.Z) - Old;
	// whole texels of the wake map (8 km / 1024) so its trail is moved exactly
	const double Texel = 800000.0 / 1024.0;
	Move.X = FMath::RoundToDouble(Move.X / Texel) * Texel;
	Move.Y = FMath::RoundToDouble(Move.Y / Texel) * Texel;
	Move.Z = 0.0;
	FRotator R = S->GetActorRotation();
	if (NewYaw)
	{
		R.Yaw = *NewYaw;
	}
	S->SetActorLocationAndRotation(Old + Move, R, false, nullptr, ETeleportType::TeleportPhysics);
	if (ASubmarinePawn* Sub = Vessel.Get())
	{
		// its torpedoes, missiles, wrecks and the weapon camera go with it
		Sub->ShiftWithBoat(Move, NewYaw != nullptr);
	}
	for (TActorIterator<AJetPawn> It(GetWorld()); It; ++It) It->ShiftWithShip(Move);
	V->ShiftOrigin(-Move);
	for (TActorIterator<ASeaStateDirector> It(GetWorld()); It; ++It)
	{
		It->ShiftWorld(-Move);
	}
}

void UShipVoyageComponent::GoToSea()
{
	UVoyageSubsystem* V = UVoyageSubsystem::Get(this);
	V->Depart();
	ShowHarbour(false);
	const float Yaw = float(V->HeadingDeg);
	MoveShip(SeaCentre, &Yaw);
	FuelAtSea = Vessel.IsValid() ? 100.f : FMath::Clamp(ShipNum(TEXT("Fuel"), 100.f), 0.f, 100.f);
	V->SavedFuelPct = FuelAtSea;
	LastAlongKm = V->AlongKm;
	bLowFuelWarned = FuelAtSea <= 15.f;
	bEmptyFuelWarned = FuelAtSea <= 0.f;
	bWasSkipping = false;
	Stage = EVoyageStage::OpenSea;
	Notice = FString::Printf(TEXT("外洋に出ました。針路 %03.0f° で %s へ（O：世界地図・早送り）"), V->HeadingDeg, *V->GetPorts()[V->Route.ToPort].Name);
	NoticeTime = 10.f;
}

void UShipVoyageComponent::GoFreeSail()
{
	UVoyageSubsystem* V = UVoyageSubsystem::Get(this);
	if (!V || !Vessel.IsValid())
	{
		return;
	}
	int32 Port = V->SubAtPort;
	if (!V->GetPorts().IsValidIndex(Port))
	{
		Port = V->FindPort(TEXT("Yokosuka"));
	}
	const float Yaw = float(Mover()->GetActorRotation().Yaw);
	if (!V->StartFreeSail(Port, Yaw, DepartRadiusCm / 100000.0))
	{
		return;
	}
	ShowHarbour(false);
	MoveShip(SeaCentre, &Yaw);
	FuelAtSea = 100.f;
	V->SavedFuelPct = 100.f;
	LastAlongKm = 0.0;
	bLowFuelWarned = false;
	bEmptyFuelWarned = false;
	bWasSkipping = false;
	bInsideHarbour = false;
	Stage = EVoyageStage::OpenSea;
	Notice = FString::Printf(TEXT("外洋に出ました（自由航行：%s の沖）。行き先なしで、深く潜れます。O：世界地図で行き先を決める"),
		*V->GetPorts()[Port].Name);
	NoticeTime = 12.f;
	UE_LOG(LogTemp, Log, TEXT("Voyage: free sailing off %s"), *V->GetPorts()[Port].Name);
}

void UShipVoyageComponent::EnterHarbour()
{
	bInsideHarbour = false;
	UVoyageSubsystem* V = UVoyageSubsystem::Get(this);
	V->SetWarp(1.f);
	V->TripLog(FString::Printf(TEXT("%s の港に入りました（入港）"), V->GetPorts().IsValidIndex(V->Route.ToPort) ? *V->GetPorts()[V->Route.ToPort].Name : TEXT("?")));
	bWasSkipping = false;
	ShowHarbour(true);
	FString StyleTag;
	if (UHarbourVarietyComponent* Variety = GetOwner() ? GetOwner()->FindComponentByClass<UHarbourVarietyComponent>() : nullptr)
	{
		Variety->ApplyPortStyle(V->Route.ToPort);
		if (Variety->IsCustomStyleActive())
		{
			StyleTag = FString::Printf(TEXT("（%s）"), *Variety->GetActiveStyleNameJp());
		}
	}
	const float Yaw = ArrivalYaw;
	MoveShip(ArrivalStart, &Yaw);
	if (ASubmarinePawn* Sub = Vessel.Get())
	{
		// the harbour is shallow: come in surfaced. Entering the harbour is the arrival for the submarine.
		Sub->SurfaceForHarbour();
		FinishSubLeg();
		return;
	}
	SetShipNum(TEXT("NextGate"), 0.f);
	SetShipBool(TEXT("Rewarded"), false);
	SetShipBool(TEXT("RewardDue"), false);
	Stage = EVoyageStage::Arriving;
	const FString ToName = V->GetPorts().IsValidIndex(V->Route.ToPort) ? V->GetPorts()[V->Route.ToPort].Name : TEXT("");
	if (V->HasNextLeg())
	{
		Notice = FString::Printf(TEXT("寄港地 %s%s に入港します（第 %d/%d 区間）。3 つのゲートを通ってターミナルに着岸してください"),
			*ToName, *StyleTag, V->CurrentLeg + 1, FMath::Max(1, V->Legs.Num()));
	}
	else
	{
		Notice = FString::Printf(TEXT("%s%s に入港します。3 つのゲートを通ってターミナルに着岸してください"), *ToName, *StyleTag);
	}
	NoticeTime = 12.f;
}

void UShipVoyageComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	UVoyageSubsystem* V = UVoyageSubsystem::Get(this);
	AActor* S = GetOwner();
	if (!V || !S)
	{
		return;
	}
	if (!bRestoreDone && (RestoreTimer -= DeltaTime) <= 0.f)
	{
		bRestoreDone = true;
		RestoreLocation();
	}
	if (bRestoreDone && (LocationSaveTimer -= DeltaTime) <= 0.f)
	{
		LocationSaveTimer = 60.f;
		SaveLocationNow();
	}
	if (V->IsTripLogging())
	{
		// v0.32: the vessel's own figures for the log of the voyage
		if (const ASubmarinePawn* Sub = Vessel.Get())
		{
			V->TripVessel = FString::Printf(TEXT("%.1f kn %s  深度 %.0f m%s"), Sub->SpeedKn(),
				UTF8_TO_TCHAR(SubmarineMath::OrderNameUtf8(Sub->Order)), Sub->DepthM, Sub->IsKeepingSetCourse() ? TEXT("  設定針路を保持中") : TEXT(""));
		}
		else
		{
			V->TripVessel = FString::Printf(TEXT("%.1f kn  燃料 %.0f%%"), ShipNum(TEXT("SpeedKnots"), 0.f), V->SavedFuelPct);
		}
	}
	const FVector Loc = Mover()->GetActorLocation();
	switch (Stage)
	{
	case EVoyageStage::Off:
	case EVoyageStage::Done:
		if (FVector2D(Loc.X, Loc.Y).Size() < DepartRadiusCm - 20000.f)
		{
			bInsideHarbour = true;
		}
		if (Vessel.IsValid() && bInsideHarbour && FVector2D(Loc.X, Loc.Y).Size() > DepartRadiusCm &&
			(V->State == EVoyageState::None || (V->State == EVoyageState::Arrived && !V->HasNextLeg())))
		{
			// the submarine sails out with no voyage: the open sea off this port (deep water), no destination
			GoFreeSail();
		}
		else if (V->State == EVoyageState::Planned)
		{
			if (Stage == EVoyageStage::Done && FMath::RoundToInt(ShipNum(TEXT("MissionState"), 0.f)) == 2)
			{
				ResetShipForDeparture();
			}
			Stage = EVoyageStage::Leaving;
		}
		else if (V->State == EVoyageState::AtSea && Stage == EVoyageStage::Off)
		{
			// a saved voyage resumed from the world map: straight out to the open sea
			ShowHarbour(false);
			const float Yaw = float(V->HeadingDeg);
			MoveShip(SeaCentre, &Yaw);
			FuelAtSea = FMath::Clamp(V->SavedFuelPct, 0.f, 100.f);
			if (!Vessel.IsValid())
			{
				SetShipNum(TEXT("Fuel"), FuelAtSea);
				SetShipNum(TEXT("MissionState"), 1.f);
			}
			LastAlongKm = V->AlongKm;
			bLowFuelWarned = FuelAtSea <= 15.f;
			bEmptyFuelWarned = FuelAtSea <= 0.f;
			bWasSkipping = false;
			Stage = EVoyageStage::OpenSea;
			if (UCasinoSubsystem* Casino = UCasinoSubsystem::Get(this); Casino && !Vessel.IsValid())
			{
				Casino->Refill(TEXT("departure"));   // the casino's chips: +500 on leaving port (Phase 19b)
			}
			const FString ToName = V->GetPorts().IsValidIndex(V->Route.ToPort) ? V->GetPorts()[V->Route.ToPort].Name : TEXT("");
			if (V->bFreeSail)
			{
				Notice = FString::Printf(TEXT("前回の場所から始めます：外洋 %.2f°%s %.2f°%s（自由航行。O：世界地図）"),
					FMath::Abs(V->Lat), V->Lat >= 0 ? TEXT("N") : TEXT("S"), FMath::Abs(V->Lon), V->Lon >= 0 ? TEXT("E") : TEXT("W"));
			}
			else if (V->Legs.Num() > 1)
			{
				Notice = FString::Printf(TEXT("航海を再開しました（第 %d/%d 区間）：%s へ 残り %.0f 海里"),
					V->CurrentLeg + 1, V->Legs.Num(), *ToName, V->RemainingKm() / 1.852);
			}
			else
			{
				Notice = FString::Printf(TEXT("航海を再開しました：%s へ 残り %.0f 海里"), *ToName, V->RemainingKm() / 1.852);
			}
			NoticeTime = 10.f;
		}
		else if (V->State == EVoyageState::Arrived && Stage == EVoyageStage::Off && V->Route.IsValid())
		{
			// e.g. console Voyage.Skip overshot arrival before entering OpenSea: go straight to harbour approach
			FuelAtSea = FMath::Clamp(V->SavedFuelPct, 0.f, 100.f);
			if (!Vessel.IsValid())
			{
				SetShipNum(TEXT("Fuel"), FuelAtSea);
				SetShipNum(TEXT("MissionState"), 1.f);
			}
			EnterHarbour();
		}
		break;
	case EVoyageStage::Leaving:
		if (V->State != EVoyageState::Planned)
		{
			Stage = EVoyageStage::Off;
		}
		else if (FVector2D(Loc.X, Loc.Y).Size() > DepartRadiusCm)
		{
			GoToSea();
		}
		break;
	case EVoyageStage::OpenSea:
	{
		if (V->State != EVoyageState::AtSea && V->State != EVoyageState::Arrived)
		{
			bWasSkipping = false;
			ShowHarbour(true);
			Stage = EVoyageStage::Off;
			break;
		}
		if (V->GetWarp() < V->SkipThreshold)
		{
			bWasSkipping = false;
			V->IntegrateLive(DeltaTime, MoverSpeedKn(), float(Mover()->GetActorRotation().Yaw));
		}
		else
		{
			UpdateSkipSteering(DeltaTime, V);
		}
		UpdateOpenSeaTelemetryAndFuel(DeltaTime, V);
		if (FVector2D(Loc.X - SeaCentre.X, Loc.Y - SeaCentre.Y).Size() > RecentreCm)
		{
			MoveShip(SeaCentre, nullptr);
		}
		if (!V->bFreeSail && (V->RemainingKm() < ArriveKm || V->State == EVoyageState::Arrived))
		{
			EnterHarbour();
		}
		break;
	}
	case EVoyageStage::Arriving:
		if (V->State == EVoyageState::None)
		{
			Stage = EVoyageStage::Off;
			break;
		}
		if (FMath::RoundToInt(ShipNum(TEXT("MissionState"), 0.f)) == 2)
		{
			if (V->HasNextLeg())
			{
				PortCallPortName = V->GetPorts().IsValidIndex(V->Route.ToPort) ? V->GetPorts()[V->Route.ToPort].Name : TEXT("");
				V->SetShipAtPort(V->Route.ToPort, false);
				PortCallCompletedLeg = V->CurrentLeg + 1;
				PortCallTotalLegs = FMath::Max(1, V->Legs.Num());
				PortCallTimer = PortCallPauseSec;
				RewardWaitTimer = 0.f;
				bPortCallAdvanced = false;
				Stage = EVoyageStage::PortCall;
				Notice = FString::Printf(TEXT("寄港地 %s に着岸しました（第 %d/%d 区間完了）。小計報酬を精算中…"),
					*PortCallPortName, PortCallCompletedLeg, PortCallTotalLegs);
				NoticeTime = PortCallPauseSec + 4.f;
			}
			else
			{
				V->State = EVoyageState::Arrived;
				V->ClearSavedVoyage();
				V->SetShipAtPort(V->Route.ToPort);   // v0.27: the ship lies here now
				Stage = EVoyageStage::Done;
				const double Days = (V->UtcNow - V->UtcDeparted).GetTotalDays();
				const double TotalKm = V->Legs.Num() > 1 ? V->TotalItineraryKm() : V->Route.TotalKm;
				const int32 StartPort = (V->ItineraryPorts.Num() >= 2) ? V->ItineraryPorts[0] : V->Route.FromPort;
				const FString FromName = V->GetPorts().IsValidIndex(StartPort) ? V->GetPorts()[StartPort].Name : TEXT("");
				const FString ToName = V->GetPorts().IsValidIndex(V->Route.ToPort) ? V->GetPorts()[V->Route.ToPort].Name : TEXT("");
				DoneText = FString::Printf(TEXT("航海完了：%s → %s  %.0f 海里・%.1f 日"), *FromName, *ToName, TotalKm / 1.852, Days);
				Notice = DoneText + TEXT("  （O：世界地図で次の航海）");
				NoticeTime = 30.f;
				UE_LOG(LogTemp, Log, TEXT("Voyage complete: %s"), *DoneText);
			}
		}
		break;
	case EVoyageStage::PortCall:
		if (V->State == EVoyageState::None)
		{
			Stage = EVoyageStage::Off;
			break;
		}
		if (!bPortCallAdvanced)
		{
			RewardWaitTimer += DeltaTime;
			if (ShipBool(TEXT("Rewarded"), false) || RewardWaitTimer >= 1.5f)
			{
				SetShipNum(TEXT("Fuel"), 100.f);
				FuelAtSea = 100.f;
				V->SavedFuelPct = 100.f;
				bLowFuelWarned = false;
				bEmptyFuelWarned = false;
				if (V->AdvanceToNextLeg())
				{
					V->SaveVoyage();
				}
				bPortCallAdvanced = true;
				if (UCasinoSubsystem* Casino = UCasinoSubsystem::Get(this); Casino && !Vessel.IsValid())
				{
					Casino->Refill(TEXT("port call"));
				}
				const FString NextTo = V->GetPorts().IsValidIndex(V->Route.ToPort) ? V->GetPorts()[V->Route.ToPort].Name : TEXT("");
				Notice = FString::Printf(TEXT("寄港地 %s：小計報酬を受領・燃料を満タン補給しました。次は %s へ出港します（F で機関室）"),
					*PortCallPortName, *NextTo);
				NoticeTime = PortCallPauseSec + 4.f;
			}
		}
		else
		{
			if (!ShipBool(TEXT("InWorkshop"), false))
			{
				PortCallTimer -= DeltaTime;
			}
			if (PortCallTimer <= 0.f)
			{
				ResetShipForDeparture();
				Stage = EVoyageStage::Leaving;
				const FString FromName = V->GetPorts().IsValidIndex(V->Route.FromPort) ? V->GetPorts()[V->Route.FromPort].Name : TEXT("");
				const FString ToName = V->GetPorts().IsValidIndex(V->Route.ToPort) ? V->GetPorts()[V->Route.ToPort].Name : TEXT("");
				Notice = FString::Printf(TEXT("第 %d/%d 区間：%s → %s（%.0f 海里）  Space で出港してください"),
					V->CurrentLeg + 1, FMath::Max(1, V->Legs.Num()), *FromName, *ToName, V->Route.TotalKm / 1.852);
				NoticeTime = 15.f;
			}
		}
		break;
	}
	NoticeTime -= DeltaTime;
	BannerTimer -= DeltaTime;
	if (BannerTimer <= 0.f)
	{
		BannerTimer = 0.25f;
		UpdateBanner();
	}
}

void UShipVoyageComponent::SetVessel(ASubmarinePawn* Sub)
{
	Vessel = Sub;
	bWasSkipping = false;
}

void UShipVoyageComponent::UpdateMooredSubs(int32 Port)
{
	ASubmarinePawn* Sub = Vessel.Get();
	if (!Sub)
	{
		return;
	}
	const UVoyageSubsystem* V = UVoyageSubsystem::Get(this);
	const UHarbourVarietyComponent* Variety = GetOwner() ? GetOwner()->FindComponentByClass<UHarbourVarietyComponent>() : nullptr;
	if (V && Variety && V->IsNavalPort(Port))
	{
		FVector Berth, Quay;
		Variety->GetBerthAndQuay(Berth, Quay);
		Sub->SetMooredBoats(true, Berth, Quay);
	}
	else
	{
		Sub->SetMooredBoats(false, FVector::ZeroVector, FVector::ZeroVector);
	}
}

void UShipVoyageComponent::SubReady()
{
	const UVoyageSubsystem* V = UVoyageSubsystem::Get(this);
	if (!V || !Vessel.IsValid())
	{
		return;
	}
	const TArray<FVoyagePort>& P = V->GetPorts();
	const int32 At = V->SubAtPort;
	UpdateMooredSubs(At);
	if (P.IsValidIndex(At))
	{
		const FString Home = P.IsValidIndex(V->SubHomePort) ? P[V->SubHomePort].Name : FString();
		Say(At == V->SubHomePort
			? FString::Printf(TEXT("母港 %s に停泊中（O：世界地図で航海を決める）"), *Home)
			: FString::Printf(TEXT("%s に停泊中（母港 %s）（O：世界地図で航海を決める）"), *P[At].Name, *Home), 12.f);
	}
}

// development: Voyage.Jump <port> | Voyage.Jump <lat> <lon> (the submarine to a point at sea) -- the world map's J without the mouse
static FAutoConsoleCommandWithWorldAndArgs GVoyageJumpCmd(TEXT("Voyage.Jump"), TEXT("Voyage.Jump <port> | <lat> <lon>: move there like the world map's J"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* W)
	{
		UShipVoyageComponent* VC = nullptr;
		for (TActorIterator<AActor> It(W); It && !VC; ++It)
		{
			VC = It->FindComponentByClass<UShipVoyageComponent>();
		}
		const UVoyageSubsystem* V = UVoyageSubsystem::Get(W);
		if (!VC || !V || Args.Num() < 1)
		{
			return;
		}
		FString Why;
		bool bOk = false;
		if (Args.Num() >= 2 && Args[0].IsNumeric() && Args[1].IsNumeric())
		{
			double Lon = 0.0, Lat = 0.0;
			bOk = V->NearestSeaPoint(FCString::Atod(*Args[1]), FCString::Atod(*Args[0]), 150.0, Lon, Lat) && VC->JumpToSea(Lon, Lat, Why);
		}
		else
		{
			bOk = VC->JumpToPort(V->FindPort(Args[0]), Why);
		}
		UE_LOG(LogTemp, Log, TEXT("Voyage.Jump %s: %s %s"), *FString::Join(Args, TEXT(" ")), bOk ? TEXT("ok") : TEXT("refused"), *Why);
	}));

// ---------------------------------------------------------------- v0.27: where we left off, and the world map's jump
FString UShipVoyageComponent::JumpTimeText(double Hours)
{
	const int32 D = FMath::FloorToInt(Hours / 24.0);
	const int32 H = FMath::RoundToInt(Hours - D * 24.0);
	return D > 0 ? FString::Printf(TEXT("%d 日 %d 時間"), D, H) : FString::Printf(TEXT("%d 時間"), FMath::Max(H, 0));
}

void UShipVoyageComponent::SaveLocationNow() const
{
	if (const UVoyageSubsystem* V = UVoyageSubsystem::Get(this))
	{
		V->SaveLocation(Vessel.IsValid());
	}
}

void UShipVoyageComponent::RestoreLocation()
{
	UVoyageSubsystem* V = UVoyageSubsystem::Get(this);
	if (!V || !V->bHasLocation || FParse::Param(FCommandLine::Get(), TEXT("NoRestore")) || FParse::Param(FCommandLine::Get(), TEXT("SubStart"))
		|| V->State != EVoyageState::None)
	{
		return;
	}
	const TArray<FVoyagePort>& P = V->GetPorts();
	const int32 Port = V->bSavedInSub ? V->SubAtPort : V->ShipAtPort;
	if (P.IsValidIndex(Port))
	{
		if (UHarbourVarietyComponent* Variety = GetOwner()->FindComponentByClass<UHarbourVarietyComponent>())
		{
			Variety->ApplyPortStyle(Port);
			Variety->UseDepartureRoute();
		}
	}
	if (V->bSavedInSub && !Vessel.IsValid())
	{
		if (UShipKeyGuideComponent* KG = GetOwner()->FindComponentByClass<UShipKeyGuideComponent>())
		{
			KG->ToggleVessel();   // into the submarine, as when we left
		}
	}
	FString Where = P.IsValidIndex(Port) ? P[Port].Name : FString();
	if (V->HasSavedVoyage())
	{
		// a voyage left at sea: straight back to it (the Off stage takes the ship out to the open sea)
		V->ResumeSavedVoyage();
		UE_LOG(LogTemp, Log, TEXT("Location: resumed the saved voyage"));
		return;
	}
	if (V->bSavedInSub && V->bSavedFreeSail && Vessel.IsValid() && V->StartFreeSailAt(V->SavedLon, V->SavedLat, V->SavedHeadingDeg))
	{
		Where = FString::Printf(TEXT("外洋 %.2f°%s %.2f°%s"), FMath::Abs(V->SavedLat), V->SavedLat >= 0 ? TEXT("N") : TEXT("S"),
			FMath::Abs(V->SavedLon), V->SavedLon >= 0 ? TEXT("E") : TEXT("W"));
		UE_LOG(LogTemp, Log, TEXT("Location: free sailing again at %s"), *Where);
		return;   // the Off stage takes the boat out (its notice says where)
	}
	if (!Where.IsEmpty())
	{
		Say(FString::Printf(TEXT("前回の場所から始めます：%s（O：世界地図、港の上で J：移動）"), *Where), 12.f);
		UE_LOG(LogTemp, Log, TEXT("Location: start in %s"), *Where);
	}
}

bool UShipVoyageComponent::JumpToPort(int32 Port, FString& OutWhy)
{
	UVoyageSubsystem* V = UVoyageSubsystem::Get(this);
	ASubmarinePawn* Sub = Vessel.Get();
	if (!V || !V->GetPorts().IsValidIndex(Port))
	{
		OutWhy = TEXT("その港には移動できません");
		return false;
	}
	if (Sub)
	{
		OutWhy = Sub->CombatReason();
		if (!OutWhy.IsEmpty())
		{
			OutWhy += TEXT("。振り切ってから移動してください");
			return false;
		}
	}
	else if (!V->GetPorts()[Port].bCivil)
	{
		OutWhy = TEXT("客船は軍港には入れません");
		return false;
	}
	double Hours = 0.0;
	if (!V->JumpToPort(Sub != nullptr, Port, Hours))
	{
		OutWhy = TEXT("移動できませんでした");
		return false;
	}
	ShowHarbour(true);
	if (UHarbourVarietyComponent* Variety = GetOwner()->FindComponentByClass<UHarbourVarietyComponent>())
	{
		Variety->ApplyPortStyle(Port);
	}
	if (Sub)
	{
		const FVector To = bHasSubBerth ? SubBerthLoc : DepartStartLoc;
		const float Yaw = bHasSubBerth ? SubBerthYaw : DepartStartYaw;
		MoveShip(To, &Yaw);
		FVector Exact = Sub->GetActorLocation();
		Exact.X = To.X;
		Exact.Y = To.Y;
		Sub->SetActorLocation(Exact, false, nullptr, ETeleportType::TeleportPhysics);
		Sub->StopAfterJump(Yaw);
		UpdateMooredSubs(Port);
	}
	else
	{
		if (bHasDepartStart)
		{
			const float Yaw = DepartStartYaw;
			MoveShip(DepartStartLoc, &Yaw);   // the sea's reference points come home with it
		}
		ResetShipForDeparture();   // exactly onto the berth, the harbour game reset
	}
	bInsideHarbour = true;
	bWasSkipping = false;
	DoneText.Reset();
	Stage = EVoyageStage::Off;
	const FVoyagePort& P = V->GetPorts()[Port];
	Say(Hours < 0.05
		? FString::Printf(TEXT("%s に移動しました（O：世界地図）"), *P.Name)
		: FString::Printf(TEXT("%s に移動しました（航海 %s分。到着 UTC %s）"), *P.Name, *JumpTimeText(Hours), *V->UtcNow.ToString(TEXT("%m-%d %H:%M"))), 14.f);
	return true;
}

bool UShipVoyageComponent::JumpToSea(double Lon, double Lat, FString& OutWhy)
{
	UVoyageSubsystem* V = UVoyageSubsystem::Get(this);
	ASubmarinePawn* Sub = Vessel.Get();
	if (!V || !Sub)
	{
		OutWhy = TEXT("海の上へ移動できるのは潜水艦だけです");
		return false;
	}
	OutWhy = Sub->CombatReason();
	if (!OutWhy.IsEmpty())
	{
		OutWhy += TEXT("。振り切ってから移動してください");
		return false;
	}
	double Hours = 0.0;
	if (!V->JumpToPoint(Lon, Lat, Hours))
	{
		OutWhy = TEXT("移動できませんでした");
		return false;
	}
	ShowHarbour(false);
	const float Yaw = float(V->HeadingDeg);
	MoveShip(SeaCentre, &Yaw);
	UpdateMooredSubs(INDEX_NONE);
	FuelAtSea = 100.f;
	V->SavedFuelPct = 100.f;
	LastAlongKm = 0.0;
	bWasSkipping = false;
	bInsideHarbour = false;
	DoneText.Reset();
	Stage = EVoyageStage::OpenSea;
	Say(FString::Printf(TEXT("外洋 %.2f°%s %.2f°%s に移動しました（自由航行。航海 %s分）"), FMath::Abs(Lat), Lat >= 0 ? TEXT("N") : TEXT("S"),
		FMath::Abs(Lon), Lon >= 0 ? TEXT("E") : TEXT("W"), *JumpTimeText(Hours)), 14.f);
	return true;
}

AActor* UShipVoyageComponent::Mover() const
{
	if (ASubmarinePawn* Sub = Vessel.Get())
	{
		return Sub;
	}
	return GetOwner();
}

float UShipVoyageComponent::MoverSpeedKn() const
{
	if (const ASubmarinePawn* Sub = Vessel.Get())
	{
		return Sub->SpeedKn();
	}
	return ShipNum(TEXT("SpeedKnots"), 0.f);
}

void UShipVoyageComponent::FinishSubLeg()
{
	UVoyageSubsystem* V = UVoyageSubsystem::Get(this);
	if (!V)
	{
		return;
	}
	// the evaluation (ETA, weather) without the cruise ship's reward: the submarine earns nothing (Phase 20f decision)
	VoyageMath::FLegEvaluation Eval;
	FString Summary;
	if (EvaluateCurrentLeg(Eval, Summary))
	{
		const int32 Cut = Summary.Find(TEXT("  快適度"));
		if (Cut != INDEX_NONE)
		{
			Summary.LeftInline(Cut);
		}
	}
	const FString ToName = V->GetPorts().IsValidIndex(V->Route.ToPort) ? V->GetPorts()[V->Route.ToPort].Name : TEXT("");
	UE_LOG(LogTemp, Log, TEXT("Voyage (submarine): arrived at %s  %s"), *ToName, *Summary);
	// Phase 20h: the submarine now lies here (its next voyage starts here); a naval port has other boats along the quay
	V->SetSubAtPort(V->Route.ToPort);
	UpdateMooredSubs(V->Route.ToPort);
	if (V->HasNextLeg())
	{
		const int32 Done = V->CurrentLeg + 1, Total = FMath::Max(1, V->Legs.Num());
		if (V->AdvanceToNextLeg())
		{
			V->SaveVoyage();
		}
		const FString NextTo = V->GetPorts().IsValidIndex(V->Route.ToPort) ? V->GetPorts()[V->Route.ToPort].Name : TEXT("");
		Stage = EVoyageStage::Leaving;
		Say(FString::Printf(TEXT("寄港地 %s に入港（第 %d/%d 区間完了）%s  次は %s へ。港を出ると外洋へ"),
			*ToName, Done, Total, *Summary, *NextTo), 20.f);
		return;
	}
	V->State = EVoyageState::Arrived;
	V->ClearSavedVoyage();
	Stage = EVoyageStage::Done;
	const double Days = (V->UtcNow - V->UtcDeparted).GetTotalDays();
	const double TotalKm = V->Legs.Num() > 1 ? V->TotalItineraryKm() : V->Route.TotalKm;
	const int32 StartPort = (V->ItineraryPorts.Num() >= 2) ? V->ItineraryPorts[0] : V->Route.FromPort;
	const FString FromName = V->GetPorts().IsValidIndex(StartPort) ? V->GetPorts()[StartPort].Name : TEXT("");
	DoneText = FString::Printf(TEXT("航海完了（潜水艦）：%s → %s  %.0f 海里・%.1f 日"), *FromName, *ToName, TotalKm / 1.852, Days);
	Say(DoneText + TEXT("  ") + Summary + TEXT("  （O：世界地図で次の航海）"), 30.f);
	UE_LOG(LogTemp, Log, TEXT("Voyage complete: %s"), *DoneText);
}

void UShipVoyageComponent::UpdateBanner()
{
	if (!Banner)
	{
		return;
	}
	// Keep the horizon clear of the ship's route and weather while the jet HUD is in use.
	if (Cast<AJetPawn>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		Banner->SetText(TEXT(""), TEXT(""));
		return;
	}
	const UVoyageSubsystem* V = UVoyageSubsystem::Get(this);
	FString L1, L2;
	if (V && V->bFreeSail && Stage == EVoyageStage::OpenSea)
	{
		const FString Off = V->GetPorts().IsValidIndex(V->Route.FromPort) ? V->GetPorts()[V->Route.FromPort].Name : TEXT("");
		double MDeg = 0.0, MKm = 0.0, ALon = 0.0, ALat = 0.0;
		const FString Goal = V->CourseToSteer(MDeg, MKm, ALon, ALat)
			? FString::Printf(TEXT("設定地点へ %.1f km・設定針路 %03.0f°"), MKm, MDeg) : FString(TEXT("行き先なし"));
		L1 = FString::Printf(TEXT("自由航行（%s の沖・%s）  %.2f°%s %.2f°%s  UTC %s  O：行き先を決める"),
			*Off, *Goal, FMath::Abs(V->Lat), V->Lat >= 0 ? TEXT("N") : TEXT("S"), FMath::Abs(V->Lon), V->Lon >= 0 ? TEXT("E") : TEXT("W"),
			*V->UtcNow.ToString(TEXT("%m/%d %H:%M")));
		if (const UVoyageWeatherSubsystem* W = UVoyageWeatherSubsystem::Get(this))
		{
			L2 = W->Describe() + TEXT("  （天気：Open-Meteo.com）");
		}
	}
	else if (V && V->Route.IsValid() && Stage != EVoyageStage::Off &&
		V->GetPorts().IsValidIndex(V->Route.FromPort) && V->GetPorts().IsValidIndex(V->Route.ToPort))
	{
		const FString From = V->GetPorts()[V->Route.FromPort].Name;
		const FString To = V->GetPorts()[V->Route.ToPort].Name;
		const FString LegTag = V->Legs.Num() > 1 ? FString::Printf(TEXT("[%d/%d] "), V->CurrentLeg + 1, V->Legs.Num()) : FString();
		if (Stage == EVoyageStage::PortCall)
		{
			L1 = FString::Printf(TEXT("寄港中：%s（%d/%d 区間完了）  次の目的地：%s（%.0f 海里）"),
				*PortCallPortName, PortCallCompletedLeg, PortCallTotalLegs, *To, V->Route.TotalKm / 1.852);
		}
		else if (Stage == EVoyageStage::Done)
		{
			L1 = DoneText;
		}
		else if (Stage == EVoyageStage::Leaving)
		{
			L1 = FString::Printf(TEXT("航海 %s%s → %s（%.0f 海里）  港を出ると外洋へ"), *LegTag, *From, *To, V->Route.TotalKm / 1.852);
		}
		else
		{
			L1 = FString::Printf(TEXT("%s%s → %s  残り %.0f 海里  %.2f°%s %.2f°%s  UTC %s  早送り ×%.0f"),
				*LegTag, *From, *To, V->RemainingKm() / 1.852,
				FMath::Abs(V->Lat), V->Lat >= 0 ? TEXT("N") : TEXT("S"), FMath::Abs(V->Lon), V->Lon >= 0 ? TEXT("E") : TEXT("W"),
				*V->UtcNow.ToString(TEXT("%m/%d %H:%M")), V->GetWarp());
		}
		if (const UVoyageWeatherSubsystem* W = UVoyageWeatherSubsystem::Get(this))
		{
			L2 = W->Describe() + TEXT("  （天気：Open-Meteo.com）");
		}
	}
	if (NoticeTime > 0.f && !Notice.IsEmpty())
	{
		L2 = Notice;
	}
	Banner->SetText(L1, L2);
}
