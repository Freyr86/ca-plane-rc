#include "ValleyNature.h"
#include "POISites.h"
#include "SlopeWorld.h"
#include "ValleyLandscape.h"
#include "Airfield.h"
#include "CirqueSite.h"
#include "GondolaRoute.h"
#include "GondolaLaunch.h"
#include "SceneContact.h"
#include "SlopeFlightPawn.h"
#include "Components/SceneComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "GameFramework/PlayerController.h"

namespace
{
    bool Protected(FVector2D P,bool Animal)
    {
        if(POISites::Clearing(P.X,P.Y)) return true;
        const double Radius=Animal?8000.:2800.;
        if(FVector2D::Distance(P,{ASlopeWorld::PilotX,ASlopeWorld::PilotY})<Radius
            || FVector2D::Distance(P,{ASlopeWorld::ChaletX,ASlopeWorld::ChaletY})<Radius
            || FVector2D::Distance(P,CirqueSite::Pilot)<Radius
            || FVector2D::Distance(P,GondolaLaunch::Pilot)<Radius
            || FVector2D::Distance(P,{-74000.,8500.})<2300. || Gondola::Clearing(P.X,P.Y)) return true;
        const FVector2D A=Airfield::Local(P.X,P.Y);
        return FMath::Abs(A.X)<Airfield::HalfLength+2500. && FMath::Abs(A.Y)<Airfield::HutSide+2600.;
    }

    FVector SurfaceNormal(FVector2D P)
    {
        constexpr float D=100.f;
        return FVector(ValleyNature::Ground(P.X-D,P.Y).Z-ValleyNature::Ground(P.X+D,P.Y).Z,
            ValleyNature::Ground(P.X,P.Y-D).Z-ValleyNature::Ground(P.X,P.Y+D).Z,2.*D).GetSafeNormal();
    }

    FVector2D Meadow(FVector2D Anchor,bool Animal)
    {
        FVector2D Best=Anchor;
        double Score=-UE_BIG_NUMBER;
        for(int32 Ring=0;Ring<30;++Ring)
            for(int32 I=0;I<(Ring?16:1);++I)
            {
                const double A=I*UE_TWO_PI/16.+Ring*.37;
                const FVector2D P=Anchor+FVector2D(FMath::Cos(A),FMath::Sin(A))*(Ring*550.);
                if(Protected(P,Animal) || ValleyNature::Ground(P.X,P.Y).Z<Valley::WaterLevel+180.) continue;
                const double Flat=SurfaceNormal(P).Z;
                if(Flat<(Animal?.965:.86)) continue;
                // Prefer an open patch instead of adding animals inside dense trees.
                const double Woodland=FMath::Max(0.f,Valley::Woodland(P.X,P.Y)-.43f);
                const double Candidate=Flat*8.-Woodland*12.-Ring*.045;
                if(Candidate>Score) { Score=Candidate; Best=P; }
            }
        return Best;
    }

    const TArray<FVector2D>& FlowerBeds()
    {
        // Placement and the grass-height mask share these five cached sites.
        // Meadow searches only on first use, never for each grass instance.
        static const TArray<FVector2D> Centres={Meadow({12500.,-7000.},false),
            Meadow({-128000.,-56000.},false),Meadow({26500.,-130000.},false),
            Meadow({13500.,-319000.},false),Meadow(CirqueSite::Point(-5500.,3800.),false)};
        return Centres;
    }

    FVector2D Shore(double Angle,double Inland)
    {
        const FVector2D Centre(Valley::LakeX,Valley::LakeY),D(FMath::Cos(Angle),FMath::Sin(Angle));
        double Low=0.,High=100000.;
        for(int I=0;I<28;++I)
        {
            const double Mid=(Low+High)*.5;
            const FVector2D P=Centre+D*Mid;
            if(Valley::ShoreDistance(P.X,P.Y)<Inland) Low=Mid; else High=Mid;
        }
        return Centre+D*((Low+High)*.5);
    }

    struct FShape
    {
        TArray<FVector> V,N;
        TArray<int32> T;
        TArray<FVector2D> UV;
        void Face(FVector A,FVector B,FVector C)
        {
            const int32 Start=V.Num();
            const FVector Normal=FVector::CrossProduct(B-A,C-A).GetSafeNormal();
            V.Append({A,B,C}); N.Append({Normal,Normal,Normal});
            UV.Append({{0,0},{1,0},{1,1}}); T.Append({Start,Start+2,Start+1});
        }
        void Ellipsoid(FVector C,FVector Size,FRotator Rotation=FRotator::ZeroRotator)
        {
            constexpr int32 Rings=8,Sides=12;
            const FQuat Q=Rotation.Quaternion();
            const int32 Base=V.Num();
            for(int R=0;R<=Rings;++R) for(int S=0;S<=Sides;++S)
            {
                const double A=UE_PI*R/Rings,B=UE_TWO_PI*S/Sides;
                const FVector D(FMath::Sin(A)*FMath::Cos(B),FMath::Sin(A)*FMath::Sin(B),FMath::Cos(A));
                V.Add(C+Q.RotateVector(D*Size));
                N.Add(Q.RotateVector((D/Size).GetSafeNormal())); UV.Emplace(double(S)/Sides,double(R)/Rings);
                if(R<Rings && S<Sides)
                {
                    const int32 I=Base+R*(Sides+1)+S,J=I+Sides+1;
                    T.Append({I,I+1,J,I+1,J+1,J});
                }
            }
        }
        void Tube(FVector A,FVector B,double R0,double R1=-1.)
        {
            if(R1<0.) R1=R0;
            const FVector Axis=(B-A).GetSafeNormal();
            FVector U,Vv; Axis.FindBestAxisVectors(U,Vv);
            constexpr int Sides=8;
            for(int I=0;I<Sides;++I)
            {
                const double P=I*UE_TWO_PI/Sides,Q=(I+1)*UE_TWO_PI/Sides;
                const FVector D=U*FMath::Cos(P)+Vv*FMath::Sin(P),E=U*FMath::Cos(Q)+Vv*FMath::Sin(Q);
                Face(A+D*R0,A+E*R0,B+E*R1); Face(A+D*R0,B+E*R1,B+D*R1);
                Face(A,A+E*R0,A+D*R0); Face(B,B+D*R1,B+E*R1);
            }
        }
    };

