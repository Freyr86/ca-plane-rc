#include "FarmPOI.h"
#include "POISites.h"
#include "SlopeWorld.h"
#include "SlopeFlightPawn.h"
#include "ValleyAir.h"
#include "SceneContact.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "StaticMeshResources.h"

namespace
{
    const FName Generated(TEXT("FarmGenerated"));
    const FLinearColor BarnRed(.38f,.027f,.018f),BarnLight(.46f,.038f,.022f),BarnDark(.27f,.019f,.013f),
        Ivory(.78f,.75f,.63f),Zinc(.38f,.41f,.40f),Steel(.11f,.14f,.14f),
        Gravel(.33f,.29f,.21f),Stone(.27f,.265f,.23f),Wood(.24f,.13f,.058f),
        Straw(.40f,.29f,.075f),Grain(.57f,.405f,.12f),Glass(.025f,.065f,.075f);

    // Match the triangles actually rendered in the surrounding terrain mesh.
    // In particular, the far valley has a coarser grid than the launch meadow.
    double RenderedHeight(double X,double Y)
    {
        const double Step=ASlopeWorld::TerrainGridSpacing(X,Y);
        const double X0=FMath::FloorToDouble(X/Step)*Step,Y0=FMath::FloorToDouble(Y/Step)*Step;
        const double U=(X-X0)/Step,V=(Y-Y0)/Step;
        const double B=ASlopeWorld::TerrainVertexHeightCm(X0,Y0+Step),C=ASlopeWorld::TerrainVertexHeightCm(X0+Step,Y0);
        const bool Lower=U+V<=1.;
        const double Corner=Lower?ASlopeWorld::TerrainVertexHeightCm(X0,Y0):ASlopeWorld::TerrainVertexHeightCm(X0+Step,Y0+Step);
        const double Dx=Lower?C-Corner:Corner-B,Dy=Lower?B-Corner:Corner-C;
        return Lower?Corner+Dx*U+Dy*V:Corner+Dx*(U-1.)+Dy*(V-1.);
    }
    FVector Ground(FVector Local)
    {
        FVector P=POISites::FarmPoint(Local);
        P.Z=RenderedHeight(P.X,P.Y)+Local.Z;
        return P;
    }
    FQuat FarmRotation() {return FRotator(0,POISites::FarmYaw(),0).Quaternion();}

    struct FShape
    {
        TArray<FVector> V,N;
        TArray<int32> T;
        TArray<FVector2D> UV;
        void Face(FVector A,FVector B,FVector C,bool TwoSided=false)
        {
            const int32 I=V.Num();
            const FVector Normal=FVector::CrossProduct(B-A,C-A).GetSafeNormal();
            V.Append({A,B,C});N.Append({Normal,Normal,Normal});UV.Append({{0,0},{1,0},{1,1}});
            T.Append({I,I+2,I+1});
            if(TwoSided)
            {
                V.Append({A,B,C});N.Append({-Normal,-Normal,-Normal});UV.Append({{0,0},{1,0},{1,1}});
                T.Append({I+3,I+4,I+5});
            }
        }
        void Quad(FVector A,FVector B,FVector C,FVector D,bool TwoSided=false)
        { Face(A,B,C,TwoSided);Face(A,C,D,TwoSided); }
    };

    // Ground overlays must preserve the terrain's B--C diagonal. Merely
    // evaluating four corner heights and drawing the other diagonal makes
    // gravel cut through a non-planar terrain cell. Use an aligned subdivision
    // of the terrain grid and clip each triangle to the requested footprint.
    // The farm lies on the 25 m valley grid; its 5 m subdivision keeps every
    // original diagonal as a union of edges, without lifting the whole yard.
    void GroundPatch(FShape& Shape,const TArray<FVector2D>& Boundary,double Clearance)
    {
        if(Boundary.Num()<3) return;
        FBox2D Bounds(ForceInit);
        for(const auto P:Boundary) Bounds+=P;
        double Step=FMath::Min(500.,double(ASlopeWorld::TerrainGridSpacing(Bounds.GetCenter().X,Bounds.GetCenter().Y)));
        for(const auto P:Boundary)
            Step=FMath::Min(Step,double(ASlopeWorld::TerrainGridSpacing(P.X,P.Y)));
        auto Clip=[&](TArray<FVector> Polygon)
        {
            for(int32 Edge=0;Edge<Boundary.Num() && !Polygon.IsEmpty();++Edge)
            {
                const FVector2D A=Boundary[Edge],B=Boundary[(Edge+1)%Boundary.Num()],D=B-A;
                auto Distance=[&](const FVector& P)
                {return D.X*(P.Y-A.Y)-D.Y*(P.X-A.X);};
                TArray<FVector> Inside;
                FVector Previous=Polygon.Last();double PreviousDistance=Distance(Previous);
                for(const FVector Current:Polygon)
                {
                    const double CurrentDistance=Distance(Current);
                    const bool WasInside=PreviousDistance>=-1.e-6,IsInside=CurrentDistance>=-1.e-6;
                    if(WasInside!=IsInside)
                    {
                        const double T=PreviousDistance/(PreviousDistance-CurrentDistance);
                        Inside.Add(FMath::Lerp(Previous,Current,FMath::Clamp(T,0.,1.)));
                    }
                    if(IsInside) Inside.Add(Current);
                    Previous=Current;PreviousDistance=CurrentDistance;
                }
                Polygon=MoveTemp(Inside);
            }
            for(int32 I=1;I+1<Polygon.Num();++I)
                if(FVector::CrossProduct(Polygon[I]-Polygon[0],Polygon[I+1]-Polygon[0]).SizeSquared()>.0001)
                    Shape.Face(Polygon[0],Polygon[I],Polygon[I+1]);
        };
        auto Point=[&](double X,double Y) {return FVector(X,Y,RenderedHeight(X,Y)+Clearance);};
        const double StartX=FMath::FloorToDouble(Bounds.Min.X/Step)*Step;
        const double StartY=FMath::FloorToDouble(Bounds.Min.Y/Step)*Step;
        for(double X=StartX;X<Bounds.Max.X;X+=Step) for(double Y=StartY;Y<Bounds.Max.Y;Y+=Step)
        {
            const FVector A=Point(X,Y),B=Point(X,Y+Step),C=Point(X+Step,Y),D=Point(X+Step,Y+Step);
            Clip({A,C,B});Clip({B,C,D});
        }
    }

