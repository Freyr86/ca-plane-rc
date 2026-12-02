#include "ValleyNature.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNatureEncounterTest,"SimPlaneur.World.WildlifeEncounters",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FNatureEncounterTest::RunTest(const FString&)
{
    FRandomStream Random(31),OtherRandom(947);
    ValleyNature::FEncounterSchedule Schedule,Other;
    Schedule.Reset(Random);Other.Reset(OtherRandom);
    TestEqual(TEXT("Wildlife begins absent"),Schedule.Occupancy(),0);
    TestFalse(TEXT("Initial exploration has a quiet interval"),Schedule.CanTry(30.));
    TestTrue(TEXT("Session seeds change encounter timing"),Schedule.NextAt!=Other.NextAt);
    double Now=Schedule.NextAt;
    TestTrue(TEXT("A first encounter can begin when due"),Schedule.Activate(0,Now,Random));
    TestFalse(TEXT("Two encounters cannot begin together"),Schedule.Activate(1,Now,Random));
    Now=Schedule.NextAt;
    TestTrue(TEXT("A second encounter can begin after the interval"),Schedule.Activate(1,Now,Random));
    Now=Schedule.NextAt+500.;
    TestFalse(TEXT("Expired but observed encounters still occupy their slots"),Schedule.CanTry(Now));
    TestFalse(TEXT("A third simultaneous encounter is forbidden"),Schedule.Activate(2,Now,Random));
    Schedule.Retire(0,Now,Random);
    TestTrue(TEXT("A safe retirement releases one slot"),Schedule.CanTry(Now));
    TestFalse(TEXT("The retired habitat does not immediately respawn"),Schedule.Activate(0,Now,Random));
    TestTrue(TEXT("Another species can use the released slot"),Schedule.Activate(2,Now,Random));

    const FVector Eye=FVector::ZeroVector,Forward=FVector::ForwardVector;
    auto Safe=[&](FVector P,double Radius=500.,FVector Pilot=FVector::ZeroVector,FVector Aircraft=FVector::ZeroVector)
    {return ValleyNature::CanChangePresence(P,Radius,Eye,Forward,Pilot,Aircraft);};
    TestFalse(TEXT("No appearance or disappearance in front of the camera"),Safe({20000,0,0}));
    TestTrue(TEXT("A distant rear encounter can change presence"),Safe({-20000,0,0}));
    TestFalse(TEXT("Looking away does not remove nearby wildlife"),Safe({-5000,0,0}));
    TestFalse(TEXT("The complete bird orbit must remain behind the camera"),Safe({-5000,30000,0},7000.));
    TestFalse(TEXT("A chase camera cannot spawn wildlife beside the pilot"),Safe({-20000,0,0},500.,{-19000,0,0}));
    TestFalse(TEXT("Wildlife cannot materialize beside the aircraft"),Safe({-20000,0,0},500.,Eye,{-19000,0,0}));
    TestFalse(TEXT("A missing view direction cannot allow placement"),
        ValleyNature::CanChangePresence({-20000,0,0},500.,Eye,FVector::ZeroVector,Eye,Eye));
    return !HasAnyErrors();
}
#endif
