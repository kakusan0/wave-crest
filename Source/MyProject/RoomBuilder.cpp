#include "RoomBuilder.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"

namespace
{
	constexpr float Cell = 100.f;     // module grid (cm)
	constexpr float OccCell = 25.f;   // furniture occupancy grid (cm)
	constexpr float Storey = 300.f;
	constexpr float HangZ = 175.f;

	FVector2D Rot(const FVector2D& V, float YawDeg)
	{
		float S, C;
		FMath::SinCos(&S, &C, FMath::DegreesToRadians(YawDeg));
		return FVector2D(V.X * C - V.Y * S, V.X * S + V.Y * C);
	}

	FTransform Xf(const FVector2D& P, float Z, float Yaw)
	{
		return FTransform(FRotator(0.f, Yaw, 0.f), FVector(P.X, P.Y, Z));
	}
}

ARoomBuilder::ARoomBuilder()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Static);
}

void ARoomBuilder::BeginPlay()
{
	Super::BeginPlay();
	SetActorTickEnabled(bMeasureFps);
}

void ARoomBuilder::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	FpsTime += FApp::GetDeltaTime();
	++FpsFrames;
	if (FpsTime >= 2.0)
	{
		MeasuredFps = float(FpsFrames / FpsTime);
		FpsTime = 0.0;
		FpsFrames = 0;
	}
}

void ARoomBuilder::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Build();
}

void ARoomBuilder::Rebuild()
{
	Build();
}

void ARoomBuilder::NextSeed()
{
	++Seed;
	Build();
}

FText ARoomBuilder::Describe() const
{
	return FText::Format(NSLOCTEXT("Interior", "Describe", "{0} / {1} / 配置 {2}{3}"),
		RoomType ? RoomType->DisplayName : FText::FromString(TEXT("-")),
		Theme ? Theme->DisplayName : FText::FromString(TEXT("-")),
		FText::AsNumber(Seed),
		bLockFurniture ? NSLOCTEXT("Interior", "Locked", "（固定）") : FText::GetEmpty());
}

// ------------------------------------------------------------------ instancing
UHierarchicalInstancedStaticMeshComponent* ARoomBuilder::Hism(UStaticMesh* Mesh, int32 Accent)
{
	const FString Key = FString::Printf(TEXT("%s_%d"), *Mesh->GetName(), Accent);
	if (TObjectPtr<UHierarchicalInstancedStaticMeshComponent>* Found = HismMap.Find(Key))
	{
		return *Found;
	}
	UHierarchicalInstancedStaticMeshComponent* H = NewObject<UHierarchicalInstancedStaticMeshComponent>(this, NAME_None, RF_Transactional);
	H->CreationMethod = EComponentCreationMethod::UserConstructionScript;
	H->SetMobility(bMovable ? EComponentMobility::Movable : EComponentMobility::Static);
	H->SetStaticMesh(Mesh);
	H->SetupAttachment(RootComponent);
	H->SetCullDistances(FMath::RoundToInt(CullDistance * 0.85f), FMath::RoundToInt(CullDistance));
	const TArray<FStaticMaterial>& Mats = Mesh->GetStaticMaterials();
	for (int32 i = 0; i < Mats.Num(); ++i)
	{
		const FName Slot = Mats[i].MaterialSlotName;
		UMaterialInterface* M = nullptr;
		if (Theme)
		{
			if (Accent >= 0 && Slot == FName(TEXT("Int_Accent")) && Theme->AccentMaterials.IsValidIndex(Accent))
			{
				M = Theme->AccentMaterials[Accent];
			}
			else if (const TObjectPtr<UMaterialInterface>* Found = Theme->SlotMaterials.Find(Slot))
			{
				M = *Found;
			}
		}
		if (M)
		{
			H->SetMaterial(i, M);
		}
	}
	H->RegisterComponent();
	HismMap.Add(Key, H);
	return H;
}

void ARoomBuilder::Add(UStaticMesh* Mesh, const FTransform& T, int32 Accent)
{
	if (!Mesh)
	{
		return;
	}
	Hism(Mesh, Accent)->AddInstance(T, false);
	++InstanceCount;
}

void ARoomBuilder::PlaceModule(UStaticMesh* Mesh, float X, float Y, float Z, float Yaw)
{
	// tiles occupy local [0,100]^2; rotate about the cell so the tile stays on its cell
	const int32 Q = (FMath::RoundToInt(Yaw / 90.f) % 4 + 4) % 4;
	static const FVector2D Offs[4] = { {0, 0}, {Cell, 0}, {Cell, Cell}, {0, Cell} };
	Add(Mesh, Xf(FVector2D(X, Y) + Offs[Q], Z, 90.f * Q));
}

