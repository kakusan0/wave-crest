#include "ShipMarkingsComponent.h"
#include "Components/DecalComponent.h"
#include "Materials/MaterialInterface.h"

namespace
{
	const TCHAR* DecalDir = TEXT("/Game/CruiseShip/Materials/Decals/");

	FShipMarking MakeMarking(const TCHAR* Name, const FString& Mat, FVector Loc, FVector Out, FVector Read, FVector2D Size, float Depth)
	{
		FShipMarking M;
		M.Name = Name;
		M.Material = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(FString(DecalDir) + Mat + TEXT(".") + Mat));
		M.Location = Loc;
		M.Outward = Out;
		M.ReadDir = Read;
		M.Size = Size;
		M.Depth = Depth;
		return M;
	}
}

UShipMarkingsComponent::UShipMarkingsComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	// Positions were measured by tracing the hull of SM_CruiseShip_Exterior (waterline z = 0, bow +X, starboard +Y).
	const FVector Stbd(0, 1, 0), Port(0, -1, 0), Fwd(1, 0, 0), Aft(-1, 0, 0), Up(0, 0, 1);
	// name on both bows, reading left to right for a viewer on that side (toward the bow on starboard, toward the stern on port)
	Markings.Add(MakeMarking(TEXT("NameS"), TEXT("MI_Decal_Name"), FVector(10600, 1400, 1250), Stbd, Fwd, FVector2D(2200, 550), 900));
	Markings.Add(MakeMarking(TEXT("NameP"), TEXT("MI_Decal_Name"), FVector(10600, -1400, 1250), Port, Aft, FVector2D(2200, 550), 900));
	// stern: name + port of registry (fictional)
	Markings.Add(MakeMarking(TEXT("Stern"), TEXT("MI_Decal_Stern"), FVector(-15000, 0, 900), Aft, Stbd, FVector2D(1000, 500), 300));
	// draft marks: ladders from the keel (z -800) to 1.6 m above the waterline, near stem and stern, both sides
	for (int32 s = 0; s < 2; ++s)
	{
		const float Sg = s == 0 ? 1.f : -1.f;
		const FVector Out = s == 0 ? Stbd : Port;
		const FVector Read = s == 0 ? Fwd : Aft;
		Markings.Add(MakeMarking(s == 0 ? TEXT("DraftFwdS") : TEXT("DraftFwdP"), TEXT("MI_Decal_Draft"), FVector(12000, 950 * Sg, -320), Out, Read, FVector2D(120, 960), 700));
		Markings.Add(MakeMarking(s == 0 ? TEXT("DraftAftS") : TEXT("DraftAftP"), TEXT("MI_Decal_Draft"), FVector(-12000, 1860 * Sg, -320), Out, Read, FVector2D(120, 960), 300));
		// bulbous-bow mark above the bulb; the symbol must point at the bow on both sides (on port it is mirrored, i.e. flipped, which is fine: it is symmetric top to bottom)
		Markings.Add(MakeMarking(s == 0 ? TEXT("BulbS") : TEXT("BulbP"), TEXT("MI_Decal_Bulb"), FVector(13500, 560 * Sg, 250), Out, Fwd, FVector2D(160, 160), 500));
	}
	// lifeboat numbers: odd to starboard, even to port, counted from forward
	for (int32 i = 0; i < 9; ++i)
	{
		const float X = 5775.f - 1150.f * i;
		const FString S = FString::Printf(TEXT("MI_Decal_LB%02d"), 2 * i + 1);
		const FString P = FString::Printf(TEXT("MI_Decal_LB%02d"), 2 * i + 2);
		FShipMarking A = MakeMarking(TEXT("LB"), S, FVector(X, 1900, 1800), Stbd, Fwd, FVector2D(120, 120), 240);
		A.Name = *FString::Printf(TEXT("LB%02d"), 2 * i + 1);
		FShipMarking B = MakeMarking(TEXT("LB"), P, FVector(X, -1900, 1800), Port, Aft, FVector2D(120, 120), 240);
		B.Name = *FString::Printf(TEXT("LB%02d"), 2 * i + 2);
		Markings.Add(A);
		Markings.Add(B);
	}
}

void UShipMarkingsComponent::OnRegister()
{
	Super::OnRegister();
	Build();
}

#if WITH_EDITOR
void UShipMarkingsComponent::PostEditChangeProperty(FPropertyChangedEvent& Event)
{
	Super::PostEditChangeProperty(Event);
	if (IsRegistered())
	{
		Build();
	}
}
#endif

void UShipMarkingsComponent::OnUnregister()
{
	Clear();
	Super::OnUnregister();
}

void UShipMarkingsComponent::Clear()
{
	for (UDecalComponent* D : Decals)
	{
		if (D)
		{
			D->DestroyComponent();
		}
	}
	Decals.Reset();
	NumDecals = 0;
}

void UShipMarkingsComponent::Build()
{
	Clear();
	AActor* Owner = GetOwner();
	if (!Owner || Owner->IsTemplate())
	{
		return;
	}
	USceneComponent* Parent = Owner->GetRootComponent();
	for (UActorComponent* C : Owner->GetComponents())
	{
		if (C && C->GetFName() == AttachTo && C->IsA<USceneComponent>())
		{
			Parent = Cast<USceneComponent>(C);
		}
	}
	if (!Parent)
	{
		return;
	}
	for (const FShipMarking& M : Markings)
	{
		UMaterialInterface* Mat = M.Material.LoadSynchronous();
		if (!Mat)
		{
			continue;
		}
		UDecalComponent* D = NewObject<UDecalComponent>(Owner, NAME_None, RF_Transient | RF_TextExportTransient | RF_DuplicateTransient);
		D->SetupAttachment(Parent);
		// Decal UVs: U runs along local +Z and V along local +Y (checked in the viewport), so project into the hull
		// (X = -outward) with Z = reading direction; Y = Z ^ X then points down, which is texture-down.
		const FMatrix Basis = FRotationMatrix::MakeFromXZ(-M.Outward.GetSafeNormal(), M.ReadDir.GetSafeNormal());
		D->SetRelativeLocation(M.Location);
		D->SetRelativeRotation(Basis.Rotator());
		D->DecalSize = FVector(M.Depth * 0.5f, M.Size.Y * 0.5f, M.Size.X * 0.5f);
		D->SetDecalMaterial(Mat);
		D->SetFadeScreenSize(0.f);
		D->CreationMethod = EComponentCreationMethod::Native;
		D->RegisterComponent();
		Decals.Add(D);
	}
	NumDecals = Decals.Num();
}
