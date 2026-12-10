#include "CasinoNpc.h"
#include "ShipWalkComponent.h"
#include "InteriorTypes.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
	const TCHAR* NpcDir = TEXT("/Game/CruiseShip/Interior/Casino/Npc/");

	template <typename T> T* LoadNpc(const TCHAR* Name)
	{
		return LoadObject<T>(nullptr, *FString::Printf(TEXT("%s%s.%s"), NpcDir, Name, Name));
	}

	UAnimSequence* Anim(const TCHAR* Name)
	{
		// weak: a motion nobody plays can be unloaded, and a strong pointer in a static would then dangle (crash in 0.18.0)
		static TMap<FString, TWeakObjectPtr<UAnimSequence>> Cache;
		const FString Key = FString::Printf(TEXT("A_Npc_%s"), Name);
		if (const TWeakObjectPtr<UAnimSequence>* F = Cache.Find(Key))
		{
			if (UAnimSequence* A = F->Get()) { return A; }
		}
		UAnimSequence* A = LoadNpc<UAnimSequence>(*Key);
		Cache.Add(Key, A);
		return A;
	}

	FLinearColor S(uint8 R, uint8 G, uint8 B) { return FLinearColor::FromSRGBColor(FColor(R, G, B)); }
	template <int N> FLinearColor Pick(FRandomStream& Rng, const FLinearColor (&A)[N]) { return A[Rng.RandRange(0, N - 1)]; }
}

ACasinoNpc::ACasinoNpc()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.1f;
	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body"));
	RootComponent = Body;
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetGenerateOverlapEvents(false);
	// 38 people: animate only what is on screen, and far ones less often
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	Body->bEnableUpdateRateOptimizations = true;
	Body->SetCullDistance(3500.f);
}

UAnimSequence* ACasinoNpc::Idle() const
{
	switch (Role)
	{
	case ECasinoNpcRole::SlotPlayer: return Anim(TEXT("SitStoolPlay"));
	case ECasinoNpcRole::StoolGuest: return Anim(TEXT("SitStool"));
	case ECasinoNpcRole::TableGuest: return Anim(TEXT("SitChair"));
	case ECasinoNpcRole::Dealer:
	case ECasinoNpcRole::Roulette: return Anim(TEXT("DealerIdle"));
	case ECasinoNpcRole::Drinker: return Anim(TEXT("StandDrink"));
	default: return Anim(TEXT("StandIdle"));
	}
}

void ACasinoNpc::Loop(UAnimSequence* A, bool bRandomStart)
{
	if (!A || !Body)
	{
		return;
	}
	Body->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	Body->PlayAnimation(A, true);
	Body->SetPlayRate(1.f);
	if (bRandomStart)
	{
		Body->SetPosition(Rng.FRand() * A->GetPlayLength(), false);
	}
}

void ACasinoNpc::Once(UAnimSequence* A)
{
	if (!A || !Body)
	{
		return;
	}
	Body->PlayAnimation(A, false);
	OnceLeft = A->GetPlayLength();
}