    TArray<FShape> QuadrupedBody(bool Chamois,const FTransform& Frame,double& Back)
    {
        TArray<FShape> Body; Body.SetNum(3);
        double HighestFoot=-UE_BIG_NUMBER;
        FVector Feet[4]; int Index=0;
        for(int Front:{-1,1}) for(int Side:{-1,1})
        {
            const FVector Probe=Frame.TransformPosition({Front*30.,Side*12.,0.});
            Feet[Index]=Frame.InverseTransformPosition(ValleyNature::Ground(Probe.X,Probe.Y));
            HighestFoot=FMath::Max(HighestFoot,Feet[Index].Z); ++Index;
        }
        Back=HighestFoot+(Chamois?61.:70.);
        Body[0].Ellipsoid({-5,0,Back},{47,16,21});
        Body[0].Ellipsoid({-32,0,Back-1.},{23,18,22});
        Body[0].Ellipsoid({27,0,Back+1.},{20,16,23});
        Body[1].Ellipsoid({-7,0,Back-11.},{31,13,13});
        Body[1].Ellipsoid({-49,0,Back-2.},{7,13,13});
        Body[0].Ellipsoid({-59,0,Back+4.},{10,4,4},FRotator(-25,0,0));
        for(const FVector Foot:Feet)
        {
            const double Front=Foot.X>0?1.:-1.;
            const FVector Hip(Foot.X,Foot.Y,Back-8.),Knee(Foot.X-Front*5.,Foot.Y,Foot.Z+29.);
            Body[0].Tube(Hip,Knee,4.2,2.6);
            Body[0].Tube(Knee,Foot+FVector(0,0,5),2.5,1.8);
            Body[2].Ellipsoid(Foot+FVector(2,0,3.2),{4.3,2.8,3.5});
        }
        return Body;
    }

    UMaterialInstanceDynamic* Colour(AActor* Owner,FLinearColor Tint)
    {
        auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial"));
        auto* M=UMaterialInstanceDynamic::Create(Base,Owner);
        M->SetVectorParameterValue(TEXT("Color"),Tint); return M;
    }

    UProceduralMeshComponent* Shape(AActor* Owner,USceneComponent* Parent,const TArray<FShape>& Sections,
        const TArray<UMaterialInterface*>& Materials,FName Tag,bool Collision=false)
    {
        auto* C=NewObject<UProceduralMeshComponent>(Owner);
        C->SetupAttachment(Parent); C->SetMobility(EComponentMobility::Movable);
        C->ComponentTags.Add(Tag); C->SetCanEverAffectNavigation(false);
        C->bUseAsyncCooking=false; C->bUseComplexAsSimpleCollision=true;
        if(Collision) SceneContact::Solid(C,TEXT("wildlife"));
        else C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        for(int32 I=0;I<Sections.Num();++I)
        {
            const auto& S=Sections[I];
            C->CreateMeshSection_LinearColor(I,S.V,S.T,S.N,S.UV,{},{},Collision);
            C->SetMaterial(I,Materials[I]);
        }
        const bool Fauna=Tag==TEXT("NatureAnimal") || Tag==TEXT("NatureBird");
        C->SetCullDistance(Fauna?0.f:65000.f);
        if(Fauna) {C->SetHiddenInGame(true);C->SetCollisionEnabled(ECollisionEnabled::NoCollision);}
        C->RegisterComponent(); return C;
    }
}

bool ValleyNature::CanChangePresence(FVector Centre,double Radius,FVector Eye,FVector Forward,FVector Pilot,FVector Aircraft)
{
    if(Centre.ContainsNaN() || Eye.ContainsNaN() || Forward.IsNearlyZero()) return false;
    const FVector Offset=Centre-Eye;
    const double Size=FMath::Max(0.,Radius),Distance=Offset.Size();
    if(Distance<9000.+Size || FVector::Dist(Centre,Pilot)<9000.+Size || FVector::Dist(Centre,Aircraft)<6000.+Size) return false;
    // Behind the camera plane, plus a generous angular margin for quick turns
    // and wide views. The radius also protects every member and bird orbit.
    return FVector::DotProduct(Offset,Forward.GetSafeNormal())+Size<-.2*Distance;
}

void ValleyNature::FEncounterSchedule::Reset(FRandomStream& Random)
{
    for(auto& Slot:Slots) Slot=FSlot();
    Started=Retired=0;NextAt=Random.FRandRange(35.,75.);
}
int32 ValleyNature::FEncounterSchedule::Occupancy() const
{int32 Count=0;for(const auto& Slot:Slots) Count+=Slot.Active?1:0;return Count;}
bool ValleyNature::FEncounterSchedule::CanTry(double Now) const
{return Now>=NextAt && Occupancy()<2;}
bool ValleyNature::FEncounterSchedule::Activate(int32 Group,double Now,FRandomStream& Random)
{
    if(Group<0 || Group>=4 || !CanTry(Now) || Slots[Group].Active || Now<Slots[Group].AvailableAt) return false;
    Slots[Group].Active=true;Slots[Group].ExpiresAt=Now+Random.FRandRange(70.,150.);
    NextAt=Now+Random.FRandRange(85.,170.);++Started;return true;
}
void ValleyNature::FEncounterSchedule::Retire(int32 Group,double Now,FRandomStream& Random)
{
    if(Group<0 || Group>=4 || !Slots[Group].Active) return;
    Slots[Group].Active=false;Slots[Group].AvailableAt=Now+Random.FRandRange(120.,260.);++Retired;
}

