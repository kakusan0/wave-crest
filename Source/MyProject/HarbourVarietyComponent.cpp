#include "HarbourVarietyComponent.h"
#include "HarbourSceneryActor.h"
#include "ShipHarbourComponent.h"
#include "ShipVoyageComponent.h"
#include "VoyageSubsystem.h"
#include "RoutePlanner.h"
#include "Algo/Reverse.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

UHarbourVarietyComponent::UHarbourVarietyComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

FString UHarbourVarietyComponent::StyleDisplayNameJp(HarbourVarietyMath::EHarbourStyle Style)
{
	switch (Style)
	{
	case HarbourVarietyMath::EHarbourStyle::Metropolis:    return TEXT("国際ハブ港");
	case HarbourVarietyMath::EHarbourStyle::Tropical:      return TEXT("南国リゾート港");
	case HarbourVarietyMath::EHarbourStyle::Nordic:        return TEXT("北欧フィヨルド港");
	case HarbourVarietyMath::EHarbourStyle::Mediterranean: return TEXT("地中海丘陵港");
	case HarbourVarietyMath::EHarbourStyle::Industrial:    return TEXT("工業・海峡港");
	default:                                               return TEXT("国際ハブ港");
	}
}

FString UHarbourVarietyComponent::GetActiveStyleNameJp() const
{
	return StyleDisplayNameJp(ActiveStyle);
}

FVector UHarbourVarietyComponent::GetShipVec(const TCHAR* Name, const FVector& Default) const
{
	const AActor* S = GetOwner();
	const FStructProperty* P = S ? CastField<FStructProperty>(S->GetClass()->FindPropertyByName(Name)) : nullptr;
	if (P && P->Struct == TBaseStructure<FVector>::Get())
	{
		return *P->ContainerPtrToValuePtr<FVector>(S);
	}
	return Default;
}

void UHarbourVarietyComponent::SetShipVec(const TCHAR* Name, const FVector& Value)
{
	AActor* S = GetOwner();
	FStructProperty* P = S ? CastField<FStructProperty>(S->GetClass()->FindPropertyByName(Name)) : nullptr;
	if (P && P->Struct == TBaseStructure<FVector>::Get())
	{
		*P->ContainerPtrToValuePtr<FVector>(S) = Value;
	}
}

float UHarbourVarietyComponent::GetShipNum(const TCHAR* Name, float Default) const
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

void UHarbourVarietyComponent::SetShipNum(const TCHAR* Name, float Value)
{
	AActor* S = GetOwner();
	FNumericProperty* P = S ? CastField<FNumericProperty>(S->GetClass()->FindPropertyByName(Name)) : nullptr;
	if (!P)
	{
		return;
	}
	void* V = P->ContainerPtrToValuePtr<void>(S);
	if (P->IsFloatingPoint()) { P->SetFloatingPointPropertyValue(V, double(Value)); }
	else { P->SetIntPropertyValue(V, int64(FMath::RoundToInt(Value))); }
}

void UHarbourVarietyComponent::BeginPlay()
{
	Super::BeginPlay();

	if (!bDefaultsCaptured)
	{
		DefaultGate1 = GetShipVec(TEXT("Gate1"), DefaultGate1);
		DefaultGate2 = GetShipVec(TEXT("Gate2"), DefaultGate2);
		DefaultGate3 = GetShipVec(TEXT("Gate3"), DefaultGate3);
		DefaultBerthLocation = GetShipVec(TEXT("BerthLocation"), DefaultBerthLocation);
		DefaultDestination = GetShipVec(TEXT("DestinationLocation"), DefaultDestination);
		DefaultQuayB = GetShipVec(TEXT("QuayB"), DefaultQuayB);
		DefaultBerthHeading = GetShipNum(TEXT("BerthHeading"), 0.f);
		if (const UShipVoyageComponent* Voy = GetOwner() ? GetOwner()->FindComponentByClass<UShipVoyageComponent>() : nullptr)
		{
			DefaultArrivalStart = Voy->ArrivalStart;
			DefaultArrivalYaw = Voy->ArrivalYaw;
		}
		if (UWorld* W = GetWorld())
		{
			for (TActorIterator<ARoutePlanner> It(W); It; ++It)
			{
				DefaultSuggestHarbor = It->SuggestHarbor;
				break;
			}
		}
		bDefaultsCaptured = true;
	}

	if (!StyleCmd)
	{
		StyleCmd = IConsoleManager::Get().RegisterConsoleCommand(
			TEXT("Harbour.Style"),
			TEXT("Switch harbour style inside L_Harbor (0..4, Metropolis/Tropical/Nordic/Mediterranean/Industrial/Default)"),
			FConsoleCommandWithArgsDelegate::CreateUObject(this, &UHarbourVarietyComponent::OnStyleConsoleCommand),
			ECVF_Default);
	}
}

void UHarbourVarietyComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	if (StyleCmd)
	{
		IConsoleManager::Get().UnregisterConsoleObject(StyleCmd);
		StyleCmd = nullptr;
	}
	HideDefaultPortB(false);
	if (SceneryActor)
	{
		SceneryActor->Destroy();
		SceneryActor = nullptr;
	}
	Super::EndPlay(Reason);
}

void UHarbourVarietyComponent::HideDefaultPortB(bool bHide)
{
	if (!bHide)
	{
		for (const TWeakObjectPtr<AStaticMeshActor>& A : HiddenDefaultActors)
		{
			if (AStaticMeshActor* M = A.Get())
			{
				M->SetActorHiddenInGame(false);
				M->SetActorEnableCollision(true);
			}
		}
		HiddenDefaultActors.Reset();
		return;
	}

	if (HiddenDefaultActors.Num() > 0)
	{
		return;
	}
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	for (TActorIterator<AStaticMeshActor> It(W); It; ++It)
	{
		if (It->GetClass() != AStaticMeshActor::StaticClass())
		{
			continue;
		}
		const UStaticMeshComponent* SMC = It->GetStaticMeshComponent();
		const FString MeshName = (SMC && SMC->GetStaticMesh()) ? SMC->GetStaticMesh()->GetName() : FString();
		// Never hide the seabed (needed by ShipWaveMotionComponent::WaterDepthAt)
		if (MeshName.Contains(TEXT("Seabed")))
		{
			continue;
		}
		const FVector Loc = It->GetActorLocation();
		const bool bIsBuoy = MeshName.Contains(TEXT("Buoy"));
		// Port B scenery and approach markers sit beyond X > 650 m; keep Port A (around X=0) intact for departure
		const bool bIsPortBOrApproach = (Loc.X > 65000.0) || bIsBuoy;
		if (bIsPortBOrApproach && !It->IsHidden())
		{
			It->SetActorHiddenInGame(true);
			It->SetActorEnableCollision(false);
			HiddenDefaultActors.Add(*It);
		}
	}
}

void UHarbourVarietyComponent::ApplyRoutePlannerLayout(const HarbourVarietyMath::FHarbourLayoutSpec& Layout)
{
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	TArray<FVector2D> RoutePts;
	RoutePts.Reserve(5);
	RoutePts.Add(FVector2D(Layout.ArrivalStartM.X * 100.0, Layout.ArrivalStartM.Y * 100.0));
	for (int32 g = 0; g < 3; ++g)
	{
		RoutePts.Add(FVector2D(Layout.GatesM[g].X * 100.0, Layout.GatesM[g].Y * 100.0));
	}
	RoutePts.Add(FVector2D(Layout.BerthM.X * 100.0, Layout.BerthM.Y * 100.0));

	ArrivalRoutePts = RoutePts;
	for (TActorIterator<ARoutePlanner> It(W); It; ++It)
	{
		It->bSceneryChanged = true;
		It->SuggestHarbor = RoutePts;
		It->ResetToSuggestedHarborRoute();
		break;
	}
}