int32 ARoomBuilder::SideLen(int32 Side) const
{
	return (Side % 2 == 0) ? W : D;
}

FVector2D ARoomBuilder::SidePoint(int32 Side, float T) const
{
	switch (Side)
	{
	case 0: return FVector2D(T, 0.f);
	case 1: return FVector2D(W * Cell, T);
	case 2: return FVector2D(W * Cell - T, D * Cell);
	default: return FVector2D(0.f, D * Cell - T);
	}
}

FVector2D ARoomBuilder::Inward(int32 Side) const
{
	static const FVector2D In[4] = { {0, 1}, {-1, 0}, {0, -1}, {1, 0} };
	return In[Side & 3];
}

// ------------------------------------------------------------------ build
void ARoomBuilder::Build()
{
	TArray<UActorComponent*> Old;
	GetComponents(Old);
	for (UActorComponent* C : Old)
	{
		if (C && C != RootComponent && C->CreationMethod == EComponentCreationMethod::UserConstructionScript)
		{
			C->DestroyComponent();
		}
	}
	HismMap.Reset();
	RootComponent->SetMobility(bMovable ? EComponentMobility::Movable : EComponentMobility::Static);
	InstanceCount = 0;
	SkippedFurniture = 0;
	ComponentCount = 0;
	if (!Kit || !RoomType)
	{
		return;
	}
	W = RoomType->WidthM;
	D = RoomType->DepthM;
	Floors = FMath::Max(1, RoomType->Floors);
	CeilZ = Storey * Floors;

	BuildShell();
	if (bLockFurniture && Layout.Num() > 0)
	{
		for (const FPlacedFurniture& P : Layout)
		{
			if (bShowCeiling || !P.Mesh || P.Xform.GetLocation().Z < CeilZ * 0.5f)
			{
				Add(P.Mesh, P.Xform, P.Accent);
			}
		}
	}
	else
	{
		Layout.Reset();
		GenerateFurniture();
	}
	if (bLights)
	{
		AddLights();
	}
	TArray<UActorComponent*> Now;
	GetComponents(Now);
	ComponentCount = Now.Num() - 1;
}

