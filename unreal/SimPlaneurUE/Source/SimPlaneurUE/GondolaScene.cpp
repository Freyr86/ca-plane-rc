#include "SlopeWorld.h"
#include "GondolaRoute.h"
#include "GondolaStructures.h"
#include "SceneContact.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

void ASlopeWorld::BuildGondola()
{
    auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube"));
    auto* Cylinder=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder"));
    auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial"));
    if(!ensure(Cube && Cylinder && Base)) return;
    auto Batch=[&](const TCHAR* Name,UStaticMesh* Mesh,FLinearColor Colour,FName Tag,bool Solid=true)
    {
        auto* C=NewObject<UInstancedStaticMeshComponent>(this,FName(Name));
        C->SetupAttachment(GetRootComponent()); C->SetMobility(EComponentMobility::Static);
        C->SetStaticMesh(Mesh);
        auto* M=UMaterialInstanceDynamic::Create(Base,this); M->SetVectorParameterValue(TEXT("Color"),Colour);
        C->SetMaterial(0,M); C->ComponentTags.Add(TEXT("GeneratedScenery")); C->ComponentTags.Add(Tag);
        C->SetCanEverAffectNavigation(false);
        if(Solid) SceneContact::Solid(C,TEXT("gondola")); else C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->RegisterComponent(); return C;
    };
    auto* Pads=Batch(TEXT("GondolaConcreteFeet"),Cube,{.32f,.31f,.28f},TEXT("GondolaPylon"));
    auto* Masts=Batch(TEXT("GondolaMasts"),Cylinder,{.27f,.31f,.31f},TEXT("GondolaPylon"));
    auto* Steel=Batch(TEXT("GondolaCrossheads"),Cube,{.085f,.115f,.12f},TEXT("GondolaPylon"));
    auto* Rims=Batch(TEXT("GondolaSheaves"),Cylinder,{.31f,.36f,.37f},TEXT("GondolaPylon"),false);
    auto* Rubber=Batch(TEXT("GondolaSheaveTyres"),Cylinder,{.024f,.031f,.032f},TEXT("GondolaPylon"),false);
    auto* Detail=Batch(TEXT("GondolaGalvanisedDetails"),Cylinder,{.44f,.48f,.48f},TEXT("GondolaPylon"),false);
    auto* Cable=Batch(TEXT("GondolaRope"),Cylinder,{.045f,.054f,.056f},TEXT("GondolaCable"));
    auto* Markings=Batch(TEXT("GondolaServiceMarks"),Cube,{.95f,.69f,.16f},TEXT("GondolaPylon"),false);
    auto Box=[](UInstancedStaticMeshComponent* C,FVector P,FVector Size,FQuat Rotation=FQuat::Identity)
    { C->AddInstance(FTransform(Rotation,P,Size/100.)); };
    auto Rod=[](UInstancedStaticMeshComponent* C,FVector A,FVector B,double Radius)
    {
        const FVector D=B-A;
        if(D.SizeSquared()<.001) return;
        C->AddInstance(FTransform(FQuat::FindBetweenNormals(FVector::UpVector,D.GetSafeNormal()),(A+B)*.5,
            FVector(Radius/50.,Radius/50.,D.Size()/100.)));
    };
    const FVector Along(Gondola::Forward,0), Across(Gondola::Right,0);
    const FQuat Bearing=Along.Rotation().Quaternion();
    const auto& Supports=Gondola::Route();
    int32 Pylons=0;
    auto Rollers=[&](FVector Centre,FVector Direction)
    {
        const FVector Up=FVector::CrossProduct(Direction,Across).GetSafeNormal();
        for(int Side:{-1,1})
        {
            const FVector Rail=Centre+Across*(Side*Gondola::TrackOffset)-Up*85.;
            Rod(Steel, Rail-Direction*150., Rail+Direction*150., 16.);
            for(int Wheel=0;Wheel<4;++Wheel)
            {
                const FVector Axle=Centre+Across*(Side*Gondola::TrackOffset)+Direction*((Wheel-1.5)*75.)-Up*32.;
                Rod(Rubber,Axle-Across*9.,Axle+Across*9.,32.);
                Rod(Rims,Axle-Across*12.,Axle-Across*9.,35.);
                Rod(Rims,Axle+Across*9.,Axle+Across*12.,35.);
                Rod(Detail,Axle-Across*21.,Axle+Across*21.,6.);
            }
        }
    };
    for(int32 I=1;I<Supports.Num()-1;++I)
    {
        const auto& P=Supports[I];
        if(P.IsStation) continue;
        ++Pylons;
        double Bottom=BIG_NUMBER,Top=-BIG_NUMBER;
        for(int X:{-1,1}) for(int Y:{-1,1})
        {
            const FVector Corner=P.Ground+Along*(X*105.)+Across*(Y*105.);
            const double Z=Gondola::SurfaceHeight(Corner.X,Corner.Y);
            Bottom=FMath::Min(Bottom,Z-35.); Top=FMath::Max(Top,Z+35.);
        }
        Box(Pads,{P.Ground.X,P.Ground.Y,(Top+Bottom)*.5},{210,210,Top-Bottom},Bearing);
        Box(Steel,{P.Ground.X,P.Ground.Y,Top+6},{114,114,12},Bearing);
        const FVector Foot(P.Ground.X,P.Ground.Y,Top+12.),Head(P.Cable.X,P.Cable.Y,P.Cable.Z-135.);
        for(int Part=0;Part<4;++Part)
        {
            const FVector A=FMath::Lerp(Foot,Head,Part/4.),B=FMath::Lerp(Foot,Head,(Part+1)/4.);
            Rod(Masts,A,B,33.-Part*4.);
            Rod(Detail,B-FVector(0,0,4),B+FVector(0,0,4),38.-Part*4.);
        }
        // Anchor bolts, service ladder and a small maintenance platform.
        for(int X:{-1,1}) for(int Y:{-1,1})
        {
            const FVector Bolt=Foot+Along*(X*42.)+Across*(Y*42.);
            Rod(Detail,Bolt-FVector(0,0,10),Bolt+FVector(0,0,14),4.5);
        }
        const FVector Rear=-Along*43.;
        for(int Side:{-1,1}) Rod(Detail,Foot+Rear+Across*(Side*24.),Head+Rear+Across*(Side*24.),2.5);
        for(double Z=Foot.Z+38.;Z<Head.Z;Z+=33.)
            Rod(Detail,FVector(Foot.X,Foot.Y,Z)+Rear-Across*24.,FVector(Foot.X,Foot.Y,Z)+Rear+Across*24.,2.);
        Box(Steel,Head-FVector(0,0,20),{36,680,38},Bearing);
        Box(Steel,Head-Along*78.-FVector(0,0,44),{130,175,7},Bearing);
        Box(Markings,Foot+Along*34.+FVector(0,0,120),{3,32,45},Bearing);
        const FVector Direction=(Supports[I+1].Cable-Supports[I-1].Cable).GetSafeNormal();
        Rollers(P.Cable,Direction);
        for(int Side:{-1,1})
            Rod(Detail,Head+Across*(Side*85.),P.Cable+Across*(Side*Gondola::TrackOffset)-FVector(0,0,85),8.);
    }
    for(int32 S=0;S<2;++S)
    {
        const auto& Station=Gondola::Station(S);
        GondolaVisual::BuildStation(this,FVector(Station.Centre,Station.FloorZ),FVector(Station.Forward,0),S==1);
        // Horizontal approach guides let the rope clear the station roof before
        // it climbs. Legs flank the pedestrian approach, never its centre.
        const FVector Guide=Station.Point(900,0,500);
        for(int Side:{-1,1})
        {
            const FVector Foot=Station.Point(900,Side*420.,-15.);
            Rod(Masts,Foot,Foot+FVector(0,0,425),16.);
            Box(Pads,Foot-FVector(0,0,20),{85,85,50},Bearing);
        }
        Box(Steel,Guide-FVector(0,0,90),{26,900,28},Bearing);
        Rollers(Guide,Along);
        // The half-turn behind each bullwheel connects the ascending/return ropes.
        FVector Last=Station.Point(0,Gondola::TrackOffset,500);
        for(int Seg=1;Seg<=40;++Seg)
        {
            const double A=UE_PI*Seg/40.;
            const FVector Next=Station.Point(-Gondola::TrackOffset*FMath::Sin(A),Gondola::TrackOffset*FMath::Cos(A),500);
            Rod(Cable,Last,Next,2.4); Last=Next;
        }
    }
    for(int32 Span=0;Span<Supports.Num()-1;++Span)
        for(int Side:{-1,1})
        {
            const int32 Segments=FMath::Max(12,FMath::CeilToInt(FVector::Distance(Supports[Span].Cable,Supports[Span+1].Cable)/160.));
            FVector Last=Gondola::CablePoint(Span,0,Side);
            for(int32 I=1;I<=Segments;++I)
            {
                const FVector Next=Gondola::CablePoint(Span,double(I)/Segments,Side);
                Rod(Cable,Last,Next,2.4); Last=Next;
            }
        }
    GondolaVisual::BuildCabin(this,Gondola::CabinAttachment(),Gondola::CableTangent(Gondola::CabinSpan,Gondola::CabinT));
    UE_LOG(LogTemp,Display,TEXT("GONDOLA_SCENE pylons=%d stations=2 cabins=1 static=1 horizontal_m=%.1f climb_m=%.1f rope_segments=%d"),
        Pylons,FVector2D::Distance(Gondola::Departure,Gondola::Arrival)*.01,
        (Gondola::Station(1).FloorZ-Gondola::Station(0).FloorZ)*.01,Cable->GetInstanceCount());
}
