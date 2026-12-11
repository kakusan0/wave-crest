#include "ShipWalkComponent.h"
#include "Misc/App.h"
#include "ShipWalker.h"
#include "RoomBuilder.h"
#include "RoutePlanner.h"
#include "ShipAutopilotComponent.h"
#include "ShipWaveMotionComponent.h"
#include "ShipHarbourComponent.h"
#include "CasinoMath.h"
#include "CasinoSlotWidget.h"
#include "CasinoSubsystem.h"
#include "CasinoNpc.h"
#include "CasinoRoulette.h"
#include "CasinoBlackjack.h"
#include "CasinoBaccarat.h"
#include "CasinoPoker.h"
#include "Camera/CameraComponent.h"
#include "EngineUtils.h"
#include "InteriorTypes.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "Components/PointLightComponent.h"

namespace
{
	const TCHAR* DataDir = TEXT("/Game/CruiseShip/Interior/Data/");
	const TCHAR* ThemeDir = TEXT("/Game/CruiseShip/Interior/Themes/");
	constexpr float DeckZ = 2100.f;   // deck 7 floor, ship-local (window band 21.1-23.0 m)

	// development aid (screenshots of rooms far from the cabin): "Walk.Start -2600:0:0" = ship-local x, y (cm) and yaw
	TAutoConsoleVariable<FString> CVarWalkStart(TEXT("Walk.Start"), TEXT(""),
		TEXT("Development: where walk mode (V) starts on deck 7, as \"x,y,yaw\" in ship-local cm / degrees. Empty = the cabin."));

	FShipRoomSpec Room(const TCHAR* Type, const TCHAR* Theme, float X, float Y, float Yaw, int32 Seed, int32 Omit)
	{
		FShipRoomSpec S;
		S.Type = TSoftObjectPtr<URoomTypeData>(FSoftObjectPath(FString::Printf(TEXT("%s%s.%s"), DataDir, Type, Type)));
		S.Theme = TSoftObjectPtr<URoomThemeData>(FSoftObjectPath(FString::Printf(TEXT("%s%s.%s"), ThemeDir, Theme, Theme)));
		S.Origin = FVector(X, Y, DeckZ);
		S.Yaw = Yaw;
		S.Seed = Seed;
		S.OmitWalls = Omit;
		return S;
	}

	FShipWalkLink Link(FVector A, float YawA, const TCHAR* ToA, FVector B, float YawB, const TCHAR* ToB)
	{
		FShipWalkLink L;
		L.A = A; L.YawA = YawA; L.ToA = FText::FromString(ToA);
		L.B = B; L.YawB = YawB; L.ToB = FText::FromString(ToB);
		return L;
	}
}

// ---------------------------------------------------------------------------------------------- hint widget

TSharedRef<SWidget> UWalkHintWidget::RebuildWidget()
{
	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		WidgetTree->RootWidget = Root;
		UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UCanvasPanelSlot* CanvasSlot = Root->AddChildToCanvas(Box);
		CanvasSlot->SetAnchors(FAnchors(0.5f, 1.f));
		CanvasSlot->SetAlignment(FVector2D(0.5f, 1.f));
		CanvasSlot->SetPosition(FVector2D(0.f, -40.f));
		CanvasSlot->SetAutoSize(true);
		PromptText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		HelpText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		for (UTextBlock* T : { PromptText.Get(), HelpText.Get() })
		{
			FSlateFontInfo F = T->GetFont();
			F.Size = (T == PromptText) ? 22 : 15;
			T->SetFont(F);
			T->SetJustification(ETextJustify::Center);
			T->SetShadowOffset(FVector2D(1.5f, 1.5f));
			T->SetShadowColorAndOpacity(FLinearColor(0, 0, 0, 0.8f));
			Box->AddChildToVerticalBox(T);
		}
		PromptText->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.85f, 0.4f)));
	}
	return Super::RebuildWidget();
}

void UWalkHintWidget::SetLines(const FText& Help, const FText& PromptLine)
{
	if (HelpText) { HelpText->SetText(Help); }
	if (PromptText) { PromptText->SetText(PromptLine); }
}

// ---------------------------------------------------------------------------------------------- component

UShipWalkComponent::UShipWalkComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
	Kit = TSoftObjectPtr<UInteriorKitData>(FSoftObjectPath(FString(DataDir) + TEXT("DA_InteriorKit.DA_InteriorKit")));

	// ---- deck 7 (floor z = 21 m), x -8 .. +42 m, inside the flat part of the superstructure (side walls at |y| = 15.3 m)
	// starboard: 10 ocean-view cabins (4 m) and a suite, windows on the ship's side; doors on the corridor
	for (int32 i = 0; i < 10; ++i)
	{
		Rooms.Add(Room(TEXT("DA_RoomType_CabinOcean"), i % 2 ? TEXT("DA_Theme_Nautical") : TEXT("DA_Theme_Modern"), -800.f + 400.f * i, 900.f, 0.f, 11 + i, 2));
	}
	Rooms.Add(Room(TEXT("DA_RoomType_ShipSuite"), TEXT("DA_Theme_Luxury"), 3200.f, 900.f, 0.f, 3, 0));
	// port: the same, turned 180 degrees (local west = ship +X, shared with the next room)
	for (int32 i = 0; i < 10; ++i)
	{
		Rooms.Add(Room(TEXT("DA_RoomType_CabinOcean"), i % 2 ? TEXT("DA_Theme_Japanese") : TEXT("DA_Theme_Tropical"), -400.f + 400.f * i, -900.f, 180.f, 31 + i, 8));
	}
	Rooms.Add(Room(TEXT("DA_RoomType_ShipSuite"), TEXT("DA_Theme_ArtDeco"), 4200.f, -900.f, 180.f, 5, 0));
	// corridors (open toward the rooms) and the aft cross passage
	Rooms.Add(Room(TEXT("DA_RoomType_ShipCorridor"), TEXT("DA_Theme_Modern"), -800.f, 700.f, 0.f, 1, 1 | 4));
	Rooms.Add(Room(TEXT("DA_RoomType_ShipCorridor"), TEXT("DA_Theme_Modern"), -800.f, -900.f, 0.f, 2, 1 | 4));
	// the aft cross passage opens (no west wall) onto the casino's door
	Rooms.Add(Room(TEXT("DA_RoomType_ShipCross"), TEXT("DA_Theme_Modern"), -800.f, -700.f, 0.f, 3, 1 | 2 | 4 | 8));
	// ---- casino aft of the cross passage (Phase 19a): x -32 .. -8 m, y -14 .. +14 m (inside the 15.3 m side walls)
	Rooms.Add(Room(TEXT("DA_RoomType_ShipCasino"), TEXT("DA_Theme_Casino"), -3200.f, -1400.f, 0.f, 9, 0));
	// centre: library, cafe-bar, dining room (doors on the port corridor) and the forward lobby
	Rooms.Add(Room(TEXT("DA_RoomType_ShipLibrary"), TEXT("DA_Theme_Nautical"), -600.f, -700.f, 0.f, 4, 2));
	Rooms.Add(Room(TEXT("DA_RoomType_ShipCafeBar"), TEXT("DA_Theme_Tropical"), 200.f, -700.f, 0.f, 6, 2));
	Rooms.Add(Room(TEXT("DA_RoomType_ShipDining"), TEXT("DA_Theme_ArtDeco"), 1200.f, -700.f, 0.f, 7, 2));
	Rooms.Add(Room(TEXT("DA_RoomType_ShipLobby"), TEXT("DA_Theme_Luxury"), 2800.f, -700.f, 0.f, 8, 1 | 4));

	// ---- doors to the open decks (pool terrace aft, bow deck, aft mooring deck)
	// the pool-deck stairs leave from the middle of the casino's aft wall (the walk to the pool deck goes through the casino)
	Links.Add(Link(FVector(-3100, 0, DeckZ + 100), 0.f, TEXT("E：船内（デッキ7・カジノ）へ"),
		FVector(-11600, 900, 2800), 180.f, TEXT("E：プールデッキへ出る")));
	Links.Add(Link(FVector(4050, 0, DeckZ + 100), 180.f, TEXT("E：船内（デッキ7）へ"),
		FVector(11800, 0, 1500), 0.f, TEXT("E：船首の甲板へ出る")));
	Links.Add(Link(FVector(-12100, -900, 2800), 0.f, TEXT("E：プールデッキへ上がる"),
		FVector(-13600, 0, 1500), 180.f, TEXT("E：船尾の甲板へ下りる")));
}

