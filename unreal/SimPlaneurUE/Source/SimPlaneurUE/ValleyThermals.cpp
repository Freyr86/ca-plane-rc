#include "ValleyThermals.h"
#include "ValleyLandscape.h"
#include "POISites.h"

namespace
{
    constexpr double CellSize=450.,MaxCarrySeconds=220.,MaxRadialSupport=700.;
    constexpr int32 HalfGrid=16,GridWidth=2*HalfGrid+1;

    struct FSource
    {
        FVector2D Position;
        FVector Normal;
        double Ground=0.,LandHeating=0.,Radius=0.,Strength=0.,Period=0.,Phase=0.;
        uint32 Seed=0;
        bool Water=false;
    };
    struct FContext
    {
        FVector Sun;
        FVector2D Flow;
        double Solar=0.,Thermals=0.,Turbulence=0.,CloudBase=0.,CloudWeight=0.;
        explicit FContext(const ValleyAir::FWeatherSettings& W)
        {
            const double Speed=FMath::IsFinite(W.WindSpeedMps)?FMath::Clamp(W.WindSpeedMps,0.,10.):4.5;
            const double Bearing=FMath::DegreesToRadians(FMath::IsFinite(W.WindFromDegrees)?W.WindFromDegrees:12.);
            Flow=Speed*FVector2D(-FMath::Cos(Bearing),-FMath::Sin(Bearing));
            Sun=ValleyAir::SunDirection(FMath::Clamp(W.SolarMinutes,0,1439));
            Solar=FMath::Clamp(ValleyAir::SolarHeating(W),0.,1.6);
            Thermals=FMath::IsFinite(W.ThermalStrength)?FMath::Clamp(W.ThermalStrength,0.,2.):1.;
            Turbulence=FMath::IsFinite(W.Turbulence)?FMath::Clamp(W.Turbulence,0.,1.):.15;
            CloudBase=FMath::IsFinite(W.CloudBaseMeters)?FMath::Clamp(W.CloudBaseMeters,80.,2500.):650.;
            CloudWeight=W.Sky==0?0.:FMath::Clamp((FMath::IsFinite(W.CloudCoverage)?W.CloudCoverage:.55)/.55,0.,1.);
        }
    };

    const TArray<FSource>& Sources()
    {
        static const TArray<FSource> Cached=[]
        {
            TArray<FSource> Result;Result.Reserve(GridWidth*GridWidth);
            for(int X=-HalfGrid;X<=HalfGrid;++X) for(int Y=-HalfGrid;Y<=HalfGrid;++Y)
            {
                FSource S;S.Seed=HashCombineFast(GetTypeHash(FIntPoint(X,Y)),90254173u);
                FRandomStream R(int32(S.Seed));
                S.Position=FVector2D(X+R.FRandRange(.15f,.85f),Y+R.FRandRange(.15f,.85f))*CellSize;
                const bool Farm=FIntPoint(X,Y)==ValleyAir::FarmThermalCell();
                // Replace this cell's procedural emitter rather than layering a
                // permanent updraft or an extra unindexed source over the crop.
                if(Farm) S.Position=POISites::FarmCentre()*.01;
                S.Ground=ValleyAir::SurfaceAltitude(S.Position.X,S.Position.Y);
                S.Water=S.Ground<=Valley::WaterLevel*.01+2.;
                const double Wood=FMath::Clamp(double(Valley::Woodland(S.Position.X*100.,S.Position.Y*100.)),0.,1.);
                // Mature dry wheat and exposed soil are a modest warm-surface
                // proxy. Sun, cloud, source slope and event lifetime still apply.
                S.LandHeating=S.Water?0.:Farm?1.12:1.-.52*Wood;
                constexpr double D=15.;
                S.Normal=FVector(ValleyAir::SurfaceAltitude(S.Position.X-D,S.Position.Y)-ValleyAir::SurfaceAltitude(S.Position.X+D,S.Position.Y),
                    ValleyAir::SurfaceAltitude(S.Position.X,S.Position.Y-D)-ValleyAir::SurfaceAltitude(S.Position.X,S.Position.Y+D),2.*D).GetSafeNormal();
                S.Radius=R.FRandRange(34.f,48.f);S.Strength=R.FRandRange(2.9f,4.2f);
                S.Period=R.FRandRange(270.f,410.f);S.Phase=R.FRand()*S.Period;
                Result.Add(S);
            }
            return Result;
        }();
        return Cached;
    }

    const FSource* SourceAt(FIntPoint Cell)
    {
        if(FMath::Abs(Cell.X)>HalfGrid || FMath::Abs(Cell.Y)>HalfGrid) return nullptr;
        return &Sources()[(Cell.X+HalfGrid)*GridWidth+Cell.Y+HalfGrid];
    }

