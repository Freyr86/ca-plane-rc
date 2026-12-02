#include "POISites.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Airfield.h"
#include "CirqueSite.h"
#include "GondolaRoute.h"
#include "SlopeWorld.h"
#include "ValleyLandscape.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPOISitesLayoutTest,"SimPlaneur.World.POI.Layout",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPOISitesLayoutTest::RunTest(const FString&)
{
    const FVector2D Farm=POISites::FarmCentre(),Half=POISites::FarmHalfSize();
    double MaxFieldGrade=0.;
    for(int32 X=-2;X<=2;++X) for(int32 Y=-2;Y<=2;++Y)
    {
        const FVector P=POISites::FarmPoint({X*Half.X*.5,Y*Half.Y*.5,0.});
        TestTrue(TEXT("The entire cultivated footprint lies on dry land"),
            P.Z>Valley::WaterLevel+1500. && Valley::ShoreDistance(P.X,P.Y)>10000.);
        const double DX=ASlopeWorld::TerrainHeightCm(P.X+400.,P.Y)-ASlopeWorld::TerrainHeightCm(P.X-400.,P.Y);
        const double DY=ASlopeWorld::TerrainHeightCm(P.X,P.Y+400.)-ASlopeWorld::TerrainHeightCm(P.X,P.Y-400.);
        MaxFieldGrade=FMath::Max(MaxFieldGrade,FMath::Sqrt(DX*DX+DY*DY)/800.);
    }
    TestTrue(TEXT("The field uses gently rolling agricultural terrain"),MaxFieldGrade<.20);
    const FVector Barn=POISites::FarmPoint({-14500.,-1000.,0.});
    double Low=UE_BIG_NUMBER,High=-UE_BIG_NUMBER;
    for(double X:{-800.,0.,800.}) for(double Y:{-800.,0.,800.})
    {
        const double Z=ASlopeWorld::TerrainHeightCm(Barn.X+X,Barn.Y+Y);
        Low=FMath::Min(Low,Z);High=FMath::Max(High,Z);
    }
    TestTrue(TEXT("The barn has a buildable foundation without a large terrain cut"),High-Low<150.);
    TArray<FVector2D> NewSites={Farm};
    for(int32 I=0;I<POISites::TurbineCount;++I)
    {
        const FVector P=POISites::TurbineCentre(I);
        NewSites.Add(FVector2D(P));
        TestTrue(TEXT("Turbine foundations stand on dry terrain"),P.Z>Valley::WaterLevel+3000.);
        TestTrue(TEXT("Turbine feet belong to their small vegetation clearing"),POISites::Clearing(P.X,P.Y));
        TestFalse(TEXT("Turbines do not overlap the wheat field"),POISites::Crop(P.X,P.Y));
        if(I>0)
        {
            const double Distance=FVector::Dist2D(P,POISites::TurbineCentre(I-1));
            TestTrue(TEXT("Neighbouring turbines are 300 to 400 metres apart"),Distance>=30000. && Distance<=40000.);
        }
    }
    const FVector2D Existing[]={FVector2D(ASlopeWorld::PilotX,ASlopeWorld::PilotY),
        FVector2D(ASlopeWorld::ChaletX,ASlopeWorld::ChaletY),Airfield::Centre,CirqueSite::Pilot,
        Gondola::Departure,Gondola::Arrival,FVector2D(Valley::LakeX,Valley::LakeY)};
    for(const auto& P:NewSites) for(const auto& Q:Existing)
        TestTrue(TEXT("New POIs remain distinct from existing flying and visitor sites"),FVector2D::Distance(P,Q)>30000.);
    TestTrue(TEXT("Farm and wind farm form separate exploration destinations"),
        FVector2D::Distance(Farm,POISites::WindFarmCentre())>150000.);
    UE_LOG(LogTemp,Display,TEXT("POI_LAYOUT farm_max_grade=%.3f barn_relief_cm=%.1f destination_spacing_m=%.1f"),
        MaxFieldGrade,High-Low,FVector2D::Distance(Farm,POISites::WindFarmCentre())*.01);
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPOISitesClearingTest,"SimPlaneur.World.POI.Clearing",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FPOISitesClearingTest::RunTest(const FString&)
{
    for(const FVector Local:{FVector::ZeroVector,FVector(-14500.,-1000.,0.),FVector(-13200.,1500.,0.)})
    {
        const FVector P=POISites::FarmPoint(Local);
        TestTrue(TEXT("Crop, barn and pump footprints are cleared"),POISites::Clearing(P.X,P.Y));
    }
    const FVector Centre=POISites::FarmPoint(FVector::ZeroVector);
    const FVector Pump=POISites::FarmPoint({-13200.,1500.,0.});
    TestTrue(TEXT("The source field is classified as wheat"),POISites::Crop(Centre.X,Centre.Y));
    TestFalse(TEXT("The farmyard is not classified as wheat"),POISites::Crop(Pump.X,Pump.Y));
    for(const auto* Track:{&POISites::FarmTrack(),&POISites::WindFarmTrack()})
        for(int32 I=1;I<Track->Num();++I)
            for(int32 Step=0;Step<=10;++Step)
            {
                const FVector P=FMath::Lerp((*Track)[I-1],(*Track)[I],Step/10.);
                TestTrue(TEXT("Vegetation clearing follows every access-road segment"),POISites::Clearing(P.X,P.Y));
            }
    const auto& Track=POISites::WindFarmTrack();
    const FVector Mid=(Track[2]+Track[3])*.5;
    const FVector Direction=(Track[3]-Track[2]).GetSafeNormal2D();
    const FVector Untouched=Mid+FVector(-Direction.Y,Direction.X,0.)*1200.;
    TestFalse(TEXT("Land beside the service road keeps its normal vegetation"),POISites::Clearing(Untouched.X,Untouched.Y));
    for(bool Farm:{false,true})
    {
        const FVector P=POISites::WalkingPoint(Farm);
        TestTrue(TEXT("Walking arrivals use dry cleared access points"),POISites::Clearing(P.X,P.Y) && P.Z>Valley::WaterLevel+1000.);
        TestTrue(TEXT("Walking arrival height comes from terrain"),FMath::Abs(P.Z-ASlopeWorld::TerrainHeightCm(P.X,P.Y))<.01);
        const auto View=POISites::Overview(Farm);
        TestFalse(TEXT("Overview camera has a finite transform"),View.ContainsNaN());
        TestTrue(TEXT("Overview camera clears the terrain"),View.GetLocation().Z>ASlopeWorld::TerrainHeightCm(View.GetLocation().X,View.GetLocation().Y)+200.);
    }
    return !HasAnyErrors();
}
#endif