USceneComponent* UShipWalkComponent::Body() const
{
	AActor* O = GetOwner();
	if (!O)
	{
		return nullptr;
	}
	for (UActorComponent* C : O->GetComponents())
	{
		if (C && C->GetFName() == AttachTo)
		{
			if (USceneComponent* S = Cast<USceneComponent>(C))
			{
				return S;
			}
		}
	}
	return O->GetRootComponent();
}

FTransform UShipWalkComponent::BodyXf() const
{
	const USceneComponent* B = Body();
	return B ? B->GetComponentTransform() : FTransform::Identity;
}

void UShipWalkComponent::BeginPlay()
{
	Super::BeginPlay();
	if (!GetWorld() || !GetWorld()->IsGameWorld())
	{
		return;
	}
	ShipMapping = LoadObject<UInputMappingContext>(nullptr, TEXT("/Game/CruiseShip/Input/IMC_Ship.IMC_Ship"));
	GetWorld()->GetTimerManager().SetTimer(InputTimer, this, &UShipWalkComponent::SetupToggleInput, 0.5f, true);
}

void UShipWalkComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	ClearRooms();
	Super::EndPlay(Reason);
}

void UShipWalkComponent::ClearRooms()
{
	DespawnCrowd();
	for (ARoomBuilder* R : Built)
	{
		if (IsValid(R))
		{
			R->Destroy();
		}
	}
	Built.Reset();
	RoomsBuilt = 0;
	LitRoom = nullptr;
	for (FShipRoomSpec& S : Rooms)
	{
		S.Type.LoadSynchronous(); // sizes for the distance checks
	}
}

void UShipWalkComponent::UpdateRoomCollision(bool bForce)
{
	// Only rooms near the passenger collide: every colliding part of a moving room is re-placed in the physics scene
	// each frame, which is what made the whole deck expensive.
	const FVector P = Walker ? Walker->GetActorLocation() : FVector(1e9);
	for (ARoomBuilder* R : Built)
	{
		if (!IsValid(R))
		{
			continue;
		}
		FVector Center, Extent;
		R->GetActorBounds(false, Center, Extent);
		const bool bNear = FVector::Dist2D(P, Center) < Extent.Size2D() + 600.f && FMath::Abs(P.Z - Center.Z) < 600.f;
		if (bForce || R->Tags.Contains(TEXT("WalkNear")) != bNear)
		{
			R->SetActorEnableCollision(bNear);
			if (bNear) { R->Tags.AddUnique(TEXT("WalkNear")); } else { R->Tags.Remove(TEXT("WalkNear")); }
		}
	}
	// Light and shadow: only the room the passenger is in gets shadowed lights and shadow-casting furniture
	ARoomBuilder* In = nullptr;
	float Best = 30.f;
	for (int32 i = 0; i < Built.Num(); ++i)
	{
		if (IsValid(Built[i]))
		{
			const float Dd = DistanceToRoom(i, WalkerLocal);
			if (Dd < Best)
			{
				Best = Dd;
				In = Built[i];
			}
		}
	}
	if (In != LitRoom.Get() || bForce)
	{
		if (LitRoom.IsValid() && LitRoom.Get() != In)
		{
			SetRoomLit(LitRoom.Get(), false);
		}
		if (In)
		{
			SetRoomLit(In, true);
		}
		LitRoom = In;
	}
}

void UShipWalkComponent::SetRoomLit(ARoomBuilder* R, bool bLit)
{
	if (!IsValid(R))
	{
		return;
	}
	const FVector P = Walker ? Walker->GetActorLocation() : R->GetActorLocation();
	TArray<UPrimitiveComponent*> Prims;
	R->GetComponents(Prims);
	for (UPrimitiveComponent* Pc : Prims)
	{
		if (Pc->CastShadow != (bLit && bRoomShadows))
		{
			Pc->SetCastShadow(bLit && bRoomShadows);
		}
	}
	TArray<UPointLightComponent*> Lights;
	R->GetComponents(Lights);
	// the nearest few lights cast shadows (each shadowed light re-renders its shadow every frame on a moving ship)
	Lights.Sort([&P](const UPointLightComponent& A, const UPointLightComponent& B)
	{
		return FVector::DistSquared(A.GetComponentLocation(), P) < FVector::DistSquared(B.GetComponentLocation(), P);
	});
	for (int32 i = 0; i < Lights.Num(); ++i)
	{
		UPointLightComponent* L = Lights[i];
		const bool bShadow = bLit && bRoomShadows && i < MaxShadowLights;
		L->SetCastShadows(bShadow);
		L->ContactShadowLength = bLit ? ContactShadowLength : 0.f;
		L->SetIntensity(L->Intensity);   // refresh the render state
		L->MarkRenderStateDirty();
	}
}

float UShipWalkComponent::DistanceToRoom(int32 Index, const FVector& Local) const
{
	const FShipRoomSpec& S = Rooms[Index];
	const URoomTypeData* T = S.Type.Get();
	const float W = (T ? T->WidthM : 4) * 100.f, D = (T ? T->DepthM : 4) * 100.f;
	// into the room's own frame (yaw is 0 or 180)
	FVector2D Q(Local.X - S.Origin.X, Local.Y - S.Origin.Y);
	if (FMath::Abs(S.Yaw) > 90.f)
	{
		Q = -Q;
	}
	const float DX = FMath::Max3(float(-Q.X), 0.f, float(Q.X) - W);
	const float DY = FMath::Max3(float(-Q.Y), 0.f, float(Q.Y) - D);
	const float DZ = FMath::Abs(Local.Z - (S.Origin.Z + 150.f));
	return FMath::Sqrt(DX * DX + DY * DY) + (DZ > 400.f ? DZ : 0.f);
}

