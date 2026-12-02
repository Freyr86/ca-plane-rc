#include "ValleyAir.h"
#include "ValleyLocalFlow.h"
#include "GliderDynamics.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformTime.h"
#include "Misc/AutomationTest.h"

namespace
{
    struct FRestoreAtmosphere
    {
        ValleyAir::FWeatherSettings Weather=ValleyAir::Settings();
        TArray<ValleyAir::FFlowObstacle> Obstacles=ValleyAir::GetFlowObstacles();
        ~FRestoreAtmosphere()
        {
            ValleyAir::SetSettings(Weather);
            ValleyAir::SetFlowObstacles(Obstacles);
        }
    };

    FVector Above(double North,double East,double Height)
    { return {North,East,-ValleyAir::SurfaceAltitude(North,East)-Height}; }

    ValleyAir::FFlowObstacle LakeBuilding()
    { return {Above(-470.,330.,12.),FVector(7.,7.,12.),.06,18017u}; }

    ValleyAir::FWeatherSettings MechanicalWeather()
    {
        ValleyAir::FWeatherSettings Weather;
        Weather.WindSpeedMps=5.; Weather.WindFromDegrees=270.;
        Weather.ThermalStrength=0.; Weather.Turbulence=0.;
        return Weather;
    }

    bool Finite(const ValleyAir::FAirSample& Air)
    {
        return !Air.VelocityNED.ContainsNaN() && !Air.TurbulenceNED.ContainsNaN()
            && FMath::IsFinite(Air.RidgeLiftMps) && FMath::IsFinite(Air.ThermalLiftMps);
    }

    bool Same(const ValleyAir::FAirSample& A,const ValleyAir::FAirSample& B)
    {
        return A.VelocityNED.Equals(B.VelocityNED,1.e-10)
            && A.TurbulenceNED.Equals(B.TurbulenceNED,1.e-10)
            && FMath::IsNearlyEqual(A.RidgeLiftMps,B.RidgeLiftMps,1.e-10)
            && FMath::IsNearlyEqual(A.ThermalLiftMps,B.ThermalLiftMps,1.e-10);
    }

