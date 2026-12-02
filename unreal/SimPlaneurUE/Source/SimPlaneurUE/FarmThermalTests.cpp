#include "ValleyThermals.h"
#include "POISites.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "ValleyLandscape.h"
#include "Misc/AutomationTest.h"

namespace
{
    ValleyAir::FWeatherSettings FarmSun()
    {
        ValleyAir::FWeatherSettings W;
        W.WindSpeedMps=0.;W.Turbulence=0.;W.SolarMinutes=14*60;
        W.Sky=0;W.CloudCoverage=0.;return W;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFarmThermalSourceTest,"SimPlaneur.Weather.FarmThermal.SourceAndLifecycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFarmThermalSourceTest::RunTest(const FString&)
{
    auto W=FarmSun();
    const FIntPoint Cell=ValleyAir::FarmThermalCell();
    const auto Event=ValleyAir::DescribeThermalEvent(Cell,0,0.,W);
    const double Time=Event.BirthSeconds+65.;
    const auto Mature=ValleyAir::DescribeThermalEvent(Cell,0,Time,W);
    const FVector2D Source=Mature.SourceMeters*100.;
    TestTrue(TEXT("The agricultural emitter is located inside the visible wheat footprint"),
        Mature.Valid && POISites::Crop(Source.X,Source.Y));
    TestTrue(TEXT("The emitter remains within its indexed cell"),
        FMath::FloorToInt(Mature.SourceMeters.X/450.)==Cell.X && FMath::FloorToInt(Mature.SourceMeters.Y/450.)==Cell.Y);
    TestTrue(TEXT("The source is real dry land rather than lake heating"),
        !Mature.WaterSource && Valley::ShoreDistance(Source.X,Source.Y)>10000.);
    const auto Core=ValleyAir::SampleThermalEvent(Cell,0,Mature.CentreNED,Time,W);
    TestTrue(TEXT("Sunlit mature wheat produces usable lift through the normal emission model"),Core.LiftMps>1.);
    TestTrue(TEXT("The cultivated source participates in the integrated atmosphere"),
        ValleyAir::Sample(Mature.CentreNED,Time,W).ThermalLiftMps>.5);
    TestEqual(TEXT("The agricultural event is absent before emission"),
        ValleyAir::SampleThermalEvent(Cell,0,Mature.CentreNED,Event.BirthSeconds-1.,W).LiftMps,0.);
    TestEqual(TEXT("The agricultural event dissipates instead of providing permanent lift"),
        ValleyAir::SampleThermalEvent(Cell,0,Mature.CentreNED,Event.EndSeconds+1.,W).LiftMps,0.);
    const FVector AtSoil(Mature.SourceMeters,-Mature.SourceAltitudeMeters);
    TestEqual(TEXT("The source does not inject vertical velocity through the ground"),
        ValleyAir::SampleThermalEvent(Cell,0,AtSoil,Time,W).LiftMps,0.);
    W.SolarMinutes=0;
    TestEqual(TEXT("The farm source is inactive at night"),
        ValleyAir::SampleThermalEvent(Cell,0,Mature.CentreNED,Time,W).LiftMps,0.);
    TestEqual(TEXT("The full field has no hidden farm updraft at night"),
        ValleyAir::SampleThermals(Mature.CentreNED,Time,W).LiftMps,0.);
    W=FarmSun();W.ThermalStrength=0.;
    TestEqual(TEXT("Disabling convection also disables the agricultural source"),
        ValleyAir::SampleThermals(Mature.CentreNED,Time,W).LiftMps,0.);
    UE_LOG(LogTemp,Display,TEXT("FARM_THERMAL source=(%.1f,%.1f)m birth=%.2f life=%.2f core_lift=%.3f"),
        Mature.SourceMeters.X,Mature.SourceMeters.Y,Event.BirthSeconds,Event.EndSeconds-Event.BirthSeconds,Core.LiftMps);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFarmThermalTransportTest,"SimPlaneur.Weather.FarmThermal.TransportAndIndex",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFarmThermalTransportTest::RunTest(const FString&)
{
    auto W=FarmSun();W.WindSpeedMps=10.;W.Turbulence=.3;
    const FIntPoint Cell=ValleyAir::FarmThermalCell();
    const auto Event=ValleyAir::DescribeThermalEvent(Cell,0,0.,W);
    const double Time=Event.DetachSeconds+35.;
    int32 MaxCells=0,MaxEvents=0;
    for(double Bearing:{135.,315.})
    {
        W.WindFromDegrees=Bearing;
        const auto Core=ValleyAir::DescribeThermalEvent(Cell,0,Time,W,220.);
        const auto Later=ValleyAir::DescribeThermalEvent(Cell,0,Time+8.,W,220.);
        const double Angle=FMath::DegreesToRadians(Bearing);
        const FVector2D Downwind(-FMath::Cos(Angle),-FMath::Sin(Angle));
        TestTrue(TEXT("Detached agricultural air travels downwind rather than remaining over the crop"),
            FVector2D::DotProduct(FVector2D(Core.CentreNED)-Core.SourceMeters,Downwind)>200.);
        TestTrue(TEXT("The detached centre continues moving with elapsed flight time"),
            FVector2D::DotProduct(FVector2D(Later.CentreNED-Core.CentreNED),Downwind)>10.);
        const auto FarmPart=ValleyAir::SampleThermalEvent(Cell,0,Core.CentreNED,Time,W);
        TestTrue(TEXT("Transport fixture samples a live farm thermal clear of terrain"),FarmPart.LiftMps>.1);
        ValleyAir::FThermalAir Exhaustive;
        for(int X=-16;X<=16;++X) for(int Y=-16;Y<=16;++Y) for(int64 Index=-3;Index<=4;++Index)
        {
            const auto Part=ValleyAir::SampleThermalEvent({X,Y},Index,Core.CentreNED,Time,W);
            Exhaustive.LiftMps+=Part.LiftMps;Exhaustive.TurbulenceNED+=Part.TurbulenceNED;
        }
        ValleyAir::FThermalQueryStats Stats;
        const auto Indexed=ValleyAir::SampleThermalsMeasured(Core.CentreNED,Time,W,Stats);
        TestTrue(TEXT("Moving the source onto the farm does not escape the finite thermal halo"),
            FMath::Abs(Indexed.LiftMps-Exhaustive.LiftMps)<1.e-8
                && Indexed.TurbulenceNED.Equals(Exhaustive.TurbulenceNED,1.e-8));
        MaxCells=FMath::Max(MaxCells,Stats.CellsVisited);
        MaxEvents=FMath::Max(MaxEvents,Stats.EventsEvaluated);
        TestEqual(TEXT("There are still only two candidate emissions per indexed source"),Stats.EventsEvaluated,Stats.SourcesInHalo*2);
    }
    TestTrue(TEXT("Farm convection retains the existing spatial and temporal work bound"),MaxCells<=81 && MaxEvents<=162);
    UE_LOG(LogTemp,Display,TEXT("FARM_THERMAL_INDEX max_cells=%d max_events=%d"),MaxCells,MaxEvents);
    return !HasAnyErrors();
}
#endif