ARoomBuilder* UShipWalkComponent::BuildRoom(int32 Index)
{
	UInteriorKitData* K = Kit.LoadSynchronous();
	USceneComponent* B = Body();
	const FShipRoomSpec& S = Rooms[Index];
	URoomTypeData* T = S.Type.LoadSynchronous();
	if (!K || !B || !T)
	{
		return nullptr;
	}
	const FTransform Xf = BodyXf();
	const FTransform Local(FRotator(0.f, S.Yaw, 0.f), S.Origin);
	ARoomBuilder* R = GetWorld()->SpawnActorDeferred<ARoomBuilder>(ARoomBuilder::StaticClass(), Local * Xf, GetOwner());
	if (!R)
	{
		return nullptr;
	}
	R->Kit = K;
	R->RoomType = T;
	R->Theme = S.Theme.LoadSynchronous();
	R->Seed = S.Seed;
	R->OmitWalls = S.OmitWalls;
	R->bMovable = true;
	R->CullDistance = RoomCullDistance;
	UGameplayStatics::FinishSpawningActor(R, Local * Xf);
	R->AttachToComponent(B, FAttachmentTransformRules::KeepWorldTransform);
	// moving geometry inside the closed superstructure: no sun shadows (they would invalidate the shadow cache
	// every frame) and no distance fields (Lumen would rebuild them every frame); the room lights do the lighting
	TArray<UPrimitiveComponent*> Prims;
	R->GetComponents(Prims);
	for (UPrimitiveComponent* Pc : Prims)
	{
		Pc->SetCastShadow(false);
		Pc->bAffectDistanceFieldLighting = false;
		Pc->MarkRenderStateDirty();
	}
	R->SetActorEnableCollision(false);
	return R;
}

void UShipWalkComponent::StreamRooms(bool bAll)
{
	// Only the rooms around the passenger exist (each one moves with the ship every frame, so fewer is faster).
	Built.SetNum(Rooms.Num());
	int32 Budget = bAll ? 1000 : 2;
	for (int32 i = 0; i < Rooms.Num(); ++i)
	{
		const float Dist = DistanceToRoom(i, WalkerLocal);
		if (!Built[i] && Dist < StreamInM * 100.f && Budget > 0)
		{
			Built[i] = BuildRoom(i);
			--Budget;
		}
		else if (Built[i] && Dist > StreamOutM * 100.f)
		{
			Built[i]->Destroy();
			Built[i] = nullptr;
		}
	}
	const int32 Before = RoomsBuilt;
	RoomsBuilt = 0;
	for (ARoomBuilder* R : Built)
	{
		RoomsBuilt += R ? 1 : 0;
	}
	if (RoomsBuilt != Before)
	{
		UE_LOG(LogTemp, Display, TEXT("ShipWalk: %d rooms around the passenger (was %d)"), RoomsBuilt, Before);
	}
}

void UShipWalkComponent::SetupToggleInput()
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	UEnhancedInputComponent* EI = PC ? Cast<UEnhancedInputComponent>(PC->InputComponent) : nullptr;
	UEnhancedInputLocalPlayerSubsystem* Sub = PC ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()) : nullptr;
	if (!EI || !Sub)
	{
		return; // try again on the next timer tick
	}
	ToggleAction = NewObject<UInputAction>(this, TEXT("IA_ToggleWalk"));
	ToggleAction->ValueType = EInputActionValueType::Boolean;
	ToggleAction->bConsumeInput = false;   // V is also the chart's harbour-run/free-voyage key: let it through
	ToggleMapping = NewObject<UInputMappingContext>(this, TEXT("IMC_ToggleWalk"));
	ToggleMapping->MapKey(ToggleAction, EKeys::V);
	Sub->AddMappingContext(ToggleMapping, 200);
	EI->BindAction(ToggleAction, ETriggerEvent::Started, this, &UShipWalkComponent::ToggleWalk);
	GetWorld()->GetTimerManager().ClearTimer(InputTimer);
	bInputReady = true;
}

void UShipWalkComponent::PlaceWalker(AShipWalker* W, const FVector& Local, float Yaw)
{
	const FTransform Xf = BodyXf();
	W->TeleportTo(Xf.TransformPosition(Local), FRotator(0.f, Xf.Rotator().Yaw + Yaw, 0.f), false, true);
	if (AController* C = W->GetController())
	{
		C->SetControlRotation(FRotator(0.f, Xf.Rotator().Yaw + Yaw, 0.f));
	}
	if (const AActor* Ship = GetOwner())
	{
		PrevShipXf = Ship->GetActorTransform();
		bHasPrevShipXf = true;
	}
	bWasFalling = false;
}

void UShipWalkComponent::ToggleWalk()
{
	APawn* Ship = Cast<APawn>(GetOwner());
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	if (!Ship || !PC)
	{
		return;
	}
	UEnhancedInputLocalPlayerSubsystem* Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer());
	if (!bWalking && PC->GetPawn() != Ship)
	{
		return;   // commanding another vessel (the submarine, Phase 20): the cruise ship's passengers stay aboard
	}
	if (!bWalking)
	{
		// not while the chart is open (V belongs to the chart there)
		for (TActorIterator<ARoutePlanner> It(GetWorld()); It; ++It)
		{
			if (It->bOpen)
			{
				return;
			}
		}
		// not while the engine room workshop is open
		if (const FBoolProperty* P = CastField<FBoolProperty>(Ship->GetClass()->FindPropertyByName(TEXT("InWorkshop"))))
		{
			if (P->GetPropertyValue_InContainer(Ship))
			{
				return;
			}
		}
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FTransform Xf = BodyXf();
		FVector Start = SpawnPoint;
		float StartYaw = SpawnYaw;
		{
			// "x,y,yaw" or "x:y:yaw" (-ExecCmds splits its commands at commas, so use ':' there)
			TArray<FString> P;
			CVarWalkStart.GetValueOnGameThread().Replace(TEXT(":"), TEXT(",")).ParseIntoArray(P, TEXT(","));
			if (P.Num() >= 2)
			{
				Start = FVector(FCString::Atof(*P[0]), FCString::Atof(*P[1]), DeckZ + 100.f);
				StartYaw = P.Num() >= 3 ? FCString::Atof(*P[2]) : 0.f;
			}
		}
		Walker = GetWorld()->SpawnActor<AShipWalker>(AShipWalker::StaticClass(), Xf.TransformPosition(Start), FRotator(0.f, Xf.Rotator().Yaw + StartYaw, 0.f), SP);
		if (!Walker)
		{
			return;
		}
		Walker->WalkOwner = this;
		if (UCharacterMovementComponent* Move = Walker->GetCharacterMovement())
		{
			// Strictly order CharacterMovement AFTER the ship, wave motion, and harbour movement each frame
			// so UpdateBasedMovement() always uses the final frame-N deck transform (no 1-frame camera jitter).
			Move->PrimaryComponentTick.AddPrerequisite(Ship, Ship->PrimaryActorTick);
			if (UShipWaveMotionComponent* Wave = Ship->FindComponentByClass<UShipWaveMotionComponent>())
			{
				Move->PrimaryComponentTick.AddPrerequisite(Wave, Wave->PrimaryComponentTick);
			}
			if (UShipHarbourComponent* Harbour = Ship->FindComponentByClass<UShipHarbourComponent>())
			{
				Move->PrimaryComponentTick.AddPrerequisite(Harbour, Harbour->PrimaryComponentTick);
			}
			Walker->PrimaryActorTick.AddPrerequisite(Move, Move->PrimaryComponentTick);
		}
		WalkerLocal = Start;
		ClearRooms();
		StreamRooms(true);
		UpdateRoomCollision(true);
		if (Sub && ShipMapping)
		{
			Sub->RemoveMappingContext(ShipMapping);
		}
		PC->Possess(Walker);
		PlaceWalker(Walker, Start, StartYaw);
		EngageAutopilot();
		bWalking = true;
		ShowHint(true);
	}
	else
	{
		if (Sub && Walker && Walker->Mapping)
		{
			Sub->RemoveMappingContext(Walker->Mapping);
		}
		PC->Possess(Ship);
		if (Sub && ShipMapping && !Sub->HasMappingContext(ShipMapping))
		{
			Sub->AddMappingContext(ShipMapping, 0);
		}
		if (Walker)
		{
			StandUp();
			Walker->Destroy();
			Walker = nullptr;
		}
		ClearRooms();
		bHintSet = false;
		bWalking = false;
		ShowHint(false);
	}
}