void ACasinoNpc::Setup(USkeletalMesh* Mesh, ECasinoNpcRole InRole, FRandomStream& Seed)
{
	Role = InRole;
	Rng.Initialize(Seed.RandRange(1, 1 << 30));
	Body->SetSkeletalMesh(Mesh);
	SetActorScale3D(FVector(Rng.FRandRange(0.95f, 1.05f)));
	static const FLinearColor Skins[] = { S(236, 196, 166), S(224, 172, 135), S(198, 145, 105), S(160, 110, 75), S(118, 78, 52), S(84, 55, 38) };
	static const FLinearColor Hairs[] = { S(20, 16, 14), S(45, 30, 20), S(80, 55, 35), S(150, 115, 70), S(200, 170, 120), S(150, 150, 150) };
	static const FLinearColor Bright[] = { S(200, 60, 60), S(40, 90, 160), S(230, 200, 90), S(60, 140, 110), S(220, 120, 160), S(240, 240, 235),
		S(110, 60, 140), S(230, 140, 60) };
	static const FLinearColor Suits[] = { S(25, 30, 50), S(45, 45, 50), S(70, 70, 75), S(30, 30, 32), S(60, 45, 35) };
	static const FLinearColor Ties[] = { S(140, 20, 30), S(30, 50, 120), S(170, 140, 50), S(60, 90, 60) };
	static const FLinearColor Pants[] = { S(190, 170, 130), S(235, 235, 228), S(35, 45, 70), S(90, 90, 95) };
	const FString N = Mesh ? Mesh->GetName() : FString();
	const bool bDealer = N.Contains(TEXT("Dealer"));
	const bool bSuit = N.Contains(TEXT("Suit"));
	TMap<FName, FLinearColor> C;
	C.Add(TEXT("Npc_Skin"), Pick(Rng, Skins));
	C.Add(TEXT("Npc_Hair"), Pick(Rng, Hairs));
	C.Add(TEXT("Npc_Eyes"), S(18, 14, 12));
	C.Add(TEXT("Npc_Shoes"), Rng.FRand() < 0.6f ? S(22, 20, 20) : S(70, 45, 30));
	if (bDealer)
	{
		C.Add(TEXT("Npc_Top"), S(235, 235, 230));
		C.Add(TEXT("Npc_Accent"), S(28, 26, 30));
		C.Add(TEXT("Npc_Trim"), S(130, 15, 28));
		C.Add(TEXT("Npc_Bottom"), S(25, 25, 28));
	}
	else if (bSuit)
	{
		const FLinearColor Suit = Pick(Rng, Suits);
		C.Add(TEXT("Npc_Top"), Suit);
		C.Add(TEXT("Npc_Bottom"), Suit);
		C.Add(TEXT("Npc_Accent"), S(240, 240, 236));
		C.Add(TEXT("Npc_Trim"), Pick(Rng, Ties));
	}
	else
	{
		C.Add(TEXT("Npc_Top"), Pick(Rng, Bright));
		C.Add(TEXT("Npc_Bottom"), Pick(Rng, Pants));
		C.Add(TEXT("Npc_Accent"), Pick(Rng, Bright));
		C.Add(TEXT("Npc_Trim"), Pick(Rng, Bright));
	}
	static TWeakObjectPtr<UMaterialInterface> BaseRef;
	UMaterialInterface* Base = BaseRef.Get();
	if (!Base)
	{
		Base = LoadNpc<UMaterialInterface>(TEXT("M_NpcColor"));
		BaseRef = Base;
	}
	const TArray<FName> Slots = Body->GetMaterialSlotNames();
	for (int32 I = 0; I < Slots.Num(); ++I)
	{
		if (UMaterialInstanceDynamic* M = Body->CreateDynamicMaterialInstance(I, Base))
		{
			const FLinearColor* Col = C.Find(Slots[I]);
			M->SetVectorParameterValue(TEXT("Color"), Col ? *Col : FLinearColor::Gray);
			M->SetScalarParameterValue(TEXT("Roughness"), Slots[I] == TEXT("Npc_Hair") ? 0.5f : (Slots[I] == TEXT("Npc_Shoes") ? 0.35f : 0.75f));
		}
	}
	Loop(Idle(), true);
	NextAct = Rng.FRandRange(3.f, 15.f);
	if (Role != ECasinoNpcRole::Walker)
	{
		SetActorTickInterval(0.25f);
	}
}

void ACasinoNpc::Gesture(const TCHAR* Name)
{
	Once(Anim(Name));
	NextAct = Rng.FRandRange(6.f, 16.f);
}

void ACasinoNpc::PlaceLocal(const FVector& Local, float InYaw)
{
	if (USceneComponent* B = Ship.Get())
	{
		const FTransform X(B->GetComponentQuat(), B->GetComponentLocation());
		SetActorLocationAndRotation(X.TransformPosition(Local), (X.GetRotation() * FRotator(0.f, InYaw, 0.f).Quaternion()));
	}
}

