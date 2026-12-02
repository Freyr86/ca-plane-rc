#include "ValleyLocalFlow.h"

namespace
{
    constexpr double BucketSize=80.,TerrainGrid=32.;
    TArray<ValleyAir::FFlowObstacle> Obstacles;
    struct FPreparedObstacle {double Base=0.,Top=0.,Height=0.,WakeLength=0.,Reach=0.;};
    TArray<FPreparedObstacle> Prepared;
    TMap<FIntPoint,TArray<int32>> Buckets;

    bool Finite(const FVector& P)
    { return FMath::IsFinite(P.X) && FMath::IsFinite(P.Y) && FMath::IsFinite(P.Z); }
    // C1 compact support: entering or leaving an index bucket cannot introduce
    // a seam because every possible nonzero contribution is indexed in it.
    double Bump(double X)
    {
        if(FMath::Abs(X)>=1.) return 0.;
        return FMath::Square(1.-X*X);
    }
    FIntPoint Bucket(double X,double Y)
    { return {int32(FMath::FloorToInt(X/BucketSize)),int32(FMath::FloorToInt(Y/BucketSize))}; }

    // Only the broad ridge profiles use this cache. Ground clearance below is
    // always evaluated on the exact surface. Thread-local caching cannot make
    // tip/centre samples depend on order, and has a bounded memory footprint.
    double BroadHeight(double X,double Y)
    {
        thread_local TMap<FIntPoint,double> Cache;
        if(Cache.Num()>8192) Cache.Reset();
        const int32 NX=FMath::FloorToInt(X/TerrainGrid),NY=FMath::FloorToInt(Y/TerrainGrid);
        auto At=[&](int32 I,int32 J)
        {
            const FIntPoint Key(I,J);
            if(const double* H=Cache.Find(Key)) return *H;
            const double H=ValleyAir::SurfaceAltitude(I*TerrainGrid,J*TerrainGrid);
            Cache.Add(Key,H);return H;
        };
        const double U=X/TerrainGrid-NX,V=Y/TerrainGrid-NY;
        return FMath::Lerp(FMath::Lerp(At(NX,NY),At(NX+1,NY),U),
            FMath::Lerp(At(NX,NY+1),At(NX+1,NY+1),U),V);
    }

    // Deterministic, advected and temporally zero-mean. All components share
    // wavelengths, so closely spaced wingtip samples remain correlated.
    FVector Eddy(double X,double Y,double Height,double Scale,double Seconds,double Speed,uint32 Seed)
    {
        const double Phase=double(Seed%65521u)*.0137;
        const double A=(X-.65*Speed*Seconds)/Scale,B=Y/Scale,C=Height/Scale;
        const double P=FMath::Sin(.83*A+.61*B+.43*C+Phase);
        const double Q=FMath::Sin(-.47*A+.91*B-.57*C+.17*Seconds+1.7*Phase);
        const double R=FMath::Sin(.37*A-.53*B+.79*C-.23*Seconds+2.3*Phase);
        return {.65*P+.35*Q,.65*Q-.35*R,.65*R+.35*P};
    }
}

void ValleyAir::SetFlowObstacles(const TArray<FFlowObstacle>& Input)
{
    // The read-only registry may itself be passed back after a scenery rebuild.
    const TArray<FFlowObstacle> Sources=Input;
    ClearFlowObstacles();
    Obstacles.Reserve(Sources.Num());Prepared.Reserve(Sources.Num());
    for(auto O:Sources)
    {
        if(!Finite(O.CentreNED) || !Finite(O.HalfSize) || !FMath::IsFinite(O.Porosity)
            || FMath::Abs(O.CentreNED.X)>20000. || FMath::Abs(O.CentreNED.Y)>20000.
            || O.HalfSize.X<=0. || O.HalfSize.Y<=0. || O.HalfSize.Z<=0.) continue;
        O.HalfSize.X=FMath::Clamp(O.HalfSize.X,.25,250.);
        O.HalfSize.Y=FMath::Clamp(O.HalfSize.Y,.25,250.);
        O.HalfSize.Z=FMath::Clamp(O.HalfSize.Z,.25,150.);
        O.Porosity=FMath::Clamp(O.Porosity,0.,1.);
        const double Ground=SurfaceAltitude(O.CentreNED.X,O.CentreNED.Y);
        FPreparedObstacle P;
        P.Top=-O.CentreNED.Z+O.HalfSize.Z;
        P.Base=FMath::Max(Ground,-O.CentreNED.Z-O.HalfSize.Z);
        P.Height=P.Top-P.Base;
        if(P.Height<=.1 || O.Porosity>=1.) continue;
        const double Radius=O.HalfSize.Size2D();
        P.WakeLength=FMath::Clamp(6.*P.Height+2.*Radius,30.,350.);
        // Includes the whole wake, its spreading shear layer and the local
        // upstream diversion, independently of the selected wind direction.
        P.Reach=FMath::Sqrt(FMath::Square(Radius+P.WakeLength)
            +FMath::Square(Radius+2.+.14*P.WakeLength))+P.Height+4.;
        const int32 Index=Obstacles.Add(O);Prepared.Add(P);
        const FIntPoint Min=Bucket(O.CentreNED.X-P.Reach,O.CentreNED.Y-P.Reach);
        const FIntPoint Max=Bucket(O.CentreNED.X+P.Reach,O.CentreNED.Y+P.Reach);
        for(int32 X=Min.X;X<=Max.X;++X) for(int32 Y=Min.Y;Y<=Max.Y;++Y)
            Buckets.FindOrAdd(FIntPoint(X,Y)).Add(Index);
    }
}

