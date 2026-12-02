#include "ValleyFlowScene.h"
#include "ValleyLocalFlow.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "HAL/PlatformTime.h"

namespace
{
    TWeakObjectPtr<const AActor> FlowOwner;
    int32 TreeCount=0, ForestCount=0, BuildingCount=0;
    struct FStand
    {
        FBox Bounds=FBox(ForceInit);
        double CrownArea=0.;
    };
    ValleyAir::FFlowObstacle Obstacle(const FBox& Bounds,double Porosity,uint32 Seed)
    {
        const FVector C=Bounds.GetCenter()*.01;
        return {FVector(C.X,C.Y,-C.Z),Bounds.GetExtent()*.01,Porosity,Seed};
    }
}

void ValleyAir::RegisterSceneFlow(const AActor& Scenery)
{
    const double Start=FPlatformTime::Seconds();
    TreeCount=ForestCount=BuildingCount=0;
    TMap<FIntPoint,FStand> Stands;
    TArray<FBox> Buildings;
    TInlineComponentArray<UPrimitiveComponent*> Components;
    Scenery.GetComponents(Components);
    // Explicit scenery actors only: aircraft, temporary test fixtures and
    // challenge markers must never become static wind obstacles.
    for(TActorIterator<AActor> It(Scenery.GetWorld());It;++It)
        if(*It!=&Scenery && It->ActorHasTag(TEXT("SceneAirObstacleOwner")))
        {
            TInlineComponentArray<UPrimitiveComponent*> Extra;
            It->GetComponents(Extra);
            Components.Append(Extra);
        }
    for(const auto* Component:Components)
    {
        const bool Tree=Component->ComponentHasTag(TEXT("tree"));
        const bool Building=Component->ComponentHasTag(TEXT("house")) || Component->ComponentHasTag(TEXT("hut"))
            || Component->ComponentHasTag(TEXT("FlowSolid"));
        if(!Tree && !Building) continue;
        FBox BuildingBounds(ForceInit);
        if(const auto* Instances=Cast<UInstancedStaticMeshComponent>(Component))
        {
            if(!Instances->GetStaticMesh()) continue;
            const FBox Local=Instances->GetStaticMesh()->GetBoundingBox();
            for(int32 I=0;I<Instances->GetInstanceCount();++I)
            {
                FTransform Transform;
                if(!Instances->GetInstanceTransform(I,Transform,true)) continue;
                const FBox Bounds=Local.TransformBy(Transform);
                if(Tree)
                {
                    ++TreeCount;
                    const FVector C=Bounds.GetCenter();
                    auto& Stand=Stands.FindOrAdd(FIntPoint(int32(FMath::FloorToInt(C.X/2500.)),int32(FMath::FloorToInt(C.Y/2500.))));
                    Stand.Bounds+=Bounds;
                    Stand.CrownArea+=UE_PI*Bounds.GetExtent().X*Bounds.GetExtent().Y;
                }
                else BuildingBounds+=Bounds;
            }
        }
        else if(Building) BuildingBounds=Component->CalcBounds(Component->GetComponentTransform()).GetBox();
        if(BuildingBounds.IsValid) Buildings.Add(BuildingBounds);
    }
    TArray<FFlowObstacle> Obstacles;
    TArray<FIntPoint> Keys;
    Stands.GetKeys(Keys);
    Keys.Sort([](const FIntPoint& A,const FIntPoint& B) {return A.X!=B.X?A.X<B.X:A.Y<B.Y;});
    for(const auto& Key:Keys)
    {
        const auto& Stand=Stands[Key];
        const FVector Size=Stand.Bounds.GetSize();
        // Combine neighbouring crowns, retaining a porous canopy. Sparse
        // groups obstruct less than a dense stand, without multiplying wakes
        // for every overlapping trunk in a forest.
        const double Cover=FMath::Clamp(Stand.CrownArea/FMath::Max(1.,Size.X*Size.Y),0.,1.);
        Obstacles.Add(Obstacle(Stand.Bounds,FMath::Lerp(.72,.42,Cover),HashCombineFast(GetTypeHash(Key),4522u)));
    }
    ForestCount=Obstacles.Num();
    // Walls, glazing and roof belong to one aerodynamic envelope. Merge only
    // touching parts; distant houses and the open station platforms stay separate.
    for(int32 I=0;I<Buildings.Num();++I)
        for(int32 J=I+1;J<Buildings.Num();)
            if(Buildings[I].ExpandBy(60.).Intersect(Buildings[J]))
            {
                Buildings[I]+=Buildings[J];
                Buildings.RemoveAt(J);
                J=I+1;
            }
            else ++J;
    for(const auto& Bounds:Buildings)
    {
        if(Bounds.GetSize().Z<75. || Bounds.GetSize().X<60. || Bounds.GetSize().Y<60.) continue;
        Obstacles.Add(Obstacle(Bounds,.06,90000u+BuildingCount++));
    }
    SetFlowObstacles(Obstacles);
    FlowOwner=&Scenery;
    UE_LOG(LogTemp,Display,TEXT("LOCAL_AIR_SCENE trees=%d forest_cells=%d buildings=%d build_ms=%.2f"),
        TreeCount,ForestCount,BuildingCount,(FPlatformTime::Seconds()-Start)*1000.);
}