    struct FThermalEmission
    {
        double Birth=0.,Feed=0.,Life=0.,Grow=0.,Decay=0.,RadiusScale=0.,Amplitude=0.,Aspect=0.,Axis=0.;
        FVector NoiseOffset=FVector::ZeroVector;
        FThermalEmission(const FSource& S,int64 Index)
        {
            FRandomStream R(int32(HashCombineFast(S.Seed,GetTypeHash(Index))));
            // Jittered emissions within non-overlapping time slots. The actual
            // intervals and strengths vary; no accumulated random state is used.
            Birth=S.Phase+(double(Index)+R.FRandRange(.05f,.35f))*S.Period;
            Feed=R.FRandRange(95.f,140.f);Life=Feed+R.FRandRange(125.f,185.f);
            Grow=R.FRandRange(12.f,25.f);Decay=R.FRandRange(45.f,75.f);
            RadiusScale=R.FRandRange(.88f,1.12f);Amplitude=R.FRandRange(.82f,1.20f);
            Aspect=R.FRandRange(1.08f,1.20f);Axis=R.FRand()*UE_TWO_PI;
            NoiseOffset=FVector(R.FRandRange(5.f,65.f),R.FRandRange(5.f,65.f),R.FRandRange(5.f,65.f));
        }
    };

    double Heating(const FSource& S,const FContext& C)
    {
        if(S.Water || C.Sun.Z<=0. || C.Solar<=0. || C.Thermals<=0.) return 0.;
        // A cached terrain normal changes exposure; forests release less heat.
        // This is a local energy proxy, not a soil-temperature or shadow solver.
        const double Exposure=FMath::Clamp(FVector::DotProduct(S.Normal,C.Sun)/FMath::Max(.15,C.Sun.Z),0.,1.45);
        return C.Solar*C.Thermals*S.LandHeating*(.15+.85*Exposure);
    }

    double MixingDepth(const FSource& S,const FContext& C)
    {
        const double DryDepth=FMath::Clamp(350.+450.*FMath::Sqrt(C.Solar),350.,900.);
        // CloudBase is an altitude MSL, never a height above every hillside.
        // A source in the configured cloud layer loses its convective depth.
        const double CloudDepth=FMath::Clamp(C.CloudBase-S.Ground,0.,DryDepth);
        return FMath::Lerp(DryDepth,CloudDepth,C.CloudWeight);
    }

    struct FShape
    {
        FVector2D Centre=FVector2D::ZeroVector;
        double Radius=0.,Peak=0.,Envelope=0.,Depth=0.,Age=0.;
    };
    FShape ShapeAt(const FSource& S,const FThermalEmission& E,double Height,double Time,const FContext& C)
    {
        FShape Shape;Shape.Age=Time-E.Birth;Shape.Depth=MixingDepth(S,C);
        Shape.Peak=S.Strength*E.Amplitude*Heating(S,C);
        Shape.Radius=FMath::Clamp(S.Radius*E.RadiusScale+.045*FMath::Max(0.,Height),28.,90.);
        Shape.Centre=S.Position;
        if(Shape.Peak<=0. || Shape.Depth<20. || Shape.Age<0. || Shape.Age>=E.Life || Height<=0. || Height>=Shape.Depth) return Shape;
        const double Rise=FMath::Clamp(.75+1.15*FMath::Sqrt(Shape.Peak),.8,4.);
        const double DetachedAge=FMath::Max(0.,Shape.Age-E.Feed);
        const double Released=DetachedAge-12.*(1.-FMath::Exp(-DetachedAge/12.));
        const double Top=FMath::Min(Shape.Depth,Rise*Shape.Age),Bottom=Rise*Released;
        if(Top<=Bottom || Height<=Bottom || Height>=Top) return Shape;
        const double Edge=FMath::Clamp((Top-Bottom)*.20,8.,55.);
        const double Vertical=FMath::SmoothStep(Bottom,Bottom+Edge,Height)*(1.-FMath::SmoothStep(Top-Edge,Top,Height));
        const double Ceiling=1.-FMath::SmoothStep(Shape.Depth*.75,Shape.Depth,Height);
        Shape.Envelope=FMath::SmoothStep(0.,E.Grow,Shape.Age)
            *(1.-FMath::SmoothStep(E.Life-E.Decay,E.Life,Shape.Age))*Vertical*Ceiling;
        // Before release: a fed bent plume. After release: actual time-dependent
        // transport of the detached volume, with smooth onset of advection.
        const double Bend=90.*(1.-FMath::Exp(-Height/(Rise*90.)));
        const double Carry=Bend+.7*Released; // strictly below 220 s for every event
        const double Wander=FMath::Min(12.,Shape.Radius*.12);
        Shape.Centre+=C.Flow*Carry+Wander*FVector2D(
            FMath::PerlinNoise2D({Shape.Age*.018+E.NoiseOffset.X,Height*.013+E.NoiseOffset.Y}),
            FMath::PerlinNoise2D({Shape.Age*.015+E.NoiseOffset.Y,Height*.011+E.NoiseOffset.Z}));
        return Shape;
    }

