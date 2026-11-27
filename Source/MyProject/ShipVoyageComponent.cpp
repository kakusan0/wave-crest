#include "ShipVoyageComponent.h"
#include "VoyageSubsystem.h"
#include "VoyageWeatherSubsystem.h"
#include "SeaStateDirector.h"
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

void UShipVoyageComponent::ShowHarbour(bool bShow)
{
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
	AActor* S = GetOwner();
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
	FuelAtSea = ShipNum(TEXT("Fuel"), 100.f);
	Stage = EVoyageStage::OpenSea;
	Notice = FString::Printf(TEXT("外洋に出ました。針路 %03.0f° で %s へ（O：世界地図・早送り）"), V->HeadingDeg, *V->GetPorts()[V->Route.ToPort].Name);
	NoticeTime = 10.f;
}

void UShipVoyageComponent::EnterHarbour()
{
	UVoyageSubsystem* V = UVoyageSubsystem::Get(this);
	V->SetWarp(1.f);
	ShowHarbour(true);
	const float Yaw = 0.f;   // +X: in through the gates
	MoveShip(ArrivalStart, &Yaw);
	SetShipNum(TEXT("NextGate"), 0.f);
	Stage = EVoyageStage::Arriving;
	Notice = FString::Printf(TEXT("%s に入港します。3 つのゲートを通って、北東ターミナルに着岸してください"), *V->GetPorts()[V->Route.ToPort].Name);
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
	const FVector Loc = S->GetActorLocation();
	switch (Stage)
	{
	case EVoyageStage::Off:
	case EVoyageStage::Done:
		if (V->State == EVoyageState::Planned)
		{
			Stage = EVoyageStage::Leaving;
		}
		else if (V->State == EVoyageState::AtSea && Stage == EVoyageStage::Off)
		{
			// a saved voyage resumed from the world map: straight out to the open sea
			ShowHarbour(false);
			const float Yaw = float(V->HeadingDeg);
			MoveShip(SeaCentre, &Yaw);
			FuelAtSea = ShipNum(TEXT("Fuel"), 100.f);
			SetShipNum(TEXT("MissionState"), 1.f);
			Stage = EVoyageStage::OpenSea;
			Notice = FString::Printf(TEXT("航海を再開しました：%s へ 残り %.0f 海里"), *V->GetPorts()[V->Route.ToPort].Name, V->RemainingKm() / 1.852);
			NoticeTime = 10.f;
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
			ShowHarbour(true);
			Stage = EVoyageStage::Off;
			break;
		}
		if (V->GetWarp() < V->SkipThreshold)
		{
			V->IntegrateLive(DeltaTime, ShipNum(TEXT("SpeedKnots"), 0.f), float(S->GetActorRotation().Yaw));
		}
		if (FVector2D(Loc.X - SeaCentre.X, Loc.Y - SeaCentre.Y).Size() > RecentreCm)
		{
			MoveShip(SeaCentre, nullptr);
		}
		SetShipNum(TEXT("Fuel"), FMath::Max(ShipNum(TEXT("Fuel"), 100.f), FuelAtSea));
		if (V->RemainingKm() < ArriveKm || V->State == EVoyageState::Arrived)
		{
			EnterHarbour();
		}
		break;
	}
	case EVoyageStage::Arriving:
		if (FMath::RoundToInt(ShipNum(TEXT("MissionState"), 0.f)) == 2)
		{
			V->State = EVoyageState::Arrived;
			V->ClearSavedVoyage();
			Stage = EVoyageStage::Done;
			const double Days = (V->UtcNow - V->UtcDeparted).GetTotalDays();
			Notice = FString::Printf(TEXT("航海完了：%s → %s  %.0f 海里・%.1f 日"), *V->GetPorts()[V->Route.FromPort].Name,
				*V->GetPorts()[V->Route.ToPort].Name, V->Route.TotalKm / 1.852, Days);
			NoticeTime = 30.f;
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

void UShipVoyageComponent::UpdateBanner()
{
	if (!Banner)
	{
		return;
	}
	const UVoyageSubsystem* V = UVoyageSubsystem::Get(this);
	FString L1, L2;
	if (V && V->Route.IsValid() && Stage != EVoyageStage::Off)
	{
		const FString From = V->GetPorts()[V->Route.FromPort].Name, To = V->GetPorts()[V->Route.ToPort].Name;
		if (Stage == EVoyageStage::Leaving)
		{
			L1 = FString::Printf(TEXT("航海：%s → %s（%.0f 海里）  港を出ると外洋へ"), *From, *To, V->Route.TotalKm / 1.852);
		}
		else
		{
			L1 = FString::Printf(TEXT("%s → %s  残り %.0f 海里  %.2f°%s %.2f°%s  UTC %s  早送り ×%.0f"), *From, *To, V->RemainingKm() / 1.852,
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
