#include "ValleyLocalFlow.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

namespace
{
    struct FRestoreLocalFlow
    {
        TArray<ValleyAir::FFlowObstacle> Previous=ValleyAir::GetFlowObstacles();
        FRestoreLocalFlow() { ValleyAir::ClearFlowObstacles(); }
        ~FRestoreLocalFlow() { ValleyAir::SetFlowObstacles(Previous); }
    };
    ValleyAir::FFlowObstacle LakeObstacle(double Porosity=0.)
    {
        ValleyAir::FFlowObstacle O;
        O.CentreNED=FVector(-470.,330.,-ValleyAir::SurfaceAltitude(-470.,330.)-6.);
        O.HalfSize=FVector(6.,6.,6.);O.Porosity=Porosity;O.Seed=13427u;
        return O;
    }
    bool Same(const ValleyAir::FLocalFlow& A,const ValleyAir::FLocalFlow& B,double Epsilon=1.e-9)
    {
        return A.MeanDeltaNED.Equals(B.MeanDeltaNED,Epsilon)
            && A.TurbulenceNED.Equals(B.TurbulenceNED,Epsilon)
            && FMath::Abs(A.Shelter-B.Shelter)<=Epsilon;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLocalObstacleTest,"SimPlaneur.Physics.LocalFlow.Obstacles",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLocalObstacleTest::RunTest(const FString&)
{
    FRestoreLocalFlow Restore;
    ValleyAir::FWeatherSettings W;W.WindSpeedMps=8.;W.Turbulence=0.;
    const FVector Wind(8.,0.,0.);
    auto O=LakeObstacle();
    const FVector Down=O.CentreNED+FVector(20,0,0),Up=O.CentreNED-FVector(20,0,0);
    const auto Baseline=ValleyAir::SampleLocalFlow(Down,12.,W,Wind);
    const auto ReverseBaseline=ValleyAir::SampleLocalFlow(Down,12.,W,-Wind);
    ValleyAir::SetFlowObstacles({O});
    const auto Solid=ValleyAir::SampleLocalFlow(Down,12.,W,Wind);
    TestTrue(TEXT("Solid building slows its downstream flow"),Solid.Shelter-Baseline.Shelter>.25
        && Solid.MeanDeltaNED.X<Baseline.MeanDeltaNED.X-2.);
    TestTrue(TEXT("Disabling turbulence preserves the mean wake"),Solid.TurbulenceNED.IsZero());
    const auto Reversed=ValleyAir::SampleLocalFlow(Down,12.,W,-Wind);
    TestTrue(TEXT("Reversing wind removes shelter on the former lee side"),
        Reversed.Shelter-ReverseBaseline.Shelter<.001);
    TestTrue(TEXT("Reversed wind shelters the opposite side"),
        ValleyAir::SampleLocalFlow(Up,12.,W,-Wind).Shelter>.25);
    O.Porosity=.65;ValleyAir::SetFlowObstacles({O});
    const auto Porous=ValleyAir::SampleLocalFlow(Down,12.,W,Wind);
    TestTrue(TEXT("Porous woodland shelters less than a solid building"),
        Porous.Shelter>Baseline.Shelter+.05 && Porous.Shelter<Solid.Shelter-.15);
    O.Porosity=0.;ValleyAir::SetFlowObstacles({O});
    const FVector Left=O.CentreNED+FVector(-8.,-5.,0.),Right=O.CentreNED+FVector(-8.,5.,0.);
    const auto LeftFlow=ValleyAir::SampleLocalFlow(Left,0.,W,Wind);
    const auto RightFlow=ValleyAir::SampleLocalFlow(Right,0.,W,Wind);
    TestTrue(TEXT("Approaching wind diverts around both sides of a building"),
        LeftFlow.MeanDeltaNED.Y<-.01 && RightFlow.MeanDeltaNED.Y>.01);
    const FVector RoofUp=O.CentreNED+FVector(-8,0,-6),RoofDown=O.CentreNED+FVector(8,0,-6);
    const auto AboveFront=ValleyAir::SampleLocalFlow(RoofUp,0.,W,Wind);
    const auto AboveRear=ValleyAir::SampleLocalFlow(RoofDown,0.,W,Wind);
    TestTrue(TEXT("Roof diversion pairs upwash with downwash in NED"),
        AboveFront.MeanDeltaNED.Z<-.01 && AboveRear.MeanDeltaNED.Z>.01);

    const FVector High=Down-FVector(0,0,150),Far=Down+FVector(450,0,0),Outside=Down+FVector(0,70,0);
    const auto HighWake=ValleyAir::SampleLocalFlow(High,12.,W,Wind);
    const auto FarWake=ValleyAir::SampleLocalFlow(Far,12.,W,Wind);
    const auto SideWake=ValleyAir::SampleLocalFlow(Outside,12.,W,Wind);
    ValleyAir::ClearFlowObstacles();
    TestTrue(TEXT("Wake has bounded vertical support"),Same(HighWake,ValleyAir::SampleLocalFlow(High,12.,W,Wind)));
    TestTrue(TEXT("Wake ends downstream"),Same(FarWake,ValleyAir::SampleLocalFlow(Far,12.,W,Wind)));
    TestTrue(TEXT("Wake has bounded lateral support"),Same(SideWake,ValleyAir::SampleLocalFlow(Outside,12.,W,Wind)));
    O.Porosity=1.;ValleyAir::SetFlowObstacles({O});
    TestTrue(TEXT("Completely porous objects have no aerodynamic effect"),
        ValleyAir::GetFlowObstacles().IsEmpty() && Same(Baseline,ValleyAir::SampleLocalFlow(Down,12.,W,Wind)));
    O.Porosity=0.;O.CentreNED.Z+=30.;ValleyAir::SetFlowObstacles({O});
    TestTrue(TEXT("Buried geometry cannot create an above-ground wind wall"),ValleyAir::GetFlowObstacles().IsEmpty());
    O=LakeObstacle();ValleyAir::SetFlowObstacles({O});
    ValleyAir::SetFlowObstacles(ValleyAir::GetFlowObstacles());
    TestEqual(TEXT("Reinstalling the read-only registry retains its objects"),ValleyAir::GetFlowObstacles().Num(),1);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLocalFlowCoherenceTest,"SimPlaneur.Physics.LocalFlow.Coherence",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLocalFlowCoherenceTest::RunTest(const FString&)
{
    FRestoreLocalFlow Restore;
    ValleyAir::FWeatherSettings W;W.WindSpeedMps=8.;W.Turbulence=.8;
    const FVector Wind(8,0,0);const auto O=LakeObstacle();
    ValleyAir::SetFlowObstacles({O});
    const FVector P=O.CentreNED+FVector(20,1,0);
    const auto Reference=ValleyAir::SampleLocalFlow(P,13.7,W,Wind);
    TestTrue(TEXT("Mechanical wake contains fluctuations"),Reference.TurbulenceNED.Size()>.01);
    ValleyAir::SampleLocalFlow(P+FVector(40,-12,-8),-41.,W,Wind);
    TestTrue(TEXT("Sampling another point or past time never advances wake state"),
        Same(Reference,ValleyAir::SampleLocalFlow(P,13.7,W,Wind),0.));
    const auto Neighbour=ValleyAir::SampleLocalFlow(P+FVector(.001,0,0),13.7,W,Wind);
    const auto Later=ValleyAir::SampleLocalFlow(P,13.7001,W,Wind);
    TestTrue(TEXT("Adjacent wingtip samples are spatially coherent"),
        (Reference.TurbulenceNED-Neighbour.TurbulenceNED).Size()<.005);
    TestTrue(TEXT("Turbulence evolves continuously through time"),
        (Reference.TurbulenceNED-Later.TurbulenceNED).Size()<.005);
    const FVector Seam(-400.,O.CentreNED.Y,O.CentreNED.Z);
    const auto Before=ValleyAir::SampleLocalFlow(Seam-FVector(.001,0,0),13.7,W,Wind);
    const auto After=ValleyAir::SampleLocalFlow(Seam+FVector(.001,0,0),13.7,W,Wind);
    TestTrue(TEXT("A distant wake remains smooth across index-bucket boundaries"),
        (Before.MeanDeltaNED-After.MeanDeltaNED).Size()<.01
        && (Before.TurbulenceNED-After.TurbulenceNED).Size()<.01);
    const FVector Edge=O.CentreNED+FVector(20,9.96,0);
    const auto EdgeIn=ValleyAir::SampleLocalFlow(Edge-FVector(0,.001,0),13.7,W,Wind);
    const auto EdgeOut=ValleyAir::SampleLocalFlow(Edge+FVector(0,.001,0),13.7,W,Wind);
    TestTrue(TEXT("Lateral wake entry has no hard edge"),
        (EdgeIn.MeanDeltaNED-EdgeOut.MeanDeltaNED).Size()<.01
        && (EdgeIn.TurbulenceNED-EdgeOut.TurbulenceNED).Size()<.01);
    const auto BearingLeft=ValleyAir::SampleLocalFlow(P,13.7,W,FVector(8,-.0001,0));
    const auto BearingRight=ValleyAir::SampleLocalFlow(P,13.7,W,FVector(8,.0001,0));
    TestTrue(TEXT("Wind bearing can cross an axis without a field discontinuity"),
        (BearingLeft.MeanDeltaNED-BearingRight.MeanDeltaNED).Size()<.01
        && (BearingLeft.TurbulenceNED-BearingRight.TurbulenceNED).Size()<.01);
    FVector Average=FVector::ZeroVector;
    for(int32 I=0;I<2000;++I) Average+=ValleyAir::SampleLocalFlow(P,.2*I,W,Wind).TurbulenceNED;
    Average/=2000.;
    TestTrue(TEXT("Wake noise does not supply a persistent vertical or horizontal acceleration"),Average.Size()<.15);
    const FVector Surface(P.X,P.Y,-ValleyAir::SurfaceAltitude(P.X,P.Y));
    TestTrue(TEXT("Flow perturbation vanishes at the ground"),
        Same(ValleyAir::SampleLocalFlow(Surface,12.,W,Wind),ValleyAir::FLocalFlow{}));
    TestTrue(TEXT("No obstacle or rotor wind is sampled below the terrain"),
        Same(ValleyAir::SampleLocalFlow(Surface+FVector(0,0,10),12.,W,Wind),ValleyAir::FLocalFlow{}));
    W.WindSpeedMps=0.;
    TestTrue(TEXT("Calm weather creates no mechanical wind even with obstacles installed"),
        Same(ValleyAir::SampleLocalFlow(P,12.,W,Wind),ValleyAir::FLocalFlow{}));
    W.WindSpeedMps=8.;
    TestTrue(TEXT("Zero incident flow creates no mechanical wind"),
        Same(ValleyAir::SampleLocalFlow(P,12.,W,FVector::ZeroVector),ValleyAir::FLocalFlow{}));
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLocalRidgeRotorTest,"SimPlaneur.Physics.LocalFlow.RidgeRotors",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLocalRidgeRotorTest::RunTest(const FString&)
{
    FRestoreLocalFlow Restore;
    ValleyAir::FWeatherSettings W;W.WindSpeedMps=8.;W.Turbulence=.7;
    double PeakShelter=0.,LowestAlong=8.,PeakUp=0.,PeakDown=0.;
    FVector StrongestPoint=FVector::ZeroVector,StrongestWind=FVector::ZeroVector;
    bool bBounded=true;
    // Search the existing launch crest in both axes, so the assertion is about
    // its lee regions rather than one specially tuned sample coordinate.
    for(int32 X=-100;X<=250;X+=25) for(int32 Y=-150;Y<=150;Y+=25)
        for(const FVector Wind:{FVector(8,0,0),FVector(-8,0,0),FVector(0,8,0),FVector(0,-8,0)})
    {
        const FVector P(X,Y,-ValleyAir::SurfaceAltitude(X,Y)-10.);
        const auto Flow=ValleyAir::SampleLocalFlow(P,17.,W,Wind);
        bBounded &= !Flow.MeanDeltaNED.ContainsNaN() && !Flow.TurbulenceNED.ContainsNaN()
            && Flow.MeanDeltaNED.Size()<=16. && Flow.TurbulenceNED.Size()<=.65*8.*W.Turbulence+1.e-9;
        if(Flow.Shelter>PeakShelter)
        { PeakShelter=Flow.Shelter;StrongestPoint=P;StrongestWind=Wind; }
        LowestAlong=FMath::Min(LowestAlong,FVector::DotProduct(Wind+Flow.MeanDeltaNED,Wind/8.));
        PeakUp=FMath::Max(PeakUp,-Flow.MeanDeltaNED.Z);PeakDown=FMath::Max(PeakDown,Flow.MeanDeltaNED.Z);
    }
    TestTrue(TEXT("Relief creates local lee shelter without scenery obstacles"),PeakShelter>.05);
    TestTrue(TEXT("Ridge separation can produce a local return flow"),LowestAlong<0.);
    TestTrue(TEXT("Rotor profiles include both vertical branches"),PeakUp>.01 && PeakDown>.01);
    TestTrue(TEXT("Mean rotors and fluctuations remain bounded across the crest"),bBounded);
    W.Turbulence=0.;
    const auto MeanOnly=ValleyAir::SampleLocalFlow(StrongestPoint,17.,W,StrongestWind);
    TestTrue(TEXT("Mean lee recirculation is retained with fluctuation strength zero"),
        MeanOnly.Shelter>.05 && MeanOnly.TurbulenceNED.IsZero());
    const auto Aloft=ValleyAir::SampleLocalFlow(StrongestPoint-FVector(0,0,3000),17.,W,StrongestWind);
    TestTrue(TEXT("Separation fades far above the local ridge"),Aloft.MeanDeltaNED.Size()<.001);
    const FVector Face(80.,0.,-ValleyAir::SurfaceAltitude(80.,0.)-8.);
    const FVector Breeze=ValleyAir::TerrainFlow({80.,0.},8.,{-1.96,-.42});
    const auto Exposed=ValleyAir::SampleLocalFlow(Face,17.,W,Breeze);
    TestTrue(TEXT("Exposed meadow retains its pre-existing slope lift"),
        -(Breeze+Exposed.MeanDeltaNED).Z>.4);
    UE_LOG(LogTemp,Display,TEXT("LOCAL_FLOW crest peak_shelter=%.3f minimum_along=%.3f up=%.3f down=%.3f"),
        PeakShelter,LowestAlong,PeakUp,PeakDown);
    return !HasAnyErrors();
}
#endif
