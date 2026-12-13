#include "JetShowcase.h"
#include "AssaultShip.h"
#include "JetFx.h"
#include "JetStovlRig.h"
#include "JetView.h"
#include "ShipKeyGuideComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "WaterBodyActor.h"

AJetShowcaseActor::AJetShowcaseActor()
{
	PrimaryActorTick.bCanEverTick = false;
	Airframe = CreateDefaultSubobject<USceneComponent>(TEXT("Airframe"));
	RootComponent = Airframe;
	Airframe->SetMobility(EComponentMobility::Movable);
	Rig = CreateDefaultSubobject<UJetStovlRigComponent>(TEXT("Rig"));
	Fx = CreateDefaultSubobject<UJetFxComponent>(TEXT("Fx"));
	View = CreateDefaultSubobject<UJetViewComponent>(TEXT("View"));
}

TMap<FName, FVector> AJetShowcaseActor::BuildAirframe(AActor* Owner, USceneComponent* Root, UJetStovlRigComponent* InRig,
	TMap<FName, UStaticMeshComponent*>& OutParts)
{
	TMap<FName, FVector> Piv;
	TArray<FName> Statics;
	TArray<FJetPartMotion> Motions;
	const FString Dir = FPaths::ProjectContentDir() / TEXT("CruiseShip/Jet/Data");
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *(Dir / TEXT("F35B_parts_*.json")), true, false);
	Files.Sort();
	for (const FString& F : Files)
	{
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *(Dir / F)))
		{
			continue;
		}
		TSharedPtr<FJsonObject> J;
		if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), J) || !J.IsValid())
		{
			UE_LOG(LogTemp, Warning, TEXT("Jet: cannot read %s"), *F);
			continue;
		}
		for (const auto& KV : J->Values)
		{
			if (KV.Key == TEXT("Static"))
			{
				for (const TSharedPtr<FJsonValue>& V : KV.Value->AsArray())
				{
					Statics.AddUnique(FName(*V->AsString()));
				}
			}
			else if (KV.Key == TEXT("Motion"))
			{
				for (const auto& M : KV.Value->AsObject()->Values)
				{
					const TSharedPtr<FJsonObject> O = M.Value->AsObject();
					FJetPartMotion PM;
					PM.Part = FName(*M.Key);
					const TArray<TSharedPtr<FJsonValue>>& R = O->GetArrayField(TEXT("rot"));
					if (R.Num() == 3)
					{
						PM.Full = FRotator(R[0]->AsNumber(), R[1]->AsNumber(), R[2]->AsNumber());
					}
					PM.Group = FName(*O->GetStringField(TEXT("group")));
					FString Parent;
					if (O->TryGetStringField(TEXT("parent"), Parent))
					{
						PM.Parent = FName(*Parent);
					}
					Motions.Add(PM);
				}
			}
			else if (KV.Value->Type == EJson::Array)
			{
				const TArray<TSharedPtr<FJsonValue>>& A = KV.Value->AsArray();
				if (A.Num() == 3)
				{
					Piv.Add(FName(*KV.Key), FVector(A[0]->AsNumber(), A[1]->AsNumber(), A[2]->AsNumber()));
				}
			}
		}
	}
	auto ParentOf = [&](FName N) -> FName
	{
		for (const FJetPartMotion& M : Motions)
		{
			if (M.Part == N)
			{
				return M.Parent;
			}
		}
		return NAME_None;
	};
	TArray<FName> Names = Statics;
	for (const auto& KV : Piv)
	{
		Names.AddUnique(KV.Key);
	}
	// parents before the parts that ride on them
	auto Depth = [&](FName N)
	{
		int32 D = 0;
		for (FName P = ParentOf(N); !P.IsNone() && D < 8; P = ParentOf(P))
		{
			++D;
		}
		return D;
	};
	Names.StableSort([&](const FName& A, const FName& B) { return Depth(A) < Depth(B); });
	for (const FName& N : Names)
	{
		const FString Asset = FString::Printf(TEXT("/Game/CruiseShip/Meshes/Jet/SM_F35B_%s.SM_F35B_%s"), *N.ToString(), *N.ToString());
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Asset, nullptr, LOAD_Quiet | LOAD_NoWarn);
		if (!Mesh)
		{
			continue;   // the eye, the screen centre and other markers have no mesh
		}
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner, FName(*(TEXT("Part_") + N.ToString())));
		C->SetStaticMesh(Mesh);
		// Bound the number of overlapping VSM casters near the pilot's eye.
		// Recesses, hinges and controls still receive shadows from the outer surfaces.
		static const TSet<FName> ShadowCasters = {
			TEXT("Body"), TEXT("Cockpit"), TEXT("Seat"), TEXT("FanDoor"),
			TEXT("GearNose"), TEXT("GearL"), TEXT("GearR"), TEXT("StabL"), TEXT("StabR"),
			TEXT("NozzleA"), TEXT("NozzleB"), TEXT("NozzleC")
		};
		C->SetCastShadow(ShadowCasters.Contains(N));
		C->SetMobility(EComponentMobility::Movable);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		const FName P = ParentOf(N);
		USceneComponent* Under = Root;
		FVector Rel = Piv.Contains(N) ? Piv[N] : FVector::ZeroVector;
		if (!P.IsNone() && OutParts.Contains(P))
		{
			Under = OutParts[P];
			const FName OnKey(*FString::Printf(TEXT("%s_on%s"), *N.ToString(), *P.ToString()));
			Rel = Piv.Contains(OnKey) ? Piv[OnKey] : Rel - (Piv.Contains(P) ? Piv[P] : FVector::ZeroVector);
		}
		C->SetupAttachment(Under);
		C->SetRelativeLocation(Rel);
		C->RegisterComponent();
		Owner->AddInstanceComponent(C);
		OutParts.Add(N, C);
	}
	if (InRig)
	{
		for (FJetPartMotion& M : Motions)
		{
			if (UStaticMeshComponent** C = OutParts.Find(M.Part))
			{
				M.Comp = *C;
				M.Base = (*C)->GetRelativeRotation();
				InRig->AddPart(M);
			}
		}
		InRig->Apply();
	}
	UE_LOG(LogTemp, Log, TEXT("Jet: %d parts from %d files, %d moving"), OutParts.Num(), Files.Num(), Motions.Num());
	return Piv;
}

