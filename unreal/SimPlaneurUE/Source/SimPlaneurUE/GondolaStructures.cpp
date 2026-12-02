#include "GondolaStructures.h"
#include "SlopeWorld.h"
#include "SceneContact.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
    const FLinearColor Steel(.055f,.072f,.075f), Zinc(.28f,.31f,.30f),
        Cream(.79f,.75f,.61f), Coral(.55f,.085f,.045f), Glass(.025f,.075f,.105f),
        Concrete(.36f,.355f,.31f), Joint(.20f,.215f,.20f), Timber(.31f,.16f,.075f),
        Marking(.83f,.59f,.18f);

    // Repeated parts share instanced batches separately for each station and
    // cabin. No component covers both ends of the valley.
    class FParts
    {
    public:
        FParts(AActor* InOwner,const FVector& Origin,const FVector& Forward,FName InTag)
            :Owner(InOwner),Tag(InTag)
        {
            FVector Horizontal(Forward.X,Forward.Y,0);
            if(!Horizontal.Normalize()) Horizontal=FVector::ForwardVector;
            Frame=FTransform(Horizontal.Rotation(),Origin);
            Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube"));
            Cylinder=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder"));
            Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial"));
        }

        bool Valid() const {return Owner && Owner->GetRootComponent() && Cube && Cylinder && Base;}
        FVector World(FVector P) const {return Frame.TransformPosition(P);}

        UMaterialInterface* Paint(FName Name,FLinearColor Colour)
        {
            if(auto* Found=Materials.Find(Name)) return *Found;
            auto* M=UMaterialInstanceDynamic::Create(Base,Owner);
            M->SetVectorParameterValue(TEXT("Color"),Colour);
            Materials.Add(Name,M);return M;
        }
        UMaterialInterface* Boards()
        {
            auto* M=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Meadow/Lakeside/M_CabinBoards"));
            return M?M:Paint(TEXT("Timber"),Timber);
        }

        void Box(FName Name,UMaterialInterface* Material,FVector P,FVector Size,
                 FName Kind=TEXT("gondola"),FRotator Rotation=FRotator::ZeroRotator)
        {
            Batch(Name,Material,false,Kind)->AddInstance(FTransform(Rotation,P,Size/100.));
        }
        void Tube(FName Name,UMaterialInterface* Material,FVector A,FVector B,double Diameter,
                  FName Kind=TEXT("gondola"))
        {
            const FVector D=B-A;
            if(D.SizeSquared()<.01) return;
            const FQuat Q=FQuat::FindBetweenNormals(FVector::UpVector,D.GetSafeNormal());
            Batch(Name,Material,true,Kind)->AddInstance(FTransform(Q,(A+B)*.5,FVector(Diameter,Diameter,D.Size())/100.));
        }
        void Beam(FName Name,UMaterialInterface* Material,FVector A,FVector B,double Width,double Height)
        {
            const FVector D=B-A;
            if(D.SizeSquared()<.01) return;
            Box(Name,Material,(A+B)*.5,{D.Size(),Width,Height},TEXT("gondola"),D.Rotation());
        }
        void Ring(FName Name,UMaterialInterface* Material,FVector Centre,double Radius,double Diameter,int Segments=48)
        {
            for(int I=0;I<Segments;++I)
            {
                const double A=I*UE_TWO_PI/Segments,B=(I+1)*UE_TWO_PI/Segments;
                Tube(Name,Material,Centre+FVector(FMath::Cos(A),FMath::Sin(A),0)*Radius,
                     Centre+FVector(FMath::Cos(B),FMath::Sin(B),0)*Radius,Diameter);
            }
        }
        void Label(const FString& Value,FVector P,FRotator Facing,float Size,FColor Colour)
        {
            auto* C=NewObject<UTextRenderComponent>(Owner);
            C->SetupAttachment(Owner->GetRootComponent());
            C->SetMobility(EComponentMobility::Static);
            C->SetText(FText::FromString(Value));
            C->SetHorizontalAlignment(EHTA_Center);
            C->SetVerticalAlignment(EVRTA_TextCenter);
            C->SetWorldSize(Size);C->SetTextRenderColor(Colour);
            C->SetWorldLocationAndRotation(World(P),Frame.GetRotation()*Facing.Quaternion());
            C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            C->SetCastShadow(false);
            C->ComponentTags.Add(Tag);C->ComponentTags.Add(TEXT("gondola"));
            C->RegisterComponent();
        }

        // Closed, chamfered shell. Separate faces carry flat normals; the
        // glazing is solid for aircraft collision, without an oversized box.
        void Shell(FName Name,UMaterialInterface* Material,FVector Centre,FVector2D Lower,
                   FVector2D Upper,double Height,double Corner)
        {
            auto Polygon=[&](FVector2D Size,double Z)
            {
                const double X=Size.X*.5,Y=Size.Y*.5,C=FMath::Min(Corner,FMath::Min(X,Y)*.8);
                return TArray<FVector>{{-X+C,-Y,Z},{X-C,-Y,Z},{X,-Y+C,Z},{X,Y-C,Z},
                    {X-C,Y,Z},{-X+C,Y,Z},{-X,Y-C,Z},{-X,-Y+C,Z}};
            };
            const auto Low=Polygon(Lower,-Height*.5),High=Polygon(Upper,Height*.5);
            TArray<FVector> V,N;TArray<int32> T;TArray<FVector2D> UV;
            auto Triangle=[&](FVector A,FVector B,FVector C)
            {
                const int32 First=V.Num();
                const FVector Normal=FVector::CrossProduct(B-A,C-A).GetSafeNormal();
                V.Append({Centre+A,Centre+B,Centre+C});N.Append({Normal,Normal,Normal});
                UV.Append({{0,0},{1,0},{1,1}});
                // Unreal front faces use clockwise winding.
                T.Append({First,First+2,First+1});
            };
            for(int I=0;I<Low.Num();++I)
            {
                const int J=(I+1)%Low.Num();
                Triangle(Low[I],Low[J],High[J]);Triangle(Low[I],High[J],High[I]);
                Triangle({0,0,Height*.5},High[I],High[J]);
                Triangle({0,0,-Height*.5},Low[J],Low[I]);
            }
            auto* C=NewObject<UProceduralMeshComponent>(Owner);
            C->SetupAttachment(Owner->GetRootComponent());C->SetMobility(EComponentMobility::Static);
            C->SetWorldTransform(Frame);C->ComponentTags.Add(Tag);C->ComponentTags.Add(Name);
            if(Tag==TEXT("GondolaCabin")) C->ComponentTags.Add(TEXT("FlowSolid"));
            SceneContact::Solid(C,TEXT("gondola"));
            C->bUseAsyncCooking=false;C->bUseComplexAsSimpleCollision=true;
            C->CreateMeshSection_LinearColor(0,V,T,N,UV,{},{},true);
            C->SetMaterial(0,Material);C->RegisterComponent();
        }

    private:
        UInstancedStaticMeshComponent* Batch(FName Name,UMaterialInterface* Material,bool Round,FName Kind)
        {
            const FName Key(*(Name.ToString()+(Round?TEXT("_Tube_"):TEXT("_Box_"))+Kind.ToString()));
            if(auto* Found=Batches.Find(Key)) return *Found;
            auto* C=NewObject<UInstancedStaticMeshComponent>(Owner);
            C->SetupAttachment(Owner->GetRootComponent());C->SetMobility(EComponentMobility::Static);
            C->SetStaticMesh(Round?Cylinder:Cube);C->SetMaterial(0,Material);C->SetWorldTransform(Frame);
            SceneContact::Solid(C,Kind);C->ComponentTags.Add(Tag);
            if(Name==TEXT("Office") || Name==TEXT("OfficeRoof")) C->ComponentTags.Add(TEXT("FlowSolid"));
            if(Kind==TEXT("terrace")) C->ComponentTags.Add(TEXT("GondolaPlatform"));
            C->SetCullDistances(220000,280000);C->RegisterComponent();Batches.Add(Key,C);return C;
        }
        AActor* Owner;
        FName Tag;
        FTransform Frame;
        UStaticMesh* Cube=nullptr;
        UStaticMesh* Cylinder=nullptr;
        UMaterialInterface* Base=nullptr;
        TMap<FName,UMaterialInterface*> Materials;
        TMap<FName,UInstancedStaticMeshComponent*> Batches;
    };
}

