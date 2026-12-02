#include "SlopeWorld.h"
#include "GondolaLaunch.h"
#include "SceneContact.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

void ASlopeWorld::BuildGondolaLaunch()
{
    auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube"));
    auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial"));
    if(!ensure(Cube && Base)) return;
    auto Paint=[&](FLinearColor Colour)
    {
        auto* M=UMaterialInstanceDynamic::Create(Base,this);
        M->SetVectorParameterValue(TEXT("Color"),Colour); return M;
    };
    auto* Timber=Paint({.25f,.13f,.055f});
    auto* Green=Paint({.025f,.105f,.10f});
    auto* Rim=Paint({.69f,.63f,.43f});
    const FVector2D Sign=GondolaLaunch::Point(-450.,900.);
    // A small sign stands behind and beside the pilot, outside the launch lane.
    const FVector TowardPilot=(FVector(GondolaLaunch::Pilot-Sign,0.)).GetSafeNormal();
    const FVector Across(-TowardPilot.Y,TowardPilot.X,0.);
    const FRotator Bearing=TowardPilot.Rotation();
    const FVector Ground=GondolaLaunch::Ground(Sign.X,Sign.Y);
    auto Part=[&](FVector Centre,FVector Size,UMaterialInterface* Material)
    {
        auto* C=NewObject<UStaticMeshComponent>(this);
        C->SetupAttachment(GetRootComponent()); C->SetMobility(EComponentMobility::Static);
        C->SetStaticMesh(Cube); C->SetMaterial(0,Material);
        C->SetRelativeLocationAndRotation(Centre,Bearing);
        C->SetRelativeScale3D(Size/100.);
        SceneContact::Solid(C,TEXT("gondola"));
        C->ComponentTags.Add(TEXT("GondolaLaunchSign")); C->RegisterComponent();
    };
    const double Top=Ground.Z+170.;
    for(int Side:{-1,1})
    {
        FVector Foot=Ground+Across*(Side*62.);
        Foot=GondolaLaunch::Ground(Foot.X,Foot.Y)-FVector(0,0,12.);
        Part(FVector(Foot.X,Foot.Y,(Foot.Z+Top)*.5),{9,9,Top-Foot.Z},Timber);
    }
    const FVector Board=Ground+FVector(0,0,141.);
    Part(Board,{10,176,66},Rim);
    Part(Board+TowardPilot*6.,{3,167,57},Green);
    auto Label=[&](const TCHAR* Words,double Z,float Size)
    {
        auto* C=NewObject<UTextRenderComponent>(this);
        C->SetupAttachment(GetRootComponent()); C->SetMobility(EComponentMobility::Static);
        C->SetText(FText::FromString(Words)); C->SetTextRenderColor(FColor(249,234,196));
        C->SetWorldSize(Size); C->SetHorizontalAlignment(EHTA_Center); C->SetVerticalAlignment(EVRTA_TextCenter);
        C->SetRelativeLocationAndRotation(Board+TowardPilot*8.+FVector(0,0,Z),Bearing);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision); C->SetCastShadow(false);
        C->ComponentTags.Add(TEXT("GondolaLaunchSign")); C->RegisterComponent();
    };
    Label(TEXT("05  /  SOMMET"),15.,17.);
    Label(TEXT("VOL DE PENTE"),-5.,15.);
    Label(TEXT("Départ vers la vallée"),-22.,9.);

    // The bench faces downhill beside the windsock, clear of the launch lane.
    // Keep its seat level and anchor each leg to the actual terrain triangles.
    auto* BenchFrame=Paint({.075f,.042f,.022f});
    auto* BenchBoards=Paint({.34f,.17f,.07f});
    const FRotator BenchBearing(0,GondolaLaunch::Heading,0);
    auto BenchPoint=[](double Ahead,double Side,double Z)
    {
        return FVector(GondolaLaunch::Bench+GondolaLaunch::Forward*Ahead+GondolaLaunch::Right*Side,Z);
    };
    auto BenchPart=[&](FVector Centre,FVector Size,UMaterialInterface* Material)
    {
        auto* C=NewObject<UStaticMeshComponent>(this);
        C->SetupAttachment(GetRootComponent()); C->SetMobility(EComponentMobility::Static);
        C->SetStaticMesh(Cube); C->SetMaterial(0,Material);
        C->SetRelativeLocationAndRotation(Centre,BenchBearing);
        C->SetRelativeScale3D(Size/100.);
        SceneContact::Solid(C,TEXT("bench"));
        C->ComponentTags.Add(TEXT("GondolaLaunchBench")); C->RegisterComponent();
    };
    double BenchGround=-BIG_NUMBER;
    for(int Rear:{-1,1}) for(int Side:{-1,1})
    {
        const FVector P=BenchPoint(Rear*18.,Side*72.,0.);
        BenchGround=FMath::Max(BenchGround,GondolaLaunch::Ground(P.X,P.Y).Z);
    }
    const double Seat=BenchGround+48.;
    for(int Side:{-1,1})
    {
        for(int Rear:{-1,1})
        {
            FVector P=BenchPoint(Rear*18.,Side*72.,0.);
            const double Foot=GondolaLaunch::Ground(P.X,P.Y).Z-6.,LegTop=Rear<0?Seat+51.:Seat-4.;
            P.Z=(Foot+LegTop)*.5;
            BenchPart(P,{7,8,LegTop-Foot},BenchFrame);
        }
        BenchPart(BenchPoint(0.,Side*72.,Seat-5.),{48,8,7},BenchFrame);
    }
    for(int I=0;I<4;++I)
        BenchPart(BenchPoint(-18.+I*12.,0.,Seat),{11,185,4},BenchBoards);
    for(int I=0;I<3;++I)
        BenchPart(BenchPoint(-12.,0.,Seat+22.+I*12.),{4,185,10},BenchBoards);
    UE_LOG(LogTemp,Display,TEXT("GONDOLA_LAUNCH pilot_m=%.2f,%.2f heading=%.1f windsock_m=%.2f,%.2f"),
        GondolaLaunch::Pilot.X*.01,GondolaLaunch::Pilot.Y*.01,GondolaLaunch::Heading,
        GondolaLaunch::Sock.X*.01,GondolaLaunch::Sock.Y*.01);
}
