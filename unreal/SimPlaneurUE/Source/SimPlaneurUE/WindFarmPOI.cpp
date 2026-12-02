#include "WindFarmPOI.h"
#include "POISites.h"
#include "SlopeWorld.h"
#include "SlopeFlightPawn.h"
#include "ValleyAir.h"
#include "SceneContact.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
    const FName Generated(TEXT("WindFarmGenerated"));
    const FLinearColor Ivory(.76f,.78f,.75f),Concrete(.33f,.33f,.29f),Metal(.18f,.23f,.24f),
        Dark(.045f,.065f,.067f),Red(.68f,.035f,.018f),Green(.13f,.24f,.20f),
        Gravel(.30f,.275f,.215f),Ruts(.22f,.205f,.17f);

    // Match the rendered triangular ground, including the coarse valley grid.
    // Foundation clearance also checks the analytic flight/contact heightfield.
    double Ground(double X,double Y)
    {
        const double Step=ASlopeWorld::TerrainGridSpacing(X,Y);
        const double X0=FMath::FloorToDouble(X/Step)*Step,Y0=FMath::FloorToDouble(Y/Step)*Step;
        const double U=(X-X0)/Step,V=(Y-Y0)/Step;
        const double B=ASlopeWorld::TerrainVertexHeightCm(X0,Y0+Step),C=ASlopeWorld::TerrainVertexHeightCm(X0+Step,Y0);
        const bool Lower=U+V<=1.;
        const double Corner=Lower?ASlopeWorld::TerrainVertexHeightCm(X0,Y0):ASlopeWorld::TerrainVertexHeightCm(X0+Step,Y0+Step);
        const double DX=Lower?C-Corner:Corner-B,DY=Lower?B-Corner:Corner-C;
        return Lower?Corner+DX*U+DY*V:Corner+DX*(U-1.)+DY*(V-1.);
    }

    struct FMesh
    {
        TArray<FVector> V,N;
        TArray<int32> T;
        TArray<FVector2D> UV;
        TArray<FLinearColor> Colour;
        void Triangle(FVector A,FVector B,FVector C,FLinearColor Tint=FLinearColor::White)
        {
            const int32 I=V.Num();const FVector Normal=FVector::CrossProduct(B-A,C-A).GetSafeNormal();
            V.Append({A,B,C});N.Append({Normal,Normal,Normal});UV.Append({{.5,.5},{.5,.5},{.5,.5}});
            Colour.Append({Tint,Tint,Tint});T.Append({I,I+2,I+1});
        }
        void Quad(FVector A,FVector B,FVector C,FVector D)
        {Triangle(A,B,C);Triangle(A,C,D);}
        void SmoothQuad(const FVector* P,const FVector* Normal,const FQuat& Rotation=FQuat::Identity)
        {
            const int32 I=V.Num();
            for(int32 K=0;K<4;++K) {V.Add(Rotation.RotateVector(P[K]));N.Add(Rotation.RotateVector(Normal[K]));UV.Add({.5,.5});Colour.Add(FLinearColor::White);}
            T.Append({I,I+2,I+1,I,I+3,I+2});
        }
        void Frustum(FVector A,FVector B,double R0,double R1,int32 Sides=48)
        {
            const FVector Axis=(B-A).GetSafeNormal();FVector U,W;Axis.FindBestAxisVectors(U,W);W=-W;
            for(int32 I=0;I<Sides;++I)
            {
                const double P=I*UE_TWO_PI/Sides,Q=(I+1)*UE_TWO_PI/Sides;
                const FVector D=U*FMath::Cos(P)+W*FMath::Sin(P),E=U*FMath::Cos(Q)+W*FMath::Sin(Q);
                const double Slope=(R0-R1)/FMath::Max(1.,FVector::Distance(A,B));
                const FVector ND=(D+Axis*Slope).GetSafeNormal(),NE=(E+Axis*Slope).GetSafeNormal();
                const FVector Points[]={A+D*R0,A+E*R0,B+E*R1,B+D*R1},Normals[]={ND,NE,NE,ND};
                SmoothQuad(Points,Normals);
                Triangle(A,A+E*R0,A+D*R0);Triangle(B,B+D*R1,B+E*R1);
            }
        }
        void Ellipsoid(FVector C,FVector Size,FLinearColor Tint=FLinearColor::White,int32 Sides=20,int32 Rings=10)
        {
            const int32 Base=V.Num();
            for(int32 R=0;R<=Rings;++R) for(int32 S=0;S<=Sides;++S)
            {
                const double A=UE_PI*R/Rings,B=UE_TWO_PI*S/Sides;
                const FVector D(FMath::Sin(A)*FMath::Cos(B),FMath::Sin(A)*FMath::Sin(B),FMath::Cos(A));
                V.Add(C+D*Size);N.Add((D/Size).GetSafeNormal());UV.Add({.5,.5});Colour.Add(Tint);
                if(R<Rings && S<Sides)
                {const int32 I=Base+R*(Sides+1)+S,J=I+Sides+1;T.Append({I,I+1,J,I+1,J+1,J});}
            }
        }
        void BeaconHalo(FVector Centre,double Radius)
        {
            // Optical point-source representation. A camera-facing disc avoids
            // the view-dependent attenuation of several intersecting cards.
            // The inner region resolves the lamp; only the outer ring is a halo.
            constexpr double Rings[]={0.,.24,.58,1.};
            constexpr float Alphas[]={.9f,.78f,.28f,0.f};
            const FVector Normal=FVector::ForwardVector;
            auto Point=[&](int Ring,int Segment)
            {const double A=Segment*UE_TWO_PI/24.;return Centre+FVector(0,FMath::Cos(A),FMath::Sin(A))*(Radius*Rings[Ring]);};
            auto Face=[&](FVector A,FVector B,FVector C,float AA,float AB,float AC)
            {
                const int I=V.Num();V.Append({A,B,C});N.Append({Normal,Normal,Normal});
                UV.Append({{.5,.5},{.5,.5},{.5,.5}});
                Colour.Append({FLinearColor(1.f,.002f,0.f,AA),FLinearColor(1.f,.002f,0.f,AB),FLinearColor(1.f,.002f,0.f,AC)});
                T.Append({I,I+2,I+1});
            };
            for(int R=0;R<3;++R) for(int S=0;S<24;++S)
            {
                Face(Point(R,S),Point(R+1,S),Point(R+1,S+1),Alphas[R],Alphas[R+1],Alphas[R+1]);
                if(R>0) Face(Point(R,S),Point(R+1,S+1),Point(R,S+1),Alphas[R],Alphas[R+1],Alphas[R]);
            }
        }
    };

    class FBuilder
    {
    public:
        explicit FBuilder(AActor* InOwner):Owner(InOwner)
        {
            Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube"));
            Cylinder=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder"));
            Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial"));
        }
        bool Valid() const {return Cube && Cylinder && Base;}
        UMaterialInstanceDynamic* Paint(FName Name,FLinearColor Tint)
        {
            if(auto* Existing=Materials.Find(Name)) return *Existing;
            auto* M=UMaterialInstanceDynamic::Create(Base,Owner);M->SetVectorParameterValue(TEXT("Color"),Tint);
            Materials.Add(Name,M);return M;
        }
        USceneComponent* Node(FName Name,USceneComponent* Parent,FVector Position,FRotator Rotation={})
        {
            auto* C=NewObject<USceneComponent>(Owner);C->ComponentTags.Append({Generated,Name});
            C->SetupAttachment(Parent);C->SetMobility(EComponentMobility::Movable);
            C->SetRelativeLocationAndRotation(Position,Rotation);C->RegisterComponent();return C;
        }
        UProceduralMeshComponent* Shape(USceneComponent* Parent,const TArray<FMesh>& Sections,
            const TArray<UMaterialInterface*>& Paints,FName Tag,bool Solid,EComponentMobility::Type Mobility=EComponentMobility::Static)
        {
            auto* C=NewObject<UProceduralMeshComponent>(Owner);C->SetupAttachment(Parent);C->SetMobility(Mobility);
            C->ComponentTags.Append({Generated,Tag});C->SetCanEverAffectNavigation(false);
            C->bUseAsyncCooking=false;C->bUseComplexAsSimpleCollision=true;
            if(Solid) SceneContact::Solid(C,TEXT("wind_turbine")); else C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            for(int32 I=0;I<Sections.Num();++I)
            {
                const auto& S=Sections[I];C->CreateMeshSection_LinearColor(I,S.V,S.T,S.N,S.UV,S.Colour,{},Solid);
                C->SetMaterial(I,Paints[I]);
            }
            C->SetCullDistance(0.);C->RegisterComponent();return C;
        }
        void Box(USceneComponent* Parent,FName Name,UMaterialInterface* Mat,FVector P,FVector Size,
            FRotator Rotation={},bool Solid=true,bool Air=false)
        {
            auto* C=Batch(Parent,Name,Mat,false,Solid,Air);
            C->AddInstance(FTransform(Rotation,P,Size/100.));
        }
        void Tube(USceneComponent* Parent,FName Name,UMaterialInterface* Mat,FVector A,FVector B,double Diameter,bool Solid=true)
        {
            const FVector D=B-A;if(D.IsNearlyZero()) return;
            Batch(Parent,Name,Mat,true,Solid,false)->AddInstance(FTransform(FQuat::FindBetweenNormals(FVector::UpVector,D.GetSafeNormal()),
                (A+B)*.5,FVector(Diameter,Diameter,D.Size())/100.));
        }
        void Label(USceneComponent* Parent,const FString& Text,FVector P,FRotator Rotation,float Size,FColor Tint)
        {
            auto* C=NewObject<UTextRenderComponent>(Owner);C->SetupAttachment(Parent);C->SetMobility(Parent->Mobility);
            C->ComponentTags.Add(Generated);C->SetText(FText::FromString(Text));C->SetHorizontalAlignment(EHTA_Center);
            C->SetVerticalAlignment(EVRTA_TextCenter);C->SetWorldSize(Size);C->SetTextRenderColor(Tint);
            C->SetRelativeLocationAndRotation(P,Rotation);C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            C->SetCastShadow(false);C->SetCullDistance(160000.);C->RegisterComponent();
        }
    private:
        UInstancedStaticMeshComponent* Batch(USceneComponent* Parent,FName Name,UMaterialInterface* Mat,bool Round,bool Solid,bool Air)
        {
            const FString Key=FString::Printf(TEXT("%p_%s_%d_%d_%d"),Parent,*Name.ToString(),Round,Solid,Air);
            if(auto* Found=Batches.Find(Key)) return *Found;
            auto* C=NewObject<UInstancedStaticMeshComponent>(Owner);C->SetupAttachment(Parent);C->SetMobility(Parent->Mobility);
            C->ComponentTags.Append({Generated,Name});if(Air) C->ComponentTags.Add(TEXT("FlowSolid"));
            C->SetStaticMesh(Round?Cylinder:Cube);C->SetMaterial(0,Mat);C->SetCanEverAffectNavigation(false);
            if(Solid) SceneContact::Solid(C,TEXT("wind_turbine"));else C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            C->SetCullDistances(220000,280000);C->RegisterComponent();Batches.Add(Key,C);return C;
        }
        AActor* Owner;
        UStaticMesh* Cube=nullptr;UStaticMesh* Cylinder=nullptr;UMaterialInterface* Base=nullptr;
        TMap<FName,UMaterialInstanceDynamic*> Materials;
        TMap<FString,UInstancedStaticMeshComponent*> Batches;
    };

    struct FBladeSection {double R,Chord,Thickness,Twist,Sweep,Prebend;};
    constexpr FBladeSection BladeSections[]={
        {130,145,.45,16,0,0},{240,205,.35,15,5,0},{420,320,.28,13,30,0},
        {650,385,.25,11,55,0},{900,365,.23,9,75,0},{1200,325,.21,7,75,4},
        {1600,278,.18,5.5,60,12},{2000,230,.16,4,35,25},{2400,185,.14,3,-2,45},
        {2800,145,.13,2.3,-45,68},{2960,125,.12,2,-66,80},{3140,105,.11,1.8,-93,96},
        {3320,82,.105,1.5,-130,115},{3450,43,.10,1.1,-165,136},{3500,10,.10,.8,-180,149}};
    constexpr int32 ProfilePoints=32;
    FVector BladePoint(int32 Section,int32 K)
    {
        const auto& S=BladeSections[Section];K=(K+ProfilePoints)%ProfilePoints;
        const bool Upper=K<=ProfilePoints/2;
        const double U=.5*(1.-FMath::Cos(UE_PI*(Upper?K:ProfilePoints-K)/(ProfilePoints/2)));
        // Closed trailing edge and a mildly cambered, thick root airfoil.
        const double Thickness=5.*S.Thickness*(.2969*FMath::Sqrt(U)-.1260*U-.3516*U*U+.2843*U*U*U-.1036*U*U*U*U)*S.Chord;
        const double X=(Upper?Thickness:-Thickness)+.018*S.Chord*FMath::Sin(UE_PI*U),Y=(U-.25)*S.Chord;
        const double A=FMath::DegreesToRadians(S.Twist);
        return {S.Prebend+X*FMath::Cos(A)-Y*FMath::Sin(A),S.Sweep+X*FMath::Sin(A)+Y*FMath::Cos(A),S.R};
    }
    FVector BladeNormal(int32 Section,int32 K)
    {
        const FVector Around=BladePoint(Section,K+1)-BladePoint(Section,K-1);
        const FVector Span=BladePoint(FMath::Min(Section+1,int32(UE_ARRAY_COUNT(BladeSections))-1),K)
            -BladePoint(FMath::Max(Section-1,0),K);
        return FVector::CrossProduct(Around,Span).GetSafeNormal();
    }
    TArray<FMesh> RotorGeometry()
    {
        TArray<FMesh> Result;Result.SetNum(2);
        for(int32 Blade=0;Blade<3;++Blade)
        {
            const FQuat Rotation(FVector::ForwardVector,Blade*UE_TWO_PI/3.);
            for(int32 S=0;S<int32(UE_ARRAY_COUNT(BladeSections))-1;++S)
            {
                const double R=(BladeSections[S].R+BladeSections[S+1].R)*.5;
                auto& Mesh=Result[(R>=2960. && R<3140.) || R>=3320.?1:0];
                for(int32 K=0;K<ProfilePoints;++K)
                {
                    const FVector P[]={BladePoint(S,K),BladePoint(S,K+1),BladePoint(S+1,K+1),BladePoint(S+1,K)};
                    const FVector N[]={BladeNormal(S,K),BladeNormal(S,K+1),BladeNormal(S+1,K+1),BladeNormal(S+1,K)};
                    Mesh.SmoothQuad(P,N,Rotation);
                }
            }
            for(int End:{0,int32(UE_ARRAY_COUNT(BladeSections))-1})
            {
                FVector Centre=FVector::ZeroVector;
                for(int K=0;K<ProfilePoints;++K) Centre+=BladePoint(End,K)/ProfilePoints;
                for(int K=0;K<ProfilePoints;++K)
                    Result[End?1:0].Triangle(Rotation.RotateVector(Centre),Rotation.RotateVector(BladePoint(End,End?K:K+1)),
                        Rotation.RotateVector(BladePoint(End,End?K+1:K)));
            }
        }
        // Rotor spinner is part of the same rotating assembly, with no disc
        // filling the spaces between the actual blades.
        Result[0].Ellipsoid({95,0,0},{210,137,137});
        return Result;
    }
    FMesh NacelleGeometry()
    {
        FMesh Mesh;
        struct FSection {double X,Y,Z;};
        const FSection Sections[]={{-490,128,112},{-435,185,155},{-165,195,168},{170,173,142},{290,113,105}};
        auto Point=[&](int S,int K)
        {
            const auto& Q=Sections[S];const double Corner=35.;
            const FVector2D Ring[]={{-Q.Y+Corner,-Q.Z},{Q.Y-Corner,-Q.Z},{Q.Y,-Q.Z+Corner},{Q.Y,Q.Z-Corner},
                {Q.Y-Corner,Q.Z},{-Q.Y+Corner,Q.Z},{-Q.Y,Q.Z-Corner},{-Q.Y,-Q.Z+Corner}};
            return FVector(Q.X,Ring[K%8].X,Ring[K%8].Y);
        };
        for(int S=0;S<int32(UE_ARRAY_COUNT(Sections))-1;++S) for(int K=0;K<8;++K)
            Mesh.Quad(Point(S,K),Point(S,K+1),Point(S+1,K+1),Point(S+1,K));
        for(int K=0;K<8;++K)
        {
            Mesh.Triangle({Sections[0].X,0,0},Point(0,K+1),Point(0,K));
            Mesh.Triangle({Sections[4].X,0,0},Point(4,K),Point(4,K+1));
        }
        return Mesh;
    }

    void GroundDisc(FMesh& Mesh,FVector2D Centre,double Radius)
    {
        constexpr int Rings=8,Sides=48;
        auto P=[&](int R,int S)
        {
            const FVector2D XY=Centre+FVector2D(FMath::Cos(S*UE_TWO_PI/Sides),FMath::Sin(S*UE_TWO_PI/Sides))*(Radius*R/Rings);
            return FVector(XY,Ground(XY.X,XY.Y)+3.);
        };
        for(int R=0;R<Rings;++R) for(int S=0;S<Sides;++S)
            if(R==0) Mesh.Triangle(P(0,S),P(1,S),P(1,S+1));
            else Mesh.Quad(P(R,S),P(R+1,S),P(R+1,S+1),P(R,S+1));
    }
    void GroundStrip(FMesh& Mesh,FVector2D A,FVector2D B,double HalfWidth,double Offset=0.,double Height=3.)
    {
        const FVector2D D=B-A,Side(-D.Y,D.X),Unit=Side.GetSafeNormal();
        const int Count=FMath::Max(1,FMath::CeilToInt(D.Size()/250.));
        auto P=[&](int I,double Across)
        {
            const FVector2D XY=A+D*(double(I)/Count)+Unit*(Offset+Across);
            return FVector(XY,Ground(XY.X,XY.Y)+Height);
        };
        for(int I=0;I<Count;++I)
        {
            // Centre seam follows terrain even when a wide strip crosses a cell.
            Mesh.Quad(P(I,-HalfWidth),P(I+1,-HalfWidth),P(I+1,0),P(I,0));
            Mesh.Quad(P(I,0),P(I+1,0),P(I+1,HalfWidth),P(I,HalfWidth));
        }
    }
}

