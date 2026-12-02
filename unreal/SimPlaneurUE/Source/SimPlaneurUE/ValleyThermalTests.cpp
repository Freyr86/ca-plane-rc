#include "ValleyThermals.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "HAL/PlatformTime.h"

namespace
{
    ValleyAir::FWeatherSettings SunnyCalm()
    {
        ValleyAir::FWeatherSettings W;
        W.WindSpeedMps=0.;W.SolarMinutes=14*60;W.Sky=0;W.CloudCoverage=0.;
        W.ThermalStrength=1.;W.Turbulence=0.;return W;
    }
    bool FindUsefulEvent(const ValleyAir::FWeatherSettings& W,FIntPoint& Cell,double& Time)
    {
        // Select a physically useful, unobstructed orbit, without hard-coding
        // a terrain coordinate or treating diagnostics as the measured lift.
        for(int X=-3;X<=3;++X) for(int Y=-3;Y<=3;++Y)
        {
            const FIntPoint Candidate(X,Y);
            const auto Initial=ValleyAir::DescribeThermalEvent(Candidate,0,0.,W);
            const double At=Initial.BirthSeconds+65.;
            const auto Info=ValleyAir::DescribeThermalEvent(Candidate,0,At,W);
            if(Info.WaterSource || Info.PeakLiftMps<2. || Info.Envelope<.8) continue;
            bool Clear=true;
            for(int Step=0;Step<16;++Step)
            {
                const double Angle=UE_TWO_PI*Step/16.;
                const FVector P=Info.CentreNED+FVector(30.*FMath::Cos(Angle),30.*FMath::Sin(Angle),0.);
                Clear&=-P.Z-ValleyAir::SurfaceAltitude(P.X,P.Y)>20.;
            }
            if(Clear) {Cell=Candidate;Time=At;return true;}
        }
        return false;
    }
    double Difference(const ValleyAir::FThermalAir& A,const ValleyAir::FThermalAir& B)
    {return FMath::Abs(A.LiftMps-B.LiftMps)+(A.TurbulenceNED-B.TurbulenceNED).Size();}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FThermalLifeTest,"SimPlaneur.Weather.ThermalLifecycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FThermalLifeTest::RunTest(const FString&)
{
    auto W=SunnyCalm();FIntPoint Cell;double Time=0.;
    if(!TestTrue(TEXT("A clear RC-sized orbit exists over sunlit land"),FindUsefulEvent(W,Cell,Time))) return false;
    const auto Info=ValleyAir::DescribeThermalEvent(Cell,0,Time,W);
    auto At=[&](double T,double H)
    {
        const auto Shape=ValleyAir::DescribeThermalEvent(Cell,0,T,W,H);
        return ValleyAir::SampleThermalEvent(Cell,0,Shape.CentreNED,T,W);
    };
    TestEqual(TEXT("The event contributes nothing before its birth"),At(Info.BirthSeconds-1.,60.).LiftMps,0.);
    TestTrue(TEXT("The fed core has useful lift in calm weather"),At(Time,60.).LiftMps>1.);
    double OrbitLift=0.;
    for(int Step=0;Step<72;++Step)
    {
        const double Angle=UE_TWO_PI*Step/72.;
        const FVector P=Info.CentreNED+FVector(30.*FMath::Cos(Angle),30.*FMath::Sin(Angle),0.);
        OrbitLift+=ValleyAir::SampleThermalEvent(Cell,0,P,Time+25.*Step/72.,W).LiftMps/72.;
    }
    TestTrue(TEXT("A 30 m RC orbit retains useful average lift for 25 seconds"),OrbitLift>.65);
    const FVector SinkPoint=Info.CentreNED+FVector(2.5*Info.CoreRadiusMeters,0.,0.);
    TestTrue(TEXT("A compensating downdraft surrounds the useful core"),
        ValleyAir::SampleThermalEvent(Cell,0,SinkPoint,Time,W).LiftMps<0.);
    const double DetachedTime=Info.DetachSeconds+50.;
    TestEqual(TEXT("After release the low layer no longer feeds lift"),At(DetachedTime,45.).LiftMps,0.);
    TestTrue(TEXT("The detached rising volume still lifts a higher glider"),At(DetachedTime,220.).LiftMps>.15);
    TestEqual(TEXT("The event is completely dissipated at its end"),At(Info.EndSeconds+1.,220.).LiftMps,0.);
    TestEqual(TEXT("The source never lifts below its terrain"),At(Time,-1.).LiftMps,0.);
    double MaxTimeJump=0.;
    for(double T=Info.BirthSeconds-1.;T<=Info.EndSeconds+1.;T+=.5)
        MaxTimeJump=FMath::Max(MaxTimeJump,Difference(At(T,220.),At(T+.02,220.)));
    TestTrue(TEXT("Birth, detachment and death are smooth in the sampled velocity"),MaxTimeJump<.03);
    auto Wind=W;Wind.WindSpeedMps=4.;Wind.WindFromDegrees=0.;
    const auto First=ValleyAir::DescribeThermalEvent(Cell,0,Info.DetachSeconds+25.,Wind,220.);
    const auto Later=ValleyAir::DescribeThermalEvent(Cell,0,Info.DetachSeconds+45.,Wind,220.);
    TestTrue(TEXT("A detached volume advects downwind as time passes"),First.CentreNED.X-Later.CentreNED.X>20.);
    const auto Next=ValleyAir::DescribeThermalEvent(Cell,1,Time,W);
    TestTrue(TEXT("Successive emissions have different duration or strength"),
        FMath::Abs((Next.EndSeconds-Next.BirthSeconds)-(Info.EndSeconds-Info.BirthSeconds))>.001
        || FMath::Abs(Next.PeakLiftMps-Info.PeakLiftMps)>.001);
    UE_LOG(LogTemp,Display,TEXT("THERMAL_LIFECYCLE cell=%d,%d core=%.3f orbit30m=%.3f max_20ms_change=%.5f"),
        Cell.X,Cell.Y,At(Time,60.).LiftMps,OrbitLift,MaxTimeJump);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FThermalEnvironmentTest,"SimPlaneur.Weather.ThermalEnvironment",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FThermalEnvironmentTest::RunTest(const FString&)
{
    auto W=SunnyCalm();FIntPoint Cell;double Time=0.;
    if(!TestTrue(TEXT("Sunlit test source exists"),FindUsefulEvent(W,Cell,Time))) return false;
    const auto Info=ValleyAir::DescribeThermalEvent(Cell,0,Time,W);
    const FVector P=Info.CentreNED;
    auto Night=W;Night.SolarMinutes=0;
    TestEqual(TEXT("No solar thermal lift at night"),ValleyAir::SampleThermals(P,Time,Night).LiftMps,0.);
    auto Off=W;Off.ThermalStrength=0.;Off.Turbulence=1.;
    const auto Disabled=ValleyAir::SampleThermals(P,Time,Off);
    TestTrue(TEXT("Disabling thermals also disables their convective fluctuations"),Disabled.LiftMps==0. && Disabled.TurbulenceNED.IsZero());
    TestTrue(TEXT("Turbulence slider zero removes convective fluctuations"),ValleyAir::SampleThermalEvent(Cell,0,P,Time,W).TurbulenceNED.IsZero());
    W.Turbulence=1.;double MaxGust=0.;
    for(int Step=0;Step<12;++Step)
        MaxGust=FMath::Max(MaxGust,ValleyAir::SampleThermalEvent(Cell,0,P,Time+Step,W).TurbulenceNED.Size());
    TestTrue(TEXT("Convective turbulence exists without ambient wind"),MaxGust>.02);
    auto Cloud=W;Cloud.Sky=1;Cloud.CloudCoverage=.55;
    Cloud.CloudBaseMeters=FMath::Clamp(Info.SourceAltitudeMeters+150.,80.,2500.);
    const auto Capped=ValleyAir::DescribeThermalEvent(Cell,0,Time,Cloud,220.);
    TestTrue(TEXT("Cloud base is interpreted as an MSL altitude"),FMath::Abs(Capped.MixingTopMetersMSL-Cloud.CloudBaseMeters)<.001);
    TestEqual(TEXT("Convection cannot extend above that mixing top"),
        ValleyAir::SampleThermalEvent(Cell,0,Capped.CentreNED,Time,Cloud).LiftMps,0.);
    bool FoundWater=false,FoundHighTerrain=false;
    for(int X=-16;X<=16 && (!FoundWater || !FoundHighTerrain);++X)
        for(int Y=-16;Y<=16 && (!FoundWater || !FoundHighTerrain);++Y)
        {
            const auto Source=ValleyAir::DescribeThermalEvent({X,Y},0,0.,W);
            if(Source.WaterSource)
            {
                FoundWater=true;
                const auto Air=ValleyAir::SampleThermalEvent({X,Y},0,Source.CentreNED,Source.BirthSeconds+70.,W);
                TestTrue(TEXT("Lake sources cannot emit fictitious solar thermals"),Air.LiftMps==0. && Air.TurbulenceNED.IsZero());
            }
            if(!Source.WaterSource && Source.SourceAltitudeMeters>100.)
            {
                FoundHighTerrain=true;auto LowCloud=Cloud;LowCloud.CloudBaseMeters=80.;
                const auto Air=ValleyAir::SampleThermalEvent({X,Y},0,Source.CentreNED,Source.BirthSeconds+70.,LowCloud);
                TestEqual(TEXT("A hillside above cloud base has no artificial 80 m AGL column"),Air.LiftMps,0.);
            }
        }
    TestTrue(TEXT("The source cache includes water and hills above low cloud"),FoundWater && FoundHighTerrain);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FThermalFieldTest,"SimPlaneur.Weather.ThermalFieldContinuityAndCost",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FThermalFieldTest::RunTest(const FString&)
{
    auto W=SunnyCalm();FIntPoint Cell;double Time=0.;
    if(!TestTrue(TEXT("Reference source exists"),FindUsefulEvent(W,Cell,Time))) return false;
    W.WindSpeedMps=10.;W.WindFromDegrees=45.;W.Turbulence=.4;
    const auto Emission=ValleyAir::DescribeThermalEvent(Cell,0,Time,W);
    Time=Emission.DetachSeconds+45.;
    const auto Advected=ValleyAir::DescribeThermalEvent(Cell,0,Time,W,220.);
    const FVector P=Advected.CentreNED;
    // Compare the accelerated spatial query with a deliberately unpruned full
    // source/event sum. This catches a missing upwind source or clipped halo.
    ValleyAir::FThermalAir Exhaustive;
    for(int X=-16;X<=16;++X) for(int Y=-16;Y<=16;++Y) for(int64 Index=-3;Index<=4;++Index)
    {
        const auto Part=ValleyAir::SampleThermalEvent({X,Y},Index,P,Time,W);
        Exhaustive.LiftMps+=Part.LiftMps;Exhaustive.TurbulenceNED+=Part.TurbulenceNED;
    }
    TestTrue(TEXT("Finite halo preserves every contributing event in strong diagonal wind"),
        Difference(ValleyAir::SampleThermals(P,Time,W),Exhaustive)<1.e-8);
    TArray<ValleyAir::FThermalAir> History;
    const double Times[]={-850.,-410.,-1.,0.,30.,Time,950.};
    for(double T:Times) History.Add(ValleyAir::SampleThermals(P,T,W));
    for(int I=History.Num()-1;I>=0;--I)
        TestTrue(TEXT("Negative history and reversed sampling order are deterministic"),
            Difference(History[I],ValleyAir::SampleThermals(P,Times[I],W))<1.e-12);
    const auto Past=ValleyAir::DescribeThermalEvent(Cell,-3,0.,W);
    const auto PastCore=ValleyAir::DescribeThermalEvent(Cell,-3,Past.BirthSeconds+65.,W);
    TestTrue(TEXT("A real pre-zero emission exists without clamping its clock"),Past.BirthSeconds<0. && PastCore.Envelope>.5);
    TestTrue(TEXT("The field remains continuous over wing-scale position changes"),
        Difference(ValleyAir::SampleThermals(P-FVector(.02,0.,0.),Time,W),ValleyAir::SampleThermals(P+FVector(.02,0.,0.),Time,W))<.03);
    TestTrue(TEXT("The field remains continuous over short time changes"),
        Difference(ValleyAir::SampleThermals(P,Time,W),ValleyAir::SampleThermals(P,Time+.02,W))<.03);
    constexpr int Count=2048;int MaxCells=0,MaxEvents=0;double Checksum=0.;
    const double Start=FPlatformTime::Seconds();
    for(int I=0;I<Count;++I)
    {
        W.WindSpeedMps=(I%3)*5.;W.WindFromDegrees=(I%7)*45.;
        const FVector At=P+FVector((I%31-15)*13.,(I%23-11)*17.,(I%5-2)*20.);
        ValleyAir::FThermalQueryStats Stats;
        const auto Air=ValleyAir::SampleThermalsMeasured(At,Time+I*.018,W,Stats);
        Checksum+=Air.LiftMps+Air.TurbulenceNED.Size();
        MaxCells=FMath::Max(MaxCells,Stats.CellsVisited);MaxEvents=FMath::Max(MaxEvents,Stats.EventsEvaluated);
    }
    const double MeanUs=(FPlatformTime::Seconds()-Start)*1.e6/Count;
    TestTrue(TEXT("Spatial and temporal work stays bounded independent of history length"),MaxCells<=81 && MaxEvents<=162);
    TestTrue(TEXT("The measured field is finite"),FMath::IsFinite(Checksum));
    UE_LOG(LogTemp,Display,TEXT("THERMAL_BENCHMARK samples=%d mean_us=%.3f max_cells=%d max_events=%d checksum=%.4f"),
        Count,MeanUs,MaxCells,MaxEvents,Checksum);
    return !HasAnyErrors();
}
#endif