void ValleyAir::ClearFlowObstacles()
{ Obstacles.Reset();Prepared.Reset();Buckets.Reset(); }

const TArray<ValleyAir::FFlowObstacle>& ValleyAir::GetFlowObstacles() { return Obstacles; }

ValleyAir::FLocalFlow ValleyAir::SampleLocalFlow(const FVector& Position,double Seconds,
    const FWeatherSettings& Weather,const FVector& UndisturbedFlow)
{
    FLocalFlow Result;
    if(!Finite(Position) || !Finite(UndisturbedFlow) || !FMath::IsFinite(Seconds)
        || !FMath::IsFinite(Weather.WindSpeedMps) || !FMath::IsFinite(Weather.Turbulence)
        || Weather.WindSpeedMps<=UE_SMALL_NUMBER || UndisturbedFlow.SizeSquared2D()<1.e-10
        || FMath::Abs(Position.X)>20000. || FMath::Abs(Position.Y)>20000.) return Result;
    const double Ground=SurfaceAltitude(Position.X,Position.Y),Altitude=-Position.Z,AGL=Altitude-Ground;
    if(AGL<=0.) return Result;
    const double Speed=FMath::Min(45.,UndisturbedFlow.Size());
    const FVector Direction=UndisturbedFlow.GetSafeNormal2D(),Side(-Direction.Y,Direction.X,0.);
    const double SurfaceFade=FMath::SmoothStep(0.,2.,AGL);
    const double Intensity=FMath::Clamp(Weather.Turbulence,0.,2.);
    double Transmission=1.,Sideways=0.,Vertical=0.;
    FVector Fluctuation=FVector::ZeroVector;
    if(const auto* Nearby=Buckets.Find(Bucket(Position.X,Position.Y))) for(const int32 Index:*Nearby)
    {
        const auto& O=Obstacles[Index];const auto& P=Prepared[Index];
        const FVector Offset=Position-O.CentreNED;
        if(Offset.SizeSquared2D()>P.Reach*P.Reach) continue;
        const double Along=FMath::Abs(Direction.X)*O.HalfSize.X+FMath::Abs(Direction.Y)*O.HalfSize.Y;
        const double Across=FMath::Abs(Side.X)*O.HalfSize.X+FMath::Abs(Side.Y)*O.HalfSize.Y;
        const double X=FVector::DotProduct(Offset,Direction),Y=FVector::DotProduct(Offset,Side);
        if(X< -Along-P.Height-4. || X>Along+P.WakeLength) continue;
        const double Downstream=FMath::Max(0.,X-Along);
        const double WakeWidth=Across+2.+.14*Downstream;
        const double MidHeight=(P.Top+P.Base)*.5,WakeHeight=.5*P.Height+2.+.10*Downstream;
        const double Cross=Bump(Y/WakeWidth),Height=Bump((Altitude-MidHeight)/WakeHeight);
        const double Entrance=FMath::SmoothStep(-Along-.4*P.Height,-Along+.2*P.Height,X);
        const double Tail=1.-FMath::SmoothStep(Along,Along+P.WakeLength,X);
        const double Wake=Entrance*Tail*Cross*Height;
        const double Solid=1.-O.Porosity;
        Transmission*=1.-.82*Solid*Wake;

        // Symmetric diversion around a footprint: outwards on the approach,
        // back towards the wake after passage. Roof upwash/downwash are paired.
        const double LocalX=X/(Along+.7*P.Height+2.),LocalY=Y/(Across+.4*P.Height+2.);
        const double Local=Solid*Bump(LocalX)*Bump(LocalY)*Bump((Altitude-MidHeight)/(.65*P.Height+2.));
        Sideways+=-.45*LocalX*LocalY*Local;
        const double Roof=Solid*Bump(X/(Along+P.Height+3.))*Bump(Y/(Across+.3*P.Height+2.))
            *Bump((Altitude-P.Top)/(.65*P.Height+2.));
        Vertical+=.16*(X/(Along+P.Height+3.))*Roof;
        if(Intensity>0. && Wake>1.e-7)
        {
            const FVector N=Eddy(X,Y,Altitude-P.Base,FMath::Max(3.,.45*P.Height+.08*Downstream),Seconds,Speed,O.Seed);
            Fluctuation+=(Direction*N.X+Side*N.Y+FVector(0,0,N.Z))*(.32*Speed*Solid*Wake*Intensity);
        }
    }

    // Three overlapping scales detect a crest upstream, not just a uniform
    // downslope. Thus the exposed slope's existing TerrainFlow is preserved.
    // These are bounded separation bubbles, not an atmospheric-wave/CFD solver.
    double RidgeTransmission=1.,RotorAlong=0.,RotorVertical=0.,RotorWeight=0.;
    double RidgeEnergy=0.;
    const double Here=BroadHeight(Position.X,Position.Y);
    for(const double Length:{35.,90.,220.})
    {
        const FVector Crest=Position-Direction*Length,Upstream=Position-Direction*(2.*Length);
        const double High=BroadHeight(Crest.X,Crest.Y),Before=BroadHeight(Upstream.X,Upstream.Y);
        const double Rise=High-Here,Shoulder=High-Before;
        const double Strength=FMath::SmoothStep(3.,18.,Rise)
            *FMath::SmoothStep(.04,.20,Shoulder/Length)*FMath::SmoothStep(.07,.35,Rise/Length);
        if(Strength<=0.) continue;
        const double RotorHeight=FMath::Clamp(.65*FMath::Min(Rise,Shoulder),4.,55.);
        const double RotorLength=2.*RotorHeight+.5*Length;
        const double X=(Length-2.5*RotorHeight)/RotorLength,Y=(AGL-1.2*RotorHeight)/RotorHeight;
        const double Cell=Strength*FMath::Exp(-X*X-Y*Y);
        // Local Gaussian circulation profile: bottom return flow and paired
        // ascent/descent. This varying-terrain approximation is not a globally
        // divergence-free solver, nor a rectified always-upward lift term.
        RotorAlong+=2.6*Y*Cell;
        RotorVertical+=2.6*X*(RotorHeight/RotorLength)*Cell;
        RotorWeight+=Strength;
        const double Shade=.45*Strength*Bump(AGL/(2.*Rise+60.));
        RidgeTransmission*=1.-Shade;
        RidgeEnergy+=Cell+Shade;
    }
    const double Normalization=FMath::Max(1.,RotorWeight);
    RotorAlong/=Normalization;RotorVertical/=Normalization;
    if(Intensity>0. && RidgeEnergy>0.)
    {
        const double X=FVector::DotProduct(Position,Direction),Y=FVector::DotProduct(Position,Side);
        const FVector N=Eddy(X,Y,AGL,28.,Seconds,Speed,97193u);
        Fluctuation+=(Direction*N.X+Side*N.Y+FVector(0,0,N.Z))
            *(.45*Speed*Intensity*FMath::Min(1.,RidgeEnergy/Normalization));
    }
    Result.Shelter=FMath::Clamp(1.-Transmission*RidgeTransmission,0.,.90)*SurfaceFade;
    Result.MeanDeltaNED=-UndisturbedFlow*Result.Shelter
        +Speed*SurfaceFade*(Direction*FMath::Clamp(RotorAlong,-.8,.25)
            +Side*FMath::Clamp(Sideways,-.22,.22)
            +FVector(0,0,FMath::Clamp(Vertical+RotorVertical,-.28,.28)));
    Result.TurbulenceNED=(Fluctuation*SurfaceFade).GetClampedToMaxSize(.65*Speed*Intensity*SurfaceFade);
    return Result;
}
