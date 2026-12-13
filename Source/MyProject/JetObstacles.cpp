#include "JetPawn.h"
#include "AssaultShip.h"
#include "HarbourSceneryActor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"

void AJetPawn::LoadObstacles()
{
    LastDeck = Carrier->GetActorTransform();
    FString Json;
    TSharedPtr<FJsonObject> Root;
    if (!FFileHelper::LoadFileToString(Json, *(FPaths::ProjectContentDir()/TEXT("CruiseShip/Jet/Data/Obstacles.json"))) ||
        !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json),Root) || !Root)
    {
        UE_LOG(LogTemp,Error,TEXT("Jet obstacles unavailable"));
        return;
    }
    for (const auto& Pair : Root->Values)
    {
        auto& Hulls = Obstacles.Add(FName(*Pair.Key));
        for (const auto& Solid : Pair.Value->AsArray())
        {
            auto& Hull = Hulls.AddDefaulted_GetRef();
            for (const auto& Face : Solid->AsArray())
            {
                const auto& V = Face->AsArray();
                if (V.Num()!=4) continue;
                Hull.Add(JetCollision::Plane{{float(V[0]->AsNumber()),float(V[1]->AsNumber()),float(V[2]->AsNumber())},float(V[3]->AsNumber())});
            }
            if (Hull.Num()<4) Hulls.Pop();
        }
    }
    RefreshShores();
    UE_LOG(LogTemp,Log,TEXT("Jet obstacles: meshes=%d shore components=%d"),Obstacles.Num(),Shores.Num());
}

void AJetPawn::RefreshShores()
{
    Shores.Reset();
    RefreshTime = 1;
    auto Collect = [this](AActor* Actor)
    {
        TInlineComponentArray<UStaticMeshComponent*> Meshes(Actor);
        for (auto* Mesh : Meshes)
            if (Mesh->GetStaticMesh() && Obstacles.Contains(Mesh->GetStaticMesh()->GetFName()))
                Shores.Add(Mesh);
    };
    for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It) Collect(*It);
    for (TActorIterator<AHarbourSceneryActor> It(GetWorld()); It; ++It) Collect(*It);
}

FName AJetPawn::SweepObstacles(const FTransform& From, const FTransform& To, float& Fraction) const
{
    // Local cm. Include the tips, fins and the wheels only when extended.
    struct FProbe { FVector Offset; float Radius; };
    static const FProbe Probes[] = {
        {{735,0,0},45}, {{610,0,0},68}, {{440,0,0},82}, {{260,0,10},99},
        {{90,0,0},102}, {{-80,0,0},99}, {{-250,0,0},94}, {{-410,0,0},85},
        {{-560,0,0},76}, {{-710,0,0},70}, {{-540,200,164},43}, {{-540,-200,164},43},
        {{-150,155,0},70}, {{-150,-155,0},70}, {{-190,265,0},55}, {{-190,-265,0},55},
        {{-230,365,0},50}, {{-230,-365,0},50}, {{-260,450,0},40}, {{-260,-450,0},40},
        {{-290,509,0},26}, {{-290,-509,0},26}, {{-645,293,-18},35}, {{-645,-293,-18},35},
        {{460,0,-155},30}, {{-130,155,-148},37}, {{-130,-155,-148},37}
    };
    FName Hit;
    auto Check = [&](FName Name, const FTransform& Before, const FTransform& After, FName Kind)
    {
        const auto* Hulls = Obstacles.Find(Name);
        if (!Hulls) return;
        const FTransform A = From.GetRelativeTransform(Before), B = To.GetRelativeTransform(After);
        auto Metres = [](FVector P) { return JetMath::V3(P.X*.01,P.Y*.01,P.Z*.01); };
        const float Scale = A.GetScale3D().GetAbsMax()*.01;
        const int32 Count = UE_ARRAY_COUNT(Probes) - (State.bGearDown ? 0 : 3);
        for (int32 i=0; i<Count; ++i)
        {
            const auto& Probe = Probes[i];
            const auto Start = Metres(A.TransformPosition(Probe.Offset));
            const auto End = Metres(B.TransformPosition(Probe.Offset));
            for (const auto& Hull : *Hulls)
                if (JetCollision::Sweep(Hull,Start,End,Scale*Probe.Radius,Fraction)) Hit = Kind;
        }
    };
    Check(TEXT("SM_AssaultShip"),LastDeck,Carrier->GetActorTransform(),TEXT("BRIDGE"));
    FBox Path(ForceInit);
    Path += From.GetLocation();
    Path += To.GetLocation();
    Path = Path.ExpandBy(850);
    for (auto& Weak : Shores)
    {
        const auto* Mesh = Weak.Get();
        if (!Mesh || !Mesh->GetStaticMesh() || !Mesh->IsVisible() || Mesh->bHiddenInGame ||
            Mesh->GetOwner()->IsHidden() || !Path.Intersect(Mesh->Bounds.GetBox())) continue;
        const auto& Frame = Mesh->GetComponentTransform();
        Check(Mesh->GetStaticMesh()->GetFName(),Frame,Frame,TEXT("LAND"));
    }
    return Hit;
}
