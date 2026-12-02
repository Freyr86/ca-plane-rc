#include "GondolaRoute.h"
#include "GondolaLaunch.h"
#include "ValleyLandscape.h"

namespace Gondola
{
    const FVector2D Departure(21200.,-279700.);
    const FVector2D Arrival(19000.,-323800.);
    const FVector2D Forward=(Arrival-Departure).GetSafeNormal();
    const FVector2D Right(-Forward.Y,Forward.X);
    const FVector2D PatchMin(12500.,-332500.),PatchMax(30000.,-272500.);
}

namespace
{
    constexpr double PylonFractions[]={.14,.31,.48,.65,.82,.94};
    double Graded(float X,float Y)
    { return Gondola::Height(X,Y,Valley::Height(X,Y)); }
    double Sag(const Gondola::FSupport& A,const Gondola::FSupport& B)
    {
        // Guide rollers keep the station strand horizontal under the canopy.
        return A.IsStation && B.IsStation ? 2.
            : FMath::Clamp(FVector::Dist2D(A.Cable,B.Cable)*.020,45.,180.);
    }
    FVector Strand(const Gondola::FSupport& A,const Gondola::FSupport& B,double T,int32 Side)
    {
        T=FMath::Clamp(T,0.,1.);
        FVector P=FMath::Lerp(A.Cable,B.Cable,T);
        P.Z-=Sag(A,B)*4.*T*(1.-T);
        return P+FVector(Gondola::Right*Gondola::TrackOffset*(Side<0?-1.:1.),0.);
    }
}

const Gondola::FStation& Gondola::Station(int32 Index)
{
    static const TArray<FStation> Stations=[]
    {
        TArray<FStation> Result;
        for(int32 I=0;I<2;++I)
        {
            const FVector2D Centre=I==0?Departure:Arrival;
            const FVector2D Facing=Forward*(I==0?1.:-1.);
            // Station datums depend only on original relief, never on the
            // terrain wrapper that calls Height(). This avoids recursion.
            const double Floor=Valley::Height(Centre.X,Centre.Y)+15.;
            Result.Add({Centre,Facing,FVector2D(-Facing.Y,Facing.X),Floor,Floor+500.});
        }
        return Result;
    }();
    return Stations[FMath::Clamp(Index,0,1)];
}

FVector2D Gondola::Local(int32 Index,float X,float Y)
{
    const FStation& S=Station(Index);
    const FVector2D P=FVector2D(X,Y)-S.Centre;
    return FVector2D(FVector2D::DotProduct(P,S.Forward),FVector2D::DotProduct(P,S.Right));
}

float Gondola::Height(float X,float Y,float Natural)
{
    if(!InPatch(X,Y)) return Natural;
    for(int32 I=0;I<2;++I)
    {
        const FVector2D P=Local(I,X,Y);
        const double Outside=FMath::Max(FMath::Abs(P.X)-1400.,FMath::Abs(P.Y)-1100.);
        if(Outside>=1600.) continue;
        const double Blend=1.-FMath::SmoothStep(0.,1600.,Outside);
        Natural=FMath::Lerp(double(Natural),Station(I).FloorZ-15.,Blend);
        break;
    }
    return GondolaLaunch::Height(X,Y,Natural);
}

bool Gondola::InPatch(float X,float Y)
{
    return X>=PatchMin.X && X<=PatchMax.X && Y>=PatchMin.Y && Y<=PatchMax.Y;
}

float Gondola::VertexHeight(float X,float Y)
{
    if(InPatch(X,Y))
    {
        // Match the exact straight edges of the outer 25 m triangles. The
        // station earthworks do not reach any patch border.
        if(FMath::IsNearlyEqual(double(X),PatchMin.X,.01) || FMath::IsNearlyEqual(double(X),PatchMax.X,.01))
        {
            const double Y0=FMath::FloorToDouble(Y/OuterTerrainStep)*OuterTerrainStep;
            return FMath::Lerp(Graded(X,Y0),Graded(X,Y0+OuterTerrainStep),(Y-Y0)/OuterTerrainStep);
        }
        if(FMath::IsNearlyEqual(double(Y),PatchMin.Y,.01) || FMath::IsNearlyEqual(double(Y),PatchMax.Y,.01))
        {
            const double X0=FMath::FloorToDouble(X/OuterTerrainStep)*OuterTerrainStep;
            return FMath::Lerp(Graded(X0,Y),Graded(X0+OuterTerrainStep,Y),(X-X0)/OuterTerrainStep);
        }
    }
    return Graded(X,Y);
}

float Gondola::SurfaceHeight(float X,float Y)
{
    const double Step=InPatch(X,Y)?TerrainStep:OuterTerrainStep;
    const double X0=FMath::FloorToDouble(X/Step)*Step,Y0=FMath::FloorToDouble(Y/Step)*Step;
    const double U=(X-X0)/Step,V=(Y-Y0)/Step;
    const double B=VertexHeight(X0,Y0+Step),C=VertexHeight(X0+Step,Y0);
    if(U+V<=1.)
    {
        const double A=VertexHeight(X0,Y0);
        return A+(C-A)*U+(B-A)*V;
    }
    const double D=VertexHeight(X0+Step,Y0+Step);
    return D+(D-B)*(U-1.)+(D-C)*(V-1.);
}