    ValleyAir::FThermalAir Evaluate(const FSource& S,const FThermalEmission& E,const FVector& P,double Time,
        const FContext& C,ValleyAir::FThermalQueryStats* Stats)
    {
        ValleyAir::FThermalAir Air;
        const double Height=-P.Z-S.Ground;
        const auto Shape=ShapeAt(S,E,Height,Time,C);
        if(Shape.Envelope<=0.) return Air;
        const FVector2D Offset=FVector2D(P)-Shape.Centre;
        if(Offset.SizeSquared()>FMath::Square(Shape.Radius*E.Aspect*6./.96)) return Air;
        if(Stats) ++Stats->ProfilesEvaluated;
        const double Angle=E.Axis+.14*FMath::PerlinNoise1D(float(Shape.Age*.008+E.NoiseOffset.X));
        const double X=(Offset.X*FMath::Cos(Angle)+Offset.Y*FMath::Sin(Angle))/E.Aspect;
        const double Y=(-Offset.X*FMath::Sin(Angle)+Offset.Y*FMath::Cos(Angle))*E.Aspect;
        const FVector Texture(Offset.X/Shape.Radius,Offset.Y/Shape.Radius,Shape.Age*.019);
        const double Distortion=1.+.04*FMath::PerlinNoise3D(Texture+E.NoiseOffset);
        const double R2=(X*X+Y*Y)/FMath::Square(Shape.Radius)*FMath::Square(Distortion);
        if(R2>=36.) return Air;
        const double Edge=1.-FMath::SmoothStep(25.,36.,R2);
        const double Core=FMath::Exp(-R2),Ring=FMath::Exp(-R2/9.);
        const double Strength=Shape.Peak*Shape.Envelope*Edge;
        // The undeformed, untruncated radial profile has zero integrated flux.
        // Deformation and the smooth finite cutoff make this an approximation.
        Air.LiftMps=Strength*(Core-Ring/9.)/(8./9.);
        if(C.Turbulence>0.)
        {
            const FVector Q=FVector(Offset.X/32.,Offset.Y/32.,Height/28.-Shape.Age*.07)+E.NoiseOffset;
            auto Gust=[](FVector At)
            {return FMath::PerlinNoise3D(At)+.35*FMath::PerlinNoise3D(At*2.7+FVector(13.4,8.1,21.7));};
            const double Amplitude=C.Turbulence*.52*Strength*Ring;
            Air.TurbulenceNED=Amplitude*FVector(Gust(Q),Gust(Q+FVector(31.2,7.7,11.3)),.8*Gust(Q+FVector(17.4,27.9,3.8)));
        }
        return Air;
    }

    double SegmentDistanceSquared(FVector2D P,FVector2D A,FVector2D B)
    {
        const FVector2D D=B-A;
        const double Along=D.SizeSquared()>1.e-9?FMath::Clamp(FVector2D::DotProduct(P-A,D)/D.SizeSquared(),0.,1.):0.;
        return FVector2D::DistSquared(P,A+D*Along);
    }