FVector ValleyNature::Ground(float X,float Y)
{
    const double S=ASlopeWorld::TerrainGridSpacing(X,Y);
    const double X0=FMath::FloorToDouble(X/S)*S,Y0=FMath::FloorToDouble(Y/S)*S,U=(X-X0)/S,V=(Y-Y0)/S;
    const double B=ASlopeWorld::TerrainVertexHeightCm(X0,Y0+S),C=ASlopeWorld::TerrainVertexHeightCm(X0+S,Y0);
    if(U+V<=1.)
    {
        const double A=ASlopeWorld::TerrainVertexHeightCm(X0,Y0);
        return {X,Y,A+(C-A)*U+(B-A)*V};
    }
    const double D=ASlopeWorld::TerrainVertexHeightCm(X0+S,Y0+S);
    return {X,Y,D+(D-B)*(U-1.)+(D-C)*(V-1.)};
}

float ValleyNature::FlowerCover(float X,float Y)
{
    float Cover=0.f;
    for(const FVector2D Centre:FlowerBeds())
    {
        const double DistanceSquared=FVector2D::DistSquared(FVector2D(X,Y),Centre);
        if(DistanceSquared>=1800.*1800.) continue;
        const float Distance=float(FMath::Sqrt(DistanceSquared));
        Cover=FMath::Max(Cover,1.f-FMath::SmoothStep(900.f,1800.f,Distance));
    }
    return Cover;
}

const TArray<ValleyNature::FLandmark>& ValleyNature::Landmarks()
{
    static const TArray<FLandmark> Places=[]
    {
        TArray<FLandmark> Result;
        Result.Add({TEXT("wildflowers"),TEXT("Prairie fleurie"),FlowerBeds()[0],EKind::Flowers});
        Result.Add({TEXT("roe_glade"),TEXT("Clairière des chevreuils"),Meadow({-121000.,-62000.},true),EKind::Wildlife});
        Result.Add({TEXT("chamois"),TEXT("Rochers des chamois"),Meadow({7000.,-332000.},true),EKind::Wildlife});
        Result.Add({TEXT("reeds"),TEXT("Roselière du lac"),Shore(1.1,300.),EKind::Shore});
        Result.Add({TEXT("gliding_birds"),TEXT("Balcon des oiseaux"),Meadow({-128000.,-71000.},true),EKind::Birds});
        return Result;
    }();
    return Places;
}

AValleyNature::AValleyNature()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickGroup=TG_PostUpdateWork;
    PrimaryActorTick.TickInterval=0.f;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("NatureRoot")));
    GetRootComponent()->SetMobility(EComponentMobility::Static);
}

void AValleyNature::BeginPlay()
{
    Super::BeginPlay();
    EncounterSeed=int32(GetTypeHash(FGuid::NewGuid()));
    EncounterRandom.Initialize(EncounterSeed);Schedule.Reset(EncounterRandom);
    BuildFlora(); BuildAnimals();
    int32 Terrestrial=0;
    for(const auto& Animal:Animals) if(!Animal.Duck) ++Terrestrial;
    UE_LOG(LogTemp,Display,TEXT("VALLEY_NATURE ready terrestrial=%d ducks=%d birds=%d landmarks=%d"),
        Terrestrial,Animals.Num()-Terrestrial,Birds.Num(),ValleyNature::Landmarks().Num());
}