void AJetShowcaseActor::BeginPlay()
{
	Super::BeginPlay();
	Pivots = BuildAirframe(this, Airframe, Rig, Parts);
	View->Init(Airframe, Pivots.Contains(TEXT("Eye")) ? Pivots[TEXT("Eye")] : FVector(162.f, 0.f, 47.f));
	USceneComponent* NozzleEnd = Parts.Contains(TEXT("NozzleC")) ? Parts[TEXT("NozzleC")] : (Parts.Contains(TEXT("NozzleB")) ? Parts[TEXT("NozzleB")] : nullptr);
	Fx->Init(NozzleEnd, Parts.Contains(TEXT("FanDoor")) ? Parts[TEXT("FanDoor")] : nullptr, Airframe);
}

void AJetShowcaseActor::SetHeat(float Heat)
{
	Fx->Heat = Heat;
	for (const auto& KV : Parts)
	{
		if (KV.Key.ToString().StartsWith(TEXT("Nozzle")))
		{
			KV.Value->SetScalarParameterValueOnMaterials(TEXT("Heat"), Heat * 3.f);
		}
	}
}

// ---------------------------------------------------------------- console (editor -game)
namespace
{
	AJetShowcaseActor* FindShow(UWorld* W)
	{
		for (TActorIterator<AJetShowcaseActor> It(W); It; ++It)
		{
			return *It;
		}
		return nullptr;
	}

	AActor* FindCruiseShip(UWorld* W)
	{
		for (TActorIterator<AActor> It(W); It; ++It)
		{
			if (It->FindComponentByClass<UShipKeyGuideComponent>())
			{
				return *It;
			}
		}
		return nullptr;
	}