bool Gondola::Footprint(float X,float Y)
{
    if(!InPatch(X,Y)) return false;
    if(GondolaLaunch::Footprint(X,Y)) return true;
    for(int32 I=0;I<2;++I)
    {
        const FVector2D P=Local(I,X,Y);
        if(FMath::Abs(P.X)<1080. && FMath::Abs(P.Y)<880.) return true;
    }
    for(double T:PylonFractions)
        if(FVector2D::DistSquared({X,Y},FMath::Lerp(Departure,Arrival,T))<FMath::Square(240.)) return true;
    return false;
}

bool Gondola::Clearing(float X,float Y)
{
    if(!InPatch(X,Y)) return false;
    if(GondolaLaunch::Clearing(X,Y)) return true;
    const FVector2D P(X,Y);
    for(int32 I=0;I<2;++I)
    {
        const FVector2D L=Local(I,X,Y);
        if(FMath::Abs(L.X)<3400. && FMath::Abs(L.Y)<3000.) return true;
    }
    const double Along=FVector2D::DotProduct(P-Departure,Forward);
    const double Across=FVector2D::DotProduct(P-Departure,Right);
    // A maintained 18 m corridor keeps branches away from the two strands.
    return Along>=0. && Along<=(Arrival-Departure).Size() && FMath::Abs(Across)<900.;
}

double Gondola::RequiredCabinClearance(float X,float Y)
{
    const FVector2D P(X,Y);
    const double Distance=FMath::Min(FVector2D::Distance(P,Departure),FVector2D::Distance(P,Arrival));
    return FMath::Lerp(80.,LineCabinClearance,FMath::SmoothStep(1200.,2800.,Distance));
}

const TArray<Gondola::FSupport>& Gondola::Route()
{
    static const TArray<FSupport> Supports=[]
    {
        TArray<FSupport> Result;
        auto Terminal=[&](int32 I,double Ahead,double T)
        {
            const FStation& S=Station(I);
            const FVector2D P=S.Centre+S.Forward*Ahead;
            Result.Add({FVector(P,S.FloorZ-15.),FVector(P,S.CableZ),T,true});
        };
        const double GuideT=900./(Arrival-Departure).Size();
        Terminal(0,0.,0.);
        Terminal(0,900.,GuideT);
        for(double T:PylonFractions)
        {
            const FVector2D P=FMath::Lerp(Departure,Arrival,T);
            const FVector Ground(P,SurfaceHeight(P.X,P.Y));
            Result.Add({Ground,Ground+FVector(0,0,1300.),T,false});
        }
        Terminal(1,900.,1.-GuideT);
        Terminal(1,0.,1.);
        // Solve the vertical clearance of a complete cabin envelope along both
        // strands, not just at the selected display cabin. End stations stay
        // fixed; only pylon heads are raised. Each increase improves all spans.
        for(int32 Pass=0;Pass<12;++Pass)
        {
            double LargestDeficit=0.;
            for(int32 Span=0;Span<Result.Num()-1;++Span)
                for(int32 J=0;J<=160;++J)
                    for(int32 Side:{-1,1})
                    {
                        const double T=J/160.;
                        const FVector P=Strand(Result[Span],Result[Span+1],T,Side);
                        double Needed=-UE_BIG_NUMBER;
                        for(double Along:{-140.,0.,140.})
                            for(double Across:{-140.,0.,140.})
                            {
                                const FVector2D Sample=FVector2D(P)+Forward*Along+Right*Across;
                                const double Clearance=RequiredCabinClearance(Sample.X,Sample.Y);
                                const double Margin=10.*FMath::Clamp((Clearance-80.)/(LineCabinClearance-80.),0.,1.);
                                Needed=FMath::Max(Needed,double(SurfaceHeight(Sample.X,Sample.Y))
                                    +CabinDrop+Clearance+Margin);
                            }
                        const double Deficit=Needed-P.Z;
                        if(Deficit<=.05) continue;
                        const double A=Result[Span].IsStation?0.:1.-T;
                        const double B=Result[Span+1].IsStation?0.:T;
                        if(A+B<.001) continue; // Quays intentionally stay at boarding height.
                        const double Lift=(Deficit+.5)/(A*A+B*B);
                        Result[Span].Cable.Z+=Lift*A;
                        Result[Span+1].Cable.Z+=Lift*B;
                        LargestDeficit=FMath::Max(LargestDeficit,Deficit);
                    }
            if(LargestDeficit<.05) break;
        }
        return Result;
    }();
    return Supports;
}

double Gondola::SpanSag(int32 Span)
{
    const auto& R=Route();
    Span=FMath::Clamp(Span,0,R.Num()-2);
    return Sag(R[Span],R[Span+1]);
}

FVector Gondola::CablePoint(int32 Span,double T,int32 Side)
{
    const auto& R=Route();
    Span=FMath::Clamp(Span,0,R.Num()-2);
    return Strand(R[Span],R[Span+1],T,Side);
}

FVector Gondola::CableTangent(int32 Span,double T,int32 Side)
{
    const auto& R=Route();
    Span=FMath::Clamp(Span,0,R.Num()-2);
    FVector D=R[Span+1].Cable-R[Span].Cable;
    D.Z-=SpanSag(Span)*4.*(1.-2.*FMath::Clamp(T,0.,1.));
    return D.GetSafeNormal()*(Side<0?-1.:1.);
}

FVector Gondola::CabinAttachment()
{ return CablePoint(CabinSpan,CabinT,1); }
