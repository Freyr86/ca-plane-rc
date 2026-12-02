#include "SlopeFlightPawn.h"
#if !UE_BUILD_SHIPPING
#include "SlopeWorld.h"
#include "GondolaRoute.h"
#include "GondolaLaunch.h"
#include "SceneContact.h"
#include "FlightMenu.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "Widgets/Input/SButton.h"

namespace
{
    TSharedPtr<SWidget> GondolaProofWidget(const TSharedRef<SWidget>& Widget,FName Tag)
    {
        if(Widget->GetTag()==Tag) return Widget;
        FChildren* Children=Widget->GetChildren();
        for(int32 I=0;Children && I<Children->Num();++I)
            if(auto Found=GondolaProofWidget(Children->GetChildAt(I),Tag)) return Found;
        return nullptr;
    }
}
#endif

void ASlopeFlightPawn::TestGondola(float Elapsed)
{
#if !UE_BUILD_SHIPPING
    static float NextAt=5.f;
    static int32 SavedSite=INDEX_NONE;
    if(Elapsed>200.f)
    {
        UE_LOG(LogTemp,Error,TEXT("GONDOLA_PROOF timeout step=%d"),MenuProofStep);
        FPlatformMisc::RequestExitWithStatus(false,3); return;
    }
    // Give streaming, vegetation and temporal rendering six real seconds after
    // each camera cut, even when the initial appearance load takes longer.
    if(!bAppearanceReady || !bModelReady || Elapsed<NextAt || FScreenshotRequest::IsScreenshotRequested()) return;
    bool OK=true;
    auto View=[this](FVector Eye,const FVector& Target)
    {
        if(Menu.IsValid()) Fly();
        bMenuOpen=false; bNoclip=true; bHeldForLaunch=true; bInBackpack=true;
        bShowWindTrails=false;
        PlaneVisual->SetHiddenInGame(true,true);
        Eye.Z=FMath::Max(Eye.Z,double(Gondola::SurfaceHeight(Eye.X,Eye.Y))+250.);
        NoclipPosition=Eye; NoclipRotation=(Target-Eye).Rotation();
        if(auto* PC=Cast<APlayerController>(GetController()))
            if(auto* HUD=PC->GetHUD()) HUD->bShowHUD=false;
    };
    auto StationView=[&](int32 Index)
    {
        const auto& S=Gondola::Station(Index);
        View(S.Point(2300.,-2200.,1300.),S.Point(0.,0.,250.));
    };
    auto Capture=[](const TCHAR* Name,bool IncludeUI=false)
    {
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Screenshots")/Name,IncludeUI,false,false);
    };
    auto Click=[this](FName Tag)
    {
        // Keep the menu alive while its action removes it from the viewport.
        const TSharedPtr<SFlightMenu> ActiveMenu=Menu;
        const auto Button=ActiveMenu.IsValid()?GondolaProofWidget(ActiveMenu.ToSharedRef(),Tag):nullptr;
        if(!Button || !Button->IsEnabled() || Button->GetType()!=TEXT("SButton")) return false;
        StaticCastSharedPtr<SButton>(Button)->SimulateClick();
        return true;
    };
    auto WorldSite=[this]() -> ASlopeWorld*
    {
        for(TActorIterator<ASlopeWorld> It(GetWorld());It;++It) return *It;
        return nullptr;
    };
    switch(MenuProofStep)
    {
    case 0:
    {
        StationView(0);
        ASlopeWorld* Site=WorldSite();
        UPrimitiveComponent* Terrain=nullptr;
        UPrimitiveComponent* Coarse=Site?Cast<UPrimitiveComponent>(Site->GetRootComponent()):nullptr;
        if(Site)
        {
            const auto Parts=Site->GetComponentsByTag(UPrimitiveComponent::StaticClass(),TEXT("GondolaTerrain"));
            if(!Parts.IsEmpty()) Terrain=Cast<UPrimitiveComponent>(Parts[0]);
        }
        OK=Terrain && Coarse;
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(GondolaGroundProof),true,this);
        double LargestError=0.; int32 Samples=0;
        auto Sample=[&](FVector2D P)
        {
            FHitResult Hit;
            const bool Found=Terrain && Terrain->LineTraceComponent(Hit,{P.X,P.Y,150000.},{P.X,P.Y,-100000.},Query);
            const double Error=Found?FMath::Abs(Hit.ImpactPoint.Z-Gondola::SurfaceHeight(P.X,P.Y)):1.e6;
            LargestError=FMath::Max(LargestError,Error);
            OK &= Found && Error<2.; ++Samples;
        };
        // Off-grid samples exercise the two terrain triangles and the graded
        // station approaches; component traces cannot accidentally hit a roof.
        for(int32 I=0;I<=24;++I)
            for(double Side:{-650.,57.,650.})
                Sample(FMath::Lerp(Gondola::Departure,Gondola::Arrival,I/24.)+Gondola::Right*Side);
        for(int32 Index=0;Index<2;++Index)
            for(double Ahead:{-1471.,-351.,789.,1553.})
                for(double Side:{-1097.,43.,1129.})
                    Sample(FVector2D(Gondola::Station(Index).Point(Ahead,Side)));
        UE_LOG(LogTemp,Display,TEXT("GONDOLA_PROOF terrain samples=%d max_error_cm=%.3f success=%d"),Samples,LargestError,OK);

        double LargestJoinError=0.; int32 JoinSamples=0;
        bool Joins=Terrain && Coarse;
        if(Terrain && Coarse)
        {
            for(int32 Edge=0;Edge<4;++Edge)
                for(double T:{.123,.267,.453,.657,.813,.937})
                {
                    const FVector2D Low=Gondola::PatchMin,High=Gondola::PatchMax;
                    const FVector2D P=Edge<2?FVector2D(Edge==0?Low.X:High.X,FMath::Lerp(Low.Y,High.Y,T))
                        :FVector2D(FMath::Lerp(Low.X,High.X,T),Edge==2?Low.Y:High.Y);
                    const FVector2D Inward=Edge<2?FVector2D(Edge==0?1.:-1.,0.) : FVector2D(0.,Edge==2?1.:-1.);
                    const FVector2D A=P+Inward*2.,B=P-Inward*2.;
                    FHitResult FineHit,CoarseHit;
                    const bool FineFound=Terrain->LineTraceComponent(FineHit,{A.X,A.Y,150000.},{A.X,A.Y,-100000.},Query);
                    const bool CoarseFound=Coarse->LineTraceComponent(CoarseHit,{B.X,B.Y,150000.},{B.X,B.Y,-100000.},Query);
                    auto EdgeHeight=[&](const FHitResult& Hit)
                    {
                        return Hit.ImpactPoint.Z-(Hit.ImpactNormal.X*(P.X-Hit.ImpactPoint.X)
                            +Hit.ImpactNormal.Y*(P.Y-Hit.ImpactPoint.Y))/Hit.ImpactNormal.Z;
                    };
                    const bool Valid=FineFound && CoarseFound && FineHit.ImpactNormal.Z>.01 && CoarseHit.ImpactNormal.Z>.01;
                    const double Error=Valid?FMath::Abs(EdgeHeight(FineHit)-EdgeHeight(CoarseHit)):1.e6;
                    LargestJoinError=FMath::Max(LargestJoinError,Error);
                    Joins &= Valid && Error<2.; ++JoinSamples;
                }
            // The old terrain must have a real hole, rather than overlapping
            // the detailed patch and giving walking two different surfaces.
            for(int32 Index=0;Index<2;++Index)
            {
                const FVector P=Gondola::Station(Index).Point(317.,-211.);
                FHitResult Hit;
                Joins &= !Coarse->LineTraceComponent(Hit,{P.X,P.Y,150000.},{P.X,P.Y,-100000.},Query);
            }
        }
        OK &= Joins;
        UE_LOG(LogTemp,Display,TEXT("GONDOLA_PROOF joins samples=%d max_error_cm=%.3f no_overlap_success=%d"),JoinSamples,LargestJoinError,Joins);

        bool Geometry=Site!=nullptr;
        if(Site)
            for(FName Tag:{FName(TEXT("GondolaStation")),FName(TEXT("GondolaPlatform")),FName(TEXT("GondolaPylon")),
                FName(TEXT("GondolaCable")),FName(TEXT("GondolaCabin"))})
            {
                const int32 Count=Site->GetComponentsByTag(UPrimitiveComponent::StaticClass(),Tag).Num();
                Geometry &= Count>0;
                UE_LOG(LogTemp,Display,TEXT("GONDOLA_PROOF geometry tag=%s components=%d"),*Tag.ToString(),Count);
            }
        OK &= Geometry;
        break;
    }
    case 1:
        Capture(TEXT("gondola-01-depart.png"));
        break;
    case 2:
    {
        ASlopeWorld* Site=WorldSite();
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(GondolaFurnitureProof),true,this);
        auto TaggedTrace=[&](FName Tag,const FVector& From,const FVector& To,FHitResult& Result)
        {
            if(!Site) return false;
            bool Found=false; double Nearest=BIG_NUMBER;
            for(auto* Item:Site->GetComponentsByTag(UPrimitiveComponent::StaticClass(),Tag))
            {
                FHitResult Hit;
                if(CastChecked<UPrimitiveComponent>(Item)->LineTraceComponent(Hit,From,To,Query) && Hit.Distance<Nearest)
                { Result=Hit; Nearest=Hit.Distance; Found=true; }
            }
            return Found;
        };
        for(int32 Index=0;Index<2;++Index)
        {
            const auto& S=Gondola::Station(Index);
            const FVector P=S.Point(650.,0.);
            FHitResult Platform,Ground;
            const bool Deck=TaggedTrace(TEXT("GondolaPlatform"),P+FVector(0,0,1000.),P-FVector(0,0,300.),Platform)
                && FMath::Abs(Platform.ImpactPoint.Z-S.FloorZ)<2.;
            double Travel=-1.,FloorError=1.e6;
            if(FindPilotGround(S.Point(1300.,0.),Ground))
            {
                // This exercises the actual pedestrian capsule and step logic
                // from the terrain through the entrance onto each quay.
                bMenuOpen=false; bNoclip=false; bHeldForLaunch=true; bInBackpack=true;
                PilotSite=Ground.ImpactPoint; PilotOffset=FVector2D::ZeroVector;
                const FVector Before=PilotPosition(),Direction(-S.Forward,0.);
                for(int32 I=0;I<100;++I) MovePilot(Direction,.02f,false);
                Travel=FVector::DotProduct(PilotPosition()-Before,Direction);
                FloorError=FMath::Abs(PilotPosition().Z-S.FloorZ);
            }
            const bool Walk=Travel>650. && FloorError<2.;
            OK &= Deck && Walk;
            UE_LOG(LogTemp,Display,TEXT("GONDOLA_PROOF station=%d deck=%d walk_cm=%.1f floor_error_cm=%.3f success=%d"),Index,Deck,Travel,FloorError,Deck && Walk);
        }
        const auto& Route=Gondola::Route();
        bool Pylons=Route.Num()>=2; int32 PylonCount=0;
        for(const auto& Support:Route)
        {
            if(Support.IsStation) continue;
            const FVector P=Support.Ground+FVector(0,0,200.);
            FHitResult Hit;
            Pylons &= TaggedTrace(TEXT("GondolaPylon"),P+FVector(Gondola::Right*500.,0.),P-FVector(Gondola::Right*500.,0.),Hit);
            ++PylonCount;
        }
        Pylons &= PylonCount==6;
        const FVector Cabin=Gondola::CabinAttachment()-FVector(0,0,300.);
        const FVector Across(Gondola::Right*650.,0.);
        FHitResult Hit;
        const bool CabinHit=TaggedTrace(TEXT("GondolaCabin"),Cabin+Across,Cabin-Across,Hit);
        FTransform Rest; FName Kind;
        const FRotator Bearing=FVector(Gondola::Forward,0.).Rotation();
        const bool AircraftHit=SceneContact::SweepTopy(GetWorld(),this,FTransform(Bearing,Cabin+Across),
            FTransform(Bearing,Cabin-Across),Rest,Kind) && Kind==TEXT("gondola");
        OK &= Pylons && CabinHit && AircraftHit;
        UE_LOG(LogTemp,Display,TEXT("GONDOLA_PROOF collision pylons=%d success=%d cabin=%d aircraft=%d kind=%s"),PylonCount,Pylons,CabinHit,AircraftHit,*Kind.ToString());
        StationView(1);
        break;
    }
    case 3:
        Capture(TEXT("gondola-02-arrivee.png"));
        break;
    case 4:
    {
        const auto& Route=Gondola::Route();
        bool Clearance=Route.Num()>=2; double Minimum=BIG_NUMBER,SmallestMargin=BIG_NUMBER;
        int32 Samples=0;
        // Check both strands with a complete upright cabin envelope. Clearance
        // is intentionally lower at the terminals for boarding from the quays.
        for(int32 Span=0;Span<Route.Num()-1;++Span)
            for(int32 I=0;I<=32;++I)
                for(int32 Side:{-1,1})
                {
                    const FVector P=Gondola::CablePoint(Span,I/32.,Side);
                    for(double Along:{-140.,0.,140.})
                        for(double Across:{-140.,0.,140.})
                        {
                            const FVector2D Ground=FVector2D(P)+Gondola::Forward*Along+Gondola::Right*Across;
                            const double Space=P.Z-Gondola::CabinDrop-Gondola::SurfaceHeight(Ground.X,Ground.Y);
                            const double Margin=Space-Gondola::RequiredCabinClearance(Ground.X,Ground.Y);
                            Minimum=FMath::Min(Minimum,Space); SmallestMargin=FMath::Min(SmallestMargin,Margin);
                            Clearance &= Margin>=-2.; ++Samples;
                        }
                }
        OK &= Clearance;
        UE_LOG(LogTemp,Display,TEXT("GONDOLA_PROOF cable_clearance samples=%d min_cm=%.2f min_margin_cm=%.2f success=%d"),Samples,Minimum,SmallestMargin,Clearance);
        if(Route.Num()>=2)
        {
            const FVector Mid=(Route[0].Cable+Route.Last().Cable)*.5;
            View(Mid+FVector(Gondola::Right*40000.+Gondola::Forward*4000.,22000.),Mid);
        }
        break;
    }
    case 5:
        Capture(TEXT("gondola-03-ligne.png"));
        break;
    case 6:
    {
        const FVector Cable=Gondola::CabinAttachment();
        View(Cable+FVector(Gondola::Right*650.-Gondola::Forward*500.,-190.),Cable-FVector(0,0,280.));
        break;
    }
    case 7:
        Capture(TEXT("gondola-04-cabine.png"));
        break;
    case 8:
    {
        const auto& S=Gondola::Station(0);
        NoclipPosition=S.Point(1300.,0.,-10000.);
        KeepNoclipAboveGround();
        FHitResult Hit;
        OK=FindPilotGround(NoclipPosition,Hit,true) && NoclipPosition.Z>=Hit.ImpactPoint.Z+84.;
        View(S.Point(1450.,0.,170.),S.Point(-400.,0.,210.));
        break;
    }
    case 9:
        Capture(TEXT("gondola-05-acces.png"));
        break;
    case 10:
    {
        SavedSite=SelectedSite;
        const FVector2D Mid=(Gondola::Departure+Gondola::Arrival)*.5;
        NoclipPosition=FVector(Mid,Gondola::SurfaceHeight(Mid.X,Mid.Y)+1500.);
        OpenMenu();
        OK=Menu.IsValid();
        if(Menu.IsValid()) Menu->OpenMapFromFlight();
        break;
    }
    case 11:
        Capture(TEXT("gondola-06-carte.png"),true);
        break;
    case 12:
    case 14:
    {
        const int32 Index=MenuProofStep==12?0:1;
        const bool Clicked=Click(Index==0?TEXT("MapGondolaDeparture"):TEXT("MapGondolaArrival"));
        const auto& S=Gondola::Station(Index);
        const FVector Expected=S.Point(2300.,-2200.,1300.);
        const FRotator Bearing=(S.Point(0.,0.,250.)-Expected).Rotation();
        const double PositionError=FVector::Distance(NoclipPosition,Expected);
        const bool Visited=Clicked && bNoclip && !bMenuOpen && !Menu.IsValid()
            && PositionError<2. && NoclipRotation.Equals(Bearing,.1f) && SelectedSite==SavedSite;
        OK &= Visited;
        UE_LOG(LogTemp,Display,TEXT("GONDOLA_PROOF map_visit station=%d clicked=%d position_error_cm=%.3f site_before=%d site_after=%d success=%d"),
            Index,Clicked,PositionError,SavedSite,SelectedSite,Visited);
        break;
    }
    case 13:
        OpenMenu();
        OK=Menu.IsValid();
        if(Menu.IsValid()) Menu->OpenMapFromFlight();
        break;
    case 15:
        OpenMenu();
        OK=Menu.IsValid();
        if(Menu.IsValid()) Menu->OpenMapFromFlight();
        break;
    case 16:
    {
        const bool Clicked=Click(TEXT("MapGondolaLaunch"));
        const FVector Ground=GondolaLaunch::Ground(GondolaLaunch::Pilot.X,GondolaLaunch::Pilot.Y);
        const bool Selected=Clicked && SelectedSite==5 && !bMenuOpen && !Menu.IsValid()
            && !bNoclip && IsHeldForLaunch() && IsWalking()
            && FVector::Dist2D(PilotPosition(),Ground)<1. && FMath::Abs(PilotPosition().Z-Ground.Z)<2.
            && FMath::Abs(FRotator::NormalizeAxis(LaunchHeading-GondolaLaunch::Heading))<.1;
        OK &= Selected;

        // Probe the real collision scene with a 9 m glider envelope, from the
        // normal hand position to thirty metres out over the slope. This also
        // catches furniture, trunks or a cable inside an otherwise clear map.
        const FVector Start=HandPose().GetLocation();
        const FVector End=Start+FVector(GondolaLaunch::Forward*3000.,0.);
        const FQuat Bearing=FRotator(0,GondolaLaunch::Heading,0).Quaternion();
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(GondolaLaunchProof),false,this);
        FHitResult Obstacle;
        const bool LaneClear=!GetWorld()->SweepSingleByChannel(Obstacle,Start,End,Bearing,SceneContact::Channel,
            FCollisionShape::MakeBox(FVector(180.,450.,20.)),Query);
        OK &= LaneClear;

        ASlopeWorld* Site=WorldSite();
        const FVector SockFoot=GondolaLaunch::Ground(GondolaLaunch::Sock.X,GondolaLaunch::Sock.Y);
        bool Mast=false,Sock=false,Anchored=false;
        if(Site)
        {
            double Highest=-BIG_NUMBER,Lowest=BIG_NUMBER;
            for(auto* Item:Site->GetComponentsByTag(UPrimitiveComponent::StaticClass(),TEXT("GondolaLaunchWindsockMast")))
            {
                auto* Part=CastChecked<UPrimitiveComponent>(Item);
                Lowest=FMath::Min(Lowest,Part->Bounds.GetBox().Min.Z);
                FHitResult Hit;
                if(Part->LineTraceComponent(Hit,SockFoot+FVector(0,0,5000.),SockFoot-FVector(0,0,40.),Query))
                    Highest=FMath::Max(Highest,Hit.ImpactPoint.Z-SockFoot.Z);
            }
            Mast=Highest>=350. && Highest<=410.;
            Anchored=FMath::Abs(Lowest-SockFoot.Z)<15.;
            const auto Socks=Site->GetComponentsByTag(UPrimitiveComponent::StaticClass(),TEXT("GondolaLaunchWindsock"));
            if(Socks.Num()==1)
            {
                const FVector Pivot=CastChecked<UPrimitiveComponent>(Socks[0])->GetComponentLocation();
                Sock=FVector::Dist2D(Pivot,SockFoot)<30. && FMath::Abs(Pivot.Z-SockFoot.Z-370.)<2.;
            }
        }
        OK &= Mast && Sock && Anchored;

        const FVector Before=PilotPosition();
        if(Selected)
            for(int32 I=0;I<33;++I) MovePilot(FVector(GondolaLaunch::Forward,0.),.01f,false);
        const double Travel=FVector::DotProduct(PilotPosition()-Before,FVector(GondolaLaunch::Forward,0.));
        OK &= Travel>90.;

        // Walk from inside the upper quay, through its real side opening and
        // along the graded access, rather than only checking a remote spawn.
        FHitResult AccessGround;
        bool AccessWalk=FindPilotGround(Gondola::Station(1).Point(650.,650.),AccessGround);
        double AccessError=BIG_NUMBER;
        if(AccessWalk)
        {
            PilotSite=AccessGround.ImpactPoint; PilotOffset=FVector2D::ZeroVector;
            for(const FVector2D Target:{GondolaLaunch::AccessStart,GondolaLaunch::AccessEnd,GondolaLaunch::Pilot})
            {
                for(int32 I=0;I<500;++I)
                {
                    const FVector2D Delta=Target-FVector2D(PilotPosition());
                    if(Delta.Size()<25.) break;
                    const FVector Previous=PilotPosition();
                    MovePilot(FVector(Delta.GetSafeNormal(),0.),.02f,false);
                    if(FVector::DistSquared(Previous,PilotPosition())<.01) break;
                }
                AccessError=FVector2D::Distance(Target,FVector2D(PilotPosition()));
                AccessWalk &= AccessError<25.;
                if(!AccessWalk) break;
            }
        }
        OK &= AccessWalk;
        // Restore the exact selected departure for its pilot-view capture.
        PilotSite=Ground; PilotOffset=FVector2D::ZeroVector;
        ResetFlight();
        if(auto* PC=Cast<APlayerController>(GetController()))
            if(auto* HUD=PC->GetHUD()) HUD->bShowHUD=true;
        UE_LOG(LogTemp,Display,TEXT("GONDOLA_PROOF launch_site selected=%d clear_9m=%d mast=%d sock=%d anchored=%d walk_cm=%.1f access=%d access_error_cm=%.1f obstruction=%s success=%d"),
            Selected,LaneClear,Mast,Sock,Anchored,Travel,AccessWalk,AccessError,*GetNameSafe(Obstacle.GetComponent()),OK);
        break;
    }
    case 17:
        Capture(TEXT("gondola-07-site-vol.png"),true);
        break;
    case 18:
        OpenMenu();
        OK=Menu.IsValid() && SelectedSite==5;
        break;
    case 19:
        Capture(TEXT("gondola-08-menu-site.png"),true);
        break;
    default:
        UE_LOG(LogTemp,Display,TEXT("GONDOLA_PROOF complete"));
        FPlatformMisc::RequestExitWithStatus(false,0); return;
    }
    UE_LOG(LogTemp,Display,TEXT("GONDOLA_PROOF step=%d success=%d eye=%s"),MenuProofStep,OK,*NoclipPosition.ToString());
    if(!OK) { FPlatformMisc::RequestExitWithStatus(false,3); return; }
    ++MenuProofStep;
    NextAt=Elapsed+6.f;
#endif
}