void ACasinoNpc::Tick(float Dt)
{
	Super::Tick(Dt);
	if (OnceLeft >= 0.f)
	{
		OnceLeft -= Dt;
		if (OnceLeft < 0.f)
		{
			Loop(Idle(), false);
		}
	}
	if (Role == ECasinoNpcRole::Walker)
	{
		if (Pause > 0.f)
		{
			Pause -= Dt;
			if (Pause <= 0.f)
			{
				Goal = FVector(Rng.FRandRange(Aisle.Min.X, Aisle.Max.X), Rng.FRandRange(Aisle.Min.Y, Aisle.Max.Y), Pos.Z);
				Loop(Anim(TEXT("Walk")), false);
				Body->SetPlayRate(1.f);
			}
			return;
		}
		const FVector D = Goal - Pos;
		const float Speed = 120.f;   // the walk cycle covers ~1.27 m a second
		if (D.Size2D() < Speed * Dt)
		{
			Pos = Goal;
			Pause = Rng.FRandRange(2.f, 7.f);
			Loop(Anim(TEXT("StandIdle")), true);
		}
		else
		{
			Pos += D.GetSafeNormal2D() * Speed * Dt;
			const float Want = D.Rotation().Yaw;
			Yaw = FMath::FixedTurn(Yaw, Want, 240.f * Dt);
		}
		PlaceLocal(Pos, Yaw);
		return;
	}
	NextAct -= Dt;
	if (NextAct > 0.f || OnceLeft >= 0.f)
	{
		return;
	}
	NextAct = Rng.FRandRange(6.f, 16.f);
	const float R = Rng.FRand();
	switch (Role)
	{
	case ECasinoNpcRole::TableGuest:
		if (R < 0.3f) { Once(Anim(TEXT("SitChairCheer"))); }
		else if (R < 0.6f) { Once(Anim(TEXT("SitChairSad"))); }
		break;
	case ECasinoNpcRole::Dealer:
		if (R < 0.75f) { Once(Anim(TEXT("DealerDeal"))); } else { Once(Anim(TEXT("Bow"))); }
		break;
	case ECasinoNpcRole::Roulette:
		break;   // spins with the wheel (ACasinoRoulette)
	default:
		break;
	}
}

// ---------------------------------------------------------------------------------------------- the crowd