void AValleyNature::BuildFlora()
{
    FRandomStream Random(262611);
    auto Group=[&](const TCHAR* Path,FName Name,float Distance)
    {
        auto* Mesh=LoadObject<UStaticMesh>(nullptr,Path);
        if(!Mesh) return static_cast<UInstancedStaticMeshComponent*>(nullptr);
        auto* C=NewObject<UInstancedStaticMeshComponent>(this,Name);
        C->SetupAttachment(GetRootComponent()); C->SetMobility(EComponentMobility::Static);
        C->SetStaticMesh(Mesh); C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetCanEverAffectNavigation(false); C->ComponentTags.Add(TEXT("NatureFlora"));
        C->SetCullDistances(FMath::RoundToInt(Distance*.75f),FMath::RoundToInt(Distance)); C->RegisterComponent(); return C;
    };
    auto* Flowers=Group(TEXT("/Game/Meadow/Dandelion/StaticMeshes/Dandelion"),TEXT("NatureWildflowers"),6500);
    auto* Fescue=Group(TEXT("/Game/Meadow/FloweringFescue/StaticMeshes/FloweringFescue"),TEXT("NatureFescue"),9500);
    auto* Shrubs=Group(TEXT("/Game/Meadow/LakePines/LakePines/StaticMeshes/pine_sapling_small_a"),TEXT("NatureSaplings"),50000);
    auto Plant=[&](UInstancedStaticMeshComponent* C,FVector2D P,double Height,double Width=1.)
    {
        if(!C || Protected(P,false)) return;
        const FVector Ground=ValleyNature::Ground(P.X,P.Y),Normal=SurfaceNormal(P);
        if(Ground.Z<Valley::WaterLevel+35. || Normal.Z<.84) return;
        const auto Bounds=C->GetStaticMesh()->GetBounds();
        const double Scale=Height/FMath::Max(1.,double(Bounds.BoxExtent.Z)*2.);
        const FQuat Q=FRotationMatrix::MakeFromZX(Normal,FRotator(0,Random.FRandRange(0,360),0).Vector()).ToQuat();
        const double Bottom=Bounds.Origin.Z-Bounds.BoxExtent.Z;
        C->AddInstance(FTransform(Q,Ground-Normal*(Bottom*Scale+1.),FVector(Scale*Width,Scale*Width,Scale)));
    };
    for(const FVector2D Centre:FlowerBeds())
        for(int Patch=0;Patch<5;++Patch)
        {
            const double A=Random.FRand()*UE_TWO_PI;
            const FVector2D Bed=Centre+FVector2D(FMath::Cos(A),FMath::Sin(A))*Random.FRandRange(180.,1150.);
            for(int I=0;I<25;++I)
            {
                const double T=Random.FRand()*UE_TWO_PI,R=FMath::Sqrt(Random.FRand())*Random.FRandRange(90.,220.);
                const FVector2D P=Bed+FVector2D(FMath::Cos(T),FMath::Sin(T))*R;
                Plant(Flowers,P,Random.FRandRange(28.,38.));
                if(I%4==0) Plant(Fescue,P+FVector2D(22,-16),Random.FRandRange(40.,55.));
            }
        }
    for(int Habitat:{1,2})
    {
        const FVector2D Centre=ValleyNature::Landmarks()[Habitat].Position;
        for(int I=0;I<9;++I)
        {
            const double A=Random.FRand()*UE_TWO_PI;
            Plant(Shrubs,Centre+FVector2D(FMath::Cos(A),FMath::Sin(A))*Random.FRandRange(900.,2100.),Random.FRandRange(75.,145.),1.15);
        }
    }

    // A single small reed bed occupies the bank, not the whole shoreline.
    TArray<FShape> Reed; Reed.SetNum(3);
    const FVector2D Bank=ValleyNature::Landmarks()[3].Position;
    for(int I=0;I<110;++I)
    {
        const FVector2D P=Bank+FVector2D(Random.FRandRange(-600,600),Random.FRandRange(-420,420));
        const double ShoreDistance=Valley::ShoreDistance(P.X,P.Y);
        if(ShoreDistance< -180. || ShoreDistance>750.) continue;
        const FVector Foot(P,FMath::Max(double(Valley::WaterLevel)-20.,ValleyNature::Ground(P.X,P.Y).Z));
        const double H=Random.FRandRange(70,135);
        const FVector Tip=Foot+FVector(Random.FRandRange(-12,12),Random.FRandRange(-12,12),H);
        Reed[0].Tube(Foot,Tip,.65,.35);
        Reed[1].Tube(Tip-FVector(0,0,21),Tip-FVector(0,0,5),2.1,2.1);
        for(int Leaf=0;Leaf<3;++Leaf)
        {
            const double A=Random.FRand()*UE_TWO_PI;
            const FVector Start=Foot+FVector(0,0,H*(.15+Leaf*.13));
            const FVector End=Start+FVector(FMath::Cos(A)*32,FMath::Sin(A)*32,H*.42);
            const FVector Side(-FMath::Sin(A)*2,FMath::Cos(A)*2,0);
            Reed[2].Face(Start-Side,End,Start+Side); Reed[2].Face(Start+Side,End,Start-Side);
        }
    }
    auto* Reeds=Shape(this,GetRootComponent(),Reed,{Colour(this,{.19f,.26f,.07f}),Colour(this,{.18f,.10f,.043f}),Colour(this,{.22f,.32f,.09f})},TEXT("NatureFlora"));
    Reeds->SetCullDistance(18000.f);
    UE_LOG(LogTemp,Display,TEXT("VALLEY_NATURE flora flowers=%d fescue=%d saplings=%d reed_beds=1"),
        Flowers?Flowers->GetInstanceCount():0,Fescue?Fescue->GetInstanceCount():0,Shrubs?Shrubs->GetInstanceCount():0);
}