AWindFarmPOI::AWindFarmPOI()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickGroup=TG_PostPhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("WindFarmRoot")));
    RootComponent->SetMobility(EComponentMobility::Static);
    Tags.Append({TEXT("SceneAirObstacleOwner"),TEXT("WindFarmPOI")});
}

void AWindFarmPOI::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    // Reconstruction may run more than once in the editor. Remove only parts
    // owned by this generator; never duplicate rotors, lights or collision.
    auto Previous=GetComponentsByTag(UActorComponent::StaticClass(),Generated);
    for(int I=Previous.Num()-1;I>=0;--I) Previous[I]->DestroyComponent();
    Machines.Reset();PreviousWeatherSeconds=-1.;CurrentRPM=0.;BeaconLevel=0.;BeaconPhase=0.;
    BuildSite();
}

void AWindFarmPOI::BuildSite()
{
    FBuilder B(this);if(!ensure(B.Valid())) return;
    auto* White=B.Paint(TEXT("TowerIvory"),Ivory);auto* Steel=B.Paint(TEXT("Steel"),Metal);
    auto* Black=B.Paint(TEXT("Joint"),Dark);auto* Crimson=B.Paint(TEXT("BladeWarning"),Red);
    auto* Cement=B.Paint(TEXT("Concrete"),Concrete);auto* Olive=B.Paint(TEXT("ServiceGreen"),Green);
    auto* GravelPaint=B.Paint(TEXT("Gravel"),Gravel);auto* TrackPaint=B.Paint(TEXT("TyreTracks"),Ruts);
    auto* GlowBase=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Meadow/Weather/M_Lightning"));
    const auto Rotor=RotorGeometry();const auto Nacelle=NacelleGeometry();
    const auto Weather=ValleyAir::Settings();
    const auto& Track=POISites::WindFarmTrack();
    FMesh Roads,Tyres;
    for(int I=1;I<Track.Num();++I)
    {
        GroundStrip(Roads,FVector2D(Track[I-1]),FVector2D(Track[I]),250.);
        for(double Lane:{-125.,125.}) GroundStrip(Tyres,FVector2D(Track[I-1]),FVector2D(Track[I]),24.,Lane,4.);
    }
    GroundDisc(Roads,FVector2D(POISites::WindFarmAccess()),1200.);

    for(int32 I=0;I<3;++I)
    {
        const FVector2D Centre(POISites::TurbineCentre(I));
        double High=-UE_BIG_NUMBER,Low=UE_BIG_NUMBER;
        for(int S=0;S<24;++S)
        {
            const FVector2D P=Centre+FVector2D(FMath::Cos(S*UE_TWO_PI/24.),FMath::Sin(S*UE_TWO_PI/24.))*590.;
            const double Rendered=Ground(P.X,P.Y),Analytic=ASlopeWorld::TerrainHeightCm(P.X,P.Y);
            High=FMath::Max(High,FMath::Max(Rendered,Analytic));Low=FMath::Min(Low,FMath::Min(Rendered,Analytic));
        }
        const double Floor=High+35.;
        GroundDisc(Roads,Centre,1200.);
        FMesh Foundation;Foundation.Frustum(FVector(Centre,Low-85.),FVector(Centre,Floor),590.,550.,64);
        B.Shape(RootComponent,{Foundation},{Cement},TEXT("WindTurbineFoundation"),true);
        FMesh Tower;Tower.Frustum(FVector(Centre,Floor),FVector(Centre,Floor+7100.),210.,123.,64);
        auto* TowerMesh=B.Shape(RootComponent,{Tower},{White},TEXT("WindTurbineTower"),true);
        TowerMesh->ComponentTags.Add(TEXT("FlowSolid"));
        FMesh Collars;
        for(double Z:{1750.,3500.,5250.})
        {
            const double Radius=FMath::Lerp(210.,123.,Z/7100.);
            Collars.Frustum(FVector(Centre,Floor+Z-2.),FVector(Centre,Floor+Z+2.),Radius+1.8,Radius+1.8,64);
        }
        B.Shape(RootComponent,{Collars},{Steel},TEXT("WindTurbineSeams"),false);
        const FVector2D TowardAccess=Track.IsValidIndex(I+1)?FVector2D(Track[I+1])-Centre:FVector2D(POISites::WindFarmAccess())-Centre;
        const double DoorYaw=FMath::RadiansToDegrees(FMath::Atan2(TowardAccess.Y,TowardAccess.X));
        const FTransform DoorFrame(FRotator(0,DoorYaw,0),FVector(Centre,Floor));
        auto DoorPoint=[&](FVector P){return DoorFrame.TransformPosition(P);};
        B.Box(RootComponent,TEXT("ServiceDoorFrame"),Steel,DoorPoint({214,0,143}),{13,132,268},FRotator(0,DoorYaw,0));
        B.Box(RootComponent,TEXT("ServiceDoor"),Olive,DoorPoint({222,0,143}),{8,111,248},FRotator(0,DoorYaw,0));
        B.Box(RootComponent,TEXT("DoorHandle"),Steel,DoorPoint({230,39,125}),{14,7,25},FRotator(0,DoorYaw,0));
        B.Label(RootComponent,FString::Printf(TEXT("T–%02d"),I+1),DoorPoint({225,0,330}),FRotator(0,DoorYaw,0),46,FColor(54,74,76));
        const FVector2D StepXY(DoorPoint({500,0,0}));
        const double Outside=Ground(StepXY.X,StepXY.Y),Rise=FMath::Max(0.,Floor+24.-Outside);
        const int32 Steps=FMath::Clamp(FMath::CeilToInt(Rise/18.),2,14);
        for(int Step=0;Step<Steps;++Step)
        {
            const double Z=Floor+24.-Step*FMath::Max(14.,Rise/Steps);
            const FVector Top=DoorPoint({260.+Step*30.,0,Z-Floor});
            const double Bottom=Ground(Top.X,Top.Y)-15.;
            B.Box(RootComponent,TEXT("AccessSteps"),Cement,{Top.X,Top.Y,(Z+Bottom)*.5},{32,145,FMath::Max(8.,Z-Bottom)},FRotator(0,DoorYaw,0));
        }
        for(int Side:{-1,1})
        {
            const FVector A=DoorPoint({260,Side*78.,115}),Last=DoorPoint({260.+(Steps-1)*30.,Side*78.,115.-Rise});
            B.Tube(RootComponent,TEXT("StairRails"),Steel,A,Last,5.);
            B.Tube(RootComponent,TEXT("StairPosts"),Steel,A-FVector(0,0,95),A,5.);
            B.Tube(RootComponent,TEXT("StairPosts"),Steel,Last-FVector(0,0,95),Last,5.);
        }
        FMachine Machine;Machine.Foot=FVector(Centre,Floor);Machine.Bearing=Weather.WindFromDegrees;Machine.Angle=17.+I*101.;
        auto* Yaw=B.Node(TEXT("WindTurbineYaw"),RootComponent,Machine.Foot+FVector(0,0,HubHeightCm),FRotator(0,Machine.Bearing,0));
        Machine.Yaw=Yaw;
        auto* NacelleMesh=B.Shape(Yaw,{Nacelle},{White},TEXT("WindTurbineNacelle"),true,EComponentMobility::Movable);
        NacelleMesh->ComponentTags.Add(TEXT("FlowSolid"));
        FMesh Bearing;Bearing.Frustum({245,0,0},{342,0,0},127.,130.,32);
        B.Shape(Yaw,{Bearing},{Black},TEXT("WindTurbineHubBearing"),true,EComponentMobility::Movable);
        auto* RotorMesh=B.Shape(Yaw,Rotor,{White,Crimson},TEXT("WindTurbineRotor"),true,EComponentMobility::Movable);
        RotorMesh->SetRelativeLocationAndRotation({345,0,0},FRotator(4.,0,Machine.Angle));Machine.Rotor=RotorMesh;
        for(int Side:{-1,1})
        {
            for(int Vent=0;Vent<9;++Vent)
                B.Box(Yaw,TEXT("NacelleVent"),Black,{-360.+Vent*27.,Side*188.,-65},{12,4,85},{},false);
            B.Label(Yaw,TEXT("ÇA PLANE !"),{-80,Side*197.,45},FRotator(0,Side*90.,0),30,FColor(39,70,77));
        }
        B.Box(Yaw,TEXT("ServiceHatch"),Steel,{-225,0,168},{180,150,9},{},false);
        for(int Side:{-1,1})
        {
            B.Tube(Yaw,TEXT("RoofRail"),Steel,{-390,Side*130.,182},{-75,Side*130.,182},5.,false);
            for(double X:{-390.,-75.}) B.Tube(Yaw,TEXT("RoofRailPosts"),Steel,{X,Side*130.,145},{X,Side*130.,182},5.,false);
        }
        B.Tube(Yaw,TEXT("AnemometerMast"),Steel,{-350,0,175},{-350,0,300},8.,false);
        B.Tube(Yaw,TEXT("AnemometerArm"),Black,{-350,-55,285},{-350,55,285},7.,false);
        for(int Side:{-1,1}) B.Box(Yaw,TEXT("AnemometerSensor"),Black,{-350,Side*55.,288},{22,26,18},{},false);
        B.Tube(Yaw,TEXT("BeaconBase"),Black,{60,0,145},{60,0,205},48.,false);
        FMesh Beacon;Beacon.Ellipsoid(FVector::ZeroVector,{32,32,30},FLinearColor(1.f,.012f,.003f,1.f),16,8);
        auto* Glow=UMaterialInstanceDynamic::Create(GlowBase?GlowBase:White,this);
        Glow->SetScalarParameterValue(TEXT("Brightness"),0.);Glow->SetVectorParameterValue(TEXT("Color"),Red);
        auto* BeaconMesh=B.Shape(Yaw,{Beacon},{Glow},TEXT("WindTurbineBeacon"),false,EComponentMobility::Movable);
        BeaconMesh->SetRelativeLocation({60,0,230});
        BeaconMesh->SetCastShadow(false);Machine.Beacon=BeaconMesh;Machine.Glow=Glow;
        FMesh OpticalHalo;OpticalHalo.BeaconHalo(FVector::ZeroVector,1.);
        auto* Halo=B.Shape(Yaw,{OpticalHalo},{Glow},TEXT("WindTurbineBeaconHalo"),false,EComponentMobility::Movable);
        Halo->SetRelativeLocation({60,0,230});Halo->SetCastShadow(false);Halo->SetReceivesDecals(false);
        Machine.BeaconHalo=Halo;
        auto* Light=NewObject<UPointLightComponent>(this);Light->SetupAttachment(Yaw);Light->SetMobility(EComponentMobility::Movable);
        Light->ComponentTags.Add(Generated);Light->SetRelativeLocation({60,0,230});Light->SetLightColor({1.f,.01f,.002f});
        Light->SetIntensity(0.);Light->SetAttenuationRadius(900.);Light->SetSourceRadius(25.);Light->SetCastShadows(false);
        Light->RegisterComponent();Machine.Light=Light;
        Machines.Add(Machine);
    }
    B.Shape(RootComponent,{Roads,Tyres},{GravelPaint,TrackPaint},TEXT("WindFarmAccessTrack"),false);

    // A small service enclosure at the actual access point, keeping the main
    // track outside the fence. The cabinet has a slab, vents and warning marks.
    const FVector2D Entry(POISites::WindFarmAccess());
    const FVector2D Forward=Track.Num()>1?(FVector2D(Track[1])-Entry).GetSafeNormal():FVector2D(1,0);
    const double Yaw=FMath::RadiansToDegrees(FMath::Atan2(Forward.Y,Forward.X));
    const FTransform ServiceFrame(FRotator(0,Yaw,0),FVector(Entry,Ground(Entry.X,Entry.Y)));
    auto Service=[&](FVector P){return ServiceFrame.TransformPosition(P);};
    const FVector Cabinet=Service({-350,460,0});
    double PadTop=Ground(Cabinet.X,Cabinet.Y)+20.;
    for(int X:{-1,1}) for(int Y:{-1,1})
    {
        const FVector Corner=Cabinet+ServiceFrame.GetRotation().RotateVector({X*280.,Y*170.,0});
        PadTop=FMath::Max(PadTop,Ground(Corner.X,Corner.Y)+20.);
    }
    B.Box(RootComponent,TEXT("TransformerSlab"),Cement,{Cabinet.X,Cabinet.Y,PadTop-18},{590,380,36},FRotator(0,Yaw,0));
    B.Box(RootComponent,TEXT("WindFarmTransformer"),Olive,{Cabinet.X,Cabinet.Y,PadTop+135},{520,310,270},FRotator(0,Yaw,0),true,true);
    B.Box(RootComponent,TEXT("TransformerRoof"),Steel,{Cabinet.X,Cabinet.Y,PadTop+278},{550,338,15},FRotator(0,Yaw,0));
    auto CabinetPoint=[&](FVector P){return FVector(Cabinet.X,Cabinet.Y,PadTop)+ServiceFrame.GetRotation().RotateVector(P);};
    for(int Side:{-1,1})
    {
        B.Box(RootComponent,TEXT("TransformerDoor"),Steel,CabinetPoint({Side*125.,-159,138}),{220,7,230},FRotator(0,Yaw,0));
        for(int V=0;V<10;++V) B.Box(RootComponent,TEXT("TransformerVents"),Black,CabinetPoint({Side*125.,-164,170.+V*6.}),{165,4,2.},FRotator(0,Yaw,0),false);
        B.Box(RootComponent,TEXT("TransformerHandle"),Black,CabinetPoint({Side*25.,-169,115}),{5,8,25},FRotator(0,Yaw,0),false);
    }
    auto* Warning=B.Paint(TEXT("Warning"),FLinearColor(.87f,.60f,.05f));
    B.Box(RootComponent,TEXT("ElectricalWarning"),Warning,CabinetPoint({0,-166,235}),{48,4,34},FRotator(0,Yaw,0),false);
    B.Label(RootComponent,TEXT("!"),CabinetPoint({0,-170,235}),FRotator(0,Yaw-90.,0),26,FColor(18,25,22));
    auto FencePoint=[&](double X,double Y,double Z)
    {FVector P=Service({X,Y,0});P.Z=Ground(P.X,P.Y)+Z;return P;};
    auto Fence=[&](FVector2D A,FVector2D End)
    {
        const int Posts=FMath::Max(1,FMath::CeilToInt(FVector2D::Distance(A,End)/190.));
        for(int P=0;P<=Posts;++P)
        {
            const FVector2D Q=FMath::Lerp(A,End,double(P)/Posts);
            B.Tube(RootComponent,TEXT("ServiceFencePosts"),Steel,FencePoint(Q.X,Q.Y,-25),FencePoint(Q.X,Q.Y,175),7.);
        }
        for(double H:{30.,65.,100.,135.,170.})
            B.Tube(RootComponent,TEXT("ServiceFenceWires"),Steel,FencePoint(A.X,A.Y,H),FencePoint(End.X,End.Y,H),2.2,false);
    };
    Fence({-760,220},{100,220});Fence({-760,220},{-760,760});Fence({-760,760},{100,760});
    Fence({100,220},{100,350});Fence({100,600},{100,760});
    // The 2.5 m entrance is visually and physically open.
    const FVector Sign=Service({-650,-470,0});const double SignZ=Ground(Sign.X,Sign.Y);
    const FQuat SignRotation=FRotator(0,Yaw+180.,0).Quaternion();
    for(int Side:{-1,1})
    {
        const FVector Q=Sign+SignRotation.RotateVector({0,Side*165.,0});
        B.Tube(RootComponent,TEXT("ParkSignPosts"),Steel,{Q.X,Q.Y,Ground(Q.X,Q.Y)-30.},{Q.X,Q.Y,SignZ+260.},9.);
    }
    B.Box(RootComponent,TEXT("ParkSign"),Olive,{Sign.X,Sign.Y,SignZ+208.},{14,390,105},FRotator(0,Yaw+180.,0));
    B.Label(RootComponent,TEXT("PARC ÉOLIEN"),FVector(Sign.X,Sign.Y,SignZ+228.)+SignRotation.RotateVector({9,0,0}),FRotator(0,Yaw+180.,0),34,FColor(226,230,212));
    B.Label(RootComponent,TEXT("PISTE DE MAINTENANCE"),FVector(Sign.X,Sign.Y,SignZ+187.)+SignRotation.RotateVector({9,0,0}),FRotator(0,Yaw+180.,0),18,FColor(203,215,194));
    UE_LOG(LogTemp,Display,TEXT("WIND_FARM ready turbines=%d hub_height_m=72 rotor_diameter_m=70 access_segments=%d"),Machines.Num(),FMath::Max(0,Track.Num()-1));
}