    TArray<FVector2D> FarmRectangle(double MinX,double MinY,double MaxX,double MaxY)
    {
        return {FVector2D(POISites::FarmPoint({MinX,MinY,0})),FVector2D(POISites::FarmPoint({MaxX,MinY,0})),
            FVector2D(POISites::FarmPoint({MaxX,MaxY,0})),FVector2D(POISites::FarmPoint({MinX,MaxY,0}))};
    }

    void VerifyGroundPatch(const TCHAR* Name,const FShape& Shape,double Clearance)
    {
#if !UE_BUILD_SHIPPING
        double Min=UE_BIG_NUMBER,Max=-UE_BIG_NUMBER,MaxError=0.;
        for(int32 I=0;I<Shape.T.Num();I+=3)
        {
            const FVector A=Shape.V[Shape.T[I]],B=Shape.V[Shape.T[I+1]],C=Shape.V[Shape.T[I+2]];
            // A quad-corner-only check misses the original intersection bug.
            // Check triangle centroids and every edge midpoint instead.
            for(const FVector P:{(A+B+C)/3.,(A+B)*.5,(A+C)*.5,(B+C)*.5})
            {
                const double Height=P.Z-RenderedHeight(P.X,P.Y);
                Min=FMath::Min(Min,Height);Max=FMath::Max(Max,Height);
                MaxError=FMath::Max(MaxError,FMath::Abs(Height-Clearance));
            }
        }
        const bool Valid=!Shape.T.IsEmpty() && Min>0. && MaxError<.05;
        UE_LOG(LogTemp,Display,TEXT("FARM_SURFACE %s %s triangles=%d clearance_min_cm=%.5f clearance_max_cm=%.5f max_plane_error_cm=%.6f"),
            Name,Valid?TEXT("PASS"):TEXT("FAIL"),Shape.T.Num()/3,Min,Max,MaxError);
        if(!Valid) UE_LOG(LogTemp,Error,TEXT("Farm overlay %s does not follow the rendered terrain triangles."),Name);
#endif
    }

    UStaticMesh* WheatTuft(AActor& Owner,UMaterialInterface* Material)
    {
        // Each card depicts a whole group of individual stalks and ears. Their
        // roots and directions differ, so the bouquet has volume rather than
        // five planes meeting at a conspicuous central star. Curved sections
        // keep the close silhouette soft when viewed from above or in wind.
        struct FCard {FVector2D Root;double Yaw,Width,Height,Bend,Lean;};
        const FCard Cards[]={{{-18,-20},15,75,99,9,-4},{{25,-14},83,82,106,-12,5},
            {{-28,18},156,73,94,13,2},{{18,27},237,80,102,-10,-5},{{3,0},307,78,98,8,4}};
        const int CardIndices[3][5]={{0,1,2,3,4},{0,2,4,-1,-1},{1,3,-1,-1,-1}};
        const int CardCounts[]={5,3,2},Segments[]={3,2,1};
        TArray<FMeshDescription> Descriptions;
        Descriptions.SetNum(3);
        for(int LOD=0;LOD<3;++LOD)
        {
            auto& Description=Descriptions[LOD];
            FStaticMeshAttributes Attributes(Description);Attributes.Register();
            auto Positions=Attributes.GetVertexPositions();
            auto Normals=Attributes.GetVertexInstanceNormals();
            auto Tangents=Attributes.GetVertexInstanceTangents();
            auto Signs=Attributes.GetVertexInstanceBinormalSigns();
            auto UV=Attributes.GetVertexInstanceUVs();UV.SetNumChannels(1);
            auto Colours=Attributes.GetVertexInstanceColors();
            auto MaterialSlots=Attributes.GetPolygonGroupMaterialSlotNames();
            const FPolygonGroupID Group=Description.CreatePolygonGroup();
            MaterialSlots[Group]=TEXT("Wheat");
            for(int CardIndex=0;CardIndex<CardCounts[LOD];++CardIndex)
            {
                const auto& Card=Cards[CardIndices[LOD][CardIndex]];
                const double Angle=FMath::DegreesToRadians(Card.Yaw);
                const FVector Across(FMath::Cos(Angle),FMath::Sin(Angle),0),Normal(-Across.Y,Across.X,0);
                const double Width=Card.Width*(LOD==0?1.:LOD==1?1.08:1.16);
                TArray<FVertexInstanceID> Instances;Instances.Reserve((Segments[LOD]+1)*2);
                for(int Row=0;Row<=Segments[LOD];++Row)
                {
                    const double T=double(Row)/Segments[LOD];
                    const FVector Centre=FVector(Card.Root,Card.Height*T)+Normal*(Card.Bend*T*T)+Across*(Card.Lean*T);
                    const FVector Up=(FVector(0,0,Card.Height)+Normal*(2.*Card.Bend*T)+Across*Card.Lean).GetSafeNormal();
                    const FVector SurfaceNormal=FVector::CrossProduct(Across,Up).GetSafeNormal();
                    for(int Side=0;Side<2;++Side)
                    {
                        const auto Vertex=Description.CreateVertex();
                        Positions[Vertex]=FVector3f(Centre+Across*((Side-.5)*Width*(1.-.06*T)));
                        const auto Instance=Description.CreateVertexInstance(Vertex);Instances.Add(Instance);
                        Normals[Instance]=FVector3f(SurfaceNormal);Tangents[Instance]=FVector3f(Across);
                        Signs[Instance]=1.f;UV.Set(Instance,0,FVector2f(float(Side),float(1.-T)));
                        // R anchors WPO at every root; alpha stays opaque in
                        // vertex data because the texture supplies the mask.
                        Colours[Instance]=FVector4f(float(T),1,1,1);
                    }
                }
                for(int Row=0;Row<Segments[LOD];++Row)
                {
                    const int I=2*Row;
                    Description.CreatePolygon(Group,{Instances[I],Instances[I+3],Instances[I+1]});
                    Description.CreatePolygon(Group,{Instances[I],Instances[I+2],Instances[I+3]});
                }
            }
        }
        auto* Mesh=NewObject<UStaticMesh>(&Owner);
        FStaticMaterial WheatMaterial(Material,TEXT("Wheat"));
        WheatMaterial.ImportedMaterialSlotName=TEXT("Wheat");
        // Runtime fast builds do not generate texture-streaming UV data.
        // A full UV covers each roughly metre-high card, including its bend.
        WheatMaterial.UVChannelData=FMeshUVChannelInfo(110.f);
        WheatMaterial.UVChannelData.bOverrideDensities=true;
        Mesh->GetStaticMaterials().Add(WheatMaterial);
        UStaticMesh::FBuildMeshDescriptionsParams Params;
        Params.bFastBuild=true;Params.bBuildSimpleCollision=false;
        Params.bCommitMeshDescription=false;Params.bMarkPackageDirty=false;
        if(!Mesh->BuildFromMeshDescriptions({&Descriptions[0],&Descriptions[1],&Descriptions[2]},Params)) return nullptr;
        Mesh->GetRenderData()->ScreenSize[0].Default=1.f;
        Mesh->GetRenderData()->ScreenSize[1].Default=.065f;
        Mesh->GetRenderData()->ScreenSize[2].Default=.020f;
        // The shader bends only the upper stalks. Extend the shared mesh, not
        // the entire 220 m component, to retain sensible HISM cluster bounds.
        Mesh->SetPositiveBoundsExtension(FVector(30.));
        Mesh->SetNegativeBoundsExtension(FVector(30.));
        Mesh->CalculateExtendedBounds();
        return Mesh;
    }