void AValleyNature::BuildAnimals()
{
    auto* Brown=Colour(this,{.28f,.15f,.072f});
    auto* DarkBrown=Colour(this,{.12f,.085f,.052f});
    auto* Cream=Colour(this,{.66f,.59f,.43f});
    auto* Dark=Colour(this,{.024f,.021f,.017f});
    auto* Feather=Colour(this,{.12f,.105f,.075f});
    auto* Green=Colour(this,{.045f,.18f,.10f});
    auto* Bill=Colour(this,{.52f,.36f,.055f});
    auto Root=[&](FVector Position,float Bearing)
    {
        auto* C=NewObject<USceneComponent>(this); C->SetupAttachment(GetRootComponent());
        C->SetHiddenInGame(true);C->SetRelativeLocationAndRotation(Position,FRotator(0,Bearing,0)); C->RegisterComponent(); return C;
    };
    for(int Habitat:{1,2}) for(int Individual=0;Individual<2;++Individual)
    {
        const bool Chamois=Habitat==2;
        // Build an invisible reusable pool. Actual habitats and grounded poses
        // are chosen later, independently for each encounter and session.
        const FVector Ground=ValleyNature::Ground(0,0);
        const float Bearing=0.f;
        const FTransform Frame(FRotator(0,Bearing,0),Ground);
        auto* AnimalRoot=Root(Ground,Bearing);
        double Back=0.;
        const auto Body=QuadrupedBody(Chamois,Frame,Back);
        auto* BodyMesh=Shape(this,AnimalRoot,Body,{Chamois?DarkBrown:Brown,Cream,Dark},TEXT("NatureAnimal"),true);
        TArray<FShape> Head; Head.SetNum(3);
        Head[0].Tube({0,0,-5},{15,0,22},10.,6.);
        Head[0].Ellipsoid({20,0,24},{15,7.5,10.},FRotator(-12,0,0));
        Head[0].Ellipsoid({34,0,19},{12,5.2,6.2},FRotator(-15,0,0));
        Head[2].Ellipsoid({43,0,16},{3.3,4.9,3.6});
        for(int Side:{-1,1})
        {
            Head[0].Ellipsoid({9,Side*10.,35},{4.,9.5,3.2},FRotator(0,0,Side*35.));
            Head[1].Ellipsoid({9.7,Side*10.2,36.2},{2.7,7.,1.5},FRotator(0,0,Side*35.));
            Head[2].Ellipsoid({24,Side*7.1,27.5},{2,1.5,2});
            if(Chamois)
            {
                Head[1].Ellipsoid({31,Side*5.7,23},{10,1.4,2.7},FRotator(-25,0,0));
                Head[2].Tube({12,Side*5.,32},{9,Side*5.6,48},1.9,1.3);
                Head[2].Tube({9,Side*5.6,48},{3,Side*5.8,52},1.3,.8);
                Head[2].Tube({3,Side*5.8,52},{0,Side*5.8,47},.8,.25);
            }
            else if(Individual==0)
            {
                Head[2].Tube({11,Side*5.,33},{3,Side*9.,50},1.7,1.);
                Head[2].Tube({3,Side*9.,50},{-3,Side*11.,61},1.,.15);
                Head[2].Tube({5,Side*8.,46},{14,Side*12.,53},1.,.15);
            }
        }
        auto* HeadMesh=Shape(this,AnimalRoot,Head,{Chamois?DarkBrown:Brown,Cream,Dark},TEXT("NatureAnimal"));
        HeadMesh->SetRelativeLocation({27,0,Back+8.});
        Animals.Add({AnimalRoot,BodyMesh,HeadMesh,Ground,Bearing,float(Individual*1.9+Habitat),Habitat-1,false,false});
    }

    for(int Individual=0;Individual<2;++Individual)
    {
        const FVector C(0,0,Valley::WaterLevel+6.);
        auto* DuckRoot=Root(C,Individual?70:95);
        TArray<FShape> Duck; Duck.SetNum(4);
        Duck[0].Ellipsoid({0,0,7},{26,12,11});
        Duck[1].Ellipsoid({-4,0,13},{19,10,6});
        Duck[0].Tube({-18,0,8},{-34,0,12},8.,.4);
        Duck[2].Tube({17,0,11},{22,0,25},4.5,4.2);
        Duck[2].Ellipsoid({24,0,28},{8,6,7});
        Duck[3].Ellipsoid({34,0,26},{7,4.5,1.8});
        auto* DuckMesh=Shape(this,DuckRoot,Duck,{Brown,Feather,Individual?Brown:Green,Bill},TEXT("NatureAnimal"));
        Animals.Add({DuckRoot,DuckMesh,nullptr,C,float(Individual?70:95),float(Individual*2.),2,true,false});
    }

    for(int I=0;I<3;++I)
    {
        TArray<FShape> Bird; Bird.SetNum(2);
        Bird[0].Ellipsoid({0,0,0},{24,7,7});
        Bird[0].Ellipsoid({22,0,3},{9,5.5,6});
        Bird[1].Tube({28,0,3},{36,0,0},3.4,.2);
        // Long, tapered wings with separated outer feathers, slightly raised
        // tips and a broad tail make a gliding silhouette from below or above.
        for(int Side:{-1,1})
        {
            const FVector A(8,Side*4.,3),B(-18,Side*7.,2),C(-23,Side*54.,8),D(1,Side*66.,11);
            Bird[0].Face(A,B,C); Bird[0].Face(A,C,D);
            Bird[0].Face(C,B,A); Bird[0].Face(D,C,A);
            for(int F=0;F<5;++F)
            {
                const FVector FeatherRoot(-20.+F*4.7,Side*(48.+F*1.7),8.+F*.6);
                const FVector Tip=FeatherRoot+FVector(-8.+F*3.,Side*(34.-F*2.5),5.);
                const FVector Width(3.5,0,0);
                Bird[1].Face(FeatherRoot-Width,Tip,FeatherRoot+Width); Bird[1].Face(FeatherRoot+Width,Tip,FeatherRoot-Width);
            }
        }
        Bird[0].Face({-19,-5,-1},{-42,-16,0},{-42,16,0});
        Bird[0].Face({-19,-5,-1},{-42,16,0},{-19,5,-1});
        Bird[0].Face({-42,16,0},{-42,-16,0},{-19,-5,-1});
        Bird[0].Face({-19,5,-1},{-42,16,0},{-19,-5,-1});
        auto* Mesh=Shape(this,GetRootComponent(),Bird,{Feather,Dark},TEXT("NatureBird"));
        Birds.Add({Mesh,FVector::ZeroVector,6500.,I*2.1,.085+I*.009,false});
    }
}