void UHarbourVarietyComponent::UseDepartureRoute()
{
	UWorld* W = GetWorld();
	if (!W || !bCustomActive || ArrivalRoutePts.Num() < 2)
	{
		return;
	}
	TArray<FVector2D> Out = ArrivalRoutePts;
	Algo::Reverse(Out);
	for (TActorIterator<ARoutePlanner> It(W); It; ++It)
	{
		It->SuggestHarbor = Out;
		It->ResetToSuggestedHarborRoute();
		break;
	}
}

void UHarbourVarietyComponent::RestoreRoutePlannerDefaults()
{
	UWorld* W = GetWorld();
	if (!W || DefaultSuggestHarbor.Num() == 0)
	{
		return;
	}
	ArrivalRoutePts.Reset();
	for (TActorIterator<ARoutePlanner> It(W); It; ++It)
	{
		It->bSceneryChanged = false;
		It->SuggestHarbor = DefaultSuggestHarbor;
		It->ResetToSuggestedHarborRoute();
		break;
	}
}

void UHarbourVarietyComponent::ApplyPortStyle(int32 PortId)
{
	const UVoyageSubsystem* V = UVoyageSubsystem::Get(this);
	if (!V || !V->GetPorts().IsValidIndex(PortId))
	{
		RestoreDefaultHarbour();
		return;
	}
	const FVoyagePort& P = V->GetPorts()[PortId];
	const HarbourVarietyMath::EHarbourStyle Style =
		HarbourVarietyMath::ClassifyPortStyle(P.Id, P.Lat, P.Lon, P.Rank);
	ApplyStyle(Style);
}

void UHarbourVarietyComponent::ApplyStyle(HarbourVarietyMath::EHarbourStyle Style)
{
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	ActiveStyle = Style;
	bCustomActive = true;

	const HarbourVarietyMath::FHarbourLayoutSpec Layout = HarbourVarietyMath::GetHarbourLayout(Style);

	// Hide default L_Harbor Port B scenery and buoys so the style scenery replaces them cleanly
	if (!bAtSea)
	{
		HideDefaultPortB(true);
	}

	if (!SceneryActor)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		SceneryActor = W->SpawnActor<AHarbourSceneryActor>(AHarbourSceneryActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	}
	if (SceneryActor)
	{
		SceneryActor->ApplyLayout(Layout);
		SceneryActor->SetSceneryVisible(!bAtSea);
	}

	// Synchronise BP_CruiseShip's gates, berth, heading, and bank-suction quay via reflection
	SetShipVec(TEXT("Gate1"), FVector(Layout.GatesM[0].X * 100.0, Layout.GatesM[0].Y * 100.0, 0.0));
	SetShipVec(TEXT("Gate2"), FVector(Layout.GatesM[1].X * 100.0, Layout.GatesM[1].Y * 100.0, 0.0));
	SetShipVec(TEXT("Gate3"), FVector(Layout.GatesM[2].X * 100.0, Layout.GatesM[2].Y * 100.0, 0.0));
	const FVector BerthCm(Layout.BerthM.X * 100.0, Layout.BerthM.Y * 100.0, 0.0);
	SetShipVec(TEXT("BerthLocation"), BerthCm);
	SetShipVec(TEXT("DestinationLocation"), BerthCm);
	SetShipNum(TEXT("BerthHeading"), float(Layout.BerthHeadingDeg));
	SetShipVec(TEXT("QuayB"), FVector(Layout.BerthM.X * 100.0, Layout.QuayFaceYM * 100.0, Layout.QuayHalfLenM * 100.0));

	if (UShipHarbourComponent* Harbour = GetOwner() ? GetOwner()->FindComponentByClass<UShipHarbourComponent>() : nullptr)
	{
		// Open-water side is opposite to QuaySideSign (+1 quay on starboard -> open water on -1 port)
		Harbour->RelocateTugHomeNearBerth(BerthCm, float(Layout.BerthHeadingDeg), -float(Layout.QuaySideSign));
	}

	if (UShipVoyageComponent* Voy = GetOwner() ? GetOwner()->FindComponentByClass<UShipVoyageComponent>() : nullptr)
	{
		Voy->ArrivalStart = FVector(Layout.ArrivalStartM.X * 100.0, Layout.ArrivalStartM.Y * 100.0, 0.0);
		Voy->ArrivalYaw = float(Layout.ArrivalYawDeg);
	}

	ApplyRoutePlannerLayout(Layout);
}