void ARoomBuilder::BuildShell()
{
	FRandomStream Rng(Seed * 7919 + 13);
	GX = W * 4;
	GY = D * 4;
	Occ.Init(0, GX * GY);
	CenterSpots.Reset();
	CenterYaw.Reset();
	StairBox = FBox2D(ForceInit);
	const int32 G = (Floors > 1) ? FMath::Clamp(RoomType->GalleryM, 0, FMath::Min(W, D) / 2 - 2) : 0;

	// ---- floor (optional medallion in the middle)
	const bool bMedal = Theme && Theme->bFloorMedallion && Kit->FloorMedallion && W >= 4 && D >= 4;
	const int32 MX = W / 2 - 1, MY = D / 2 - 1;
	for (int32 X = 0; X < W; ++X)
	{
		for (int32 Y = 0; Y < D; ++Y)
		{
			if (bMedal && (X == MX || X == MX + 1) && (Y == MY || Y == MY + 1))
			{
				continue;
			}
			PlaceModule(Kit->Floor, X * Cell, Y * Cell, 0.f, 0.f);
		}
	}
	if (bMedal)
	{
		Add(Kit->FloorMedallion, Xf(FVector2D(MX * Cell, MY * Cell), 0.f, 0.f));
	}

	// ---- gallery ring and staircase for multi-storey rooms
	int32 StairX = -1;
	if (G > 0)
	{
		StairX = W / 2 - 1;
		const float YEnd = (D - G) * Cell, YStart = YEnd - 500.f;
		for (int32 K = 0; K < 2; ++K)
		{
			Add(Kit->Stair, Xf(FVector2D((StairX + K) * Cell, YStart), 0.f, 0.f));
		}
		StairBox = FBox2D(FVector2D(StairX * Cell - 10.f, YStart - 120.f), FVector2D((StairX + 2) * Cell + 10.f, YEnd));
		for (int32 F = 1; F < Floors; ++F)
		{
			const float Z = Storey * F;
			for (int32 X = 0; X < W; ++X)
			{
				for (int32 Y = 0; Y < D; ++Y)
				{
					if (X < G || Y < G || X >= W - G || Y >= D - G)
					{
						PlaceModule(Kit->Floor, X * Cell, Y * Cell, Z, 0.f);
						PlaceModule(Kit->Ceiling, X * Cell, Y * Cell, Z - 10.f, 0.f);
					}
				}
			}
			for (int32 X = G; X < W - G; ++X)
			{
				Add(Kit->Railing, Xf(FVector2D(X * Cell, G * Cell), Z, 0.f));
				if (F > 1 || (X != StairX && X != StairX + 1))
				{
					Add(Kit->Railing, Xf(FVector2D((X + 1) * Cell, (D - G) * Cell), Z, 180.f));
				}
			}
			for (int32 Y = G; Y < D - G; ++Y)
			{
				Add(Kit->Railing, Xf(FVector2D(G * Cell, (Y + 1) * Cell), Z, 270.f));
				Add(Kit->Railing, Xf(FVector2D((W - G) * Cell, Y * Cell), Z, 90.f));
			}
		}
	}

	// ---- walls
	Sides.SetNum(4);
	for (int32 S = 0; S < 4; ++S)
	{
		const int32 L = SideLen(S);
		FWallSide& Side = Sides[S];
		Side.Kind.Init(Plain, L);
		Side.Tall.Init(false, L);
		Side.Hung.Init(false, L);
		Side.bDecor = Theme && Theme->DecorWall && Rng.FRand() < Theme->DecorWallChance;
		if (Side.bDecor)
		{
			for (uint8& K : Side.Kind) K = Decor;
		}
		if (S == RoomType->WindowWall)
		{
			for (int32 I = 0; I < L; ++I)
			{
				if (RoomType->bBalcony)
				{
					if (L < 4 || (I > 0 && I < L - 1)) Side.Kind[I] = Glass;
				}
				else if (RoomType->WindowEvery > 0 && I > 0 && I < L - 1 && (I % RoomType->WindowEvery) == RoomType->WindowEvery / 2)
				{
					Side.Kind[I] = Window;
				}
			}
		}
		if (S == RoomType->DoorWall && L >= 3)
		{
			const int32 Mid = (L - 2) / 2;
			const int32 P = FMath::Clamp(Mid + (L > 6 ? Rng.RandRange(-1, 1) : 0), 0, L - 2);
			Side.Kind[P] = DoorL;
			Side.Kind[P + 1] = DoorR;
			// keep the doorway and the way in clear
			const FVector2D Pd = SidePoint(S, (P + 1) * Cell);
			const FVector2D In = Inward(S);
			const FVector2D Al = Rot(In, -90.f);
			auto Rect = [&](float HalfW, float Depth)
			{
				FBox2D B(ForceInit);
				B += Pd + Al * HalfW;
				B += Pd - Al * HalfW;
				B += Pd + Al * HalfW + In * Depth;
				B += Pd - Al * HalfW + In * Depth;
				return B;
			};
			Mark(Rect(75.f, 150.f));
			const FBox2D Aisle = Rect(RoomType->AisleCm * 0.5f, (S % 2 == 0 ? D : W) * Cell * 0.5f);
			const int32 X0 = FMath::Max(0, FMath::FloorToInt(Aisle.Min.X / OccCell)), X1 = FMath::Min(GX - 1, FMath::CeilToInt(Aisle.Max.X / OccCell) - 1);
			const int32 Y0 = FMath::Max(0, FMath::FloorToInt(Aisle.Min.Y / OccCell)), Y1 = FMath::Min(GY - 1, FMath::CeilToInt(Aisle.Max.Y / OccCell) - 1);
			for (int32 X = X0; X <= X1; ++X)
				for (int32 Y = Y0; Y <= Y1; ++Y)
					if (Occ[Y * GX + X] == 0) Occ[Y * GX + X] = 2;
		}
	}
	UStaticMesh* DoorMesh = (Theme && Theme->DoorMesh) ? Theme->DoorMesh.Get() : Kit->Door.Get();
	for (int32 F = 0; F < Floors; ++F)
	{
		const float Z = Storey * F;
		for (int32 S = 0; S < 4; ++S)
		{
			if (SkipSide(S))
			{
				continue;
			}
			const FWallSide& Side = Sides[S];
			for (int32 I = 0; I < Side.Kind.Num(); ++I)
			{
				uint8 K = Side.Kind[I];
				if (F > 0 && (K == DoorL || K == DoorR || K == Glass))
				{
					K = (K == Glass) ? Window : (Side.bDecor ? Decor : Plain);
				}
				UStaticMesh* M = nullptr;
				switch (K)
				{
				case Plain: M = Kit->Wall; break;
				case Decor: M = (Theme && Theme->DecorWall) ? Theme->DecorWall.Get() : Kit->Wall.Get(); break;
				case Window: M = Kit->WallWindow; break;
				case Glass: M = Kit->WallGlass; break;
				case DoorL: M = DoorMesh; break;
				default: break;
				}
				if (M)
				{
					Add(M, Xf(SidePoint(S, I * Cell), Z, SideYaw(S)));
				}
			}
		}
		for (int32 C = 0; C < 4; ++C)
		{
			if ((bCutaway && C != 2) || (OmitWalls & ((1 << C) | (1 << ((C + 3) % 4)))) != 0)
			{
				continue;
			}
			Add(Kit->Corner, Xf(SidePoint(C, 0.f), Z, SideYaw(C)));
		}
	}

	// ---- ceiling
	if (bShowCeiling)
	{
		const bool bCove = Theme && Theme->bCoveCeiling && Kit->CeilingCove;
		for (int32 X = 0; X < W; ++X)
		{
			for (int32 Y = 0; Y < D; ++Y)
			{
				int32 Q = -1;
				if (bCove)
				{
					Q = (Y == 0) ? 0 : (X == W - 1) ? 1 : (Y == D - 1) ? 2 : (X == 0) ? 3 : -1;
				}
				PlaceModule(Q >= 0 ? Kit->CeilingCove.Get() : Kit->Ceiling.Get(), X * Cell, Y * Cell, CeilZ, Q >= 0 ? 90.f * Q : 0.f);
			}
		}
	}

	// ---- pillars (on the gallery edge in multi-storey rooms, otherwise a grid)
	const int32 PS = RoomType->PillarSpacingM;
	UStaticMesh* PillarMesh = (Theme && Theme->PillarMesh) ? Theme->PillarMesh.Get() : Kit->Pillar.Get();
	if (PS > 0 && PillarMesh)
	{
		TArray<FVector2D> Spots;
		if (G > 0)
		{
			for (int32 X = G; X <= W - G; X += PS) { Spots.Add({float(X), float(G)}); Spots.Add({float(X), float(D - G)}); }
			for (int32 Y = G + PS; Y < D - G; Y += PS) { Spots.Add({float(G), float(Y)}); Spots.Add({float(W - G), float(Y)}); }
		}
		else
		{
			for (int32 X = PS; X < W; X += PS)
				for (int32 Y = PS; Y < D; Y += PS)
					Spots.Add({float(X), float(Y)});
		}
		for (const FVector2D& P : Spots)
		{
			const FVector2D C = P * Cell;
			if (StairBox.bIsValid && StairBox.ExpandBy(40.f).IsInside(C))
			{
				continue;
			}
			const int32 NF = (G > 0) ? 1 : Floors;
			for (int32 F = 0; F < NF; ++F)
			{
				Add(PillarMesh, Xf(C - FVector2D(20.f, 20.f), Storey * F, 0.f));
			}
			Mark(FBox2D(C - FVector2D(35.f, 35.f), C + FVector2D(35.f, 35.f)));
		}
	}
	if (StairBox.bIsValid)
	{
		Mark(StairBox);
	}

	// ---- balcony
	if (RoomType->bBalcony && RoomType->WindowWall >= 0 && Kit->BalconyDeck)
	{
		const int32 S = RoomType->WindowWall & 3;
		const int32 L = SideLen(S);
		const int32 BD = FMath::Max(1, RoomType->BalconyDepthM);
		const FVector2D In = Inward(S);
		const float Yaw = SideYaw(S);
		for (int32 I = 0; I < L; ++I)
		{
			for (int32 J = 0; J < BD; ++J)
			{
				Add(Kit->BalconyDeck, Xf(SidePoint(S, I * Cell) - In * (10.f + (J + 1) * Cell), 0.f, Yaw));
			}
			Add(Kit->Railing, Xf(SidePoint(S, I * Cell) - In * (10.f + BD * Cell), 0.f, Yaw));
		}
		for (int32 J = 0; J < BD; ++J)
		{
			Add(Kit->Railing, Xf(SidePoint(S, 0.f) - In * (10.f + J * Cell), 0.f, Yaw + 270.f));
			Add(Kit->Railing, Xf(SidePoint(S, L * Cell) - In * (10.f + J * Cell), 0.f, Yaw + 270.f));
		}
		if (UStaticMesh* BF = Kit->BalconyFurniture)
		{
			const FBox B = BF->GetBoundingBox();
			const FVector2D Spot = SidePoint(S, L * Cell * 0.5f) - In * (10.f + BD * Cell * 0.5f);
			Add(BF, Xf(Spot - Rot(FVector2D(B.GetCenter()), Yaw), 0.f, Yaw));
		}
	}
}

