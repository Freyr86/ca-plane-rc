#include "ChallengeCourse.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include <limits>

namespace
{
    FChallengeCourse StraightCourse()
    {
        auto C=FChallengeCourse::New(); C.Name=TEXT("Vallée · découverte");
        for(double X:{0.,10000.,20000.}) C.Points.Add({FVector(X,0,0),2000.,0.});
        return C;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChallengeValidationTest,"SimPlaneur.Challenges.Validation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FChallengeValidationTest::RunTest(const FString&)
{
    auto C=StraightCourse(); FString Why;
    TestTrue(TEXT("A route with a start, waypoint and finish is valid"),C.Valid(&Why));
    TestEqual(TEXT("Route distance is in metres"),C.DistanceMeters(),200.);
    auto Bad=C;Bad.Points[1].Centre=C.Points[0].Centre;
    TestFalse(TEXT("Adjacent overlapping cylinders cannot silently validate together"),Bad.Valid(&Why));
    TestFalse(TEXT("Invalid route explains what to change"),Why.IsEmpty());
    Bad=C;Bad.Points[0].RadiusCm=500.;TestTrue(TEXT("A five metre radius is accepted"),Bad.Valid());
    Bad.Points[0].RadiusCm=499.;TestFalse(TEXT("A radius below five metres is rejected"),Bad.Valid());
    Bad=C;Bad.Points[0].RadiusCm=100.;TestFalse(TEXT("Tiny radii are rejected"),Bad.Valid());
    Bad=C;Bad.CylinderColour=-1;TestFalse(TEXT("Negative palette indices are rejected"),Bad.Valid());
    Bad=C;Bad.CylinderColour=ChallengeCourse::ColourCount();TestFalse(TEXT("Colours must belong to the palette"),Bad.Valid());
    Bad=C;Bad.ActiveOpacity=Bad.OtherOpacity=0.;TestTrue(TEXT("Fully invisible zones remain valid race zones"),Bad.Valid());
    Bad=C;Bad.ActiveOpacity=Bad.OtherOpacity=1.;TestTrue(TEXT("Full opacity is accepted"),Bad.Valid());
    Bad=C;Bad.ActiveOpacity=-.01;TestFalse(TEXT("Negative active opacity is rejected"),Bad.Valid());
    Bad=C;Bad.OtherOpacity=1.01;TestFalse(TEXT("Opacity over one is rejected"),Bad.Valid());
    Bad=C;Bad.ActiveOpacity=std::numeric_limits<double>::quiet_NaN();TestFalse(TEXT("Nonfinite active opacity is rejected"),Bad.Valid());
    Bad=C;Bad.OtherOpacity=std::numeric_limits<double>::infinity();TestFalse(TEXT("Nonfinite other opacity is rejected"),Bad.Valid());
    Bad=C;Bad.Points[0].Centre.X=ChallengeCourse::MapLimitCm;TestFalse(TEXT("The complete cylinder stays inside the map"),Bad.Valid());
    Bad=C;Bad.Points[0].CeilingCm=100.;TestFalse(TEXT("A nonzero ceiling must be usable"),Bad.Valid());
    Bad=C;Bad.Points[1].Centre.Z=std::numeric_limits<double>::quiet_NaN();TestFalse(TEXT("Nonfinite coordinates are rejected"),Bad.Valid());
    Bad=C;Bad.Points.Last().Centre=C.Points[0].Centre;
    TestTrue(TEXT("A return to the start after an intermediate waypoint is allowed"),Bad.Valid());
    const FChallengePoint Zone{FVector(0,0,100),2000.,500.};
    TestTrue(TEXT("A point above the floor and under the ceiling is inside"),Zone.Contains({0,0,300}));
    TestFalse(TEXT("The centre circle does not allow a below-ground passage"),Zone.Contains({0,0,0}));
    TestFalse(TEXT("The ceiling is measured above the zone floor"),Zone.Contains({0,0,601}));
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChallengeTimingTest,"SimPlaneur.Challenges.SweptTiming",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FChallengeTimingTest::RunTest(const FString&)
{
    const auto C=StraightCourse();
    FChallengeRun Fast;Fast.Arm(C);Fast.Step({0,0,1000},{25000,0,1000},25.);
    TestTrue(TEXT("One long segment still crosses every required cylinder"),Fast.State==FChallengeRun::EState::Finished);
    TestTrue(TEXT("Start and finish crossings interpolate elapsed time"),FMath::IsNearlyEqual(Fast.Time(),16.,1.e-7));
    TestEqual(TEXT("Each crossed zone emits one signal"),Fast.Signals,3);
    TestEqual(TEXT("All three split times are retained"),Fast.Splits.Num(),3);
    if(Fast.Splits.Num()==3) TestTrue(TEXT("The middle split is measured from departure"),FMath::IsNearlyEqual(Fast.Splits[1],6.,1.e-7));
    FChallengeRun Fine;Fine.Arm(C);
    for(int32 I=0;I<250;++I) Fine.Step({I*100.,0,1000},{(I+1)*100.,0,1000},.1);
    TestTrue(TEXT("Exact frame-end boundary crossings are not missed"),Fine.State==FChallengeRun::EState::Finished);
    TestTrue(TEXT("Timing does not depend on frame segmentation"),FMath::IsNearlyEqual(Fine.Time(),Fast.Time(),1.e-7));
    Fine.Step({25000,0,1000},{30000,0,1000},10.);
    TestTrue(TEXT("The final time remains frozen after arrival"),FMath::IsNearlyEqual(Fine.Time(),16.,1.e-7));
    Fine.Arm(Fine.Course);
    TestTrue(TEXT("Retrying from the run's own snapshot retains the course"),Fine.State==FChallengeRun::EState::Ready && Fine.Course.SameLayout(C));
    FChallengeRun FlyThrough;FlyThrough.Arm(C);FlyThrough.Step({-5000,0,1000},{25000,0,1000},30.);
    TestTrue(TEXT("A pilot approaching from outside may enter and leave the start in one step"),
        FlyThrough.State==FChallengeRun::EState::Finished && FMath::IsNearlyEqual(FlyThrough.Time(),16.,1.e-7));
    FChallengeRun Touch;Touch.Arm(C);Touch.Step({-5000,2000,1000},{5000,2000,1000},10.);
    TestTrue(TEXT("A tangent touch does not fabricate a departure"),Touch.State==FChallengeRun::EState::Ready);
    FChallengeRun Cancelled;Cancelled.Arm(C);Cancelled.Invalidate(TEXT("Planeur récupéré"));
    Cancelled.Step({0,0,1000},{25000,0,1000},25.);
    TestTrue(TEXT("An interrupted run cannot finish later"),Cancelled.State==FChallengeRun::EState::Invalid && Cancelled.Time()==0.);
    auto Small=C;
    for(int32 I=0;I<Small.Points.Num();++I) {Small.Points[I].Centre.X=I*2000.;Small.Points[I].RadiusCm=500.;}
    FChallengeRun SmallFast;SmallFast.Arm(Small);SmallFast.Step({0,0,1000},{5000,0,1000},.5);
    TestTrue(TEXT("Five metre cylinders crossed entirely in one step are all counted"),
        SmallFast.State==FChallengeRun::EState::Finished && SmallFast.Signals==3);
    TestTrue(TEXT("Five metre cylinders retain interpolated timing"),FMath::IsNearlyEqual(SmallFast.Time(),.3,1.e-7));
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChallengeOrderTest,"SimPlaneur.Challenges.OrderAndHeight",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FChallengeOrderTest::RunTest(const FString&)
{
    auto C=StraightCourse();C.Points[2].Centre={0,10000,0};
    FChallengeRun Run;Run.Arm(C);Run.Step({0,0,1000},{0,15000,1000},15.);
    TestTrue(TEXT("Crossing the finish before the waypoint does not count"),Run.State==FChallengeRun::EState::Racing && Run.NextPoint==1);
    Run.Step({0,15000,1000},{10000,0,1000},15.);
    TestEqual(TEXT("The required waypoint is then accepted"),Run.NextPoint,2);
    Run.Step({10000,0,1000},{0,10000,1000},15.);
    TestTrue(TEXT("Returning to the finish in order ends the race"),Run.State==FChallengeRun::EState::Finished);

    C=StraightCourse();C.Points[1].CeilingCm=500.;
    Run.Arm(C);Run.Step({0,0,1000},{10000,0,1000},10.);
    TestEqual(TEXT("Flying over a capped zone does not validate it"),Run.NextPoint,1);
    Run.Step({10000,0,1000},{10000,0,300},1.);
    TestEqual(TEXT("Entering the allowed cylinder through its top is counted"),Run.NextPoint,2);
    Run.Step({10000,0,300},{20000,0,300},10.);
    TestTrue(TEXT("The capped course can still be completed"),Run.State==FChallengeRun::EState::Finished);

    C=StraightCourse();C.Points[0].CeilingCm=500.;
    Run.Arm(C);Run.Step({0,0,100},{0,0,1000},1.);
    TestTrue(TEXT("Climbing out through the start roof is not a departure"),Run.State==FChallengeRun::EState::Ready);
    Run.Step({0,0,1000},{5000,0,1000},5.);
    TestTrue(TEXT("Leaving the start above its ceiling is not a departure"),Run.State==FChallengeRun::EState::Ready);
    C=StraightCourse();Run.Arm(C);auto Edited=C;Edited.Points[1].Centre.Y=3000.;
    Run.Step(Edited,{0,0,1000},{25000,0,1000},25.);
    TestTrue(TEXT("An explicitly changed course invalidates the old race"),Run.State==FChallengeRun::EState::Invalid);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChallengeStorageTest,"SimPlaneur.Challenges.StorageAndRecords",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FChallengeStorageTest::RunTest(const FString&)
{
    const FString Folder=FPaths::ProjectSavedDir()/TEXT("Automation")/(TEXT("Challenge-")+FGuid::NewGuid().ToString(EGuidFormats::Digits));
    const FString Path=Folder/TEXT("courses.json");
    FChallengeLibrary Library;auto C=StraightCourse();FString Why;
    TestTrue(TEXT("A valid route can be added"),Library.Upsert(C,&Why));
    TestTrue(TEXT("First complete time becomes the record"),Library.Record(C,35.25));
    TestFalse(TEXT("A slower time cannot replace the record"),Library.Record(C,40.));
    TestFalse(TEXT("An invalid time cannot become a record"),Library.Record(C,-1.));
    TestTrue(TEXT("Library writes successfully"),Library.Save(Path,&Why));
    FChallengeLibrary Read;
    TestTrue(TEXT("Saved routes and records load again"),Read.Load(Path,&Why));
    const auto* Loaded=Read.Find(C.Id);
    TestTrue(TEXT("The route, accented name and record survive a round trip"),Loaded && Loaded->Name==C.Name
        && Loaded->SameLayout(C) && Loaded->BestSeconds==35.25);
    auto Rename=C;Rename.Name=TEXT("Tour de la vallée");Read.Upsert(Rename);
    TestTrue(TEXT("Renaming preserves the record"),Read.Find(C.Id) && Read.Find(C.Id)->BestSeconds==35.25);
    auto Edited=C;Edited.Points[1].Centre.Y+=3000.;Read.Upsert(Edited);
    TestTrue(TEXT("Changing the geometry resets its old record"),Read.Find(C.Id) && Read.Find(C.Id)->BestSeconds==0.);
    TestFalse(TEXT("An old route snapshot cannot set the edited route's record"),Read.Record(C,10.));
    TestTrue(TEXT("The edited route can acquire its own record"),Read.Record(Edited,21.));
    FFileHelper::SaveStringToFile(TEXT("{truncated"),*Path);
    TestFalse(TEXT("Damaged JSON is rejected"),Read.Load(Path,&Why));
    TestTrue(TEXT("A failed load preserves the current library"),Read.Find(C.Id) && Read.Find(C.Id)->BestSeconds==21.);
    TestTrue(TEXT("A route can be removed"),Read.Remove(C.Id));
    TestTrue(TEXT("Deleting and saving persists the empty library"),Read.Save(Path,&Why));
    FChallengeLibrary Empty;Empty.Load(Path);TestEqual(TEXT("Removed course is absent on reload"),Empty.Courses.Num(),0);
    IFileManager::Get().Delete(*Path,false,true);IFileManager::Get().DeleteDirectory(*Folder,false,false);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FChallengeAppearanceTest,"SimPlaneur.Challenges.AppearanceAndMigration",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FChallengeAppearanceTest::RunTest(const FString&)
{
    const FString Folder=FPaths::ProjectSavedDir()/TEXT("Automation")/(TEXT("ChallengeAppearance-")+FGuid::NewGuid().ToString(EGuidFormats::Digits));
    const FString Path=Folder/TEXT("courses.json");
    auto C=StraightCourse();C.bShowMarkers=false;C.bShowCylinderFill=false;C.CylinderColour=6;C.ActiveOpacity=.32;C.OtherOpacity=.09;
    FChallengeLibrary Library;FString Why;
    TestTrue(TEXT("Appearance settings do not prevent saving a valid route"),Library.Upsert(C,&Why) && Library.Record(C,42.5) && Library.Save(Path,&Why));
    FChallengeLibrary Read;
    TestTrue(TEXT("Saved appearance settings load"),Read.Load(Path,&Why));
    const auto* Loaded=Read.Find(C.Id);
    TestTrue(TEXT("Visibility, colour and separate opacities survive a round trip"),Loaded && Loaded->SameAppearance(C)
        && !Loaded->bShowMarkers && !Loaded->bShowCylinderFill && Loaded->CylinderColour==6 && Loaded->BestSeconds==42.5
        && Loaded->ActiveOpacity==.32 && Loaded->OtherOpacity==.09);

    auto Edited=C;Edited.bShowMarkers=true;
    TestFalse(TEXT("Changing markers is an appearance edit"),Edited.SameAppearance(C));
    Edited=C;Edited.bShowCylinderFill=true;
    TestFalse(TEXT("Changing cylinder fill is an appearance edit"),Edited.SameAppearance(C));
    Edited=C;Edited.CylinderColour=1;
    TestFalse(TEXT("Changing the colour is an appearance edit"),Edited.SameAppearance(C));
    Edited=C;Edited.ActiveOpacity=0.;
    TestFalse(TEXT("Changing active opacity is an appearance edit"),Edited.SameAppearance(C));
    Edited=C;Edited.OtherOpacity=0.;
    TestFalse(TEXT("Changing other opacity is an appearance edit"),Edited.SameAppearance(C));
    Edited=C;Edited.CylinderColour=1;Edited.ActiveOpacity=Edited.OtherOpacity=0.;
    TestTrue(TEXT("Appearance does not change race geometry"),Edited.SameLayout(C));
    TestTrue(TEXT("Editing appearance preserves the record"),Read.Upsert(Edited,&Why) && Read.Find(C.Id) && Read.Find(C.Id)->BestSeconds==42.5);
    TestTrue(TEXT("A run with an older appearance may still improve the same route's record"),Read.Record(C,40.));
    FChallengeRun Run;Run.Arm(Edited);Run.Step(C,{0,0,1000},{25000,0,1000},25.);
    TestTrue(TEXT("Zero opacity does not invalidate or alter course timing"),Run.State==FChallengeRun::EState::Finished && FMath::IsNearlyEqual(Run.Time(),16.,1.e-7));

    // A real old-format document: no appearance keys existed in version 1.
    const FString Legacy=FString::Printf(TEXT("{\"version\":1,\"courses\":[{\"id\":\"%s\",\"name\":\"Parcours historique\",\"bestSeconds\":42.5,\"points\":[{\"x\":0,\"y\":0,\"z\":0,\"radiusCm\":2000,\"ceilingCm\":0},{\"x\":10000,\"y\":0,\"z\":0,\"radiusCm\":2000,\"ceilingCm\":0}]}]}"),*C.Id);
    TestTrue(TEXT("Old-format fixture is written"),FFileHelper::SaveStringToFile(Legacy,*Path));
    TestTrue(TEXT("Version 1 documents without appearance keys still load"),Read.Load(Path,&Why));
    Loaded=Read.Find(C.Id);
    TestTrue(TEXT("Old courses receive visible cyan markers and retain their records"),Loaded && Loaded->bShowMarkers
        && Loaded->bShowCylinderFill && Loaded->CylinderColour==0 && Loaded->BestSeconds==42.5
        && Loaded->ActiveOpacity==.14 && Loaded->OtherOpacity==.07);
    TestTrue(TEXT("An old course can be saved with the new options"),Read.Save(Path,&Why));
    FChallengeLibrary Migrated;
    TestTrue(TEXT("A migrated course reloads with its record"),Migrated.Load(Path,&Why) && Migrated.Find(C.Id) && Migrated.Find(C.Id)->BestSeconds==42.5);

    const auto WithOptions=[&](const FString& Fields)
    {return Legacy.Replace(TEXT("\"bestSeconds\":42.5,"),*(TEXT("\"bestSeconds\":42.5,")+Fields+TEXT(",")));};
    TestTrue(TEXT("A partially upgraded file is written"),FFileHelper::SaveStringToFile(WithOptions(TEXT("\"showMarkers\":false")),*Path));
    TestTrue(TEXT("Each absent appearance option keeps its own default"),Read.Load(Path,&Why) && Read.Find(C.Id)
        && !Read.Find(C.Id)->bShowMarkers && Read.Find(C.Id)->bShowCylinderFill && Read.Find(C.Id)->CylinderColour==0
        && Read.Find(C.Id)->ActiveOpacity==.14 && Read.Find(C.Id)->OtherOpacity==.07);
    const TCHAR* InvalidFields[]={TEXT("\"showMarkers\":\"false\""),TEXT("\"showMarkers\":0"),TEXT("\"showMarkers\":null"),
        TEXT("\"showCylinderFill\":\"true\""),TEXT("\"showCylinderFill\":null"),TEXT("\"showCylinderFill\":[]"),
        TEXT("\"cylinderColour\":-1"),TEXT("\"cylinderColour\":8"),TEXT("\"cylinderColour\":1.5"),
        TEXT("\"cylinderColour\":\"2\""),TEXT("\"cylinderColour\":null"),TEXT("\"cylinderColour\":1e300"),
        TEXT("\"activeOpacity\":-0.01"),TEXT("\"activeOpacity\":1.01"),TEXT("\"activeOpacity\":\"0.5\""),TEXT("\"activeOpacity\":null"),
        TEXT("\"otherOpacity\":-0.01"),TEXT("\"otherOpacity\":1.01"),TEXT("\"otherOpacity\":true"),TEXT("\"otherOpacity\":1e300")};
    for(const TCHAR* Fields:InvalidFields)
    {
        TestTrue(TEXT("Invalid appearance fixture is written"),FFileHelper::SaveStringToFile(WithOptions(Fields),*Path));
        TestFalse(FString::Printf(TEXT("Reject malformed option %s"),Fields),Read.Load(Path,&Why));
        TestTrue(TEXT("Rejected appearance data preserves the live course and record"),Read.Find(C.Id)
            && !Read.Find(C.Id)->bShowMarkers && Read.Find(C.Id)->bShowCylinderFill && Read.Find(C.Id)->CylinderColour==0
            && Read.Find(C.Id)->BestSeconds==42.5 && Read.Find(C.Id)->ActiveOpacity==.14 && Read.Find(C.Id)->OtherOpacity==.07);
    }
    TestTrue(TEXT("A file with zero opacity is written"),FFileHelper::SaveStringToFile(WithOptions(TEXT("\"activeOpacity\":0,\"otherOpacity\":0")),*Path));
    TestTrue(TEXT("Zero opacities are read even when the colour key is absent"),Read.Load(Path,&Why) && Read.Find(C.Id)
        && Read.Find(C.Id)->ActiveOpacity==0. && Read.Find(C.Id)->OtherOpacity==0. && Read.Find(C.Id)->CylinderColour==0);
    TestTrue(TEXT("Zero opacity saves without resetting the course record"),Read.Save(Path,&Why));
    FChallengeLibrary ZeroReload;
    TestTrue(TEXT("Zero opacity and the record survive another load"),ZeroReload.Load(Path,&Why) && ZeroReload.Find(C.Id)
        && ZeroReload.Find(C.Id)->ActiveOpacity==0. && ZeroReload.Find(C.Id)->OtherOpacity==0. && ZeroReload.Find(C.Id)->BestSeconds==42.5);
    IFileManager::Get().Delete(*Path,false,true);IFileManager::Get().DeleteDirectory(*Folder,false,false);
    return !HasAnyErrors();
}
#endif