bool AValleyNature::FindEncounter(int32 Group,FVector Eye,FVector Forward,FVector Pilot,FVector Aircraft)
{
    const int32 Count=Group==3 && EncounterRandom.FRand()<.15f?3:EncounterRandom.RandRange(1,2);
    for(int32 Try=0;Try<28;++Try)
    {
        const double Angle=EncounterRandom.FRand()*UE_TWO_PI;
        const double Range=EncounterRandom.FRandRange(Group==3?28000.:12500.,Group==3?65000.:38000.);
        const FVector2D P=Group==2?Shore(Angle,-EncounterRandom.FRandRange(1000.,2600.)):
            FVector2D(Eye)+FVector2D(FMath::Cos(Angle),FMath::Sin(Angle))*Range;
        if(FMath::Abs(P.X)>520000. || FMath::Abs(P.Y)>520000. || Protected(P,true)) continue;
        FVector Centre=ValleyNature::Ground(P.X,P.Y);
        double Radius=850.;
        double OrbitRadius=0.;
        if(Group==3)
        {
            OrbitRadius=EncounterRandom.FRandRange(4500.,7500.);
            const double Outside=OrbitRadius+(Count-1)*650.;
            double Top=Centre.Z,Low=Centre.Z;
            for(int Sample=0;Sample<32;++Sample)
            {
                const double A=Sample*UE_TWO_PI/32.;
                const FVector2D At=P+FVector2D(FMath::Cos(A),FMath::Sin(A))*Outside;
                const double Height=ValleyNature::Ground(At.X,At.Y).Z;
                Top=FMath::Max(Top,Height);Low=FMath::Min(Low,Height);
            }
            // Gliders of the natural kind favour the rising ground and ridges.
            if(Top<8500. && Top-Low<1800.) continue;
            Centre.Z=Top+6000.+EncounterRandom.FRandRange(0.,1800.);
            Radius=Outside+500.;
        }
        else if(Group==2)
        {
            if(FVector2D::Distance(P,FVector2D(Eye))>70000.) continue;
            Centre.Z=Valley::WaterLevel+6.;
        }
        else
        {
            if(Centre.Z<Valley::WaterLevel+180. || SurfaceNormal(P).Z<.95) continue;
            if(Group==0 && (Centre.Z>23000. || Valley::Woodland(P.X,P.Y)>.66f)) continue;
            if(Group==1)
            {
                const double Relief=FMath::Max(FMath::Abs(ValleyNature::Ground(P.X+6500,P.Y).Z-Centre.Z),
                    FMath::Abs(ValleyNature::Ground(P.X,P.Y+6500).Z-Centre.Z));
                if(Centre.Z<8500. || Relief<1400.) continue;
            }
        }
        if(!ValleyNature::CanChangePresence(Centre,Radius,Eye,Forward,Pilot,Aircraft)) continue;
        bool Clear=true;
        for(int Other=0;Other<4;++Other)
            if(Schedule.Slots[Other].Active && FVector::Dist(Centre,Encounters[Other].Centre)<12000.+Radius+Encounters[Other].Radius) Clear=false;
        if(!Clear) continue;
        TArray<FVector> Positions;
        for(int Individual=0;Group<3 && Individual<Count;++Individual)
        {
            const FVector2D At=P+FVector2D(Individual?EncounterRandom.FRandRange(260.,500.):0.,
                Individual?EncounterRandom.FRandRange(-250.,250.):0.);
            const FVector Ground=ValleyNature::Ground(At.X,At.Y);
            if(Protected(At,true)) {Clear=false;break;}
            if(Group==2)
            {
                // Include each duck's complete swimming loop, including islands.
                for(int Sample=0;Sample<8;++Sample)
                {
                    const double A=Sample*UE_TWO_PI/8.;
                    const FVector2D Swim=At+FVector2D(FMath::Cos(A)*150.,FMath::Sin(A)*100.);
                    if(ValleyNature::Ground(Swim.X,Swim.Y).Z>Valley::WaterLevel-40.
                        || Valley::ShoreDistance(Swim.X,Swim.Y)>-180.) Clear=false;
                }
                Positions.Add(FVector(At,Valley::WaterLevel+6.));
            }
            else
            {
                if(Ground.Z<Valley::WaterLevel+180. || SurfaceNormal(At).Z<.95
                    || GetWorld()->OverlapBlockingTestByChannel(Ground+FVector(0,0,80),FQuat::Identity,
                        SceneContact::Channel,FCollisionShape::MakeSphere(75),FCollisionQueryParams(SCENE_QUERY_STAT(NatureStance),false,this)))
                    Clear=false;
                Positions.Add(Ground);
            }
        }
        if(!Clear) continue;
        Encounters[Group]={Centre,Radius,Count};
        if(Group==3)
        {
            for(int I=0;I<Count;++I)
            {
                auto& Bird=Birds[I]; Bird.Centre=Centre;Bird.Radius=OrbitRadius+I*650.;
                Bird.Phase=EncounterRandom.FRand()*UE_TWO_PI;Bird.Rate=EncounterRandom.FRandRange(.065,.10);
            }
        }
        else
        {
            int32 Individual=0;
            for(auto& Animal:Animals) if(Animal.Group==Group && Individual<Count)
            {
                Animal.Centre=Positions[Individual++];Animal.Bearing=EncounterRandom.FRandRange(0.f,360.f);
                Animal.Phase=EncounterRandom.FRand()*UE_TWO_PI;
                if(auto* AnimalRoot=Animal.Root.Get()) AnimalRoot->SetRelativeLocationAndRotation(Animal.Centre,FRotator(0,Animal.Bearing,0));
                if(!Animal.Duck)
                {
                    double Back=0.;
                    const auto Sections=QuadrupedBody(Group==1,FTransform(FRotator(0,Animal.Bearing,0),Animal.Centre),Back);
                    if(auto* Body=Animal.Body.Get())
                    {
                        Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                        for(int I=0;I<Sections.Num();++I)
                        {
                            const auto& S=Sections[I];
                            Body->CreateMeshSection_LinearColor(I,S.V,S.T,S.N,S.UV,{},{},true);
                        }
                    }
                    if(auto* Head=Animal.Head.Get()) Head->SetRelativeLocation({27,0,Back+8.});
                }
            }
        }
        return true;
    }
    return false;
}

void AValleyNature::SetEncounterVisible(int32 Group,bool Visible)
{
    if(Group==3)
    {
        for(int I=0;I<Birds.Num();++I)
        {
            Birds[I].Visible=Visible && I<Encounters[Group].Count;
            if(auto* Mesh=Birds[I].Mesh.Get()) Mesh->SetHiddenInGame(!Birds[I].Visible);
        }
    }
    else
    {
        int32 Individual=0;
        for(auto& Animal:Animals) if(Animal.Group==Group)
        {
            Animal.Visible=Visible && Individual++<Encounters[Group].Count;
            // Disable contact first. A hidden or relocating animal never leaves
            // an invisible obstacle behind for the pilot or glider.
            if(auto* Body=Animal.Body.Get()) Body->SetCollisionEnabled(Animal.Visible && !Animal.Duck?
                ECollisionEnabled::QueryAndPhysics:ECollisionEnabled::NoCollision);
            if(auto* AnimalRoot=Animal.Root.Get()) AnimalRoot->SetHiddenInGame(!Animal.Visible,true);
        }
    }
}