// ------------------------------------------------------------------ occupancy
bool ARoomBuilder::Free(const FBox2D& B, bool bAisle) const
{
	const int32 X0 = FMath::FloorToInt(B.Min.X / OccCell), X1 = FMath::CeilToInt(B.Max.X / OccCell) - 1;
	const int32 Y0 = FMath::FloorToInt(B.Min.Y / OccCell), Y1 = FMath::CeilToInt(B.Max.Y / OccCell) - 1;
	for (int32 X = FMath::Max(0, X0); X <= FMath::Min(GX - 1, X1); ++X)
	{
		for (int32 Y = FMath::Max(0, Y0); Y <= FMath::Min(GY - 1, Y1); ++Y)
		{
			const uint8 O = Occ[Y * GX + X];
			if (O == 1 || (bAisle && O == 2))
			{
				return false;
			}
		}
	}
	return true;
}

void ARoomBuilder::Mark(const FBox2D& B)
{
	const int32 X0 = FMath::FloorToInt((B.Min.X + 1.f) / OccCell), X1 = FMath::CeilToInt((B.Max.X - 1.f) / OccCell) - 1;
	const int32 Y0 = FMath::FloorToInt((B.Min.Y + 1.f) / OccCell), Y1 = FMath::CeilToInt((B.Max.Y - 1.f) / OccCell) - 1;
	for (int32 X = FMath::Max(0, X0); X <= FMath::Min(GX - 1, X1); ++X)
	{
		for (int32 Y = FMath::Max(0, Y0); Y <= FMath::Min(GY - 1, Y1); ++Y)
		{
			Occ[Y * GX + X] = 1;
		}
	}
}