    class FParts
    {
    public:
        FParts(AActor& InOwner,FTransform InFrame,FName InGroup,USceneComponent* InParent=nullptr)
            :Owner(InOwner),Frame(InFrame),Group(InGroup),Parent(InParent?InParent:InOwner.GetRootComponent())
        {
            Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube"));
            Cylinder=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder"));
            Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial"));
        }
        bool Valid() const {return Parent && Cube && Cylinder && Base;}
        UMaterialInterface* Paint(FName Name,FLinearColor Colour)
        {
            if(auto* Found=Materials.Find(Name)) return *Found;
            auto* M=UMaterialInstanceDynamic::Create(Base,&Owner);
            M->SetVectorParameterValue(TEXT("Color"),Colour);
            Materials.Add(Name,M);return M;
        }
        void Box(FName Name,UMaterialInterface* Material,FVector P,FVector Size,FRotator Rotation=FRotator::ZeroRotator,bool Solid=false)
        { Batch(Name,Material,false,Solid)->AddInstance(FTransform(Rotation,P,Size/100.)); }
        void Rod(FName Name,UMaterialInterface* Material,FVector A,FVector B,double Diameter,bool Solid=false)
        {
            const FVector D=B-A;if(D.SizeSquared()<.001) return;
            Batch(Name,Material,true,Solid)->AddInstance(FTransform(FQuat::FindBetweenNormals(FVector::UpVector,D.GetSafeNormal()),
                (A+B)*.5,FVector(Diameter,Diameter,D.Size())/100.));
        }
        void Beam(FName Name,UMaterialInterface* Material,FVector A,FVector B,double Width,double Height,bool Solid=false)
        {
            const FVector D=B-A;if(D.SizeSquared()<.001) return;
            Box(Name,Material,(A+B)*.5,{D.Size(),Width,Height},D.Rotation(),Solid);
        }
        UProceduralMeshComponent* Mesh(FName Name,const FShape& Shape,UMaterialInterface* Material,bool Solid=false,bool Flow=false)
        {
            auto* C=NewObject<UProceduralMeshComponent>(&Owner);
            C->SetupAttachment(Parent);C->SetMobility(Parent->Mobility);
            C->SetRelativeTransform(Frame);C->ComponentTags.Append({Generated,Group,Name});
            C->SetCanEverAffectNavigation(false);
            if(Solid) SceneContact::Solid(C,TEXT("farm")); else C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            if(Flow) C->ComponentTags.Add(TEXT("FlowSolid"));
            C->bUseAsyncCooking=false;C->bUseComplexAsSimpleCollision=true;
            C->CreateMeshSection_LinearColor(0,Shape.V,Shape.T,Shape.N,Shape.UV,{},{},Solid);
            C->SetMaterial(0,Material);C->RegisterComponent();return C;
        }
        void Label(FString Text,FVector Position,FRotator Facing,double Size,FColor Colour)
        {
            auto* C=NewObject<UTextRenderComponent>(&Owner);
            C->SetupAttachment(Parent);C->SetMobility(Parent->Mobility);
            C->SetRelativeTransform(FTransform(Frame.GetRotation()*Facing.Quaternion(),Frame.TransformPosition(Position)));
            C->SetText(FText::FromString(Text));C->SetTextRenderColor(Colour);C->SetWorldSize(Size);
            C->SetHorizontalAlignment(EHTA_Center);C->SetVerticalAlignment(EVRTA_TextCenter);
            C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->SetCastShadow(false);
            C->ComponentTags.Append({Generated,Group});C->SetCullDistance(50000.);C->RegisterComponent();
        }
    private:
        UInstancedStaticMeshComponent* Batch(FName Name,UMaterialInterface* Material,bool Round,bool Solid)
        {
            const FName Key(*(Name.ToString()+(Round?TEXT("Cylinder"):TEXT("Box"))+(Solid?TEXT("Solid"):TEXT("Visual"))));
            if(auto* Found=Batches.Find(Key)) return *Found;
            auto* C=NewObject<UInstancedStaticMeshComponent>(&Owner);
            C->SetupAttachment(Parent);C->SetMobility(Parent->Mobility);C->SetRelativeTransform(Frame);
            C->SetStaticMesh(Round?Cylinder:Cube);C->SetMaterial(0,Material);
            C->ComponentTags.Append({Generated,Group,Name});C->SetCanEverAffectNavigation(false);
            if(Solid) SceneContact::Solid(C,TEXT("farm")); else C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            C->SetCullDistances(120000,170000);C->RegisterComponent();Batches.Add(Key,C);return C;
        }
        AActor& Owner;
        FTransform Frame;
        FName Group;
        USceneComponent* Parent;
        UStaticMesh* Cube=nullptr;
        UStaticMesh* Cylinder=nullptr;
        UMaterialInterface* Base=nullptr;
        TMap<FName,UMaterialInterface*> Materials;
        TMap<FName,UInstancedStaticMeshComponent*> Batches;
    };
}

