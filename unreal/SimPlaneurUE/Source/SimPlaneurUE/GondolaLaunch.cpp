#include "GondolaLaunch.h"
#include "GondolaRoute.h"
#include "ValleyLandscape.h"

namespace GondolaLaunch
{
    // Independent constants avoid cross-translation-unit initialization of
    // Gondola::Forward or the lazily constructed station datums.
    const FVector2D Forward(.049824661146971025,.9987579802642829);
    const FVector2D Right(-.9987579802642829,.049824661146971025);
    const float Heading=87.1440747f;
    // Upper station local coordinates: 17 m downhill, 24 m towards its office.
    const FVector2D Pilot(16687.682771315573,-321982.532246798);
    const FVector2D Sock=Pilot+Forward*(-50.)+Right*1000.;
    const FVector2D Bench=Pilot-Forward*300.+Right*600.;
    // From the side step to the rear of the launch apron, outside the cable lanes.
    const FVector2D AccessStart(18133.503847507676,-323105.9651177959);
    const FVector2D AccessEnd=Pilot-Forward*350.;
}

namespace
{
    FVector2D Local(float X,float Y)
    {
        const FVector2D D=FVector2D(X,Y)-GondolaLaunch::Pilot;
        return {FVector2D::DotProduct(D,GondolaLaunch::Forward),FVector2D::DotProduct(D,GondolaLaunch::Right)};
    }

    double ApronBlend(float X,float Y)
    {
        const FVector2D P=Local(X,Y);
        // A 13 m-wide, gently sloping stance keeps even the 9 m glider clear.
        // Earthworks end within 12 m along / 13.5 m across the pilot.
        const double Outside=FMath::Max(FMath::Abs(P.X)-500.,FMath::Abs(P.Y)-650.);
        return 1.-FMath::SmoothStep(0.,700.,Outside);
    }

    struct FAccessSample { double T,Distance,StationSide; };
    FAccessSample Access(float X,float Y)
    {
        const FVector2D Segment=GondolaLaunch::AccessEnd-GondolaLaunch::AccessStart;
        const FVector2D Offset=FVector2D(X,Y)-GondolaLaunch::AccessStart;
        const double T=FMath::Clamp(FVector2D::DotProduct(Offset,Segment)/Segment.SizeSquared(),0.,1.);
        const double StationSide=FVector2D::DotProduct(FVector2D(X-19000.,Y+323800.),GondolaLaunch::Right);
        return {T,(Offset-Segment*T).Size(),StationSide};
    }

    double AccessBlend(const FAccessSample& P)
    {
        // Leave the station slab and its side step at their original datum.
        return (1.-FMath::SmoothStep(100.,400.,P.Distance))*FMath::SmoothStep(1050.,1650.,P.StationSide);
    }

    double ApronDatum()
    {
        // Slightly above the original ridge. Never use the graded height here:
        // Ground() and the world height wrapper both call Height() recursively.
        static const double Z=Valley::Height(GondolaLaunch::Pilot.X,GondolaLaunch::Pilot.Y)+35.;
        return Z;
    }
}

float GondolaLaunch::Height(float X,float Y,float Existing)
{
    if(!Gondola::InPatch(X,Y)) return Existing;
    const FVector2D P=Local(X,Y);
    const double Apron=ApronBlend(X,Y);
    const double Plane=ApronDatum()-.08*P.X;
    double Z=FMath::Lerp(double(Existing),Plane,Apron);
    const FAccessSample Path=Access(X,Y);
    const double Weight=AccessBlend(Path)*(1.-Apron);
    if(Weight>0.)
    {
        const double StationGround=Gondola::Station(1).FloorZ-15.;
        const double PathGround=FMath::Lerp(StationGround,ApronDatum()+28.,Path.T);
        Z=FMath::Lerp(Z,PathGround,Weight);
    }
    return Z;
}

float GondolaLaunch::SurfaceBlend(float X,float Y)
{
    if(!Gondola::InPatch(X,Y)) return 0.f;
    const double Apron=ApronBlend(X,Y);
    return Apron+AccessBlend(Access(X,Y))*(1.-Apron);
}

bool GondolaLaunch::Clearing(float X,float Y)
{
    const FVector2D P=Local(X,Y);
    // Keep the approach and the first 100 m of flight clear; the launch axis
    // is parallel to, and 24 m away from, the cable car line.
    return (P.X>-1600. && P.X<10000. && FMath::Abs(P.Y)<1700.)
        || Access(X,Y).Distance<650.;
}

bool GondolaLaunch::ShortGrass(float X,float Y)
{
    const FVector2D P=Local(X,Y);
    return (P.X>-950. && P.X<1500. && FMath::Abs(P.Y)<1200.)
        || Access(X,Y).Distance<300.;
}

bool GondolaLaunch::Footprint(float X,float Y)
{
    const FVector2D P(X,Y);
    const FVector2D FromBench=P-Bench;
    const bool UnderBench=FMath::Abs(FVector2D::DotProduct(FromBench,Forward))<35.
        && FMath::Abs(FVector2D::DotProduct(FromBench,Right))<110.;
    return FVector2D::DistSquared(P,Sock)<FMath::Square(35.)
        || FVector2D::DistSquared(P,Point(-450.,900.))<FMath::Square(150.) || UnderBench;
}

FVector GondolaLaunch::Ground(float X,float Y)
{ return {X,Y,Gondola::SurfaceHeight(X,Y)}; }