void AValleyNature::UpdateEncounters(double Dt,FVector Eye,FVector Forward,FVector Pilot,FVector Aircraft,bool MenuOpen,bool Stable)
{
    bEncounterPaused=MenuOpen;
    if(MenuOpen) return;
    EncounterSeconds+=FMath::Clamp(Dt,0.,1.);
    if(!Stable || EncounterSeconds<CheckAt) return;
    CheckAt=EncounterSeconds+1.;
    for(int Group=0;Group<4;++Group)
    {
        const auto& Slot=Schedule.Slots[Group];const auto& Encounter=Encounters[Group];
        if(Slot.Active && EncounterSeconds>=Slot.ExpiresAt
            && ValleyNature::CanChangePresence(Encounter.Centre,Encounter.Radius,Eye,Forward,Pilot,Aircraft))
        {
            SetEncounterVisible(Group,false);Schedule.Retire(Group,EncounterSeconds,EncounterRandom);
        }
    }
    if(!Schedule.CanTry(EncounterSeconds)) return;
    int32 Order[4]={0,1,2,3};
    for(int I=3;I>0;--I) Swap(Order[I],Order[EncounterRandom.RandRange(0,I)]);
    for(int Group:Order)
        if(!Schedule.Slots[Group].Active && EncounterSeconds>=Schedule.Slots[Group].AvailableAt
            && FindEncounter(Group,Eye,Forward,Pilot,Aircraft)
            && Schedule.Activate(Group,EncounterSeconds,EncounterRandom))
        {
            SetEncounterVisible(Group,true);AnimateAnimals();return;
        }
    Schedule.NextAt=EncounterSeconds+EncounterRandom.FRandRange(20.,40.);
}

void AValleyNature::AnimateAnimals()
{
    const double Time=EncounterSeconds;
    for(const FAnimal& Animal:Animals)
    {
        if(!Animal.Visible) continue;
        if(Animal.Duck)
        {
            if(auto* Root=Animal.Root.Get())
            {
                const double A=Time*.025+Animal.Phase;
                Root->SetRelativeLocation(Animal.Centre+FVector(120*FMath::Cos(A),70*FMath::Sin(A),.65*FMath::Sin(Time*1.8+Animal.Phase)));
                Root->SetRelativeRotation(FRotator(0,FMath::RadiansToDegrees(FMath::Atan2(70*FMath::Cos(A),-120*FMath::Sin(A))),0));
            }
        }
        else if(auto* Head=Animal.Head.Get())
            Head->SetRelativeRotation(FRotator(-5.+4.*FMath::Sin(Time*.29+Animal.Phase),
                11.*FMath::Sin(Time*.17+Animal.Phase),1.2*FMath::Sin(Time*.23+Animal.Phase)));
    }
    for(const FBird& Bird:Birds)
        if(auto* Mesh=Bird.Visible?Bird.Mesh.Get():nullptr)
        {
            const double A=Time*Bird.Rate+Bird.Phase;
            Mesh->SetRelativeLocation(Bird.Centre+FVector(FMath::Cos(A)*Bird.Radius,FMath::Sin(A)*Bird.Radius,160.*FMath::Sin(A*.7+Bird.Phase)));
            Mesh->SetRelativeRotation(FRotator(2.*FMath::Sin(A),FMath::RadiansToDegrees(A)+90.,-13.));
        }
}

void AValleyNature::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* PC=GetWorld()?GetWorld()->GetFirstPlayerController():nullptr;
    const auto* Plane=PC?Cast<ASlopeFlightPawn>(PC->GetPawn()):nullptr;
    if(!PC || !Plane || Plane->IsMenuOpen())
    {
        bHaveGameView=false;StableViewSeconds=0.;bEncounterPaused=true;return;
    }
    FVector Eye;FRotator View;PC->GetPlayerViewPoint(Eye,View);
    const FVector Forward=View.Vector();
    // Camera changes and teleports must settle before any presence change.
    // This also lets the camera manager replace the previous menu frame.
    if(!bHaveGameView || FVector::DistSquared(Eye,LastEye)>600.*600.
        || FVector::DotProduct(Forward,LastForward)<.985) StableViewSeconds=0.;
    else StableViewSeconds+=FMath::Clamp(double(DeltaSeconds),0.,.1);
    LastEye=Eye;LastForward=Forward;bHaveGameView=true;
    UpdateEncounters(DeltaSeconds,Eye,Forward,Plane->PilotPosition(),Plane->GetActorLocation(),false,StableViewSeconds>.75);
    AnimateAnimals();
}

ValleyNature::FEncounterDebug AValleyNature::GetEncounterDebug() const
{
    ValleyNature::FEncounterDebug D;
    D.Seed=EncounterSeed;D.PooledAnimals=Animals.Num();D.PooledBirds=Birds.Num();
    D.ActiveGroups=Schedule.Occupancy();D.Started=Schedule.Started;D.Retired=Schedule.Retired;
    D.Seconds=EncounterSeconds;D.NextAt=Schedule.NextAt;D.Paused=bEncounterPaused;
    for(const auto& Animal:Animals) if(Animal.Visible)
    {++D.ActiveAnimals;if(const auto* AnimalRoot=Animal.Root.Get()) D.VisiblePositions.Add(AnimalRoot->GetComponentLocation());}
    for(const auto& Bird:Birds) if(Bird.Visible)
    {++D.ActiveBirds;if(const auto* Mesh=Bird.Mesh.Get()) D.VisiblePositions.Add(Mesh->GetComponentLocation());}
    return D;
}