AFarmPOI::AFarmPOI()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickInterval=1.f/30.f;
    auto* Root=CreateDefaultSubobject<USceneComponent>(TEXT("FarmRoot"));
    Root->SetMobility(EComponentMobility::Static);SetRootComponent(Root);
    Tags.Add(TEXT("SceneAirObstacleOwner"));Tags.Add(TEXT("FarmPOI"));
}

void AFarmPOI::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    for(auto* Component:GetComponentsByTag(UActorComponent::StaticClass(),Generated)) Component->DestroyComponent();
    PumpYaw=nullptr;PumpRotor=nullptr;StemCount=0;RotorSpeed=RotorAngle=0.;LastWeatherSeconds=-1.;
    WheatMaterial=nullptr;DistantWheatMaterial=nullptr;
    BuildBarn();BuildField();BuildPump();UpdateWheatWeather(0.);
    UE_LOG(LogTemp,Display,TEXT("FARM_POI wheat_stems=%d barn_m=%.2f,%.2f,%.2f"),StemCount,BarnCentre.X*.01,BarnCentre.Y*.01,BarnCentre.Z*.01);
}

void AFarmPOI::BuildBarn()
{
    const FVector LocalBarn(-14500.,-1000.,0.);
    BarnCentre=Ground(LocalBarn);
    double Bottom=BarnCentre.Z,Floor=BarnCentre.Z;
    for(int X:{-1,1}) for(int Y:{-1,1})
    {
        const double Z=Ground(LocalBarn+FVector(X*1150.,Y*750.,0.)).Z;
        Floor=FMath::Max(Floor,Z);Bottom=FMath::Min(Bottom,Z);
    }
    Floor+=18.;BarnCentre.Z=Floor;
    FParts P(*this,FTransform(FarmRotation(),BarnCentre),TEXT("FarmBarn"));
    if(!P.Valid()) return;
    auto* Red=P.Paint(TEXT("BarnRed"),BarnRed);auto* Light=P.Paint(TEXT("BarnLight"),BarnLight);
    auto* Dark=P.Paint(TEXT("BarnDark"),BarnDark);auto* White=P.Paint(TEXT("White"),Ivory);
    auto* Roof=P.Paint(TEXT("Zinc"),Zinc);auto* Iron=P.Paint(TEXT("Steel"),Steel);
    auto* Concrete=P.Paint(TEXT("Stone"),Stone);auto* Window=P.Paint(TEXT("Glass"),Glass);
    P.Box(TEXT("Foundation"),Concrete,{0,0,(Bottom-Floor-20.)*.5},{2260,1460,Floor-Bottom+20.},FRotator::ZeroRotator,true);
    // Closed barn shell: the two closed doors are real surfaces, while the
    // air-obstacle envelope is a single coherent building, not each trim board.
    const TArray<FVector2D> Profile={{-700,0},{-700,450},{-400,800},{0,1000},{400,800},{700,450},{700,0}};
    FShape Shell;
    for(int32 I=0;I<Profile.Num();++I)
    {
        const auto A=Profile[I],B=Profile[(I+1)%Profile.Num()];
        Shell.Quad({-1100,A.X,A.Y},{1100,A.X,A.Y},{1100,B.X,B.Y},{-1100,B.X,B.Y});
    }
    for(int End:{-1,1}) for(int I=0;I<Profile.Num();++I)
    {
        const auto A=Profile[I],B=Profile[(I+1)%Profile.Num()];
        if(End>0) Shell.Face({1100,0,400},{1100,B.X,B.Y},{1100,A.X,A.Y});
        else Shell.Face({-1100,0,400},{-1100,A.X,A.Y},{-1100,B.X,B.Y});
    }
    P.Mesh(TEXT("FarmBarnShell"),Shell,Red,true,true);
    auto GableHeight=[](double Y)
    {
        Y=FMath::Abs(Y);
        return Y<=400.?1000.-Y*.5:800.-(Y-400.)*(350./300.);
    };
    for(int Side:{-1,1}) for(int I=0;I<92;++I)
    {
        const double X=-1092.+24.*I;
        P.Box(I%3?TEXT("SideBoardsRed"):TEXT("SideBoardsLight"),I%3?Red:Light,{X,Side*704.,224.},{22,8,448});
        P.Box(TEXT("SideBoardBattens"),Dark,{X+11.5,Side*710.,225.},{2,5,450});
    }
    for(int End:{-1,1}) for(int I=0;I<58;++I)
    {
        const double Y=-684.+24.*I,H=GableHeight(Y)-4.;
        P.Box(I%4?TEXT("GableBoardsRed"):TEXT("GableBoardsLight"),I%4?Red:Light,{End*1104.,Y,H*.5},{8,22,H});
        P.Box(TEXT("GableBattens"),Dark,{End*1110.,Y+11.5,H*.5},{4,2,H});
    }
    for(int End:{-1,1}) for(int Side:{-1,1})
        P.Box(TEXT("CornerTrim"),White,{End*1112.,Side*696.,226.},{22,22,452});
    for(int Side:{-1,1})
    {
        P.Box(TEXT("BaseTrim"),White,{0,Side*715.,15.},{2225,14,24});
        P.Box(TEXT("EaveTrim"),White,{0,Side*720.,443.},{2280,18,25});
    }
    for(int End:{-1,1}) P.Box(TEXT("GableBelt"),White,{End*1120.,0,454.},{18,1430,22});

    // Four roof faces make the recognisable American gambrel silhouette.
    const FVector2D RoofProfile[]={{-755,450},{-425,820},{0,1035},{425,820},{755,450}};
    FShape RoofMesh;
    for(int I=0;I<4;++I)
    {
        const auto A=RoofProfile[I],B=RoofProfile[I+1];
        RoofMesh.Quad({-1160,A.X,A.Y},{1160,A.X,A.Y},{1160,B.X,B.Y},{-1160,B.X,B.Y},true);
        for(int End:{-1,1})
            P.Beam(TEXT("RoofFascia"),White,{End*1160.,A.X,A.Y-8},{End*1160.,B.X,B.Y-8},18,22);
        for(int Seam=0;Seam<=23;++Seam)
        {
            const double X=-1150.+100.*Seam;
            P.Rod(TEXT("StandingSeams"),Roof,{X,A.X,A.Y+4},{X,B.X,B.Y+4},4.5);
        }
    }
    P.Mesh(TEXT("FarmBarnRoof"),RoofMesh,Roof,true);
    P.Rod(TEXT("RidgeCap"),Roof,{-1170,0,1038},{1170,0,1038},12.);
    for(int Side:{-1,1})
    {
        P.Rod(TEXT("Gutter"),Roof,{-1170,Side*758.,445},{1170,Side*758.,445},14.);
        P.Rod(TEXT("Downpipe"),Roof,{-1090,Side*758.,445},{-1090,Side*758.,35},10.);
    }

    auto Door=[&](FVector Centre,double Width,double Height,bool SideDoor)
    {
        auto Point=[&](double U,double V,double Out=0.)
        { return Centre+(SideDoor?FVector(U,-Out,V):FVector(Out,U,V)); };
        auto Size=[&](double U,double V,double Out)
        { return SideDoor?FVector(U,Out,V):FVector(Out,U,V); };
        P.Box(TEXT("DoorShadow"),Iron,Centre,Size(Width+34,Height+25,12));
        P.Box(TEXT("Doors"),Dark,Point(0,0,8),Size(Width,Height,12));
        for(int Side:{-1,1}) P.Box(TEXT("DoorFrame"),White,Point(Side*(Width*.5+8),0,21),Size(20,Height+40,16));
        P.Box(TEXT("DoorFrame"),White,Point(0,Height*.5+12,21),Size(Width+40,24,16));
        P.Box(TEXT("DoorFrame"),White,Point(0,-Height*.5+9,21),Size(Width,18,16));
        P.Box(TEXT("DoorDivider"),White,Point(0,0,22),Size(15,Height,18));
        for(int Half:{-1,1})
        {
            const double Middle=Half*Width*.25,HalfWidth=Width*.25-15.;
            for(int Direction:{-1,1})
                P.Beam(TEXT("DoorCrosses"),White,Point(Middle-HalfWidth,Direction*(Height*.5-22),24),
                    Point(Middle+HalfWidth,-Direction*(Height*.5-22),24),14,14);
            P.Box(TEXT("DoorHandles"),Iron,Point(Half*17.,-30.,37),Size(7,26,7));
        }
    };
    Door({1122,0,201},540,388,false);
    Door({-450,-722,190},600,365,true);
    Door({450,-722,190},600,365,true);
    Door({1124,0,672},250,245,false);
    P.Box(TEXT("LoftSill"),White,{1132,0,538},{27,300,20});
    P.Box(TEXT("BarnNameBoard"),Dark,{1133,0,480},{15,680,72});
    P.Label(TEXT("FERME DES BLÉS"),{1143,0,480},FRotator::ZeroRotator,31,FColor(239,230,198));
    for(int Side:{1}) for(double X:{-600.,600.})
    {
        P.Box(TEXT("WindowTrim"),White,{X,Side*719.,320.},{188,17,145});
        P.Box(TEXT("WindowGlass"),Window,{X,Side*730.,320.},{156,8,114});
        P.Box(TEXT("WindowMullions"),White,{X,Side*737.,320.},{7,5,114});
        P.Box(TEXT("WindowMullions"),White,{X,Side*737.,320.},{156,5,7});
    }

    // Ventilated cupola, matching the reference's light louvres and red base.
    const double CX=-380.;
    P.Box(TEXT("CupolaBase"),White,{CX,0,1060},{255,255,30});
    P.Box(TEXT("CupolaRed"),Red,{CX,0,1115},{220,220,95});
    P.Box(TEXT("CupolaVentShadow"),Iron,{CX,0,1230},{220,220,140});
    for(int X:{-1,1}) for(int Y:{-1,1}) P.Box(TEXT("CupolaTrim"),White,{CX+X*112.,Y*112.,1180.},{17,17,240});
    for(int Side:{-1,1}) for(int I=0;I<8;++I)
    {
        P.Box(TEXT("CupolaLouvres"),White,{CX,Side*116.,1175.+17.*I},{210,20,8},FRotator(0,0,Side*20.));
        P.Box(TEXT("CupolaLouvres"),White,{CX+Side*116.,0,1175.+17.*I},{20,210,8},FRotator(Side*20.,0,0));
    }
    FShape CupolaRoof;
    const FVector Peak(CX,0,1385);
    const FVector Corners[]={{CX-155,-155,1308},{CX+155,-155,1308},{CX+155,155,1308},{CX-155,155,1308}};
    for(int I=0;I<4;++I) CupolaRoof.Face(Corners[I],Corners[(I+1)%4],Peak,true);
    P.Mesh(TEXT("CupolaRoof"),CupolaRoof,Roof);

    // Small agricultural props keep the apron readable without cluttering it.
    auto* Hay=P.Paint(TEXT("Hay"),Straw);auto* Timber=P.Paint(TEXT("Timber"),Wood);
    for(int I=0;I<3;++I)
    {
        const FVector Site=LocalBarn+FVector(-650.+175.*I,1050.,0);
        const FVector World=Ground(Site);
        const FVector L=FTransform(FarmRotation(),BarnCentre).InverseTransformPosition(World);
        P.Rod(TEXT("HayBales"),Hay,L+FVector(-70,0,88),L+FVector(70,0,88),176.,true);
        for(int Band:{-1,1}) for(int S=0;S<20;++S)
        {
            const double A=UE_TWO_PI*S/20.,B=UE_TWO_PI*(S+1)/20.;
            P.Rod(TEXT("BaleTwine"),Timber,L+FVector(Band*48.,89.*FMath::Cos(A),88.+89.*FMath::Sin(A)),
                L+FVector(Band*48.,89.*FMath::Cos(B),88.+89.*FMath::Sin(B)),1.5);
        }
    }
}

