#include "AssaultShip.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "SeaStateDirector.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	TAutoConsoleVariable<int32> CVarDeckLights(TEXT("Jet.DeckLights"), -1,
		TEXT("Jet.DeckLights -1|0|1: the assault ship's night deck lights (-1 = follow the time of day, 0 = off, 1 = on as at full night)."));
	TAutoConsoleVariable<float> CVarDeckLightScale(TEXT("Jet.DeckLightScale"), 1.f,
		TEXT("Jet.DeckLightScale <x>: scale of the assault ship's deck flood lights and spot lamps."));

	// ship frame (cm): x forward, y starboard (right), z up from the waterline; the island stands on the starboard side
	// (x 0..40 m, y 9.3..15.9 m), its mast at x 24 m reaches 56 m up
	constexpr float Deck = AAssaultShipActor::DeckZCm;
}

AAssaultShipActor::AAssaultShipActor()
{
	PrimaryActorTick.bCanEverTick = true;
	Hull = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Hull"));
	RootComponent = Hull;
	Hull->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Hull->SetMobility(EComponentMobility::Movable);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Mesh(TEXT("/Game/CruiseShip/Meshes/Jet/SM_AssaultShip.SM_AssaultShip"));
	if (Mesh.Succeeded())
	{
		Hull->SetStaticMesh(Mesh.Object);
	}

	// ---- night flood lights. Only the two mast lights cast shadows (soft, large source): enough to ground the aircraft
	// and the deck gear without the cost of nine shadowed movable lights.
	auto Add = [this](const TCHAR* Name, const FVector& At, const FVector& Aim, float OuterDeg, uint8 Kind, bool bShadows, float Reach)
	{
		USpotLightComponent* L = CreateDefaultSubobject<USpotLightComponent>(Name);
		L->SetupAttachment(Hull);
		L->SetMobility(EComponentMobility::Movable);
		L->SetRelativeLocationAndRotation(At, (Aim - At).Rotation());
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetIntensity(0.f);
		L->SetOuterConeAngle(OuterDeg);
		L->SetInnerConeAngle(OuterDeg * 0.55f);
		L->SetAttenuationRadius(Reach);
		L->SetSourceRadius(bShadows ? 40.f : 20.f);
		L->SetSoftSourceRadius(bShadows ? 80.f : 0.f);
		L->bUseTemperature = true;
		L->Temperature = 4300.f;   // neutral-white LED floods
		L->SetCastShadows(bShadows);
		L->SetAffectTranslucentLighting(false);
		L->SetVolumetricScatteringIntensity(0.5f);
		L->SetVisibility(false);
		Floods.Add(L);
		FloodKind.Add(Kind);
	};
	// mast (25 m above the deck): forward and aft along the landing lane
	Add(TEXT("FloodMastFwd"), FVector(2400.f, 1000.f, Deck + 2500.f), FVector(8000.f, -400.f, Deck), 42.f, 0, true, 11000.f);
	Add(TEXT("FloodMastAft"), FVector(2400.f, 1000.f, Deck + 2500.f), FVector(-6000.f, -400.f, Deck), 42.f, 0, true, 11000.f);
	// island faces (9-13 m above the deck): forward, aft, and the deck beside the island (parking row)
	Add(TEXT("FloodIslandFwd"), FVector(4100.f, 900.f, Deck + 1300.f), FVector(9000.f, -600.f, Deck), 50.f, 1, false, 8000.f);
	Add(TEXT("FloodIslandAft"), FVector(-100.f, 900.f, Deck + 1300.f), FVector(-7000.f, -600.f, Deck), 50.f, 1, false, 8000.f);
	Add(TEXT("FloodIslandPort"), FVector(2000.f, 900.f, Deck + 900.f), FVector(2000.f, -1200.f, Deck), 60.f, 1, false, 4000.f);
	// port deck edge (the catwalk, 2.5 m above the deck), aimed across the deck
	const float EdgeX[] = { 10000.f, 4000.f, -2000.f, -8000.f };
	const TCHAR* EdgeName[] = { TEXT("FloodEdge0"), TEXT("FloodEdge1"), TEXT("FloodEdge2"), TEXT("FloodEdge3") };
	for (int32 i = 0; i < 4; ++i)
	{
		Add(EdgeName[i], FVector(EdgeX[i], -1650.f, Deck + 250.f), FVector(EdgeX[i], 800.f, Deck), 60.f, 2, false, 3600.f);
	}

	// ---- landing spot lamps: a weak amber pool on each spot, as if from the deck-recessed spot lights
	const TCHAR* LampName[NumSpots] = { TEXT("SpotLamp0"), TEXT("SpotLamp1"), TEXT("SpotLamp2"), TEXT("SpotLamp3"), TEXT("SpotLamp4"), TEXT("SpotLamp5") };
	for (int32 i = 0; i < NumSpots; ++i)
	{
		UPointLightComponent* P = CreateDefaultSubobject<UPointLightComponent>(LampName[i]);
		P->SetupAttachment(Hull);
		P->SetMobility(EComponentMobility::Movable);
		P->SetRelativeLocation(FVector(SpotXCm(i), LaneYCm, Deck + 120.f));
		P->SetIntensityUnits(ELightUnits::Candelas);
		P->SetIntensity(0.f);
		P->SetAttenuationRadius(700.f);
		P->SetSourceRadius(30.f);
		P->SetLightColor(FLinearColor(1.f, 0.78f, 0.5f));
		P->SetCastShadows(false);
		P->SetAffectTranslucentLighting(false);
		P->SetVisibility(false);
		SpotLamps.Add(P);
	}
}