FBox2D ARoomBuilder::Footprint(UStaticMesh* Mesh, const FVector2D& Origin, float Yaw, float Margin) const
{
	const FBox B = Mesh->GetBoundingBox();
	FBox2D R(ForceInit);
	for (float X : { B.Min.X, B.Max.X })
	{
		for (float Y : { B.Min.Y, B.Max.Y })
		{
			R += Origin + Rot(FVector2D(X, Y), Yaw);
		}
	}
	return R.ExpandBy(Margin);
}

UStaticMesh* ARoomBuilder::PickItem(const UInteriorFurnitureSet* Set, FRandomStream& Rng) const
{
	const FName Tag = Theme ? Theme->ThemeTag : NAME_None;
	bool bThemed = false;
	if (!Tag.IsNone())
	{
		for (const FFurnitureItem& It : Set->Items)
		{
			bThemed |= (It.Mesh && It.ThemeTag == Tag);
		}
	}
	float Total = 0.f;
	TArray<const FFurnitureItem*> Pool;
	for (const FFurnitureItem& It : Set->Items)
	{
		if (It.Mesh && (bThemed ? It.ThemeTag == Tag : It.ThemeTag.IsNone()))
		{
			Pool.Add(&It);
			Total += FMath::Max(0.f, It.Weight);
		}
	}
	if (Pool.Num() == 0)
	{
		return nullptr;
	}
	float R = Rng.FRand() * Total;
	for (const FFurnitureItem* It : Pool)
	{
		R -= FMath::Max(0.f, It->Weight);
		if (R <= 0.f)
		{
			return It->Mesh;
		}
	}
	return Pool.Last()->Mesh;
}

int32 ARoomBuilder::PickAccent(UStaticMesh* Mesh, FRandomStream& Rng) const
{
	if (!Theme || Theme->AccentMaterials.Num() == 0)
	{
		return -1;
	}
	for (const FStaticMaterial& M : Mesh->GetStaticMaterials())
	{
		if (M.MaterialSlotName == FName(TEXT("Int_Accent")))
		{
			return Rng.RandRange(0, Theme->AccentMaterials.Num() - 1);
		}
	}
	return -1;
}