void UHarbourVarietyComponent::RestoreDefaultHarbour()
{
	bCustomActive = false;
	ActiveStyle = HarbourVarietyMath::EHarbourStyle::Metropolis;
	if (SceneryActor)
	{
		SceneryActor->SetSceneryVisible(false);
	}
	HideDefaultPortB(false);
	if (bDefaultsCaptured)
	{
		SetShipVec(TEXT("Gate1"), DefaultGate1);
		SetShipVec(TEXT("Gate2"), DefaultGate2);
		SetShipVec(TEXT("Gate3"), DefaultGate3);
		SetShipVec(TEXT("BerthLocation"), DefaultBerthLocation);
		SetShipVec(TEXT("DestinationLocation"), DefaultDestination);
		SetShipNum(TEXT("BerthHeading"), DefaultBerthHeading);
		SetShipVec(TEXT("QuayB"), DefaultQuayB);
		if (UShipVoyageComponent* Voy = GetOwner() ? GetOwner()->FindComponentByClass<UShipVoyageComponent>() : nullptr)
		{
			Voy->ArrivalStart = DefaultArrivalStart;
			Voy->ArrivalYaw = DefaultArrivalYaw;
		}
		RestoreRoutePlannerDefaults();
	}
}

void UHarbourVarietyComponent::SetAtSea(bool bInAtSea)
{
	bAtSea = bInAtSea;
	if (bAtSea)
	{
		if (SceneryActor)
		{
			SceneryActor->SetSceneryVisible(false);
		}
	}
	else if (bCustomActive)
	{
		HideDefaultPortB(true);
		if (SceneryActor)
		{
			SceneryActor->SetSceneryVisible(true);
		}
	}
}

void UHarbourVarietyComponent::OnStyleConsoleCommand(const TArray<FString>& Args)
{
	if (Args.Num() == 0)
	{
		return;
	}
	const FString& Arg = Args[0];
	if (Arg.Equals(TEXT("Default"), ESearchCase::IgnoreCase) || Arg.Equals(TEXT("Off"), ESearchCase::IgnoreCase))
	{
		RestoreDefaultHarbour();
		return;
	}
	if (Arg.IsNumeric())
	{
		const int32 Idx = FMath::Clamp(FCString::Atoi(*Arg), 0, int32(HarbourVarietyMath::EHarbourStyle::Count) - 1);
		ApplyStyle(static_cast<HarbourVarietyMath::EHarbourStyle>(Idx));
		return;
	}
	if (Arg.Equals(TEXT("Metropolis"), ESearchCase::IgnoreCase)) { ApplyStyle(HarbourVarietyMath::EHarbourStyle::Metropolis); }
	else if (Arg.Equals(TEXT("Tropical"), ESearchCase::IgnoreCase)) { ApplyStyle(HarbourVarietyMath::EHarbourStyle::Tropical); }
	else if (Arg.Equals(TEXT("Nordic"), ESearchCase::IgnoreCase)) { ApplyStyle(HarbourVarietyMath::EHarbourStyle::Nordic); }
	else if (Arg.Equals(TEXT("Mediterranean"), ESearchCase::IgnoreCase)) { ApplyStyle(HarbourVarietyMath::EHarbourStyle::Mediterranean); }
	else if (Arg.Equals(TEXT("Industrial"), ESearchCase::IgnoreCase)) { ApplyStyle(HarbourVarietyMath::EHarbourStyle::Industrial); }
}