float AAssaultShipActor::SpotXCm(int32 Spot)
{
	static const float X[NumSpots] = { 8800.f, 5800.f, 2800.f, -1200.f, -5200.f, -9200.f };
	return X[FMath::Clamp(Spot, 0, NumSpots - 1)];
}

FVector AAssaultShipActor::SpotWorld(int32 Spot) const
{
	return GetActorTransform().TransformPosition(FVector(SpotXCm(Spot), LaneYCm, DeckZCm));
}

bool AAssaultShipActor::DeckBelow(const FVector& World, FVector& OutDeckPoint) const
{
	const FVector L = GetActorTransform().InverseTransformPosition(World);
	OutDeckPoint = GetActorTransform().TransformPosition(FVector(L.X, L.Y, DeckZCm));
	return L.X > DeckAftCm && L.X < DeckFwdCm && FMath::Abs(L.Y) < DeckHalfWidthCm;
}

float AAssaultShipActor::DeckLightLevel()
{
	const int32 Mode = CVarDeckLights.GetValueOnGameThread();
	if (Mode >= 0)
	{
		return Mode > 0 ? 1.f : 0.f;
	}
	UWorld* W = GetWorld();
	if (!W)
	{
		return 0.f;
	}
	if (!Director.IsValid() && W->GetTimeSeconds() - DirectorScanT > 3.0)
	{
		DirectorScanT = W->GetTimeSeconds();
		for (TActorIterator<ASeaStateDirector> It(W); It; ++It)
		{
			Director = *It;
			break;
		}
	}
	if (const ASeaStateDirector* D = Director.Get())
	{
		// Night: 0 with the sun 2 deg up, 1 at 10 deg below the horizon. Switch on early in the dusk.
		return FMath::SmoothStep(0.05f, 0.6f, D->Night);
	}
	// no director: from the sun's height (the atmosphere's sun light): on from 2 deg up, full at 6 deg below
	for (TActorIterator<ADirectionalLight> It(W); It; ++It)
	{
		const UDirectionalLightComponent* L = Cast<UDirectionalLightComponent>(It->GetLightComponent());
		if (L && L->IsUsedAsAtmosphereSunLight() && L->GetAtmosphereSunLightIndex() == 0)
		{
			const float ElevDeg = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(-float(L->GetDirection().Z), -1.f, 1.f)));
			return 1.f - FMath::SmoothStep(-6.f, 2.f, ElevDeg);
		}
	}
	return 0.f;
}

void AAssaultShipActor::UpdateDeckLights()
{
	const float Level = FMath::Clamp(DeckLightLevel(), 0.f, 1.f) * FMath::Max(CVarDeckLightScale.GetValueOnGameThread(), 0.f);
	if (FMath::Abs(Level - LastLevel) < 0.002f)
	{
		return;
	}
	LastLevel = Level;
	const bool bOn = Level > 0.001f;
	const float KindCd[3] = { MastFloodCandela, IslandFloodCandela, EdgeFloodCandela };
	for (int32 i = 0; i < Floods.Num(); ++i)
	{
		if (USpotLightComponent* L = Floods[i])
		{
			L->SetVisibility(bOn);
			L->SetIntensity(KindCd[FMath::Min<int32>(FloodKind.IsValidIndex(i) ? FloodKind[i] : 2, 2)] * Level);
		}
	}
	for (UPointLightComponent* P : SpotLamps)
	{
		if (P)
		{
			P->SetVisibility(bOn);
			P->SetIntensity(SpotLampCandela * Level);
		}
	}
}

void AAssaultShipActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (SpeedMs != 0.f)
	{
		AddActorWorldOffset(GetActorForwardVector() * SpeedMs * 100.f * DeltaSeconds);
	}
	UpdateDeckLights();
}