// ------------------------------------------------------------------ furniture
bool ARoomBuilder::TryWall(UStaticMesh* Mesh, const UInteriorFurnitureSet* Set, FRandomStream& Rng, bool bCorner)
{
	const FBox B = Mesh->GetBoundingBox();
	const float HalfX = (B.Max.X - B.Min.X) * 0.5f, Cx = (B.Max.X + B.Min.X) * 0.5f;
	const bool bTall = B.Max.Z > 120.f;
	const bool bLow = B.Max.Z < 85.f;
	for (int32 Try = 0; Try < 48; ++Try)
	{
		const int32 S = Rng.RandRange(0, 3);
		const float Len = SideLen(S) * Cell;
		if (Len < 2.f * HalfX + 10.f)
		{
			continue;
		}
		float T = bCorner ? (Rng.FRand() < 0.5f ? HalfX + 4.f : Len - HalfX - 4.f)
			: FMath::Clamp(FMath::GridSnap(Rng.FRandRange(HalfX + 4.f, Len - HalfX - 4.f), 25.f), HalfX + 4.f, Len - HalfX - 4.f);
		const int32 C0 = FMath::Clamp(FMath::FloorToInt((T - HalfX) / Cell), 0, SideLen(S) - 1);
		const int32 C1 = FMath::Clamp(FMath::FloorToInt((T + HalfX - 1.f) / Cell), 0, SideLen(S) - 1);
		bool bOk = true;
		for (int32 C = C0; C <= C1 && bOk; ++C)
		{
			const uint8 K = Sides[S].Kind[C];
			bOk = !(K == DoorL || K == DoorR) && (bLow || (K != Window && K != Glass));
		}
		if (!bOk)
		{
			continue;
		}
		const float Yaw = SideYaw(S);
		const FVector2D Target = SidePoint(S, T) + Inward(S) * 3.f;
		const FVector2D Origin = Target - Rot(FVector2D(Cx, B.Min.Y), Yaw);
		const FBox2D Fp = Footprint(Mesh, Origin, Yaw, 0.f);
		if (!Free(Fp, false) || !Free(Fp.ExpandBy(Set->ClearanceCm), false))
		{
			continue;
		}
		Mark(Fp);
		if (bTall)
		{
			for (int32 C = C0; C <= C1; ++C) Sides[S].Tall[C] = true;
		}
		const FTransform T3 = Xf(Origin, 0.f, Yaw);
		const int32 Acc = PickAccent(Mesh, Rng);
		Layout.Add({ Mesh, T3, Acc });
		Add(Mesh, T3, Acc);
		return true;
	}
	return false;
}

bool ARoomBuilder::TryCenter(UStaticMesh* Mesh, const UInteriorFurnitureSet* Set, FRandomStream& Rng)
{
	const float M = Set->ClearanceCm;
	// candidate spots on a lattice the size of the set, so repeated sets line up in rows
	TArray<TPair<FVector2D, float>> Cand;
	for (int32 Q = 0; Q < 2; ++Q)
	{
		const float Yaw = 90.f * (Q + 2 * Rng.RandRange(0, 1));
		const FBox2D F0 = Footprint(Mesh, FVector2D::ZeroVector, Yaw, 0.f);
		const FVector2D Size = F0.GetSize();
		const float XMin = M - F0.Min.X, XMax = W * Cell - M - F0.Max.X;
		const float YMin = M - F0.Min.Y, YMax = D * Cell - M - F0.Max.Y;
		if (XMax < XMin || YMax < YMin)
		{
			continue;
		}
		const float SX = Size.X + M, SY = Size.Y + M;
		const float OX = XMin + FMath::Fmod(XMax - XMin, SX) * 0.5f, OY = YMin + FMath::Fmod(YMax - YMin, SY) * 0.5f;
		for (int32 Half = 0; Half < 2; ++Half)   // the lattice and the same lattice shifted by half a step (around pillars)
			for (float X = OX + Half * SX * 0.5f; X <= XMax + 1.f; X += SX)
				for (float Y = OY + Half * SY * 0.5f; Y <= YMax + 1.f; Y += SY)
					Cand.Add({ FVector2D(X, Y), Yaw });
		for (int32 K = 0; K < 40; ++K)   // free spots in case the lattice is blocked
			Cand.Add({ FVector2D(FMath::GridSnap(Rng.FRandRange(XMin, XMax), 25.f), FMath::GridSnap(Rng.FRandRange(YMin, YMax), 25.f)), Yaw });
	}
	for (int32 I = Cand.Num() - 1; I > 0; --I)
	{
		Cand.Swap(I, Rng.RandRange(0, I));
	}
	for (const TPair<FVector2D, float>& C : Cand)
	{
		const FBox2D Fp = Footprint(Mesh, C.Key, C.Value, 0.f);
		if (!Free(Fp, true) || !Free(Fp.ExpandBy(M), false))
		{
			continue;
		}
		Mark(Fp);
		CenterSpots.Add(Fp.GetCenter());
		CenterYaw.Add(C.Value);
		const FTransform T3 = Xf(C.Key, 0.f, C.Value);
		const int32 Acc = PickAccent(Mesh, Rng);
		Layout.Add({ Mesh, T3, Acc });
		Add(Mesh, T3, Acc);
		return true;
	}
	return false;
}