    ValleyAir::FThermalAir SampleField(const FVector& P,double Time,const ValleyAir::FWeatherSettings& W,ValleyAir::FThermalQueryStats* Stats)
    {
        ValleyAir::FThermalAir Sum;
        if(Stats) *Stats=ValleyAir::FThermalQueryStats();
        if(P.ContainsNaN() || !FMath::IsFinite(Time) || FMath::Abs(Time)>1.e12
            || FMath::Abs(P.X)>11000. || FMath::Abs(P.Y)>11000.) return Sum;
        const FContext C(W);
        if(C.Solar<=0. || C.Thermals<=0.) return Sum;
        const double AGL=-P.Z-ValleyAir::SurfaceAltitude(P.X,P.Y);
        if(AGL<=0.) return Sum;
        const FVector2D XY(P),Upwind=XY-C.Flow*MaxCarrySeconds;
        const int32 X0=FMath::Max(-HalfGrid,FMath::FloorToInt((FMath::Min(XY.X,Upwind.X)-MaxRadialSupport)/CellSize));
        const int32 X1=FMath::Min(HalfGrid,FMath::FloorToInt((FMath::Max(XY.X,Upwind.X)+MaxRadialSupport)/CellSize));
        const int32 Y0=FMath::Max(-HalfGrid,FMath::FloorToInt((FMath::Min(XY.Y,Upwind.Y)-MaxRadialSupport)/CellSize));
        const int32 Y1=FMath::Min(HalfGrid,FMath::FloorToInt((FMath::Max(XY.Y,Upwind.Y)+MaxRadialSupport)/CellSize));
        const auto& Grid=Sources();
        for(int X=X0;X<=X1;++X) for(int Y=Y0;Y<=Y1;++Y)
        {
            if(Stats) ++Stats->CellsVisited;
            const auto& Source=Grid[(X+HalfGrid)*GridWidth+Y+HalfGrid];
            if(Source.Water || SegmentDistanceSquared(Source.Position,XY,Upwind)>FMath::Square(MaxRadialSupport)) continue;
            if(Stats) ++Stats->SourcesInHalo;
            const int64 Cycle=FMath::FloorToInt64((Time-Source.Phase)/Source.Period);
            // Life <=325 s and period>=270 s with birth jitter in [.05,.35].
            // Any earlier event is already dead; a later one is not born yet.
            for(int64 Index=Cycle-1;Index<=Cycle;++Index)
            {
                if(Stats) ++Stats->EventsEvaluated;
                const FThermalEmission Event(Source,Index);
                const auto Air=Evaluate(Source,Event,P,Time,C,Stats);
                Sum.LiftMps+=Air.LiftMps;Sum.TurbulenceNED+=Air.TurbulenceNED;
            }
        }
        const double GroundFade=FMath::SmoothStep(0.,7.,AGL);
        Sum.LiftMps*=GroundFade;Sum.TurbulenceNED*=GroundFade;
        return Sum;
    }
}

FIntPoint ValleyAir::FarmThermalCell()
{
    const FVector2D SourceMeters=POISites::FarmCentre()*.01;
    return {int32(FMath::FloorToInt(SourceMeters.X/CellSize)),int32(FMath::FloorToInt(SourceMeters.Y/CellSize))};
}

ValleyAir::FThermalAir ValleyAir::SampleThermals(const FVector& P,double Seconds,const FWeatherSettings& Weather)
{return SampleField(P,Seconds,Weather,nullptr);}

ValleyAir::FThermalAir ValleyAir::SampleThermalsMeasured(const FVector& P,double Seconds,const FWeatherSettings& Weather,FThermalQueryStats& Stats)
{return SampleField(P,Seconds,Weather,&Stats);}

ValleyAir::FThermalEventInfo ValleyAir::DescribeThermalEvent(FIntPoint Cell,int64 Index,double Seconds,const FWeatherSettings& Weather,double Height)
{
    FThermalEventInfo Info;
    const auto* Source=SourceAt(Cell);
    if(!Source || !FMath::IsFinite(Seconds) || !FMath::IsFinite(Height)) return Info;
    const FContext C(Weather);const FThermalEmission Event(*Source,Index);const auto Shape=ShapeAt(*Source,Event,Height,Seconds,C);
    Info.Valid=true;Info.WaterSource=Source->Water;Info.SourceMeters=Source->Position;
    Info.BirthSeconds=Event.Birth;Info.DetachSeconds=Event.Birth+Event.Feed;Info.EndSeconds=Event.Birth+Event.Life;
    Info.SourceAltitudeMeters=Source->Ground;Info.MixingTopMetersMSL=Source->Ground+Shape.Depth;
    Info.SourceHeating=Heating(*Source,C);Info.PeakLiftMps=Shape.Peak;Info.CoreRadiusMeters=Shape.Radius;
    Info.Envelope=Shape.Envelope;Info.CentreNED=FVector(Shape.Centre,-Source->Ground-Height);
    if(Shape.Age>=0. && Shape.Age<Event.Life && Shape.Peak>0. && Shape.Depth>=20.)
        Info.Phase=Shape.Age<Event.Grow?EThermalPhase::Growing:Shape.Age<Event.Feed?EThermalPhase::Feeding:
            Shape.Age<Event.Life-Event.Decay?EThermalPhase::Detached:EThermalPhase::Dissipating;
    return Info;
}

ValleyAir::FThermalAir ValleyAir::SampleThermalEvent(FIntPoint Cell,int64 Index,const FVector& P,double Seconds,const FWeatherSettings& Weather)
{
    FThermalAir Air;const auto* Source=SourceAt(Cell);
    if(!Source || P.ContainsNaN() || !FMath::IsFinite(Seconds)) return Air;
    const double AGL=-P.Z-SurfaceAltitude(P.X,P.Y);if(AGL<=0.) return Air;
    Air=Evaluate(*Source,FThermalEmission(*Source,Index),P,Seconds,FContext(Weather),nullptr);
    const double GroundFade=FMath::SmoothStep(0.,7.,AGL);
    Air.LiftMps*=GroundFade;Air.TurbulenceNED*=GroundFade;return Air;
}