void GondolaVisual::BuildStation(AActor* Owner,const FVector& PlatformCentre,const FVector& TowardLine,bool Arrival)
{
    FParts P(Owner,PlatformCentre,TowardLine,TEXT("GondolaStation"));
    if(!ensure(P.Valid())) return;
    auto* Metal=P.Paint(TEXT("Steel"),Steel);auto* Silver=P.Paint(TEXT("Zinc"),Zinc);
    auto* Ivory=P.Paint(TEXT("Cream"),Cream);auto* Red=P.Paint(TEXT("Coral"),Coral);
    auto* Stone=P.Paint(TEXT("Concrete"),Concrete);auto* Dark=P.Paint(TEXT("Joint"),Joint);
    auto* Windows=P.Paint(TEXT("Glazing"),Glass);auto* Wood=P.Boards();
    auto* Gold=P.Paint(TEXT("Marking"),Marking);

    // GradeHeight provides the surrounding apron; the separate slab top is a
    // walkable terrace, never the roof of one giant collision box.
    P.Box(TEXT("Deck"),Stone,{0,0,-12},{2000,1600,24},TEXT("terrace"));
    for(int Side:{-1,1}) for(int I=0;I<8;++I)
    {
        const FVector Centre(-875+250*I,Side*785.,0),World=P.World(Centre);
        const double Bottom=FMath::Min(-35.,double(ASlopeWorld::TerrainHeightCm(World.X,World.Y))-PlatformCentre.Z-35.);
        P.Box(TEXT("Foundation"),Dark,Centre+FVector(0,0,(Bottom-12)*.5),{250,30,-12-Bottom});
    }
    for(int End:{-1,1}) for(int I=0;I<6;++I)
    {
        const FVector Centre(End*985.,-666.666+266.666*I,0),World=P.World(Centre);
        const double Bottom=FMath::Min(-35.,double(ASlopeWorld::TerrainHeightCm(World.X,World.Y))-PlatformCentre.Z-35.);
        P.Box(TEXT("Foundation"),Dark,Centre+FVector(0,0,(Bottom-12)*.5),{30,266.666,-12-Bottom});
    }
    P.Box(TEXT("Step"),Stone,{1035,0,-11.25},{70,400,7.5},TEXT("terrace"));
    P.Box(TEXT("Step"),Stone,{650,835,-11.25},{500,70,7.5},TEXT("terrace"));
    // Fine paving joints and painted boarding lines remain below a shoe sole.
    for(int X=-750;X<=750;X+=250) P.Box(TEXT("Paving"),Dark,{double(X),0,.15},{1.2,1590,.3});
    for(int Y=-550;Y<=550;Y+=275) P.Box(TEXT("Paving"),Dark,{0,double(Y),.15},{1990,1.2,.3});
    for(int Side:{-1,1}) for(double Y:{147.,373.})
        P.Box(TEXT("BoardingLine"),Gold,{220,Side*Y,.5},{1480,4,1});

    auto Rail=[&](FVector A,FVector B)
    {
        const double Length=(B-A).Size();const int Count=FMath::Max(1,FMath::CeilToInt(Length/160.));
        for(int I=0;I<=Count;++I)
        {
            const FVector Foot=FMath::Lerp(A,B,double(I)/Count);
            P.Tube(TEXT("RailPosts"),Silver,Foot+FVector(0,0,2),Foot+FVector(0,0,98),5.);
            P.Box(TEXT("RailFeet"),Metal,Foot+FVector(0,0,1),{16,16,2});
        }
        for(double Z:{48.,96.}) P.Tube(TEXT("RailBars"),Silver,A+FVector(0,0,Z),B+FVector(0,0,Z),4.);
    };
    Rail({-975,-775,0},{-975,775,0});Rail({-975,-775,0},{975,-775,0});
    Rail({-975,775,0},{330,775,0});Rail({930,775,0},{975,775,0});
    // Leave the complete cabin envelope open on both lanes, as well as the
    // central pedestrian approach: lane +/-260, half cabin width 90 cm.
    Rail({975,-775,0},{975,-390,0});Rail({975,390,0},{975,775,0});

    // Open steel canopy: its four posts leave both cable lanes and the central
    // approach free. A chamfered metal roof reads as a terminal from the air.
    for(double X:{-650.,480.}) for(int Side:{-1,1})
    {
        P.Box(TEXT("ColumnFoot"),Stone,{X,Side*465.,15},{82,82,30});
        P.Box(TEXT("Columns"),Metal,{X,Side*465.,310},{28,28,600});
        P.Beam(TEXT("Braces"),Metal,{X,Side*465.,470},{X,Side*340.,610},14,14);
    }
    for(double X:{-650.,-75.,480.}) P.Box(TEXT("CrossGirders"),Metal,{X,0,598},{22,1000,26});
    for(int Side:{-1,1}) P.Box(TEXT("LongGirders"),Metal,{-75,Side*465.,608},{1360,25,28});
    P.Shell(TEXT("CanopyFascia"),Ivory,{-75,0,625},{1480,1120},{1480,1120},30,130);
    P.Shell(TEXT("CanopyRoof"),Metal,{-75,0,648},{1460,1100},{1430,1070},28,125);
    for(int I=-4;I<=4;++I) P.Box(TEXT("RoofSeams"),Silver,{-75,I*104.,663},{1160,2.8,1.5});
    P.Box(TEXT("FrontSign"),Red,{652,0,582},{12,920,78});
    P.Label(TEXT("TÉLÉCABINE"),{660,0,596},{},35,FColor(248,236,204));
    P.Label(Arrival?TEXT("GARE AMONT"):TEXT("GARE AVAL"),{660,0,557},{},19,FColor(248,236,204));
    for(double X:{-550.,400.}) for(int Side:{-1,1})
    {
        P.Box(TEXT("LightHousing"),Metal,{X,Side*400.,578},{85,20,12});
        P.Box(TEXT("LightLens"),Ivory,{X,Side*400.,571},{75,16,2});
    }

    // The fixed bullwheel is a rim and spokes, rather than a solid disc hiding
    // the mechanism. Root builds the cable return arc at radius 260 cm.
    P.Tube(TEXT("DriveMast"),Metal,{0,0,0},{0,0,480},68);
    P.Box(TEXT("DriveBase"),Stone,{0,0,22},{155,155,44});
    P.Tube(TEXT("DriveHub"),Silver,{0,0,470},{0,0,552},78);
    for(int I=0;I<8;++I)
    {
        const double A=I*UE_TWO_PI/8.;
        P.Beam(TEXT("WheelSpokes"),Red,{0,0,500},{FMath::Cos(A)*245,FMath::Sin(A)*245,500},17,17);
    }
    P.Ring(TEXT("WheelRim"),Red,{0,0,492},251,14);
    P.Ring(TEXT("WheelRim"),Red,{0,0,508},251,14);
    P.Ring(TEXT("WheelGroove"),Metal,{0,0,500},255,7);
    P.Box(TEXT("MotorHousing"),Silver,{-115,0,562},{265,145,90});
    for(int I=0;I<8;++I) P.Box(TEXT("MotorVents"),Metal,{-200.+24*I,-74,562},{11,4,58});
    P.Box(TEXT("DrivePanel"),Ivory,{50,0,154},{34,73,98});
    P.Tube(TEXT("EmergencyButton"),Red,{69,0,160},{77,0,160},13);

    // Compact service office beside the return lane, with a sheltered counter.
    P.Box(TEXT("Office"),Wood,{-175,642.5,164},{950,265,328});
    P.Box(TEXT("OfficePlinth"),Dark,{-175,642.5,25},{968,281,50});
    P.Box(TEXT("OfficeRoof"),Metal,{-175,642.5,340.5},{1040,350,25});
    for(int X=-620;X<300;X+=46) P.Box(TEXT("CladdingJoints"),Dark,{double(X),507,182},{2.5,4,270});
    P.Box(TEXT("OfficeDoorFrame"),Ivory,{-500,503,110},{115,14,220});
    P.Box(TEXT("OfficeDoor"),Metal,{-500,493,106},{96,8,207});
    P.Box(TEXT("OfficeDoorGlass"),Windows,{-500,487,153},{74,4,83});
    P.Tube(TEXT("DoorHandle"),Ivory,{-464,479,91},{-464,479,111},3.5);
    for(double X:{-205.,90.})
    {
        P.Box(TEXT("WindowFrame"),Ivory,{X,503,195},{245,14,150});
        P.Box(TEXT("OfficeGlass"),Windows,{X,493,195},{222,6,126});
        P.Box(TEXT("WindowMullion"),Metal,{X,487,195},{5,5,126});
        P.Box(TEXT("WindowSill"),Ivory,{X,489,116},{264,42,10});
    }
    P.Box(TEXT("OfficeSign"),Red,{-175,497,297},{870,12,48});
    P.Label(Arrival?TEXT("BELVÉDÈRE  /  ARRIVÉE"):TEXT("ACCUEIL  /  DÉPART"),{-175,489,297},FRotator(0,-90,0),24,FColor(248,236,204));

    auto Bench=[&](double X)
    {
        for(int End:{-1,1}) for(int Side:{-1,1})
            P.Box(TEXT("BenchLegs"),Metal,{X+End*105.,-660.+Side*17.,24},{7,7,46});
        for(int I=0;I<3;++I) P.Box(TEXT("BenchSeat"),Wood,{X,-678.+I*18.,49},{270,16,6});
        for(int End:{-1,1}) P.Box(TEXT("BenchBackPosts"),Metal,{X+End*105.,-690,71},{7,7,88});
        for(int I=0;I<3;++I) P.Box(TEXT("BenchBack"),Wood,{X,-686,70.+I*13.},{270,6,11});
    };
    Bench(-420);Bench(430);
    P.Tube(TEXT("Bin"),Metal,{-835,-645,0},{-835,-645,90},57);
    P.Tube(TEXT("BinLid"),Silver,{-835,-645,90},{-835,-645,97},64);
    P.Box(TEXT("BinOpening"),Windows,{-805,-645,75},{2,32,13});

    UE_LOG(LogTemp,Display,TEXT("GONDOLA_STATION %s platform_m=%.2f,%.2f,%.2f"),
        Arrival?TEXT("arrival"):TEXT("departure"),PlatformCentre.X*.01,PlatformCentre.Y*.01,PlatformCentre.Z*.01);
}