bool ARoomBuilder::TryHang(UStaticMesh* Mesh, FRandomStream& Rng)
{
	const FBox B = Mesh->GetBoundingBox();
	const int32 N = FMath::Max(1, FMath::CeilToInt((B.Max.X - B.Min.X) / Cell - 0.05f));
	for (int32 Try = 0; Try < 40; ++Try)
	{
		const int32 S = Rng.RandRange(0, 3);
		if (SkipSide(S))
		{
			continue;
		}
		const int32 L = SideLen(S);
		if (L < N)
		{
			continue;
		}
		const int32 C = Rng.RandRange(0, L - N);
		bool bOk = true;
		for (int32 I = C; I < C + N && bOk; ++I)
		{
			const uint8 K = Sides[S].Kind[I];
			bOk = (K == Plain || K == Decor) && !Sides[S].Tall[I] && !Sides[S].Hung[I]
				&& !(I > 0 && Sides[S].Hung[I - 1]) && !(I + 1 < L && Sides[S].Hung[I + 1]);
		}
		if (!bOk)
		{
			continue;
		}
		for (int32 I = C; I < C + N; ++I) Sides[S].Hung[I] = true;
		const float Yaw = SideYaw(S);
		const FVector2D Target = SidePoint(S, (C + N * 0.5f) * Cell) + Inward(S) * 4.f;
		const FVector2D Origin = Target - Rot(FVector2D(B.GetCenter().X, B.Min.Y), Yaw);
		const FTransform T3 = Xf(Origin, HangZ - B.GetCenter().Z, Yaw);
		const int32 Acc = PickAccent(Mesh, Rng);
		Layout.Add({ Mesh, T3, Acc });
		Add(Mesh, T3, Acc);
		return true;
	}
	return false;
}

