#include "GondolaRoute.h"
#include "GondolaLaunch.h"
#include "ValleyLandscape.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGondolaRouteTest,"SimPlaneur.World.GondolaRoute",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FGondolaRouteTest::RunTest(const FString&)
{
    using namespace Gondola;
    TestTrue(TEXT("Departure keeps the requested world coordinates"),Departure.Equals({21200.,-279700.},.01));
    TestTrue(TEXT("Arrival keeps the requested world coordinates"),Arrival.Equals({19000.,-323800.},.01));
    TestTrue(TEXT("Both station entries face the line"),Station(0).Forward.Equals(Gondola::Forward,.0001) && Station(1).Forward.Equals(-Gondola::Forward,.0001));
    TestTrue(TEXT("Route length is about 442 metres"),FMath::IsNearlyEqual((Arrival-Departure).Size()*.01,441.5484,.01));
    TestTrue(TEXT("The line climbs the actual hillside"),Station(1).FloorZ-Station(0).FloorZ>20000.
        && Station(1).FloorZ-Station(0).FloorZ<25000.);

    const auto& R=Route();
    if(!TestEqual(TEXT("Two terminals, two exit guides and six pylons"),R.Num(),10)) return false;
    int32 Pylons=0;
    bool SupportsValid=true,StationGuidesValid=true;
    for(int32 I=0;I<R.Num();++I)
    {
        SupportsValid &= !R[I].Ground.ContainsNaN() && !R[I].Cable.ContainsNaN();
        SupportsValid &= FVector2D(R[I].Cable).Equals(FMath::Lerp(Departure,Arrival,R[I].T),.05);
        SupportsValid &= FMath::IsNearlyEqual(R[I].Ground.Z,double(SurfaceHeight(R[I].Ground.X,R[I].Ground.Y)),.1);
        if(I>0) SupportsValid &= R[I].T>R[I-1].T;
        if(!R[I].IsStation)
        {
            ++Pylons;
            SupportsValid &= R[I].Cable.Z-R[I].Ground.Z>=1100. && R[I].Cable.Z-R[I].Ground.Z<=2200.;
        }
    }
    TestEqual(TEXT("Six actual intermediate pylons"),Pylons,6);
    TestTrue(TEXT("Support heights and locations follow the rendered terrain"),SupportsValid);
    for(int32 I=0;I<2;++I)
    {
        const int32 End=I==0?0:R.Num()-1,Guide=I==0?1:R.Num()-2,Span=I==0?0:R.Num()-2;
        const auto& S=Station(I);
        StationGuidesValid &= R[End].IsStation && R[Guide].IsStation;
        StationGuidesValid &= R[End].Cable.Equals(FVector(S.Centre,S.CableZ),.05);
        StationGuidesValid &= R[Guide].Cable.Equals(S.Point(900.,0.,500.),.05);
        for(int32 Side:{-1,1})
        {
            const FVector UnderRoof=CablePoint(Span,.5,Side);
            StationGuidesValid &= UnderRoof.Z>=S.FloorZ+497. && UnderRoof.Z<=S.FloorZ+501.;
        }
    }
    TestTrue(TEXT("Horizontal exit guides keep both strands below the station canopies"),StationGuidesValid);

    bool CablesValid=true,EnvelopeClear=true;
    double LowestFloorClearance=UE_BIG_NUMBER,LowestOpenLineClearance=UE_BIG_NUMBER;
    for(int32 Span=0;Span<R.Num()-1;++Span)
        for(int32 Side:{-1,1})
        {
            if(Span>0) CablesValid &= CablePoint(Span,0.,Side).Equals(CablePoint(Span-1,1.,Side),.01);
            const FVector Mid=CablePoint(Span,.5,Side);
            CablesValid &= Mid.Z<(R[Span].Cable.Z+R[Span+1].Cable.Z)*.5;
            const FVector Other=CablePoint(Span,.5,-Side);
            CablesValid &= FMath::IsNearlyEqual(FVector::Dist(Mid,Other),2.*TrackOffset,.05);
            CablesValid &= FMath::IsNearlyEqual(CableTangent(Span,.5,Side).Size(),1.,.0001);
            for(int32 J=0;J<=256;++J)
            {
                const FVector P=CablePoint(Span,J/256.,Side);
                CablesValid &= !P.ContainsNaN();
                // Independent denser sample, on the actual body corners rather
                // than the wider 140 cm engineering envelope used by Route().
                for(double Along:{-125.,125.})
                    for(double Across:{-110.,110.})
                    {
                        const FVector2D Sample=FVector2D(P)+Gondola::Forward*Along+Right*Across;
                        const double Clearance=P.Z-CabinDrop-SurfaceHeight(Sample.X,Sample.Y);
                        const double Required=RequiredCabinClearance(Sample.X,Sample.Y);
                        EnvelopeClear &= Clearance>=Required-1.;
                        LowestFloorClearance=FMath::Min(LowestFloorClearance,Clearance);
                        if(Required>=LineCabinClearance-.01) LowestOpenLineClearance=FMath::Min(LowestOpenLineClearance,Clearance);
                    }
            }
        }
    TestTrue(TEXT("Two continuous separated strands sag and remain finite"),CablesValid);
    TestTrue(TEXT("Complete cabin body clears terrain on both strands"),EnvelopeClear);
    TestTrue(TEXT("Open line retains at least 3.5 metres under a cabin"),LowestOpenLineClearance>=LineCabinClearance-1.);
    TestTrue(TEXT("Display cabin is attached to its intended strand"),CabinAttachment().Equals(CablePoint(CabinSpan,CabinT,1),.01));
    AddInfo(FString::Printf(TEXT("Gondola %.1f m run, %.1f m climb, minimum cabin clearance %.2f m (open line %.2f m)"),
        (Arrival-Departure).Size()*.01,(Station(1).FloorZ-Station(0).FloorZ)*.01,LowestFloorClearance*.01,LowestOpenLineClearance*.01));
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGondolaGradingTest,"SimPlaneur.World.GondolaGrading",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FGondolaGradingTest::RunTest(const FString&)
{
    using namespace Gondola;
    bool PadsFlat=true,ExteriorPreserved=true,BoundaryJoined=true,MaskCorrect=true;
    for(int32 I=0;I<2;++I)
    {
        const auto& S=Station(I);
        for(double Along:{-1000.,0.,1000.})
            for(double Across:{-800.,0.,800.})
            {
                const FVector P=S.Point(Along,Across);
                PadsFlat &= FMath::IsNearlyEqual(double(SurfaceHeight(P.X,P.Y)),S.FloorZ-15.,.1);
                MaskCorrect &= Footprint(P.X,P.Y) && Clearing(P.X,P.Y);
            }
        for(int32 J=0;J<32;++J)
        {
            const double A=J*UE_TWO_PI/32.;
            const FVector2D P=S.Centre+FVector2D(FMath::Cos(A),FMath::Sin(A))*6000.;
            const float Original=Valley::Height(P.X,P.Y);
            ExteriorPreserved &= Height(P.X,P.Y,Original)==Original;
        }
    }
    // Fine boundary vertices coincide with coarse 25 m edges, including at
    // locations that are not vertices of the surrounding mountain mesh.
    for(int32 Axis=0;Axis<2;++Axis)
        for(int32 Edge=0;Edge<2;++Edge)
        {
            const double Fixed=Axis==0?(Edge==0?PatchMin.X:PatchMax.X):(Edge==0?PatchMin.Y:PatchMax.Y);
            const double Min=Axis==0?PatchMin.Y:PatchMin.X,Max=Axis==0?PatchMax.Y:PatchMax.X;
            for(double V=Min;V<=Max;V+=125.)
            {
                const double Low=FMath::FloorToDouble(V/OuterTerrainStep)*OuterTerrainStep;
                const FVector2D P=Axis==0?FVector2D(Fixed,V):FVector2D(V,Fixed);
                const FVector2D A=Axis==0?FVector2D(Fixed,Low):FVector2D(Low,Fixed);
                const FVector2D B=Axis==0?FVector2D(Fixed,Low+OuterTerrainStep):FVector2D(Low+OuterTerrainStep,Fixed);
                const double Expected=FMath::Lerp(double(Valley::Height(A.X,A.Y)),double(Valley::Height(B.X,B.Y)),(V-Low)/OuterTerrainStep);
                BoundaryJoined &= FMath::IsNearlyEqual(double(VertexHeight(P.X,P.Y)),Expected,.1);
                BoundaryJoined &= FMath::IsNearlyEqual(double(SurfaceHeight(P.X,P.Y)),Expected,.1);
            }
        }
    for(const auto& Support:Route())
        if(!Support.IsStation) MaskCorrect &= Footprint(Support.Ground.X,Support.Ground.Y)
            && Clearing(Support.Ground.X,Support.Ground.Y);
    TestTrue(TEXT("Both station platforms stay 15 cm above level ground"),PadsFlat);
    TestTrue(TEXT("Station and pylon geometry exclude grass under their footprints"),MaskCorrect);
    TestTrue(TEXT("Earthworks leave the surrounding relief unchanged"),ExteriorPreserved);
    TestTrue(TEXT("Fine ground joins the outer terrain without vertical seams"),BoundaryJoined);
    TestEqual(TEXT("The grading wrapper preserves unrelated terrain inputs"),Height(0.,0.,123.4f),123.4f);
    TestFalse(TEXT("Unrelated locations are not cleared"),Clearing(0.,0.));
    return !HasAnyErrors();
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGondolaLaunchTest,"SimPlaneur.World.GondolaLaunch",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FGondolaLaunchTest::RunTest(const FString&)
{
    const FVector Pilot=GondolaLaunch::Ground(GondolaLaunch::Pilot.X,GondolaLaunch::Pilot.Y);
    const FVector2D Heading(FRotator(0,GondolaLaunch::Heading,0).Vector());
    TestTrue(TEXT("The launch bearing is a normalized downhill frame"),
        GondolaLaunch::Forward.Equals(Heading,.0001)
        && FMath::IsNearlyEqual(GondolaLaunch::Right.SizeSquared(),1.,.0001)
        && FMath::Abs(FVector2D::DotProduct(GondolaLaunch::Forward,GondolaLaunch::Right))<.0001);
    TestTrue(TEXT("The departure is beside the upper station"),
        FVector2D::Distance(GondolaLaunch::Pilot,Gondola::Arrival)<6000.
        && Gondola::InPatch(Pilot.X,Pilot.Y));

    const FVector2D Far=GondolaLaunch::Point(2000.,0.);
    const double Fall=Pilot.Z-GondolaLaunch::Ground(Far.X,Far.Y).Z;
    TestTrue(TEXT("The launch opens onto descending terrain"),Fall>50.);
    bool LaneClear=true,StationClear=true,CableClear=true,Managed=true;
    double LeastGroundClearance=UE_BIG_NUMBER,LeastRopeSeparation=UE_BIG_NUMBER;
    // A 9 m aircraft held 45 cm to the pilot's right fits inside these sampled
    // limits. This independent check follows a level initial departure, rather
    // than deriving a flight path from the grading implementation.
    for(int32 I=0;I<=60;++I)
        for(double Side:{-500.,-250.,0.,250.,500.})
        {
            const FVector2D P=GondolaLaunch::Point(45.+I*50.,Side);
            const double Clearance=Pilot.Z+145.-GondolaLaunch::Ground(P.X,P.Y).Z;
            LeastGroundClearance=FMath::Min(LeastGroundClearance,Clearance);
            LaneClear &= Clearance>25.;
            const double Offset=FMath::Abs(FVector2D::DotProduct(P-Gondola::Arrival,Gondola::Right));
            const double RopeSeparation=Offset-Gondola::TrackOffset;
            LeastRopeSeparation=FMath::Min(LeastRopeSeparation,RopeSeparation);
            CableClear &= RopeSeparation>200.;
            for(int32 Station=0;Station<2;++Station)
            {
                const FVector2D Local=Gondola::Local(Station,P.X,P.Y);
                StationClear &= FMath::Abs(Local.X)>1200. || FMath::Abs(Local.Y)>1000.;
            }
            Managed &= GondolaLaunch::Clearing(P.X,P.Y);
        }
    TestTrue(TEXT("A 9 m glider has ground clearance along the initial departure"),LaneClear);
    TestTrue(TEXT("The initial departure stays clear of the two station footprints"),StationClear);
    TestTrue(TEXT("The departure lane remains beside the cable route"),CableClear);
    TestTrue(TEXT("Trees are excluded from the wide launch lane"),Managed);
    const FVector2D SockLocal=GondolaLaunch::Sock-GondolaLaunch::Pilot;
    TestTrue(TEXT("The windsock mast is outside the nine metre wingspan"),
        FMath::Abs(FVector2D::DotProduct(SockLocal,GondolaLaunch::Right))>550.);
    TestTrue(TEXT("The pilot stands on the rendered terrain"),
        FMath::IsNearlyEqual(Pilot.Z,double(Gondola::SurfaceHeight(Pilot.X,Pilot.Y)),.1));
    TestEqual(TEXT("The flight area does not grade unrelated terrain"),GondolaLaunch::Height(0,0,123.4f),123.4f);
    AddInfo(FString::Printf(TEXT("Summit launch %.2f, %.2f m: fall at 20 m %.2f m, initial 9 m lane clearance %.2f m, cable lateral margin %.2f m"),
        Pilot.X*.01,Pilot.Y*.01,Fall*.01,LeastGroundClearance*.01,LeastRopeSeparation*.01));
    return !HasAnyErrors();
}
#endif