void GondolaVisual::BuildCabin(AActor* Owner,const FVector& CableAttachment,const FVector& AlongLine)
{
    FParts P(Owner,CableAttachment,AlongLine,TEXT("GondolaCabin"));
    if(!ensure(P.Valid())) return;
    auto* Metal=P.Paint(TEXT("Steel"),Steel);auto* Ivory=P.Paint(TEXT("Cream"),Cream);
    auto* Red=P.Paint(TEXT("Coral"),Coral);auto* Windows=P.Paint(TEXT("Glazing"),Glass);
    auto* Silver=P.Paint(TEXT("Zinc"),Zinc);

    P.Shell(TEXT("CabinUnderbody"),Metal,{0,0,-410},{196,157},{220,180},20,27);
    P.Shell(TEXT("CabinLowerBody"),Red,{0,0,-366},{220,180},{220,180},68,30);
    P.Shell(TEXT("CabinWaist"),Ivory,{0,0,-331},{224,184},{224,184},8,30);
    P.Shell(TEXT("CabinGlazing"),Windows,{0,0,-266},{218,178},{218,178},122,29);
    P.Shell(TEXT("CabinHeader"),Red,{0,0,-198},{224,184},{224,184},14,30);
    P.Shell(TEXT("CabinRoof"),Ivory,{0,0,-183},{238,198},{220,180},16,35);
    // Corner stiles follow the octagonal shell; the dark tinted panels
    // remain real collision surfaces for both the pilot and the glider.
    const FVector2D Corners[]={{-80,-90},{80,-90},{110,-60},{110,60},{80,90},{-80,90},{-110,60},{-110,-60}};
    for(const auto& V:Corners) P.Tube(TEXT("CornerFrames"),Metal,FVector(V,-327),FVector(V,-205),5.5);
    for(int Side:{-1,1})
    {
        P.Box(TEXT("DoorSeam"),Metal,{0,Side*91.,-291},{4,4,190});
        P.Box(TEXT("DoorSill"),Metal,{0,Side*91.,-401},{152,7,6});
        for(int Door:{-1,1}) P.Tube(TEXT("DoorPull"),Ivory,{Door*12.,Side*95.,-338},{Door*12.,Side*95.,-309},3.);
        P.Label(TEXT("01"),{0,Side*94.,-364},FRotator(0,Side*90.,0),28,FColor(248,236,204));
        // Small ventilation opening above each side window.
        P.Box(TEXT("CabinVent"),Metal,{0,Side*94.,-198},{82,3,5});
    }
    for(int End:{-1,1})
    {
        P.Box(TEXT("EndMullion"),Metal,{End*111.,0,-266},{4,4,122});
        P.Label(TEXT("ÇA PLANE !"),{End*112.,0,-365},FRotator(0,End>0?0.:180.,0),19,FColor(248,236,204));
    }
    // Bent hanger rises clear of the roof and meets the exact cable point.
    P.Box(TEXT("HangerFoot"),Metal,{0,-70,-175},{65,39,10});
    P.Beam(TEXT("Hanger"),Metal,{0,-70,-172},{0,-115,-116},16,16);
    P.Beam(TEXT("Hanger"),Metal,{0,-115,-116},{0,-105,-54},16,16);
    P.Beam(TEXT("Hanger"),Metal,{0,-105,-54},{0,0,-25},16,16);
    P.Beam(TEXT("Hanger"),Metal,{0,0,-25},{0,0,0},14,14);
    const double Horizontal=FVector2D(AlongLine.X,AlongLine.Y).Size();
    const FVector CableDirection=FVector(Horizontal,0,AlongLine.Z).GetSafeNormal();
    P.Tube(TEXT("CableGrip"),Silver,-CableDirection*29,CableDirection*29,11.);
    P.Box(TEXT("GripJaw"),Metal,{0,0,-9},{46,24,12});
    for(int Side:{-1,1}) P.Tube(TEXT("GripBolts"),Ivory,{Side*16.,-15,-9},{Side*16.,15,-9},6.);
    UE_LOG(LogTemp,Display,TEXT("GONDOLA_CABIN attachment_m=%.2f,%.2f,%.2f bottom_m=%.2f static=1"),
        CableAttachment.X*.01,CableAttachment.Y*.01,CableAttachment.Z*.01,(CableAttachment.Z-420)*.01);
}