void ValleyAir::UnregisterSceneFlow(const AActor& Scenery)
{
    if(FlowOwner.Get()!=&Scenery) return;
    ClearFlowObstacles();
    FlowOwner.Reset();
    TreeCount=ForestCount=BuildingCount=0;
}

bool ValleyAir::CheckSceneFlow()
{
    FWeatherSettings Weather;
    Weather.ThermalStrength=0.; Weather.Turbulence=.4;
    Weather.WindSpeedMps=5.; Weather.WindFromDegrees=270.;
    const FVector Flow(0,5,0);
    const auto& Obstacles=GetFlowObstacles();
    if(Obstacles.IsEmpty())
    {
        UE_LOG(LogTemp,Error,TEXT("LOCAL_AIR_PROOF FAIL no scenery obstacles registered"));
        return false;
    }
    int32 AffectedForests=0,AffectedBuildings=0;
    double PeakShelter=0.,PeakGust=0.;
    for(const auto& O:Obstacles)
    {
        const FVector P=O.CentreNED+FVector(0,O.HalfSize.Y+4.,0);
        if(-P.Z<SurfaceAltitude(P.X,P.Y)+1.) continue;
        const auto Air=SampleLocalFlow(P,31.,Weather,Flow);
        PeakShelter=FMath::Max(PeakShelter,Air.Shelter);
        PeakGust=FMath::Max(PeakGust,Air.TurbulenceNED.Size());
        if(Air.Shelter>.01) (O.Porosity>.3?AffectedForests:AffectedBuildings)++;
    }
    // Three spatial samples per physics tick (centre and both tips), plus a
    // generous 600 extra samples/s for instruments and wind trails.
    FVector Checksum=FVector::ZeroVector;
    constexpr int32 Count=24000;
    const double Start=FPlatformTime::Seconds();
    Weather.ThermalStrength=1.;
    for(int32 I=0;I<Count;++I)
    {
        const auto& O=Obstacles[I%FMath::Max(1,Obstacles.Num())];
        FVector P=O.CentreNED+FVector(0,O.HalfSize.Y+5.,-O.HalfSize.Z-8.);
        P.Z=FMath::Min(P.Z,-SurfaceAltitude(P.X,P.Y)-4.);
        Checksum+=Sample(P,30.+(I/3)/120.,Weather).VelocityNED;
    }
    const double Micros=(FPlatformTime::Seconds()-Start)*1.e6/Count;
    const bool Pass=TreeCount>1000 && ForestCount>100 && BuildingCount>=5
        && AffectedForests>100 && AffectedBuildings>=3 && PeakGust>.01
        && !Checksum.ContainsNaN() && Micros<1000.;
    UE_LOG(LogTemp,Display,TEXT("LOCAL_AIR_PROOF %s forest_wakes=%d building_wakes=%d max_shelter=%.3f max_gust=%.3f sample_us=%.2f estimated_cpu_ms_per_second=%.2f"),
        Pass?TEXT("PASS"):TEXT("FAIL"),AffectedForests,AffectedBuildings,PeakShelter,PeakGust,Micros,Micros*.960);
    return Pass;
}