#if !UE_BUILD_SHIPPING
bool AValleyNature::VerifyEncountersForProof(FString& Failure)
{
    auto Fail=[&](const TCHAR* Why){Failure=Why;return false;};
    if(Animals.Num()!=6 || Birds.Num()!=3 || Schedule.Occupancy()!=0 || Schedule.Started!=0)
        return Fail(TEXT("The initial wildlife pool must be hidden, with no encounter started."));
    for(const auto& Animal:Animals)
        if(Animal.Visible || !Animal.Body.IsValid() || !Animal.Body->bHiddenInGame
            || Animal.Body->GetCollisionEnabled()!=ECollisionEnabled::NoCollision)
            return Fail(TEXT("An inactive animal retained visibility or collision."));
    for(const auto& Bird:Birds)
        if(Bird.Visible || !Bird.Mesh.IsValid() || !Bird.Mesh->bHiddenInGame)
            return Fail(TEXT("An inactive bird was visible."));

    // The isolated proof advances the real placement/scheduler code with a
    // specified observer. Restore the player's untouched schedule afterward.
    const auto SavedSchedule=Schedule;const auto SavedRandom=EncounterRandom;
    const double SavedSeconds=EncounterSeconds,SavedCheck=CheckAt;
    const bool SavedPaused=bEncounterPaused;
    EncounterRandom.Initialize(262611);Schedule.Reset(EncounterRandom);EncounterSeconds=CheckAt=0.;
    const bool Passed=[&]()
    {
        const FVector Observer=ValleyNature::Ground(12500,-7000)+FVector(0,0,170);
        const FVector Direction=FVector::ForwardVector;
        for(int Second=0;Second<30;++Second) UpdateEncounters(1.,Observer,Direction,Observer,Observer,false);
        if(Schedule.Started!=0) return Fail(TEXT("Wildlife appeared before the initial quiet interval."));
        int32 Target=INDEX_NONE;
        for(int Second=0;Second<900 && Target==INDEX_NONE;++Second)
        {
            UpdateEncounters(1.,Observer,Direction,Observer,Observer,false);AnimateAnimals();
            if(Schedule.Occupancy()>2) return Fail(TEXT("Encounter occupancy exceeded two groups."));
            for(int Group=0;Group<2;++Group) if(Schedule.Slots[Group].Active) Target=Group;
        }
        if(Target==INDEX_NONE) return Fail(TEXT("No suitable terrestrial encounter was activated in the bounded placement proof."));
        for(int Group=0;Group<4;++Group) if(Schedule.Slots[Group].Active
            && !ValleyNature::CanChangePresence(Encounters[Group].Centre,Encounters[Group].Radius,Observer,Direction,Observer,Observer))
            return Fail(TEXT("An encounter appeared inside the observer's protected view or distance."));
        for(const auto& Animal:Animals) if(Animal.Visible && !Animal.Duck)
        {
            if(!Animal.Centre.Equals(ValleyNature::Ground(Animal.Centre.X,Animal.Centre.Y),.1)
                || Animal.Body->bHiddenInGame || Animal.Body->GetCollisionEnabled()==ECollisionEnabled::NoCollision)
                return Fail(TEXT("A visible quadruped lacks grounded placement or its physical body."));
        }
        const double BeforeMenu=EncounterSeconds;const int32 BeforeStarts=Schedule.Started,BeforeRetires=Schedule.Retired;
        for(int Second=0;Second<300;++Second) UpdateEncounters(1.,Observer,-Direction,Observer,Observer,true);
        if(EncounterSeconds!=BeforeMenu || Schedule.Started!=BeforeStarts || Schedule.Retired!=BeforeRetires)
            return Fail(TEXT("The menu changed the encounter clock or occupancy."));

        const FVector Centre=Encounters[Target].Centre;
        const FVector Watching=Centre+FVector(35000,0,2500),Looking=(Centre-Watching).GetSafeNormal();
        for(int Second=0;Second<300;++Second) UpdateEncounters(1.,Watching,Looking,Watching,Watching,false);
        if(!Schedule.Slots[Target].Active || EncounterSeconds<Schedule.Slots[Target].ExpiresAt)
            return Fail(TEXT("An observed encounter disappeared instead of waiting off screen."));
        // A switched camera is never used until its view has settled.
        UpdateEncounters(1.,Watching,-Looking,Watching,Watching,false,false);
        if(!Schedule.Slots[Target].Active) return Fail(TEXT("An unstable camera view retired wildlife."));
        UpdateEncounters(1.,Watching,-Looking,Watching,Watching,false);
        if(Schedule.Slots[Target].Active) return Fail(TEXT("An expired encounter did not retire safely behind the observer."));
        for(const auto& Animal:Animals) if(Animal.Group==Target
            && (Animal.Visible || !Animal.Body->bHiddenInGame || Animal.Body->GetCollisionEnabled()!=ECollisionEnabled::NoCollision))
            return Fail(TEXT("Retired wildlife left an invisible collider."));
        Failure=FString::Printf(TEXT("pool=6+3 quiet=1 placement=1 menu_pause=1 watched_retirement_blocked=1 hidden_collision_off=1 started=%d retired=%d"),
            Schedule.Started,Schedule.Retired);
        return true;
    }();
    for(int Group=0;Group<4;++Group) SetEncounterVisible(Group,false);
    Schedule=SavedSchedule;EncounterRandom=SavedRandom;EncounterSeconds=SavedSeconds;CheckAt=SavedCheck;
    bEncounterPaused=SavedPaused;bHaveGameView=false;StableViewSeconds=0.;
    return Passed;
}
#endif