FVector AWindFarmPOI::TurbineHub(int32 Index) const
{
    return Machines.IsValidIndex(Index) && Machines[Index].Rotor.IsValid()?Machines[Index].Rotor->GetComponentLocation():GetActorLocation();
}

void AWindFarmPOI::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);if(Machines.Num()!=3 || !GetWorld()) return;
    if(!Pilot.IsValid()) if(auto* PC=GetWorld()->GetFirstPlayerController()) Pilot=Cast<ASlopeFlightPawn>(PC->GetPawn());
    const double Seconds=Pilot.IsValid()?Pilot->GetWeatherSeconds():GetWorld()->GetTimeSeconds();
    // The pawn can open the menu earlier in this frame, after its weather clock
    // advanced. Discard that final delta rather than moving a rotor after pause.
    if(Pilot.IsValid() && Pilot->IsMenuOpen()) {PreviousWeatherSeconds=Seconds;return;}
    const double Dt=PreviousWeatherSeconds<0. || Seconds<PreviousWeatherSeconds?0.:FMath::Clamp(Seconds-PreviousWeatherSeconds,0.,.10);
    PreviousWeatherSeconds=Seconds;
    const auto W=ValleyAir::Settings();
    // A bounded visual operating curve with cut-in and rotor inertia. This does
    // not add a thrust disc or fictitious aerodynamic force to the aircraft.
    const double HubWind=FMath::Max(0.,W.WindSpeedMps)*1.4;
    const double TargetRPM=FMath::SmoothStep(2.5,5.,HubWind)*FMath::Min(14.,5.+.7*HubWind);
    CurrentRPM=FMath::FInterpTo(CurrentRPM,TargetRPM,Dt,.45);
    const double Night=1.-FMath::SmoothStep(-.045,.12,ValleyAir::SunDirection(W.SolarMinutes).Z);
    BeaconPhase=FMath::Fmod(Seconds,2.);if(BeaconPhase<0.) BeaconPhase+=2.;
    const double Pulse=FMath::SmoothStep(0.,.08,BeaconPhase)*(1.-FMath::SmoothStep(.58,.72,BeaconPhase));
    BeaconLevel=Night*Pulse;
    FVector Eye=FVector::ZeroVector;
    double Fov=75.;int32 ViewportWidth=1600,ViewportHeight=1000;
    if(auto* PC=GetWorld()->GetFirstPlayerController())
    {
        FRotator CameraRotation;PC->GetPlayerViewPoint(Eye,CameraRotation);
        PC->GetViewportSize(ViewportWidth,ViewportHeight);
        if(PC->PlayerCameraManager) Fov=PC->PlayerCameraManager->GetFOVAngle();
    }
    for(int32 I=0;I<Machines.Num();++I)
    {
        auto& M=Machines[I];
        const double Turn=FMath::FindDeltaAngleDegrees(M.Bearing,W.WindFromDegrees);
        if(HubWind>.5) M.Bearing=FRotator::ClampAxis(M.Bearing+FMath::Clamp(Turn,-2.*Dt,2.*Dt));
        M.Angle=FRotator::ClampAxis(M.Angle+6.*CurrentRPM*Dt*(.985+.015*I));
        if(M.Yaw.IsValid()) M.Yaw->SetRelativeRotation(FRotator(0,M.Bearing,0));
        if(M.Rotor.IsValid()) M.Rotor->SetRelativeRotation(FRotator(4.,0,M.Angle));
        // The flight camera keeps a daylight manual exposure (-12.6 EV).
        // Strong emission is needed for a physical 64 cm lamp at kilometre range;
        // increasing point-light radius would merely light the surrounding world.
        if(M.Glow.IsValid()) M.Glow->SetScalarParameterValue(TEXT("Brightness"),float(80000.*BeaconLevel));
        if(M.Beacon.IsValid()) M.Beacon->SetVisibility(BeaconLevel>.002);
        if(M.BeaconHalo.IsValid() && M.Beacon.IsValid())
        {
            const FVector Lamp=M.Beacon->GetComponentLocation(),ToEye=Eye-Lamp;
            const double Distance=ToEye.Size();
            // About 3–4 pixels at the tested 1600 px width, with a hard 3 m
            // optical diameter limit. At close range the real globe is larger
            // on screen and the halo stays at the lamp's physical radius.
            const double PixelRadius=1.8;
            const double Radius=FMath::Clamp(2.*Distance*FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(Fov,20.,120.))*.5)
                *PixelRadius/FMath::Max(640,ViewportWidth),32.,150.);
            const FVector Direction=ToEye.GetSafeNormal();
            M.BeaconHalo->SetWorldLocationAndRotation(Lamp+Direction*35.,Direction.Rotation());
            M.BeaconHalo->SetWorldScale3D(FVector(Radius));
            M.BeaconHalo->SetVisibility(BeaconLevel>.002);
        }
        if(M.Light.IsValid()) M.Light->SetIntensity(float(45.*BeaconLevel));
    }
}