void ACasinoNpc::SpawnCrowd(UWorld* World, USceneComponent* ShipBody, const FShipRoomSpec& R, const URoomTypeData* Type, int32 Seed,
	TArray<ACasinoNpc*>& Out, TSet<int32>& SlotTaken, TSet<int32>& StoolTaken, TSet<int32>& BjTaken, TSet<int32>& BacTaken, TSet<int32>& StudTaken)
{
	if (!World || !ShipBody || !Type)
	{
		return;
	}
	static const TCHAR* GuestMeshes[] = { TEXT("SK_Npc_SuitM"), TEXT("SK_Npc_ResortM"), TEXT("SK_Npc_DressF"), TEXT("SK_Npc_ResortF") };
	USkeletalMesh* Guests[4];
	for (int32 I = 0; I < 4; ++I)
	{
		Guests[I] = LoadNpc<USkeletalMesh>(GuestMeshes[I]);
	}
	USkeletalMesh* Dealers[2] = { LoadNpc<USkeletalMesh>(TEXT("SK_Npc_DealerM")), LoadNpc<USkeletalMesh>(TEXT("SK_Npc_DealerF")) };
	if (!Guests[0] || !Dealers[0])
	{
		UE_LOG(LogTemp, Warning, TEXT("Casino: NPC meshes missing (%s)"), NpcDir);
		return;
	}
	FRandomStream Rng(Seed);
	const FTransform ShipX(ShipBody->GetComponentQuat(), ShipBody->GetComponentLocation());
	const FTransform RoomXf(FRotator(0.f, R.Yaw, 0.f), R.Origin);
	auto Spawn = [&](USkeletalMesh* Mesh, ECasinoNpcRole Role, const FVector& Local, float LocalYaw)
	{
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACasinoNpc* N = World->SpawnActor<ACasinoNpc>(ACasinoNpc::StaticClass(), ShipX.TransformPosition(Local),
			(ShipX.GetRotation() * FRotator(0.f, LocalYaw, 0.f).Quaternion()).Rotator(), SP);
		if (!N)
		{
			return (ACasinoNpc*)nullptr;
		}
		N->Ship = ShipBody;
		N->Pos = Local;
		N->Yaw = LocalYaw;
		N->AttachToComponent(ShipBody, FAttachmentTransformRules::KeepWorldTransform);
		N->Setup(Mesh, Role, Rng);
		Out.Add(N);
		return N;
	};
	auto Guest = [&]() { return Guests[Rng.RandRange(0, 3)]; };
	const float Floor = R.Origin.Z;
	int32 SlotIndex = 0;
	TArray<FVector> Seats;
	TArray<float> Faces;
	for (const FRoomFixedFurniture& F : Type->Fixed)
	{
		if (!F.Mesh)
		{
			continue;
		}
		const FString Name = F.Mesh->GetName();
		const FTransform PX = FTransform(FRotator(0.f, F.Yaw, 0.f), FVector(F.Location.X, F.Location.Y, 0.f)) * RoomXf;
		const float PieceYaw = F.Yaw + R.Yaw;
		auto At = [&](float X, float Y) { FVector P = PX.TransformPosition(FVector(X, Y, 0.f)); P.Z = Floor; return P; };
		auto FaceTo = [&](float X, float Y, float TX, float TY) { return PieceYaw + FMath::RadiansToDegrees(FMath::Atan2(TY - Y, TX - X)); };
		Seats.Reset();
		Faces.Reset();
		if (Name.Contains(TEXT("SlotBank")))
		{
			// 3 machines: stools at mesh (x, +45), the player faces the machine (-Y); about one machine in four is taken
			for (const float X : { -80.f, 0.f, 80.f })
			{
				if (Rng.FRand() < 0.27f)
				{
					SlotTaken.Add(SlotIndex);
					Spawn(Guest(), ECasinoNpcRole::SlotPlayer, At(X, 45.f), PieceYaw - 90.f);
				}
				++SlotIndex;
			}
			continue;
		}
		if (Name.Contains(TEXT("RouletteRotor")) || Name.Contains(TEXT("Cage")))
		{
			continue;
		}
		ECasinoNpcRole SeatRole = ECasinoNpcRole::TableGuest;
		if (Name.Contains(TEXT("Roulette")))
		{
			for (int32 I = 0; I < 5; ++I)
			{
				Seats.Add(FVector(-125.f + 60.f * I, 95.f, 0.f));
				Faces.Add(PieceYaw - 90.f);
			}
			SeatRole = ECasinoNpcRole::StoolGuest;
			Spawn(Dealers[Rng.RandRange(0, 1)], ECasinoNpcRole::Roulette, At(40.f, -100.f), PieceYaw + 90.f);
			// two people watching behind the stools
			for (int32 I = 0; I < 2; ++I)
			{
				Spawn(Guest(), ECasinoNpcRole::Watcher, At(-90.f + 130.f * I + Rng.FRandRange(-20.f, 20.f), 215.f), PieceYaw - 90.f + Rng.FRandRange(-20.f, 20.f));
			}
		}
		else if (Name.Contains(TEXT("Blackjack")) || Name.Contains(TEXT("Stud")))
		{
			for (int32 K = 0; K < 5; ++K)
			{
				const float A = PI + PI * (K + 0.5f) / 5.f;
				const float X = 145.f * FMath::Cos(A), Y = -(122.f * FMath::Sin(A) + 40.f);
				Seats.Add(FVector(X, Y, 0.f));
				Faces.Add(FaceTo(X, Y, 0.f, -40.f));
			}
			Spawn(Dealers[Rng.RandRange(0, 1)], ECasinoNpcRole::Dealer, At(0.f, -90.f), PieceYaw + 90.f);
		}
		else if (Name.Contains(TEXT("Baccarat")))
		{
			for (int32 K = 0; K < 6; ++K)
			{
				const float A = PI + PI * (K + 0.5f) / 6.f;
				const float X = 185.f * FMath::Cos(A), Y = -105.f * FMath::Sin(A);
				Seats.Add(FVector(X, Y, 0.f));
				Faces.Add(FaceTo(X, Y, 0.f, 0.f));
			}
			Spawn(Dealers[Rng.RandRange(0, 1)], ECasinoNpcRole::Dealer, At(0.f, -105.f), PieceYaw + 90.f);
		}
		else if (Name.Contains(TEXT("Bar")))
		{
			// people at the bar counter (front = mesh +Y)
			const FBox B = F.Mesh->GetBoundingBox();
			for (int32 I = 0; I < 4; ++I)
			{
				const float X = FMath::Lerp(B.Min.X + 60.f, B.Max.X - 60.f, (I + Rng.FRandRange(-0.2f, 0.2f)) / 3.f);
				Spawn(Guest(), I == 2 ? ECasinoNpcRole::Watcher : ECasinoNpcRole::Drinker, At(X, B.Max.Y + 40.f), PieceYaw - 90.f + Rng.FRandRange(-25.f, 25.f));
			}
			continue;
		}
		else
		{
			continue;
		}
		// two or three guests a table, always one seat left for the player
		const int32 Want = FMath::Min(Rng.RandRange(2, 3), Seats.Num() - 1);
		TArray<int32> Order;
		for (int32 I = 0; I < Seats.Num(); ++I) { Order.Add(I); }
		for (int32 I = Order.Num() - 1; I > 0; --I) { Order.Swap(I, Rng.RandRange(0, I)); }
		for (int32 I = 0; I < Want; ++I)
		{
			const int32 K = Order[I];
			if (SeatRole == ECasinoNpcRole::StoolGuest)
			{
				StoolTaken.Add(K);
			}
			else if (Name.Contains(TEXT("Blackjack")))
			{
				BjTaken.Add(K);
			}
			else if (Name.Contains(TEXT("Baccarat")))
			{
				BacTaken.Add(K);
			}
			else if (Name.Contains(TEXT("Stud")))
			{
				StudTaken.Add(K);
			}
			Spawn(Guest(), SeatRole, At(Seats[K].X, Seats[K].Y), Faces[K]);
		}
	}
	// people walking the main aisle between the tables (room y 12.5 .. 15.5 m, x 7 .. 22.5 m)
	for (int32 I = 0; I < 5; ++I)
	{
		const FVector P0 = RoomXf.TransformPosition(FVector(Rng.FRandRange(700.f, 2250.f), Rng.FRandRange(1250.f, 1550.f), 0.f));
		ACasinoNpc* W = Spawn(Guest(), ECasinoNpcRole::Walker, FVector(P0.X, P0.Y, Floor), Rng.FRandRange(-180.f, 180.f));
		if (W)
		{
			const FVector A = RoomXf.TransformPosition(FVector(700.f, 1250.f, 0.f));
			const FVector B = RoomXf.TransformPosition(FVector(2250.f, 1550.f, 0.f));
			W->Aisle = FBox2D(FVector2D(FMath::Min(A.X, B.X), FMath::Min(A.Y, B.Y)), FVector2D(FMath::Max(A.X, B.X), FMath::Max(A.Y, B.Y)));
			W->Pause = W->Rng.FRandRange(0.5f, 4.f);
			W->PrimaryActorTick.TickInterval = 0.f;   // walking: every frame (smooth)
		}
	}
	UE_LOG(LogTemp, Log, TEXT("Casino: %d people, %d slot machines taken"), Out.Num(), SlotTaken.Num());
}