void UShipWalkComponent::EngageAutopilot()
{
	// Under way, the ship must keep going safely while nobody is on the bridge: follow the planned route and dock by
	// itself at the end. With a lower assist level only course and speed are held.
	AActor* Ship = GetOwner();
	const FNumericProperty* MP = Ship ? CastField<FNumericProperty>(Ship->GetClass()->FindPropertyByName(TEXT("MissionState"))) : nullptr;
	const int32 Mission = MP ? int32(MP->GetSignedIntPropertyValue(MP->ContainerPtrToValuePtr<void>(Ship))) : 0;
	UShipAutopilotComponent* A = Ship ? Ship->FindComponentByClass<UShipAutopilotComponent>() : nullptr;
	if (!A || Mission != 1)
	{
		return;
	}
	if (!A->bRouteFollow)
	{
		A->ToggleRouteFollow();
	}
	if (A->bRouteFollow)
	{
		if (!A->bAutoDock)
		{
			A->ToggleAutoDock();
		}
		AutoNotice = A->bAutoDock ? TEXT("自動航行に切り替えました（航路追従・自動着岸）。操船に戻ったら 0 で解除できます")
		                          : TEXT("自動航行に切り替えました（航路追従）。港の近くでは操船に戻ってください");
	}
	else
	{
		if (!A->bHeadingHold)
		{
			A->ToggleHeadingHold();
		}
		if (!A->bSpeedHold)
		{
			A->ToggleSpeedHold();
		}
		AutoNotice = A->bHeadingHold ? TEXT("自動航行に切り替えました（針路・速度を保持）。航路は追いません")
		                             : TEXT("アシスト段階が「すべて手動」のため、自動航行にできません（港で P）");
	}
	NoticeTimer = 8.f;
}