	/** open water for the 257 m ship near the cruise ship (the same test as the submarine's spawn, a longer strip) */
	FTransform OpenWaterFor(UWorld* W, AActor* Ship)
	{
		const FRotator Yaw(0.f, Ship ? Ship->GetActorRotation().Yaw : 0.f, 0.f);
		const FVector Base = Ship ? Ship->GetActorLocation() : FVector::ZeroVector;
		const FVector Fwd = Yaw.Vector(), Right = FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y);
		FCollisionQueryParams Q(SCENE_QUERY_STAT(JetShipSpawn), true);   // complex; the cruise ship itself must be avoided too
		for (TActorIterator<AWaterBody> It(W); It; ++It)
		{
			Q.AddIgnoredActor(*It);
		}
		// the cruise ship's own hull does not block the WorldStatic channel: keep 40 m clear of its box
		FBox Avoid(ForceInit);
		if (Ship)
		{
			Avoid = Ship->GetComponentsBoundingBox(true, true).ExpandBy(FVector(4000.f, 4000.f, 0.f));
		}
		auto Open = [&](const FVector& P)
		{
			for (float Along = -13000.f; Along <= 13000.f; Along += 3250.f)
			{
				for (float Side : { -1800.f, 0.f, 1800.f })
				{
					const FVector C = P + Fwd * Along + Right * Side;
					if (Avoid.IsValid && Avoid.IsInsideXY(C))
					{
						return false;
					}
					FHitResult H;
					if (W->LineTraceSingleByChannel(H, FVector(C.X, C.Y, Base.Z + 8000.f), FVector(C.X, C.Y, Base.Z - 300.f), ECC_WorldStatic, Q))
					{
						return false;
					}
				}
			}
			return true;
		};
		const FVector Tries[] = { Right * 25000.f, Right * -25000.f, Right * 35000.f, Right * -35000.f, Right * 15000.f, Right * -15000.f,
			Fwd * 40000.f, Fwd * 60000.f,
			Fwd * 80000.f, Fwd * 100000.f, Fwd * 150000.f, Fwd * -60000.f, Fwd * 200000.f };
		for (const FVector& T : Tries)
		{
			if (Open(Base + T))
			{
				UE_LOG(LogTemp, Log, TEXT("Jet: the assault ship in open water at %s"), *(Base + T).ToString());
				return FTransform(Yaw, Base + T);
			}
		}
		UE_LOG(LogTemp, Warning, TEXT("Jet: no open water found; the assault ship 1.5 km ahead"));
		return FTransform(Yaw, Base + Fwd * 150000.f);
	}

	float Arg(const TArray<FString>& A, float Def)
	{
		return A.Num() > 0 ? FCString::Atof(*A[0]) : Def;
	}

	FAutoConsoleCommandWithWorldAndArgs GJetShow(TEXT("Jet.Show"),
		TEXT("Jet.Show [deck|deckhover|hover|air]: the assault ship in open water and the F-35B on / over it"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
		{
			if (!W)
			{
				return;
			}
			const FString Pose = A.Num() > 0 ? A[0].ToLower() : FString(TEXT("deck"));
			AJetShowcaseActor* Show = FindShow(W);
			AAssaultShipActor* Ship = Show ? Show->Ship.Get() : nullptr;
			if (!Ship)
			{
				FActorSpawnParameters SP;
				SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				const FTransform T = OpenWaterFor(W, FindCruiseShip(W));
				Ship = W->SpawnActor<AAssaultShipActor>(AAssaultShipActor::StaticClass(), T, SP);
			}
			if (!Show)
			{
				FActorSpawnParameters SP;
				SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				Show = W->SpawnActor<AJetShowcaseActor>(AJetShowcaseActor::StaticClass(), FTransform::Identity, SP);
			}
			if (!Show || !Ship)
			{
				return;
			}
			Show->Ship = Ship;
			const FTransform ST = Ship->GetActorTransform();
			const float Gear = 185.f;   // JetMath::GearHeightM: the aircraft's origin above its wheels
			FVector At = Ship->SpotWorld(2) + FVector(0.f, 0.f, Gear);
			float Stovl = 0.f, GearUp = 0.f, Heat = 0.f;
			if (Pose == TEXT("deckhover"))
			{
				At += FVector(0.f, 0.f, 900.f);
				Stovl = 1.f;
				Heat = 0.8f;
			}
			else if (Pose == TEXT("hover"))
			{
				At = ST.TransformPosition(FVector(-22000.f, 0.f, 2500.f));   // over the water astern of the ship
				Stovl = 1.f;
				Heat = 0.8f;
			}
			else if (Pose == TEXT("air"))
			{
				At = ST.TransformPosition(FVector(-40000.f, -6000.f, 30000.f));
				GearUp = 1.f;
				Heat = 0.4f;
			}
			Show->SetActorLocationAndRotation(At, FRotator(0.f, Ship->GetActorRotation().Yaw, 0.f));
			Show->Rig->STOVL_Blend = Stovl;
			Show->Rig->GearUp = GearUp;
			Show->SetHeat(Heat);
			Show->Fx->bOverWater = Pose == TEXT("hover") || Pose == TEXT("air");
			Show->Fx->HeightM = Pose == TEXT("deckhover") ? 10.85f : (Pose == TEXT("hover") ? 25.f : (Pose == TEXT("air") ? 300.f : Gear / 100.f));
			Show->View->SetMode(Show->View->GetMode());
			UE_LOG(LogTemp, Log, TEXT("Jet.Show %s at %s"), *Pose, *At.ToString());
		}));

	FAutoConsoleCommandWithWorldAndArgs GJetStovl(TEXT("Jet.Stovl"), TEXT("Jet.Stovl <0..1>: the STOVL conversion"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
		{
			if (AJetShowcaseActor* S = FindShow(W)) { S->Rig->STOVL_Blend = FMath::Clamp(Arg(A, 1.f), 0.f, 1.f); }
		}));
	FAutoConsoleCommandWithWorldAndArgs GJetGear(TEXT("Jet.Gear"), TEXT("Jet.Gear <0..1>: 1 = gear up"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
		{
			if (AJetShowcaseActor* S = FindShow(W)) { S->Rig->GearUp = FMath::Clamp(Arg(A, 1.f), 0.f, 1.f); }
		}));
	FAutoConsoleCommandWithWorldAndArgs GJetBay(TEXT("Jet.Bay"), TEXT("Jet.Bay <0..1>: the weapon bay doors"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
		{
			if (AJetShowcaseActor* S = FindShow(W)) { S->Rig->BayOpen = FMath::Clamp(Arg(A, 1.f), 0.f, 1.f); }
		}));
	FAutoConsoleCommandWithWorldAndArgs GJetCanopy(TEXT("Jet.Canopy"), TEXT("Jet.Canopy <0..1>: open the canopy"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
		{
			if (AJetShowcaseActor* S = FindShow(W)) { S->Rig->CanopyOpen = FMath::Clamp(Arg(A, 1.f), 0.f, 1.f); }
		}));
	FAutoConsoleCommandWithWorldAndArgs GJetHeat(TEXT("Jet.Heat"), TEXT("Jet.Heat <0..1>: engine output for the effects"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
		{
			if (AJetShowcaseActor* S = FindShow(W)) { S->SetHeat(FMath::Clamp(Arg(A, 1.f), 0.f, 1.f)); }
		}));
	FAutoConsoleCommandWithWorldAndArgs GJetView(TEXT("Jet.View"), TEXT("Jet.View chase|hover|cockpit|deck"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
		{
			if (AJetShowcaseActor* S = FindShow(W)) { S->View->SetMode(FName(*(A.Num() > 0 ? A[0].ToLower() : FString(TEXT("chase"))))); }
		}));
	FAutoConsoleCommandWithWorldAndArgs GJetHide(TEXT("Jet.Hide"), TEXT("Jet.Hide: remove the showcase and look through the player again"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W)
		{
			if (AJetShowcaseActor* S = FindShow(W))
			{
				if (AAssaultShipActor* Ship = S->Ship.Get())
				{
					Ship->Destroy();
				}
				S->Destroy();
				if (APlayerController* PC = W->GetFirstPlayerController())
				{
					PC->SetViewTargetWithBlend(PC->GetPawn(), 0.f);
				}
			}
		}));
}

FTransform AJetShowcaseActor::FindDeckSpawn(UWorld* World, AActor* CruiseShip)
{
	return OpenWaterFor(World, CruiseShip);
}