void ARoomBuilder::GenerateFurniture()
{
	FRandomStream Rng(Seed * 104729 + 7);
	// fixed pieces first (casino tables, slot banks), so the random furniture keeps clear of them
	for (const FRoomFixedFurniture& F : RoomType->Fixed)
	{
		if (!F.Mesh)
		{
			continue;
		}
		const FVector2D P(F.Location.X, F.Location.Y);
		const FBox2D Fp = Footprint(F.Mesh, P, F.Yaw, 0.f);
		Mark(Fp);
		if (F.Location.Z < 1.f)
		{
			// floor pieces are also spots for ceiling fittings (a chandelier over each table, in list order)
			CenterSpots.Add(Fp.GetCenter());
			CenterYaw.Add(F.Yaw);
		}
		const FTransform T3 = Xf(P, F.Location.Z, F.Yaw);
		const int32 Acc = PickAccent(F.Mesh, Rng);
		Layout.Add({ F.Mesh, T3, Acc });
		Add(F.Mesh, T3, Acc);
	}
	static const EFurniturePlacement Order[] = { EFurniturePlacement::AgainstWall, EFurniturePlacement::Corner, EFurniturePlacement::Center,
		EFurniturePlacement::Rug, EFurniturePlacement::WallHang, EFurniturePlacement::Ceiling };
	for (EFurniturePlacement Pass : Order)
	{
		int32 RugIdx = 0, CeilIdx = 0;
		for (const FRoomFurnitureRule& Rule : RoomType->Furniture)
		{
			const UInteriorFurnitureSet* Set = Rule.Set;
			if (!Set || Set->Placement != Pass)
			{
				continue;
			}
			const int32 Count = Rng.RandRange(FMath::Min(Rule.Min, Rule.Max), FMath::Max(Rule.Min, Rule.Max));
			UStaticMesh* Same = (Pass == EFurniturePlacement::Center) ? PickItem(Set, Rng) : nullptr;   // one kind per rule keeps rows tidy
			for (int32 K = 0; K < Count; ++K)
			{
				UStaticMesh* Mesh = Same ? Same : PickItem(Set, Rng);
				if (!Mesh)
				{
					break;
				}
				bool bPlaced = false;
				switch (Pass)
				{
				case EFurniturePlacement::AgainstWall: bPlaced = TryWall(Mesh, Set, Rng, false); break;
				case EFurniturePlacement::Corner: bPlaced = TryWall(Mesh, Set, Rng, true); break;
				case EFurniturePlacement::Center: bPlaced = TryCenter(Mesh, Set, Rng); break;
				case EFurniturePlacement::WallHang: bPlaced = TryHang(Mesh, Rng); break;
				case EFurniturePlacement::Rug:
				{
					const FBox B = Mesh->GetBoundingBox();
					FVector2D Spot(W * Cell * 0.5f, D * Cell * 0.5f);
					float Yaw = 0.f;
					if (CenterSpots.IsValidIndex(RugIdx))
					{
						Spot = CenterSpots[RugIdx];
						Yaw = CenterYaw[RugIdx];
					}
					else if (RugIdx > 0)
					{
						break;
					}
					++RugIdx;
					const FTransform T3 = Xf(Spot - Rot(FVector2D(B.GetCenter()), Yaw), 0.f, Yaw);
					const int32 Acc = PickAccent(Mesh, Rng);
					Layout.Add({ Mesh, T3, Acc });
					Add(Mesh, T3, Acc);
					bPlaced = true;
					break;
				}
				case EFurniturePlacement::Ceiling:
				{
					const FBox B = Mesh->GetBoundingBox();
					FVector2D Spot;
					if (CenterSpots.IsValidIndex(CeilIdx))
					{
						Spot = CenterSpots[CeilIdx];
					}
					else
					{
						Spot = FVector2D(FMath::GridSnap(Rng.FRandRange(100.f, W * Cell - 100.f), 50.f), FMath::GridSnap(Rng.FRandRange(100.f, D * Cell - 100.f), 50.f));
					}
					++CeilIdx;
					if (StairBox.bIsValid && StairBox.IsInside(Spot))
					{
						break;
					}
					const FTransform T3 = Xf(Spot - Rot(FVector2D(B.GetCenter()), 0.f), CeilZ - B.Max.Z, 0.f);
					Layout.Add({ Mesh, T3, -1 });
					if (bShowCeiling)   // ceiling fittings are left out of the cutaway view
					{
						Add(Mesh, T3, -1);
					}
					bPlaced = true;
					break;
				}
				}
				if (!bPlaced)
				{
					++SkippedFurniture;
				}
			}
		}
	}
}

void ARoomBuilder::AddLights()
{
	const float Area = float(W * D);
	const int32 N = FMath::Clamp(FMath::RoundToInt(Area / FMath::Max(4.f, RoomType->LightAreaM2)), 1, 16);
	const int32 NX = FMath::Clamp(FMath::RoundToInt(FMath::Sqrt(N * float(W) / float(D))), 1, N);
	const int32 NY = FMath::Max(1, FMath::CeilToInt(float(N) / NX));
	const float SX = W * Cell / NX, SY = D * Cell / NY;
	const FLinearColor Col = Theme ? Theme->LightColor : FLinearColor(1.f, 0.9f, 0.75f);
	const float Cd = Theme ? Theme->LightIntensity : 60.f;
	for (int32 I = 0; I < NX; ++I)
	{
		for (int32 J = 0; J < NY; ++J)
		{
			UPointLightComponent* L = NewObject<UPointLightComponent>(this, NAME_None, RF_Transactional);
			L->CreationMethod = EComponentCreationMethod::UserConstructionScript;
			L->SetupAttachment(RootComponent);
			L->SetMobility(EComponentMobility::Movable);
			L->SetRelativeLocation(FVector((I + 0.5f) * SX, (J + 0.5f) * SY, CeilZ - 40.f));
			L->SetIntensityUnits(ELightUnits::Candelas);
			L->SetIntensity(Cd * (Floors > 1 ? 2.f : 1.f));
			L->SetLightColor(Col);
			L->SetAttenuationRadius(FMath::Max(SX, SY) * 1.5f + 150.f * Floors);
			L->SetSourceRadius(15.f);
			L->SetCastShadows(false);
			L->MaxDrawDistance = CullDistance;
#if WITH_EDITORONLY_DATA
			L->bVisualizeComponent = false;   // no editor sprite per light
#endif
			L->RegisterComponent();
		}
	}
}
