#include "SlopeWorld.h"
#include "GondolaRoute.h"
#include "GondolaLaunch.h"
#include "ValleyLandscape.h"
#include "SceneContact.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"

void ASlopeWorld::BuildGondolaTerrain()
{
    const auto Existing=GetComponentsByTag(UProceduralMeshComponent::StaticClass(),TEXT("GondolaTerrain"));
    auto* Patch=Existing.Num()?CastChecked<UProceduralMeshComponent>(Existing[0]):nullptr;
    if(!Patch)
    {
        Patch=NewObject<UProceduralMeshComponent>(this,TEXT("GondolaTerrain"));
        Patch->SetupAttachment(GetRootComponent());
        Patch->SetMobility(EComponentMobility::Static);
        Patch->ComponentTags.Add(TEXT("GondolaTerrain"));
        SceneContact::Solid(Patch,TEXT("ground"));
        Patch->bUseAsyncCooking=false;
        Patch->RegisterComponent();
    }
    const int32 NX=FMath::RoundToInt((Gondola::PatchMax.X-Gondola::PatchMin.X)/Gondola::TerrainStep);
    const int32 NY=FMath::RoundToInt((Gondola::PatchMax.Y-Gondola::PatchMin.Y)/Gondola::TerrainStep);
    TArray<FVector> Vertices,Normals;
    TArray<int32> Triangles;
    TArray<FVector2D> UV;
    TArray<FLinearColor> Colours;
    const int32 Count=(NX+1)*(NY+1);
    Vertices.Reserve(Count); Normals.Reserve(Count); UV.Reserve(Count); Colours.Reserve(Count);
    Triangles.Reserve(NX*NY*6);
    for(int32 I=0;I<=NX;++I)
        for(int32 J=0;J<=NY;++J)
        {
            const float X=Gondola::PatchMin.X+I*Gondola::TerrainStep,Y=Gondola::PatchMin.Y+J*Gondola::TerrainStep;
            const float Z=Gondola::VertexHeight(X,Y);
            const float Edge=FMath::Min(FMath::Min(X-Gondola::PatchMin.X,Gondola::PatchMax.X-X),
                FMath::Min(Y-Gondola::PatchMin.Y,Gondola::PatchMax.Y-Y));
            const float Step=FMath::Lerp(750.f,75.f,FMath::SmoothStep(0.f,2500.f,Edge));
            const FVector Normal=FVector(TerrainHeightCm(X-Step,Y)-TerrainHeightCm(X+Step,Y),
                TerrainHeightCm(X,Y-Step)-TerrainHeightCm(X,Y+Step),2.f*Step).GetSafeNormal();
            Vertices.Emplace(X,Y,Z); Normals.Add(Normal); UV.Emplace(X/4000.,Y/4000.);
            const float Rock=FMath::SmoothStep(.12f,.42f,1.f-float(Normal.Z))*FMath::SmoothStep(9000.f,22000.f,Z);
            const float Alpine=FMath::SmoothStep(17300.f,31600.f,Z);
            const float Wood=FMath::SmoothStep(.43f,.68f,Valley::Woodland(X,Y))*(1.f-Alpine);
            const float LaunchGrass=GondolaLaunch::SurfaceBlend(X,Y);
            Colours.Emplace(Wood*(1.f-LaunchGrass),FMath::Max(Rock,Alpine*.85f)*(1.f-LaunchGrass),0,1);
            if(I<NX && J<NY)
            {
                const int32 A=I*(NY+1)+J,B=A+1,C=A+NY+1;
                Triangles.Append({A,B,C,B,C+1,C});
            }
        }
    Patch->CreateMeshSection_LinearColor(0,Vertices,Triangles,Normals,UV,Colours,{},true,false);
    Patch->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Meadow/M_AlpineSward.M_AlpineSward")));
    UE_LOG(LogTemp,Display,TEXT("GONDOLA_TERRAIN vertices=%d triangles=%d step_cm=250"),Vertices.Num(),Triangles.Num()/3);
}
