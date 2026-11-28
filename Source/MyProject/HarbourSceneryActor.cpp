#include "HarbourSceneryActor.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

AHarbourSceneryActor::AHarbourSceneryActor()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	auto MakeComp = [this](const TCHAR* Name, bool bWithCollision) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(Root);
		C->SetMobility(EComponentMobility::Movable);
		C->SetCollisionEnabled(bWithCollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		if (bWithCollision)
		{
			C->SetCollisionResponseToAllChannels(ECR_Block);
		}
		return C;
	};

	LandMesh = MakeComp(TEXT("LandMesh"), false);
	// Quay must have WorldStatic-compatible collision so UShipHarbourComponent::QuaySide() detects it
	QuayMesh = MakeComp(TEXT("QuayMesh"), true);
	TerminalMesh = MakeComp(TEXT("TerminalMesh"), false);
	PropsMesh = MakeComp(TEXT("PropsMesh"), false);
	BreakwaterMesh = MakeComp(TEXT("BreakwaterMesh"), false);

	BuoyMeshes.Reserve(6);
	for (int32 i = 0; i < 6; ++i)
	{
		const FString Name = FString::Printf(TEXT("GateBuoy_%d"), i);
		UStaticMeshComponent* B = CreateDefaultSubobject<UStaticMeshComponent>(*Name);
		B->SetupAttachment(Root);
		B->SetMobility(EComponentMobility::Movable);
		B->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		BuoyMeshes.Add(B);
	}
}

UStaticMesh* AHarbourSceneryActor::LoadMeshOrFallback(const FString& PrimaryPath, const TCHAR* FallbackPath)
{
	if (UStaticMesh* Primary = LoadObject<UStaticMesh>(nullptr, *PrimaryPath))
	{
		return Primary;
	}
	if (FallbackPath && FallbackPath[0] != TEXT('\0'))
	{
		return LoadObject<UStaticMesh>(nullptr, FallbackPath);
	}
	return nullptr;
}

void AHarbourSceneryActor::ApplyLayout(const HarbourVarietyMath::FHarbourLayoutSpec& Layout)
{
	const FString StyleName = UTF8_TO_TCHAR(Layout.CodeName);
	const FString Base = FString::Printf(TEXT("/Game/CruiseShip/Meshes/Harbours/SM_Harbour_%s_"), *StyleName);

	LandMesh->SetStaticMesh(LoadMeshOrFallback(
		Base + TEXT("Land.SM_Harbour_") + StyleName + TEXT("_Land"),
		TEXT("/Game/CruiseShip/Meshes/Port/SM_Land.SM_Land")));
	QuayMesh->SetStaticMesh(LoadMeshOrFallback(
		Base + TEXT("Quay.SM_Harbour_") + StyleName + TEXT("_Quay"),
		TEXT("/Game/CruiseShip/Meshes/Port/SM_Quay.SM_Quay")));
	TerminalMesh->SetStaticMesh(LoadMeshOrFallback(
		Base + TEXT("Terminal.SM_Harbour_") + StyleName + TEXT("_Terminal"),
		TEXT("/Game/CruiseShip/Meshes/Port/SM_Terminal.SM_Terminal")));
	PropsMesh->SetStaticMesh(LoadMeshOrFallback(
		Base + TEXT("Props.SM_Harbour_") + StyleName + TEXT("_Props"),
		nullptr));
	BreakwaterMesh->SetStaticMesh(LoadMeshOrFallback(
		Base + TEXT("Breakwater.SM_Harbour_") + StyleName + TEXT("_Breakwater"),
		TEXT("/Game/CruiseShip/Meshes/Port/SM_Breakwater.SM_Breakwater")));

	// Place origin at the quay face centre; +Y of the generated meshes extends landward (away from BerthM.Y)
	const bool bLandIsPosY = Layout.QuayFaceYM >= Layout.BerthM.Y;
	const FVector QuayOrigin(Layout.BerthM.X * 100.0, Layout.QuayFaceYM * 100.0, 0.0);
	const FRotator QuayRot(0.0, bLandIsPosY ? 0.0 : 180.0, 0.0);
	SetActorLocationAndRotation(QuayOrigin, QuayRot, false, nullptr, ETeleportType::TeleportPhysics);

	// Position the 3 pairs of channel buoys at the layout's gates in world space
	UStaticMesh* GreenBuoy = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/CruiseShip/Meshes/Port/SM_Buoy_Green.SM_Buoy_Green"));
	UStaticMesh* RedBuoy = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/CruiseShip/Meshes/Port/SM_Buoy_Red.SM_Buoy_Red"));
	HarbourVarietyMath::FVec2 Prev = Layout.ArrivalStartM;
	for (int32 g = 0; g < 3; ++g)
	{
		HarbourVarietyMath::FVec2 GreenM, RedM;
		HarbourVarietyMath::ComputeGateBuoyPositions(Prev, Layout.GatesM[g], Layout.GateHalfWidthM, GreenM, RedM);
		Prev = Layout.GatesM[g];

		if (BuoyMeshes.IsValidIndex(g * 2))
		{
			BuoyMeshes[g * 2]->SetStaticMesh(GreenBuoy);
			BuoyMeshes[g * 2]->SetWorldLocation(FVector(GreenM.X * 100.0, GreenM.Y * 100.0, 0.0));
		}
		if (BuoyMeshes.IsValidIndex(g * 2 + 1))
		{
			BuoyMeshes[g * 2 + 1]->SetStaticMesh(RedBuoy);
			BuoyMeshes[g * 2 + 1]->SetWorldLocation(FVector(RedM.X * 100.0, RedM.Y * 100.0, 0.0));
		}
	}
}

void AHarbourSceneryActor::SetSceneryVisible(bool bVisible)
{
	SetActorHiddenInGame(!bVisible);
	SetActorEnableCollision(bVisible);
	if (QuayMesh)
	{
		QuayMesh->SetCollisionEnabled(bVisible ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	}
}