    void LaunchAt(FGliderDynamics& Glider,const FVector& Position,const FVector& Wind)
    {
        Glider.SetWind(Wind);
        const FVector WorldPosition(Position.X*100.,Position.Y*100.,-Position.Z*100.);
        const FVector GroundVelocity=Wind+FVector(9.,0.,.5);
        Glider.LaunchFrom(FTransform(FRotator(-1.4,0.,0.),WorldPosition),
            FVector(GroundVelocity.X,GroundVelocity.Y,-GroundVelocity.Z));
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAtmosphereSamplingOrderTest,"SimPlaneur.Weather.Atmosphere.SamplingOrder",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAtmosphereSamplingOrderTest::RunTest(const FString&)
{
    FRestoreAtmosphere Restore;
    ValleyAir::SetFlowObstacles({LakeBuilding()});
    auto Weather=MechanicalWeather();
    Weather.ThermalStrength=1.; Weather.Turbulence=.65;
    const FVector Points[]={Above(-470.,342.,14.),Above(80.,0.,8.),
        Above(230.,170.,90.),Above(-1850.,1020.,180.)};
    const double Times[]={-1234.5,-2.,0.,.0001,27.25,1599.,7200.125};
    TArray<ValleyAir::FAirSample> Reference;
    for(const double Time:Times) for(const FVector& Point:Points)
    {
        const auto Air=ValleyAir::Sample(Point,Time,Weather);
        TestTrue(TEXT("Historical and current samples are finite"),Finite(Air));
        TestTrue(TEXT("Displayed lift components reconstruct the sampled vertical air"),
            FMath::IsNearlyEqual(Air.VelocityNED.Z,
                -Air.RidgeLiftMps-Air.ThermalLiftMps+Air.TurbulenceNED.Z,1.e-10));
        Reference.Add(Air);
    }

    // Trails and observers query unrelated points and history between physics
    // samples. Also exercise terrain-cache eviction before repeating them.
    for(int32 I=0;I<1024;++I)
        ValleyAir::Sample(Above(-5500.+350.*(I%32),-5500.+350.*(I/32),60.),
            -300.+I*.37,Weather);
    auto OtherWeather=Weather;
    OtherWeather.WindFromDegrees=95.; OtherWeather.SolarMinutes=60;
    ValleyAir::SetSettings(OtherWeather);
    for(int32 T=UE_ARRAY_COUNT(Times)-1;T>=0;--T)
        for(int32 P=UE_ARRAY_COUNT(Points)-1;P>=0;--P)
            TestTrue(TEXT("Explicit weather and time give the same field regardless of query order or global settings"),
                Same(Reference[T*UE_ARRAY_COUNT(Points)+P],ValleyAir::Sample(Points[P],Times[T],Weather)));
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAtmosphereObstacleLifecycleTest,"SimPlaneur.Weather.Atmosphere.ObstacleLifecycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAtmosphereObstacleLifecycleTest::RunTest(const FString&)
{
    FRestoreAtmosphere Restore;
    const auto Weather=MechanicalWeather();
    ValleyAir::SetSettings(Weather);
    ValleyAir::ClearFlowObstacles();
    const FVector Position=Above(-470.,345.,12.);
    const auto Unobstructed=ValleyAir::Sample(Position,31.,Weather);
    FGliderDynamics Glider;
    if(!TestTrue(TEXT("Load Topy for obstacle integration"),Glider.LoadModel(Glider.TopyModelPath()))) return false;
    LaunchAt(Glider,Position,Unobstructed.VelocityNED);
    ValleyAir::SampleGlider(Glider,31.);
    const FVector OriginalWind=Glider.LocalWind(),OriginalRelativeFlow=Glider.RelativeFlowNED();

    ValleyAir::SetFlowObstacles({LakeBuilding()});
    const auto Sheltered=ValleyAir::Sample(Position,31.,Weather);
    TestTrue(TEXT("Registered building changes the integrated air field in its wake"),
        Sheltered.VelocityNED.Y<Unobstructed.VelocityNED.Y-.2);
    ValleyAir::SampleGlider(Glider,31.);
    TestTrue(TEXT("Aircraft receives the same obstacle field as instruments"),
        Glider.LocalWind().Equals(ValleyAir::Sample(Glider.PositionNED(),31.,Weather).VelocityNED,1.e-10));
    TestTrue(TEXT("Shelter changes air-relative flight through wind velocity"),
        Glider.RelativeFlowNED().Equals(OriginalRelativeFlow+Glider.LocalWind()-OriginalWind,1.e-10));
    TestTrue(TEXT("Obstacle changes the aircraft's local wind"),(Glider.LocalWind()-OriginalWind).Size()>.2);

    ValleyAir::ClearFlowObstacles();
    ValleyAir::SampleGlider(Glider,31.);
    TestTrue(TEXT("Removing scenery restores the original aircraft wind immediately"),Glider.LocalWind().Equals(OriginalWind,1.e-10));
    TestTrue(TEXT("Removing scenery leaves no stale field at the sampling point"),
        Same(Unobstructed,ValleyAir::Sample(Position,31.,Weather)));
    TestEqual(TEXT("Obstacle registry is empty after removal"),ValleyAir::GetFlowObstacles().Num(),0);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAtmosphereWingGradientTest,"SimPlaneur.Weather.Atmosphere.WingGradient",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAtmosphereWingGradientTest::RunTest(const FString&)
{
    FRestoreAtmosphere Restore;
    const auto Weather=MechanicalWeather();
    ValleyAir::SetSettings(Weather);
    ValleyAir::SetFlowObstacles({LakeBuilding()});
    FGliderDynamics Integrated;
    if(!TestTrue(TEXT("Load Topy for resolved wing field"),Integrated.LoadModel(Integrated.TopyModelPath()))) return false;
    const FVector Position=Above(-470.,330.,24.);
    LaunchAt(Integrated,Position,ValleyAir::Sample(Position,31.,Weather).VelocityNED);
    FGliderDynamics Explicit=Integrated,CentreOnly=Integrated;
    double PeakVerticalGradient=0.,PeakRollDifference=0.;
    bool SameCentre=true,SameMotion=true;
    for(int32 I=0;I<36;++I)
    {
        const double Time=31.+I*FGliderDynamics::TimeStep;
        ValleyAir::SampleGlider(Integrated,Time);
        const FVector Centre=Explicit.PositionNED(),Offset=Explicit.RightTipOffsetNED();
        // Deliberately use a different order from SampleGlider. No generated
        // torque or force is supplied: both paths use the public wind input.
        const FVector Left=ValleyAir::Sample(Centre-Offset,Time,Weather).VelocityNED;
        const FVector Mid=ValleyAir::Sample(Centre,Time,Weather).VelocityNED;
        const FVector Right=ValleyAir::Sample(Centre+Offset,Time,Weather).VelocityNED;
        Explicit.SetWind(Mid,Right-Left);
        CentreOnly.SetWind(Mid);
        PeakVerticalGradient=FMath::Max(PeakVerticalGradient,FMath::Abs(Right.Z-Left.Z));
        SameCentre&=Integrated.LocalWind().Equals(Mid,1.e-10);
        Integrated.Step(0.,0.); Explicit.Step(0.,0.); CentreOnly.Step(0.,0.);
        SameMotion&=Integrated.PositionNED().Equals(Explicit.PositionNED(),1.e-9)
            && Integrated.VelocityNED().Equals(Explicit.VelocityNED(),1.e-9)
            && Integrated.AngularVelocityWorld().Equals(Explicit.AngularVelocityWorld(),1.e-9);
        PeakRollDifference=FMath::Max(PeakRollDifference,
            FMath::Abs(Integrated.AngularVelocityWorld().X-CentreOnly.AngularVelocityWorld().X));
    }
    TestTrue(TEXT("Centre and both wing samples belong to the same field"),SameCentre);
    TestTrue(TEXT("Integrated sampling is identical to explicit centre and tip wind inputs"),SameMotion);
    TestTrue(TEXT("Roof flow supplies a resolved vertical difference across the wings"),PeakVerticalGradient>.005);
    TestTrue(TEXT("Removing only the wing gradient changes physical roll response"),PeakRollDifference>1.e-4);
    UE_LOG(LogTemp,Display,TEXT("ATMOSPHERE_WINGS tip_delta_z=%.6f m/s roll_rate_difference=%.6f rad/s"),
        PeakVerticalGradient,PeakRollDifference);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAtmosphereIndexedCostTest,"SimPlaneur.Weather.Atmosphere.IndexedCost",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAtmosphereIndexedCostTest::RunTest(const FString&)
{
    FRestoreAtmosphere Restore;
    auto Weather=MechanicalWeather();
    Weather.ThermalStrength=1.; Weather.Turbulence=.4;
    TArray<ValleyAir::FFlowObstacle> Population;
    Population.Reserve(10000);
    for(int32 X=0;X<100;++X) for(int32 Y=0;Y<100;++Y)
        Population.Add({Above(-3960.+80.*X,-3960.+80.*Y,7.),FVector(4.,4.,7.),.5,uint32(X*100+Y+1)});
    Population[0]=LakeBuilding(); // Known flat-ground wake for the effect assertion.
    TArray<FVector> Points;
    for(int32 I=0;I<256;++I)
    {
        const auto& O=Population[(I*37)%Population.Num()];
        FVector P=O.CentreNED+FVector(2.,16.,-2.);
        P.Z=FMath::Min(P.Z,-ValleyAir::SurfaceAltitude(P.X,P.Y)-3.);
        Points.Add(P);
    }
    FVector Checksum=FVector::ZeroVector;
    auto Measure=[&]()
    {
        // Warm lazy thermal sources and terrain caches before timing. Take the
        // best of three equal workloads to reduce unrelated scheduler noise.
        for(const auto& P:Points) Checksum+=ValleyAir::Sample(P,61.25,Weather).VelocityNED;
        constexpr int32 Count=4096;
        double Best=1.e30;
        for(int32 Pass=0;Pass<3;++Pass)
        {
            const double Start=FPlatformTime::Seconds();
            for(int32 I=0;I<Count;++I)
                Checksum+=ValleyAir::Sample(Points[I%Points.Num()],61.25+(I%120)/120.,Weather).VelocityNED;
            Best=FMath::Min(Best,(FPlatformTime::Seconds()-Start)*1.e6/Count);
        }
        return Best;
    };
    ValleyAir::ClearFlowObstacles();
    const double EmptyMicros=Measure();
    const auto EmptyProbe=ValleyAir::Sample(Points[0],61.25,Weather);
    const double InstallStart=FPlatformTime::Seconds();
    ValleyAir::SetFlowObstacles(Population);
    const double InstallMs=(FPlatformTime::Seconds()-InstallStart)*1000.;
    TestEqual(TEXT("Benchmark installs ten thousand valid canopy envelopes"),ValleyAir::GetFlowObstacles().Num(),10000);
    const double PopulatedMicros=Measure();
    const auto PopulatedProbe=ValleyAir::Sample(Points[0],61.25,Weather);
    TestTrue(TEXT("Benchmark samples an affected wake rather than an empty index bucket"),
        (PopulatedProbe.VelocityNED-EmptyProbe.VelocityNED).Size()>.05);
    TestTrue(TEXT("Indexed obstacle sampling has bounded overhead relative to empty scenery"),
        PopulatedMicros<EmptyMicros*6.+30.);
    TestTrue(TEXT("Benchmark accumulates finite air velocities"),!Checksum.ContainsNaN());
    ValleyAir::ClearFlowObstacles();
    TestTrue(TEXT("Clearing the large index restores the original integrated field"),
        Same(EmptyProbe,ValleyAir::Sample(Points[0],61.25,Weather)));
    // This is a regression guard and measurement, not a hardware-independent
    // frame-rate promise. 960 samples/s covers 120 Hz centre/tips plus trails.
    UE_LOG(LogTemp,Display,TEXT("ATMOSPHERE_INDEX obstacles=10000 install_ms=%.2f empty_us=%.3f populated_us=%.3f ratio=%.2f cpu_ms_per_second_at_960_samples=%.2f checksum=%.3f"),
        InstallMs,EmptyMicros,PopulatedMicros,PopulatedMicros/FMath::Max(.001,EmptyMicros),
        PopulatedMicros*.960,Checksum.Size());
    return !HasAnyErrors();
}
#endif