void AFarmPOI::BuildField()
{
    FParts World(*this,FTransform::Identity,TEXT("FarmWheat"));
    if(!World.Valid()) return;
    auto* EarMaterial=World.Paint(TEXT("Grain"),Grain);
    auto* SoilMaterial=World.Paint(TEXT("Soil"),FLinearColor(.22f,.17f,.085f));
    auto* GravelMaterial=World.Paint(TEXT("Gravel"),Gravel);
    const FVector2D Half=POISites::FarmHalfSize();
    FRandomStream Random(1152916);
    auto Crop=[&](double X,double Y)
    {
        // Headlands and two paired tractor tramlines, with a passable entrance.
        if(FMath::Abs(X)>Half.X-150. || FMath::Abs(Y)>Half.Y-150.) return false;
        for(double Track:{-2600.,2600.}) if(FMath::Abs(FMath::Abs(Y-Track)-95.)<25.) return false;
        return true;
    };
    // A low terrain-conforming soil layer defines the planted field, including
    // the tractor tracks. It never changes aircraft or walking collision.
    FShape Soil;
    GroundPatch(Soil,FarmRectangle(-Half.X,-Half.Y,Half.X,Half.Y),2.);
    VerifyGroundPatch(TEXT("soil"),Soil,2.);
    World.Mesh(TEXT("FarmCultivatedSoil"),Soil,SoilMaterial)->SetCastShadow(false);
    if(auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Meadow/Wheat/M_WheatFoliage")))
        WheatMaterial=UMaterialInstanceDynamic::Create(Material,this);
    if(auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Meadow/Wheat/M_WheatDistant")))
        DistantWheatMaterial=UMaterialInstanceDynamic::Create(Material,this);
    for(auto* Material:{WheatMaterial.Get(),DistantWheatMaterial.Get()}) if(Material)
    {
        Material->SetScalarParameterValue(TEXT("NearFadeStart"),14000.f);
        Material->SetScalarParameterValue(TEXT("NearFadeEnd"),20000.f);
    }
    if(!WheatMaterial || !DistantWheatMaterial)
        UE_LOG(LogTemp,Warning,TEXT("Farm wheat foliage assets are missing; regenerate /Game/Meadow/Wheat before packaging."));
    auto* WheatMesh=WheatMaterial?WheatTuft(*this,WheatMaterial):nullptr;
    if(WheatMesh)
    {
        auto* Wheat=NewObject<UHierarchicalInstancedStaticMeshComponent>(this);
        Wheat->SetupAttachment(GetRootComponent());Wheat->SetMobility(EComponentMobility::Static);
        Wheat->SetStaticMesh(WheatMesh);Wheat->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Wheat->SetCanEverAffectNavigation(false);Wheat->SetCastShadow(false);
        Wheat->SetVisibleInRayTracing(false);Wheat->SetEvaluateWorldPositionOffset(true);
        Wheat->InstancingRandomSeed=1152916;
        Wheat->ComponentTags.Append({Generated,TEXT("FarmWheat"),TEXT("FarmWheatDetail")});
        // Pixel-distance coverage blends to the far canopy at 140--200 m.
        // The extra 10 m prevents cluster culling from cutting that fade short.
        Wheat->SetCullDistances(20000,21000);Wheat->RegisterComponent();
        TArray<FTransform> Plants;Plants.Reserve(56000);
        for(double X=-Half.X+35.;X<Half.X-30.;X+=78.) for(double Y=-Half.Y+25.;Y<Half.Y-25.;Y+=76.)
        {
            const double SX=X+Random.FRandRange(-17.f,17.f),SY=Y+Random.FRandRange(-15.f,15.f);
            if(!Crop(SX,SY)) continue;
            const FVector Root=Ground({SX,SY,0});
            const double GradeX=(RenderedHeight(Root.X+50.,Root.Y)-RenderedHeight(Root.X-50.,Root.Y))/100.;
            const double GradeY=(RenderedHeight(Root.X,Root.Y+50.)-RenderedHeight(Root.X,Root.Y-50.))/100.;
            const FVector Normal=FVector(-GradeX,-GradeY,1.).GetSafeNormal();
            const FQuat Alignment=FQuat::FindBetweenNormals(FVector::UpVector,Normal);
            const FQuat Rotation=Alignment*FRotator(0,Random.FRandRange(0.f,360.f),0).Quaternion();
            const double Width=Random.FRandRange(.91f,1.08f),Height=Random.FRandRange(.88f,1.12f);
            Plants.Emplace(Rotation,Root,FVector(Width,Width,Height));
        }
        Wheat->AddInstances(Plants,false,false,false);
        // Approximate visible stems represented by the five textured groups;
        // actual geometry is 30 / 12 / 4 triangles per clump across the LODs.
        StemCount=100*Plants.Num();
        UE_LOG(LogTemp,Display,TEXT("FARM_WHEAT clumps=%d lod_triangles=30,12,4 fade_start_m=140 fade_end_m=200 cull_m=210"),Plants.Num());
    }
    // The distant canopy has only a few thin terrain-conforming strips. It
    // supplies continuous field colour after the detailed instanced LODs fade.
    constexpr double PatchSize=3200.;
    for(double PX=-Half.X;PX<Half.X;PX+=PatchSize) for(double PY=-Half.Y;PY<Half.Y;PY+=PatchSize)
    {
        const double EndX=FMath::Min(Half.X,PX+PatchSize),EndY=FMath::Min(Half.Y,PY+PatchSize);
        FShape Canopy;
        for(double X=PX;X<EndX;X+=300.) for(double Y=PY;Y<EndY;Y+=75.)
        {
            const double X1=FMath::Min(EndX,X+300.),Y1=FMath::Min(EndY,Y+64.);
            if(!Crop((X+X1)*.5,(Y+Y1)*.5)) continue;
            const double Height=81.+4.*FMath::Sin(X*.003+Y*.0015);
            Canopy.Quad(Ground({X,Y,Height}),Ground({X1,Y,Height}),Ground({X1,Y1,Height}),Ground({X,Y1,Height}));
        }
        auto* Far=World.Mesh(TEXT("FarmWheatCanopy"),Canopy,DistantWheatMaterial?DistantWheatMaterial.Get():EarMaterial);
        Far->SetCastShadow(false);Far->MinDrawDistance=11000.;Far->SetCullDistance(400000.);
        // FParts registers immediately. Refresh the proxy after setting the
        // coarse reject distance; the material supplies the precise pixel fade.
        Far->MarkRenderStateDirty();
    }
    FShape Apron;
    GroundPatch(Apron,FarmRectangle(-16500.,-3000.,-10800.,2800.),3.);
    VerifyGroundPatch(TEXT("apron"),Apron,3.);
    World.Mesh(TEXT("FarmApron"),Apron,GravelMaterial)->SetCastShadow(false);
    FShape Track;
    const auto& Road=POISites::FarmTrack();
    for(int32 Segment=1;Segment<Road.Num();++Segment)
    {
        const FVector A=Road[Segment-1],B=Road[Segment];
        const FVector Direction=(B-A).GetSafeNormal2D(),Side(-Direction.Y,Direction.X,0.);
        GroundPatch(Track,{FVector2D(A-Side*200.),FVector2D(B-Side*200.),FVector2D(B+Side*200.),FVector2D(A+Side*200.)},4.);
    }
    VerifyGroundPatch(TEXT("access_track"),Track,4.);
    World.Mesh(TEXT("FarmAccessTrack"),Track,GravelMaterial)->SetCastShadow(false);
    FParts Fence(*this,FTransform::Identity,TEXT("FarmFence"));
    auto* Timber=Fence.Paint(TEXT("FenceTimber"),Wood);auto* Wire=Fence.Paint(TEXT("Wire"),Zinc);
    auto FenceLine=[&](FVector2D A,FVector2D B)
    {
        const int Count=FMath::CeilToInt(FVector2D::Distance(A,B)/450.);
        FVector Previous=FVector::ZeroVector;
        for(int I=0;I<=Count;++I)
        {
            const FVector2D XY=FMath::Lerp(A,B,double(I)/Count);
            const FVector G=Ground(FVector(XY,0));
            Fence.Rod(TEXT("FencePosts"),Timber,G-FVector(0,0,10),G+FVector(0,0,115),9.,true);
            if(I>0) for(double Z:{48.,98.}) Fence.Rod(TEXT("FenceWire"),Wire,Previous+FVector(0,0,Z),G+FVector(0,0,Z),.9);
            Previous=G;
        }
    };
    for(int Side:{-1,1}) FenceLine({-Half.X-200,Side*(Half.Y+200)},{Half.X+200,Side*(Half.Y+200)});
    FenceLine({Half.X+200,-Half.Y-200},{Half.X+200,Half.Y+200});
    for(int Side:{-1,1}) FenceLine({-Half.X-200,Side*600.},{-Half.X-200,Side*(Half.Y+200)});
}

void AFarmPOI::BuildPump()
{
    const FVector Local(-13200.,1500.,0.);
    FVector Origin=Ground(Local);
    FParts P(*this,FTransform(FarmRotation(),Origin),TEXT("FarmPumpTower"));
    if(!P.Valid()) return;
    auto* Metal=P.Paint(TEXT("Zinc"),Zinc);auto* Dark=P.Paint(TEXT("Steel"),Steel);auto* Concrete=P.Paint(TEXT("Concrete"),Stone);
    constexpr double Height=1100.;
    auto HalfWidth=[](double Z) {return FMath::Lerp(130.,34.,Z/Height);};
    for(int X:{-1,1}) for(int Y:{-1,1})
    {
        const FVector FootLocal(X*130.,Y*130.,0);
        const double GroundZ=Ground(Local+FootLocal).Z-Origin.Z;
        P.Box(TEXT("PumpFootings"),Concrete,{X*130.,Y*130.,GroundZ+6},{60,60,35},FRotator::ZeroRotator,true);
        P.Rod(TEXT("PumpLegs"),Metal,{X*130.,Y*130.,GroundZ+20},{X*34.,Y*34.,Height},8.,true);
    }
    for(int Level=0;Level<4;++Level)
    {
        const double Low=Level*275.+25.,High=(Level+1)*275.,L=HalfWidth(Low),H=HalfWidth(High);
        for(int Side:{-1,1})
        {
            P.Rod(TEXT("PumpCrossBraces"),Metal,{-L,Side*L,Low},{H,Side*H,High},4.,true);
            P.Rod(TEXT("PumpCrossBraces"),Metal,{L,Side*L,Low},{-H,Side*H,High},4.,true);
            P.Rod(TEXT("PumpCrossBraces"),Metal,{Side*L,-L,Low},{Side*H,H,High},4.,true);
            P.Rod(TEXT("PumpCrossBraces"),Metal,{Side*L,L,Low},{Side*H,-H,High},4.,true);
            P.Rod(TEXT("PumpHoops"),Dark,{-H,Side*H,High},{H,Side*H,High},6.);
            P.Rod(TEXT("PumpHoops"),Dark,{Side*H,-H,High},{Side*H,H,High},6.);
        }
    }
    P.Rod(TEXT("PumpRiser"),Dark,{0,0,15},{0,0,Height+15},8.,true);
    for(int I=0;I<35;++I)
    {
        const double Z=40.+29.*I,Width=HalfWidth(Z);
        P.Rod(TEXT("PumpLadder"),Metal,{-Width-9,-23,Z},{-Width-9,23,Z},3.);
    }
    P.Box(TEXT("PumpWellCover"),Concrete,{0,0,22},{200,160,44},FRotator::ZeroRotator,true);
    P.Rod(TEXT("OutletPipe"),Metal,{0,0,80},{260,0,80},7.);
    const FVector TankWorld=Ground(Local+FVector(300,0,0));
    const double TankZ=TankWorld.Z-Origin.Z;
    for(int I=0;I<32;++I)
    {
        const double A=I*UE_TWO_PI/32.,B=(I+1)*UE_TWO_PI/32.;
        P.Beam(TEXT("WaterTroughWall"),Metal,{300+105*FMath::Cos(A),105*FMath::Sin(A),TankZ+48},
            {300+105*FMath::Cos(B),105*FMath::Sin(B),TankZ+48},6,88,true);
    }
    auto* Water=P.Paint(TEXT("TroughWater"),FLinearColor(.06f,.14f,.135f));
    P.Rod(TEXT("TroughWater"),Water,{300,0,TankZ+72},{300,0,TankZ+75},204.);

    PumpYaw=NewObject<USceneComponent>(this);PumpYaw->SetupAttachment(GetRootComponent());
    PumpYaw->SetMobility(EComponentMobility::Movable);
    PumpYaw->ComponentTags.Append({Generated,TEXT("FarmPumpYaw")});
    PumpYaw->SetWorldLocation(Origin+FVector(0,0,Height+35.));
    YawDegrees=ValleyAir::Settings().WindFromDegrees;PumpYaw->SetWorldRotation(FRotator(0,YawDegrees,0));PumpYaw->RegisterComponent();
    FParts Head(*this,FTransform::Identity,TEXT("FarmPumpHead"),PumpYaw);
    auto* Silver=Head.Paint(TEXT("Silver"),Zinc);auto* Iron=Head.Paint(TEXT("Iron"),Steel);
    Head.Box(TEXT("Gearbox"),Silver,{0,0,0},{105,55,60},FRotator::ZeroRotator,true);
    Head.Rod(TEXT("RotorShaft"),Iron,{-55,0,0},{95,0,0},12.,true);
    Head.Beam(TEXT("TailBoom"),Silver,{-40,0,-8},{-390,0,0},10,10,true);
    FShape Tail;
    Tail.Quad({-275,-3,-25},{-465,-3,-25},{-465,-3,105},{-340,-3,105},true);
    Head.Mesh(TEXT("PumpTailVane"),Tail,Silver,true);
    Head.Beam(TEXT("TailTrim"),Iron,{-465,-5,-25},{-465,-5,105},3,3);

    PumpRotor=NewObject<USceneComponent>(this);PumpRotor->SetupAttachment(PumpYaw);
    PumpRotor->SetMobility(EComponentMobility::Movable);PumpRotor->SetRelativeLocation({100,0,0});
    PumpRotor->ComponentTags.Append({Generated,TEXT("FarmPumpRotor")});PumpRotor->RegisterComponent();
    FParts Rotor(*this,FTransform::Identity,TEXT("PumpFanParts"),PumpRotor);
    auto* Blade=Rotor.Paint(TEXT("Blade"),FLinearColor(.48f,.51f,.49f));auto* Rim=Rotor.Paint(TEXT("Rim"),Zinc);
    Rotor.Rod(TEXT("RotorHub"),Rim,{-16,0,0},{20,0,0},32.,true);
    FShape Blades;
    for(int I=0;I<18;++I)
    {
        const double A=I*UE_TWO_PI/18.;
        auto Point=[&](double R,double Offset,double Pitch)
        {return FVector(Pitch,R*FMath::Cos(A+Offset),R*FMath::Sin(A+Offset));};
        Blades.Quad(Point(56,-.105,-5),Point(56,.105,5),Point(146,.115,11),Point(146,-.115,-11),true);
        Rotor.Rod(TEXT("RotorSpokes"),Rim,{0,0,0},Point(146,0,0),2.3);
    }
    Rotor.Mesh(TEXT("PumpFanBlades"),Blades,Blade,true);
    for(double Radius:{55.,144.}) for(int I=0;I<54;++I)
    {
        const double A=I*UE_TWO_PI/54.,B=(I+1)*UE_TWO_PI/54.;
        Rotor.Rod(TEXT("FanRims"),Rim,{-5,Radius*FMath::Cos(A),Radius*FMath::Sin(A)},
            {-5,Radius*FMath::Cos(B),Radius*FMath::Sin(B)},2.1);
    }
}

void AFarmPOI::UpdateWheatWeather(double WeatherSeconds)
{
    const auto Weather=ValleyAir::Settings();
    const double Bearing=FMath::DegreesToRadians(Weather.WindFromDegrees);
    const FLinearColor Direction(-FMath::Cos(Bearing),-FMath::Sin(Bearing),0,1);
    for(auto* Material:{WheatMaterial.Get(),DistantWheatMaterial.Get()}) if(Material)
    {
        Material->SetScalarParameterValue(TEXT("WheatTime"),float(WeatherSeconds));
        Material->SetVectorParameterValue(TEXT("WindDirection"),Direction);
        Material->SetScalarParameterValue(TEXT("WindStrength"),float(FMath::Clamp(Weather.WindSpeedMps,0.,10.)));
    }
}

void AFarmPOI::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    double Now=GetWorld()?GetWorld()->GetTimeSeconds():FMath::Max(0.,LastWeatherSeconds)+DeltaSeconds;
    bool MenuOpen=false;
    if(const auto* Controller=GetWorld()?GetWorld()->GetFirstPlayerController():nullptr)
        if(const auto* Plane=Cast<ASlopeFlightPawn>(Controller->GetPawn()))
        {
            Now=Plane->GetWeatherSeconds();MenuOpen=Plane->IsMenuOpen();
        }
    // Material time shares the flight clock, including its menu pause and
    // free-camera progression. Update even if the pump or pilot is absent.
    UpdateWheatWeather(Now);
    const double Dt=LastWeatherSeconds<0.?0.:FMath::Clamp(Now-LastWeatherSeconds,0.,.25);
    LastWeatherSeconds=Now;
    // Opening a menu may occur between the pilot's weather update and this
    // actor's tick: discard its final unconsumed pump interval immediately.
    if(MenuOpen || !PumpYaw || !PumpRotor) return;
    const auto Weather=ValleyAir::Settings();
    const double Wind=FMath::Clamp(Weather.WindSpeedMps,0.,10.);
    RotorSpeed=FMath::FInterpTo(RotorSpeed,Wind<.25?0.:Wind*32.,Dt,1.5);
    RotorAngle=FMath::Fmod(RotorAngle+RotorSpeed*Dt,360.);
    PumpRotor->SetRelativeRotation(FRotator(0,0,RotorAngle));
    if(Wind>.25)
    {
        YawDegrees=FMath::FixedTurn(YawDegrees,Weather.WindFromDegrees,Dt*25.);
        PumpYaw->SetWorldRotation(FRotator(0,YawDegrees,0));
    }
}