void UShipWalkComponent::ShowHint(bool bShow)
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	// the ship's own HUD (speed, orders, mission title) is hidden while walking
	if (AActor* Ship = GetOwner())
	{
		if (const FObjectPropertyBase* P = CastField<FObjectPropertyBase>(Ship->GetClass()->FindPropertyByName(TEXT("HUD"))))
		{
			if (UUserWidget* ShipHud = Cast<UUserWidget>(P->GetObjectPropertyValue_InContainer(Ship)))
			{
				ShipHud->SetVisibility(bShow ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
			}
		}
	}
	if (bShow && !Hint && PC)
	{
		Hint = CreateWidget<UWalkHintWidget>(PC, UWalkHintWidget::StaticClass());
		if (Hint)
		{
			Hint->AddToViewport(50);
		}
	}
	if (Hint)
	{
		Hint->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

int32 UShipWalkComponent::NearestLinkEnd(const FVector& Local, bool& bAtA) const
{
	int32 Best = INDEX_NONE;
	float BestD = LinkReach;
	for (int32 i = 0; i < Links.Num(); ++i)
	{
		const float DA = FVector::Dist(Local, Links[i].A);
		const float DB = FVector::Dist(Local, Links[i].B);
		if (DA < BestD) { BestD = DA; Best = i; bAtA = true; }
		if (DB < BestD) { BestD = DB; Best = i; bAtA = false; }
	}
	return Best;
}

void UShipWalkComponent::UseNearestLink(AShipWalker* W)
{
	if (!W)
	{
		return;
	}
	if (IsSeated())
	{
		StandUp();
		return;
	}
	const FVector WLocal = BodyXf().InverseTransformPosition(W->GetActorLocation());
	if (const int32 S = NearestSeat(WLocal); S != INDEX_NONE)
	{
		SitAt(S);
		return;
	}
	bool bAtA = false;
	const int32 L = NearestLinkEnd(WLocal, bAtA);
	if (L == INDEX_NONE)
	{
		return;
	}
	const FShipWalkLink& K = Links[L];
	if (IsSeated())
	{
		return;
	}
	// the rooms at the far end must stand (with collision) before the passenger arrives: streaming builds only two a tick,
	// and the passenger fell through the unbuilt casino floor to the lifeboat deck below
	WalkerLocal = bAtA ? K.B : K.A;
	StreamRooms(true);
	PlaceWalker(W, WalkerLocal, bAtA ? K.YawB : K.YawA);
	UpdateRoomCollision(true);
}

void UShipWalkComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (bTestToggle)
	{
		bTestToggle = false;
		ToggleWalk();
	}
	if (bTestUse)
	{
		bTestUse = false;
		UseNearestLink(Walker);
	}
	if (!bWalking || !Walker)
	{
		bHasPrevShipXf = false;
		bWasFalling = false;
		return;
	}
	const double T0 = FPlatformTime::Seconds();
	++TickCount;
	if (const AActor* Ship = GetOwner())
	{
		const FTransform CurrShipXf = Ship->GetActorTransform();
		UCharacterMovementComponent* Move = Walker->GetCharacterMovement();
		const bool bFalling = Move && Move->IsFalling();
		if (bHasPrevShipXf)
		{
			const FVector CurLoc = Walker->GetActorLocation();
			const FVector Rel = PrevShipXf.InverseTransformPosition(CurLoc);
			const FVector Carried = CurrShipXf.TransformPosition(Rel);
			FVector Delta = Carried - CurLoc;
			Delta.Z = 0.f;
			const bool bTeleport = Delta.SizeSquared() > FMath::Square(50000.f);
			// Carry the walker on airborne frames (UpdateBasedMovement did not run) AND on large open-sea
			// re-centring teleports (so walking at sea never drops the passenger overboard every 2 km).
			if ((bWasFalling || bTeleport) && !Delta.IsNearlyZero())
			{
				Walker->AddActorWorldOffset(Delta, !bTeleport, nullptr,
					bTeleport ? ETeleportType::TeleportPhysics : ETeleportType::None);
			}
			// Apply pure steering yaw (without wave pitch/roll Euler coupling) every frame
			const float DeltaYaw = FMath::FindDeltaAngleDegrees(PrevShipXf.Rotator().Yaw, CurrShipXf.Rotator().Yaw);
			if (!FMath::IsNearlyZero(DeltaYaw))
			{
				const FRotator YawRot(0.f, DeltaYaw, 0.f);
				if (Move && bWasFalling)
				{
					Move->Velocity = YawRot.RotateVector(Move->Velocity);
				}
				if (AController* C = Walker->GetController())
				{
					C->SetControlRotation(C->GetControlRotation() + YawRot);
				}
			}
		}
		PrevShipXf = CurrShipXf;
		bHasPrevShipXf = true;
		bWasFalling = bFalling;
	}
	WalkerLocal = BodyXf().InverseTransformPosition(Walker->GetActorLocation());
	CollisionTimer -= DeltaTime;
	if (CollisionTimer <= 0.f)
	{
		CollisionTimer = 0.25f;
		StreamRooms(false);
		UpdateRoomCollision(false);
	}
	// never lose the passenger overboard: below the main deck or far outside the hull -> back to the cabin
	if (WalkerLocal.Z < 900.f || FMath::Abs(WalkerLocal.Y) > 2400.f || FMath::Abs(WalkerLocal.X) > 16000.f)
	{
		PlaceWalker(Walker, SpawnPoint, SpawnYaw);
	}
	UpdateSlot(DeltaTime);
	bool bAtA = false;
	const int32 L = NearestLinkEnd(WalkerLocal, bAtA);
	FText Line = L == INDEX_NONE ? FText::GetEmpty() : (bAtA ? Links[L].ToB : Links[L].ToA);
	if (IsSeated())
	{
		Line = FText::GetEmpty();
	}
	else if (NearestSeat(WalkerLocal) >= StudBase)
	{
		Line = FText::FromString(TEXT("E：ポーカーの席に座る（アンティ 10〜200 チップ）"));
	}
	else if (NearestSeat(WalkerLocal) >= BacBase)
	{
		Line = FText::FromString(TEXT("E：バカラの席に座る（1 回 10〜200 チップ）"));
	}
	else if (NearestSeat(WalkerLocal) >= BjBase)
	{
		Line = FText::FromString(TEXT("E：ブラックジャックの席に座る（1 回 10〜200 チップ）"));
	}
	else if (NearestSeat(WalkerLocal) >= StoolBase)
	{
		Line = FText::FromString(TEXT("E：ルーレットに座る（1 回 2,000 チップまで）"));
	}
	else if (NearestSeat(WalkerLocal) != INDEX_NONE)
	{
		Line = FText::FromString(FString::Printf(TEXT("E：スロットに座る（1 回 %d〜%d チップ）"), CasinoMath::BetSteps[0],
			CasinoMath::BetSteps[CasinoMath::NumBetSteps - 1]));
	}
	if (NoticeTimer > 0.f)
	{
		NoticeTimer -= DeltaTime;
		if (Line.IsEmpty())
		{
			Line = FText::FromString(AutoNotice);
		}
	}
	// only touch the widget when the prompt changes (setting text every frame re-lays it out)
	const FString NewPrompt = Line.ToString();
	static const bool bShowFps = FParse::Param(FCommandLine::Get(), TEXT("walkfps"));
	FpsAccum += float(FApp::GetDeltaTime());   // real time (not the fast-forward)
	++FpsFrames;
	bool bFpsDue = false;
	if (FpsAccum >= 1.f)
	{
		WalkFps = FpsFrames / FpsAccum;
		FpsAccum = 0.f;
		FpsFrames = 0;
		bFpsDue = bShowFps;
	}
	static bool bWasSeated = false;
	if (bWasSeated != IsSeated())
	{
		bWasSeated = IsSeated();
		bHintSet = false;
	}
	if (Hint && (NewPrompt != Prompt || !bHintSet || bFpsDue))
	{
		FString Help = IsSeated() ? (AtPoker() ? TEXT("ポーカーの席　V：操船に戻る")
			: (AtBaccarat() ? TEXT("バカラの席　V：操船に戻る")
			: (AtBlackjack() ? TEXT("ブラックジャックの席　V：操船に戻る")
			: (AtRoulette() ? TEXT("ルーレットの席　V：操船に戻る") : TEXT("スロットの席　V：操船に戻る")))))
			: TEXT("徒歩モード　WASD：歩く　Shift：走る　マウス：見回す　スペース：ジャンプ　E：ドア　V：操船に戻る");
		if (bShowFps)
		{
			Help += FString::Printf(TEXT("　｜ %.0f fps"), WalkFps);
		}
		Hint->SetLines(FText::FromString(Help), Line);
		bHintSet = true;
	}
	Prompt = NewPrompt;
	LastTickMs = float((FPlatformTime::Seconds() - T0) * 1000.0);
}

// ---------------------------------------------------------------------------------------------- slot machines (Phase 19b)

void UShipWalkComponent::BuildSlotSeats()
{
	bSeatsBuilt = true;
	SlotSeats.Reset();
	SlotSeatYaw.Reset();
	StoolSeats.Reset();
	StoolSeatYaw.Reset();
	bHasRoulette = false;
	BjSeats.Reset();
	BjSeatYaw.Reset();
	bHasBlackjack = false;
	BacSeats.Reset();
	BacSeatYaw.Reset();
	bHasBaccarat = false;
	StudSeats.Reset();
	StudSeatYaw.Reset();
	bHasStud = false;
	for (const FShipRoomSpec& R : Rooms)
	{
		const URoomTypeData* T = R.Type.LoadSynchronous();
		if (!T || !R.Type.ToString().Contains(TEXT("ShipCasino")))
		{
			continue;
		}
		CasinoRoom = Rooms.IndexOfByPredicate([&R](const FShipRoomSpec& X) { return &X == &R; });
		const FTransform RoomXf(FRotator(0.f, R.Yaw, 0.f), R.Origin);
		for (const FRoomFixedFurniture& F : T->Fixed)
		{
			if (F.Mesh && F.Mesh->GetName() == TEXT("SM_Casino_Roulette") && !bHasRoulette)
			{
				bHasRoulette = true;
				RouletteXf = FTransform(FRotator(0.f, F.Yaw, 0.f), FVector(F.Location.X, F.Location.Y, 0.f)) * RoomXf;
				ACasinoRoulette::StoolSeats(RouletteXf, R.Origin.Z, StoolSeats, StoolSeatYaw);
				continue;
			}
			if (F.Mesh && F.Mesh->GetName() == TEXT("SM_Casino_Blackjack") && !bHasBlackjack)
			{
				bHasBlackjack = true;
				BlackjackXf = FTransform(FRotator(0.f, F.Yaw, 0.f), FVector(F.Location.X, F.Location.Y, 0.f)) * RoomXf;
				ACasinoBlackjack::ChairSeats(BlackjackXf, R.Origin.Z, BjSeats, BjSeatYaw);
				continue;
			}
			if (F.Mesh && F.Mesh->GetName() == TEXT("SM_Casino_Baccarat") && !bHasBaccarat)
			{
				bHasBaccarat = true;
				BaccaratXf = FTransform(FRotator(0.f, F.Yaw, 0.f), FVector(F.Location.X, F.Location.Y, 0.f)) * RoomXf;
				ACasinoBaccarat::ChairSeats(BaccaratXf, R.Origin.Z, BacSeats, BacSeatYaw);
				continue;
			}
			if (F.Mesh && F.Mesh->GetName() == TEXT("SM_Casino_Stud") && !bHasStud)
			{
				bHasStud = true;
				StudXf = FTransform(FRotator(0.f, F.Yaw, 0.f), FVector(F.Location.X, F.Location.Y, 0.f)) * RoomXf;
				ACasinoPoker::ChairSeats(StudXf, R.Origin.Z, StudSeats, StudSeatYaw);
				continue;
			}
			if (!F.Mesh || !F.Mesh->GetName().Contains(TEXT("SlotBank")))
			{
				continue;
			}
			// SM_Casino_SlotBank: three machines at mesh x -80, 0, +80 cm, screens and stools toward mesh +Y
			const FTransform PieceXf = FTransform(FRotator(0.f, F.Yaw, 0.f), FVector(F.Location.X, F.Location.Y, 0.f)) * RoomXf;
			for (const float X : { -80.f, 0.f, 80.f })
			{
				FVector P = PieceXf.TransformPosition(FVector(X, 100.f, 0.f));
				P.Z = R.Origin.Z + 100.f;
				SlotSeats.Add(P);
				SlotSeatYaw.Add(FRotator::NormalizeAxis(F.Yaw + R.Yaw - 90.f));
			}
		}
	}
	UE_LOG(LogTemp, Log, TEXT("Casino: %d slot seats"), SlotSeats.Num());
}

int32 UShipWalkComponent::NearestSeat(const FVector& Local) const
{
	int32 Best = INDEX_NONE;
	float BestD = 70.f;
	for (int32 I = 0; I < SlotSeats.Num(); ++I)
	{
		const float D = FVector::Dist2D(Local, SlotSeats[I]);
		if (D < BestD && FMath::Abs(Local.Z - SlotSeats[I].Z) < 150.f && !SlotTaken.Contains(I))
		{
			BestD = D;
			Best = I;
		}
	}
	for (int32 I = 0; I < StoolSeats.Num(); ++I)
	{
		const float D = FVector::Dist2D(Local, StoolSeats[I]);
		if (D < BestD && FMath::Abs(Local.Z - StoolSeats[I].Z) < 150.f && !StoolTaken.Contains(I) && Roulette.IsValid())
		{
			BestD = D;
			Best = StoolBase + I;
		}
	}
	for (int32 I = 0; I < BjSeats.Num(); ++I)
	{
		const float D = FVector::Dist2D(Local, BjSeats[I]);
		if (D < BestD && FMath::Abs(Local.Z - BjSeats[I].Z) < 150.f && !BjTaken.Contains(I) && Blackjack.IsValid())
		{
			BestD = D;
			Best = BjBase + I;
		}
	}
	for (int32 I = 0; I < BacSeats.Num(); ++I)
	{
		const float D = FVector::Dist2D(Local, BacSeats[I]);
		if (D < BestD && FMath::Abs(Local.Z - BacSeats[I].Z) < 150.f && !BacTaken.Contains(I) && Baccarat.IsValid())
		{
			BestD = D;
			Best = BacBase + I;
		}
	}
	for (int32 I = 0; I < StudSeats.Num(); ++I)
	{
		const float D = FVector::Dist2D(Local, StudSeats[I]);
		if (D < BestD && FMath::Abs(Local.Z - StudSeats[I].Z) < 150.f && !StudTaken.Contains(I) && Poker.IsValid())
		{
			BestD = D;
			Best = StudBase + I;
		}
	}
	return Best;
}

void UShipWalkComponent::SitAt(int32 Index)
{
	APlayerController* PC = UGameplayStatics::GetPlayerController(this, 0);
	UCasinoSubsystem* Casino = UCasinoSubsystem::Get(this);
	if (Index >= StudBase && Walker && PC && Poker.IsValid() && StudSeats.IsValidIndex(Index - StudBase))
	{
		Seat = Index;
		PlaceWalker(Walker, StudSeats[Index - StudBase], StudSeatYaw[Index - StudBase]);
		if (AController* C = Walker->GetController())
		{
			C->SetControlRotation(C->GetControlRotation() + FRotator(-32.f, 0.f, 0.f));   // eyes on the felt
		}
		if (Walker->Camera)
		{
			Walker->Camera->SetRelativeLocation(FVector(25.f, 0.f, 34.f));   // seated on the chair, leaning in
		}
		Poker->Sit(PC, Index - StudBase);
		UE_LOG(LogTemp, Log, TEXT("Casino: sit at poker chair %d"), Index - StudBase);
		return;
	}
	if (Index >= BacBase && Index < StudBase && Walker && PC && Baccarat.IsValid() && BacSeats.IsValidIndex(Index - BacBase))
	{
		Seat = Index;
		PlaceWalker(Walker, BacSeats[Index - BacBase], BacSeatYaw[Index - BacBase]);
		if (AController* C = Walker->GetController())
		{
			C->SetControlRotation(C->GetControlRotation() + FRotator(-28.f, 0.f, 0.f));   // eyes on the felt
		}
		if (Walker->Camera)
		{
			Walker->Camera->SetRelativeLocation(FVector(25.f, 0.f, 34.f));   // seated on the chair, leaning in
		}
		Baccarat->Sit(PC, Index - BacBase);
		UE_LOG(LogTemp, Log, TEXT("Casino: sit at baccarat chair %d"), Index - BacBase);
		return;
	}
	if (Index >= BjBase && Index < BacBase && Walker && PC && Blackjack.IsValid() && BjSeats.IsValidIndex(Index - BjBase))
	{
		Seat = Index;
		PlaceWalker(Walker, BjSeats[Index - BjBase], BjSeatYaw[Index - BjBase]);
		if (AController* C = Walker->GetController())
		{
			C->SetControlRotation(C->GetControlRotation() + FRotator(-30.f, 0.f, 0.f));   // eyes on the felt
		}
		if (Walker->Camera)
		{
			Walker->Camera->SetRelativeLocation(FVector(25.f, 0.f, 30.f));   // seated on the chair, leaning in
		}
		Blackjack->Sit(PC, Index - BjBase);
		UE_LOG(LogTemp, Log, TEXT("Casino: sit at blackjack chair %d"), Index - BjBase);
		return;
	}
	if (Index >= StoolBase && Index < BjBase && Walker && PC && Roulette.IsValid() && StoolSeats.IsValidIndex(Index - StoolBase))
	{
		Seat = Index;
		PlaceWalker(Walker, StoolSeats[Index - StoolBase], StoolSeatYaw[Index - StoolBase]);
		if (AController* C = Walker->GetController())
		{
			C->SetControlRotation(C->GetControlRotation() + FRotator(-24.f, 0.f, 0.f));   // eyes on the layout and the wheel
		}
		if (Walker->Camera)
		{
			Walker->Camera->SetRelativeLocation(FVector(0.f, 0.f, 58.f));   // on a tall stool: eyes ~1.55 m, into the bowl
		}
		Roulette->Sit(PC);
		UE_LOG(LogTemp, Log, TEXT("Casino: sit at roulette stool %d"), Index - StoolBase);
		return;
	}
	if (!Walker || !PC || !Casino || !SlotSeats.IsValidIndex(Index))
	{
		return;
	}
	Seat = Index;
	SpinT = -1.f;
	PlaceWalker(Walker, SlotSeats[Index], SlotSeatYaw[Index]);
	if (AController* C = Walker->GetController())
	{
		C->SetControlRotation(C->GetControlRotation() + FRotator(-4.f, 0.f, 0.f));   // eyes on the reels
	}
	if (Walker->Camera)
	{
		Walker->Camera->SetRelativeLocation(FVector(0.f, 0.f, 30.f));   // seated: eyes ~1.2 m, level with the reel screen
	}
	if (!SlotUi)
	{
		SlotUi = CreateWidget<UCasinoSlotWidget>(PC, UCasinoSlotWidget::StaticClass());
	}
	if (SlotUi && !SlotUi->IsInViewport())
	{
		SlotUi->AddToViewport(60);
	}
	ChipsShown = Casino->GetChips();
	for (int32 R = 0; R < 3; ++R)
	{
		ReelPos[R] = float(FMath::RandRange(0, CasinoMath::StopsPerReel - 1));
		SlotUi->SetReel(R, int32(ReelPos[R]), false);
	}
	SlotUi->SetInfo(CasinoMath::BetSteps[BetIdx], ChipsShown);
	SlotUi->SetResult(FText::FromString(TEXT("スペースで回す")), FLinearColor(0.9f, 0.9f, 0.9f));
	UE_LOG(LogTemp, Log, TEXT("Casino: sit at slot %d, chips %lld"), Index, ChipsShown);
}

void UShipWalkComponent::StandUp()
{
	if (Seat == INDEX_NONE)
	{
		return;
	}
	UE_LOG(LogTemp, Log, TEXT("Casino: stand up from %s %d"),
		AtPoker() ? TEXT("poker chair") : (AtBaccarat() ? TEXT("baccarat chair") : (AtBlackjack() ? TEXT("blackjack chair") : (AtRoulette() ? TEXT("roulette stool") : TEXT("slot")))),
		AtPoker() ? Seat - StudBase : (AtBaccarat() ? Seat - BacBase : (AtBlackjack() ? Seat - BjBase : (AtRoulette() ? Seat - StoolBase : Seat))));
	if (AtRoulette() && Roulette.IsValid())
	{
		Roulette->Stand();
	}
	if (AtBlackjack() && Blackjack.IsValid())
	{
		Blackjack->Stand();
	}
	if (AtBaccarat() && Baccarat.IsValid())
	{
		Baccarat->Stand();
	}
	if (AtPoker() && Poker.IsValid())
	{
		Poker->Stand();
	}
	Seat = INDEX_NONE;
	if (Walker && Walker->Camera)
	{
		Walker->Camera->SetRelativeLocation(FVector(0.f, 0.f, 70.f));
	}
	SpinT = -1.f;   // the spin was already paid when it started (UCasinoSubsystem::SpinSlot)
	if (SlotUi)
	{
		SlotUi->RemoveFromParent();
	}
}

void UShipWalkComponent::SlotSpin()
{
	if (AtRoulette())
	{
		if (Roulette.IsValid()) { Roulette->PlaceChip(); }
		return;
	}
	if (AtBlackjack())
	{
		if (Blackjack.IsValid()) { Blackjack->Space(); }
		return;
	}
	if (AtBaccarat())
	{
		if (Baccarat.IsValid()) { Baccarat->Deal(); }
		return;
	}
	if (AtPoker())
	{
		if (Poker.IsValid()) { Poker->Space(); }
		return;
	}
	UCasinoSubsystem* Casino = UCasinoSubsystem::Get(this);
	if (!IsSeated() || SpinT >= 0.f || !Casino || !SlotUi)
	{
		return;
	}
	const FSlotSpin S = Casino->SpinSlot(CasinoMath::BetSteps[BetIdx]);
	if (!S.bOk)
	{
		SlotUi->SetResult(FText::FromString(TEXT("チップが足りません（出港と寄港地で 500 補充）")), FLinearColor(1.f, 0.45f, 0.35f));
		return;
	}
	SpinT = 0.f;
	SpinBet = S.Bet;
	SpinWin = S.Win;
	for (int32 R = 0; R < 3; ++R)
	{
		SpinStops[R] = S.Stops[R];
	}
	ChipsShown -= S.Bet;
	SlotUi->SetInfo(SpinBet, ChipsShown);
	SlotUi->SetResult(FText::GetEmpty(), FLinearColor::White);
}

void UShipWalkComponent::SlotSide(int32 Dir)
{
	if (AtRoulette() && Roulette.IsValid())
	{
		Roulette->MoveTarget(Dir);
	}
	if (AtBlackjack() && Blackjack.IsValid())
	{
		Blackjack->Side(Dir);
	}
	if (AtBaccarat() && Baccarat.IsValid())
	{
		Baccarat->ChangeSide(Dir);
	}
	if (AtPoker() && Poker.IsValid())
	{
		Poker->Side(Dir);
	}
}

void UShipWalkComponent::SlotClear()
{
	if (AtRoulette() && Roulette.IsValid())
	{
		Roulette->ClearBets();
	}
	if (AtBlackjack() && Blackjack.IsValid())
	{
		Blackjack->Split();
	}
	if (AtPoker() && Poker.IsValid())
	{
		Poker->Fold();
	}
}

void UShipWalkComponent::SlotBet(int32 Dir)
{
	if (AtRoulette())
	{
		if (Roulette.IsValid()) { Roulette->ChangeChip(Dir); }
		return;
	}
	if (AtBlackjack())
	{
		if (Blackjack.IsValid()) { Blackjack->ChangeBet(Dir); }
		return;
	}
	if (AtBaccarat())
	{
		if (Baccarat.IsValid()) { Baccarat->ChangeBet(Dir); }
		return;
	}
	if (AtPoker())
	{
		if (Poker.IsValid()) { Poker->ChangeBet(Dir); }
		return;
	}
	if (!IsSeated() || SpinT >= 0.f || !SlotUi)
	{
		return;
	}
	BetIdx = FMath::Clamp(BetIdx + Dir, 0, CasinoMath::NumBetSteps - 1);
	SlotUi->SetInfo(CasinoMath::BetSteps[BetIdx], ChipsShown);
}

void UShipWalkComponent::UpdateSlot(float Dt)
{
	if (!bSeatsBuilt)
	{
		BuildSlotSeats();
	}
	UpdateCrowd();
	if (!IsSeated() || !Walker)
	{
		return;
	}
	// stay on the stool (the walker still rides the ship; only the input is taken away)
	const FVector Want = BodyXf().TransformPosition(AtPoker() ? StudSeats[Seat - StudBase]
		: (AtBaccarat() ? BacSeats[Seat - BacBase]
		: (AtBlackjack() ? BjSeats[Seat - BjBase]
		: (AtRoulette() ? StoolSeats[Seat - StoolBase] : SlotSeats[Seat]))));
	if (FVector::Dist2D(Walker->GetActorLocation(), Want) > 25.f)
	{
		Walker->SetActorLocation(FVector(Want.X, Want.Y, Walker->GetActorLocation().Z));
	}
	if (SpinT < 0.f || !SlotUi)
	{
		return;
	}
	SpinT += Dt;
	bool bAllStopped = true;
	for (int32 R = 0; R < 3; ++R)
	{
		const float StopAt = 0.9f + 0.45f * R;
		if (SpinT < StopAt)
		{
			ReelPos[R] += Dt * 16.f;
			SlotUi->SetReel(R, int32(ReelPos[R]), true);
			bAllStopped = false;
		}
		else
		{
			ReelPos[R] = float(SpinStops[R]);
			SlotUi->SetReel(R, SpinStops[R], false);
		}
	}
	if (bAllStopped && SpinT >= 2.0f)
	{
		SpinT = -1.f;
		if (UCasinoSubsystem* Casino = UCasinoSubsystem::Get(this))
		{
			ChipsShown = Casino->GetChips();
		}
		SlotUi->SetInfo(CasinoMath::BetSteps[BetIdx], ChipsShown);
		if (SpinWin > 0)
		{
			const int32 Sym = CasinoMath::StripSymbol(SpinStops[0]);
			const bool bTriple = Sym == CasinoMath::StripSymbol(SpinStops[1]) && Sym == CasinoMath::StripSymbol(SpinStops[2]);
			const FString What = bTriple ? FString::Printf(TEXT("%s×3"), *UCasinoSlotWidget::SymbolName(Sym).ToString())
				: FString(TEXT("カモメ×2"));
			SlotUi->SetResult(FText::FromString(FString::Printf(TEXT("当たり！ %s　＋%d チップ"), *What, SpinWin)),
				bTriple ? UCasinoSlotWidget::SymbolColor(Sym) : FLinearColor(1.f, 0.85f, 0.4f));
		}
		else
		{
			SlotUi->SetResult(FText::FromString(TEXT("はずれ")), FLinearColor(0.7f, 0.7f, 0.7f));
		}
	}
}

// ---------------------------------------------------------------------------------------------- the casino's people (Phase 19c)

void UShipWalkComponent::UpdateCrowd()
{
	const bool bRoom = Built.IsValidIndex(CasinoRoom) && IsValid(Built[CasinoRoom]);
	if (bRoom && Crowd.Num() == 0)
	{
		TArray<ACasinoNpc*> Out;
		SlotTaken.Reset();
		StoolTaken.Reset();
		BjTaken.Reset();
		BacTaken.Reset();
		StudTaken.Reset();
		ACasinoNpc::SpawnCrowd(GetWorld(), Body(), Rooms[CasinoRoom], Rooms[CasinoRoom].Type.LoadSynchronous(), 1903, Out, SlotTaken, StoolTaken, BjTaken, BacTaken, StudTaken);
		for (ACasinoNpc* N : Out)
		{
			Crowd.Add(N);
		}
		if (bHasRoulette)
		{
			Roulette = ACasinoRoulette::Spawn(GetWorld(), Body(), RouletteXf, Built[CasinoRoom]);
			for (ACasinoNpc* N : Out)
			{
				if (Roulette.IsValid() && N && N->GetRole() == ECasinoNpcRole::Roulette)
				{
					Roulette->Dealer = N;
				}
			}
		}
		if (bHasBlackjack)
		{
			Blackjack = ACasinoBlackjack::Spawn(GetWorld(), Body(), BlackjackXf);
			// its dealer: the dealer standing nearest the table
			float BestD = 300.f;
			const FVector At = BodyXf().TransformPosition(BlackjackXf.GetLocation());
			for (ACasinoNpc* N : Out)
			{
				if (Blackjack.IsValid() && N && N->GetRole() == ECasinoNpcRole::Dealer && FVector::Dist2D(N->GetActorLocation(), At) < BestD)
				{
					BestD = FVector::Dist2D(N->GetActorLocation(), At);
					Blackjack->Dealer = N;
				}
			}
		}
		if (bHasBaccarat)
		{
			Baccarat = ACasinoBaccarat::Spawn(GetWorld(), Body(), BaccaratXf);
			float BestD = 300.f;
			const FVector At = BodyXf().TransformPosition(BaccaratXf.GetLocation());
			for (ACasinoNpc* N : Out)
			{
				if (Baccarat.IsValid() && N && N->GetRole() == ECasinoNpcRole::Dealer && FVector::Dist2D(N->GetActorLocation(), At) < BestD)
				{
					BestD = FVector::Dist2D(N->GetActorLocation(), At);
					Baccarat->Dealer = N;
				}
			}
		}
		if (bHasStud)
		{
			Poker = ACasinoPoker::Spawn(GetWorld(), Body(), StudXf);
			float BestD = 300.f;
			const FVector At = BodyXf().TransformPosition(StudXf.GetLocation());
			for (ACasinoNpc* N : Out)
			{
				if (!Poker.IsValid() || !N) { continue; }
				const float D = FVector::Dist2D(N->GetActorLocation(), At);
				if (N->GetRole() == ECasinoNpcRole::Dealer && D < BestD)
				{
					BestD = D;
					Poker->Dealer = N;
				}
				else if (N->GetRole() == ECasinoNpcRole::TableGuest && D < 260.f)
				{
					Poker->Guests.Add(N);
				}
			}
		}
	}
	else if (!bRoom && Crowd.Num() > 0)
	{
		DespawnCrowd();
	}
}

void UShipWalkComponent::DespawnCrowd()
{
	if (AtRoulette() || AtBlackjack() || AtBaccarat() || AtPoker())
	{
		StandUp();
	}
	if (Roulette.IsValid())
	{
		Roulette->Destroy();
	}
	Roulette.Reset();
	StoolTaken.Reset();
	if (Blackjack.IsValid())
	{
		Blackjack->Destroy();
	}
	Blackjack.Reset();
	BjTaken.Reset();
	if (Baccarat.IsValid())
	{
		Baccarat->Destroy();
	}
	Baccarat.Reset();
	BacTaken.Reset();
	if (Poker.IsValid())
	{
		Poker->Destroy();
	}
	Poker.Reset();
	StudTaken.Reset();
	for (const TWeakObjectPtr<ACasinoNpc>& N : Crowd)
	{
		if (N.IsValid())
		{
			N->Destroy();
		}
	}
	Crowd.Reset();
	SlotTaken.Reset();
}
