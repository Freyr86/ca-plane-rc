#include "POISites.h"
#include "SlopeWorld.h"

namespace
{
    const FVector2D Turbines[]={FVector2D(95000.,-85000.),FVector2D(125000.,-95000.),FVector2D(160000.,-95000.)};
    const FVector2D FarmRoad[]={FVector2D(-16500.,4200.),FVector2D(-13000.,1500.),FVector2D(-11300.,0.)};

    FVector Ground(FVector2D P)
    { return FVector(P,ASlopeWorld::TerrainHeightCm(P.X,P.Y)); }

    FVector2D FarmWorld(FVector2D Local)
    { return POISites::FarmCentre()+Local.GetRotated(POISites::FarmYaw()); }

    FVector2D FarmLocal(double X,double Y)
    { return (FVector2D(X,Y)-POISites::FarmCentre()).GetRotated(-POISites::FarmYaw()); }

    const TArray<FVector2D>& WindRoad()
    {
        static const TArray<FVector2D> Points=[]
        {
            const FVector2D Direction=(Turbines[2]-Turbines[0]).GetSafeNormal();
            const FVector2D Side(-Direction.Y,Direction.X);
            TArray<FVector2D> Result={Turbines[0]+Side*2500.};
            for(const FVector2D P:Turbines) Result.Add(P+Side*1100.);
            return Result;
        }();
        return Points;
    }

    bool NearSegment(FVector2D P,FVector2D A,FVector2D B,double Radius)
    {
        const FVector2D D=B-A;
        const double T=D.SizeSquared()>1.e-9?FMath::Clamp(FVector2D::DotProduct(P-A,D)/D.SizeSquared(),0.,1.):0.;
        return FVector2D::DistSquared(P,A+T*D)<=Radius*Radius;
    }
}

FVector2D POISites::FarmCentre() { return {60000.,87500.}; }
double POISites::FarmYaw() { return 0.; }
FVector2D POISites::FarmHalfSize() { return {11000.,7500.}; }

FVector POISites::FarmPoint(FVector Local)
{
    FVector Point=Ground(FarmWorld(FVector2D(Local)));
    Point.Z+=Local.Z;
    return Point;
}

const TArray<FVector>& POISites::FarmTrack()
{
    static const TArray<FVector> Points=[]
    {
        TArray<FVector> Result;
        for(const FVector2D P:FarmRoad) Result.Add(Ground(FarmWorld(P)));
        return Result;
    }();
    return Points;
}

FVector POISites::TurbineCentre(int32 Index)
{ return Ground(Turbines[FMath::Clamp(Index,0,TurbineCount-1)]); }

FVector2D POISites::WindFarmCentre()
{ return (Turbines[0]+Turbines[1]+Turbines[2])/3.; }

FVector POISites::WindFarmAccess() { return Ground(WindRoad()[0]); }

const TArray<FVector>& POISites::WindFarmTrack()
{
    static const TArray<FVector> Points=[]
    {
        TArray<FVector> Result;
        for(const FVector2D P:WindRoad()) Result.Add(Ground(P));
        return Result;
    }();
    return Points;
}

bool POISites::Crop(double X,double Y)
{
    const FVector2D Local=FarmLocal(X,Y),Half=FarmHalfSize();
    return FMath::Abs(Local.X)<=Half.X && FMath::Abs(Local.Y)<=Half.Y;
}

bool POISites::Clearing(double X,double Y)
{
    if(!FMath::IsFinite(X) || !FMath::IsFinite(Y)) return false;
    const FVector2D Local=FarmLocal(X,Y),Half=FarmHalfSize();
    if(FMath::Abs(Local.X)<=Half.X+100. && FMath::Abs(Local.Y)<=Half.Y+100.) return true;
    if(Local.X>=-16600. && Local.X<=-11200. && Local.Y>=-3000. && Local.Y<=3500.) return true;
    for(int32 I=1;I<UE_ARRAY_COUNT(FarmRoad);++I)
        if(NearSegment(Local,FarmRoad[I-1],FarmRoad[I],250.)) return true;
    const FVector2D P(X,Y);
    for(const FVector2D Centre:Turbines)
        if(FVector2D::DistSquared(P,Centre)<=FMath::Square(1600.)) return true;
    const auto& Road=WindRoad();
    if(FVector2D::DistSquared(P,Road[0])<=FMath::Square(1400.)) return true;
    for(int32 I=1;I<Road.Num();++I)
        if(NearSegment(P,Road[I-1],Road[I],350.)) return true;
    return false;
}

FVector POISites::WalkingPoint(bool Farm)
{ return Farm?FarmTrack()[0]:WindFarmAccess(); }

FTransform POISites::Overview(bool Farm)
{
    const FVector Target=Farm?FarmPoint({-4000.,0.,350.}):Ground(WindFarmCentre())+FVector(0,0,5000.);
    const FVector Eye=Farm?FarmPoint({-21000.,-24000.,12000.}):Target+FVector(-26000.,34000.,16000.);
    return FTransform((Target-Eye).Rotation(),Eye);
}
