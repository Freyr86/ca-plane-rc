#include "SlopeFlightPawn.h"
#include "POISites.h"
#include "SlopeWorld.h"

void ASlopeFlightPawn::ExplorePOI(bool Farm)
{
    if(!bMenuOpen || !bModelReady || !bAppearanceReady) return;
    ExploreScene();
    if(bMenuOpen || !bNoclip) return;
    FVector Target;
    if(Farm)
    {
        NoclipPosition=POISites::FarmPoint({-11800.,-2300.,1500.});
        Target=POISites::FarmPoint({-14500.,-1000.,450.});
    }
    else
    {
        NoclipPosition=POISites::WindFarmAccess()+FVector(-6500.,-10000.,3800.);
        Target=POISites::TurbineCentre(0)+FVector(0,0,4800.);
    }
    NoclipPosition.Z=FMath::Max(NoclipPosition.Z,double(ASlopeWorld::TerrainHeightCm(NoclipPosition.X,NoclipPosition.Y))+250.);
    NoclipRotation=(Target-NoclipPosition).Rotation();
}

#if !UE_BUILD_SHIPPING
#include "FarmPOI.h"
#include "WindFarmPOI.h"
#include "FlightMenu.h"
#include "FlightMap.h"
#include "ValleyAir.h"
#include "ValleyLocalFlow.h"
#include "SceneContact.h"
#include "Components/PrimitiveComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "HAL/FileManager.h"
#include "UnrealClient.h"
#include "ProceduralMeshComponent.h"
#include "Widgets/Input/SButton.h"

namespace
{
    TSharedPtr<SWidget> POIWidget(const TSharedRef<SWidget>& Widget,FName Tag)
    {
        if(Widget->GetTag()==Tag) return Widget;
        FChildren* Children=Widget->GetChildren();
        for(int32 I=0;Children && I<Children->Num();++I)
            if(auto Found=POIWidget(Children->GetChildAt(I),Tag)) return Found;
        return nullptr;
    }
}
#endif

void ASlopeFlightPawn::TestPOIs(float Elapsed)
{
#if !UE_BUILD_SHIPPING
    static float NextAt=5.f;
    static const bool FarmOnly=FParse::Param(FCommandLine::Get(),TEXT("POIFarmOnly"));
    static const bool WheatOnly=FParse::Param(FCommandLine::Get(),TEXT("POIWheatProof"));
    static bool Good=true;
    static TArray<FQuat> InitialRotors;
    static TArray<FQuat> MenuRotors;
    static double MenuWeatherTime=0.,MenuPumpAngle=0.;
    static ValleyAir::FWeatherSettings SavedWeather;
    if(Elapsed>240.f)
    {
        UE_LOG(LogTemp,Error,TEXT("POI_PROOF timeout stage=%d"),MenuProofStep);
        FPlatformMisc::RequestExitWithStatus(false,3);return;
    }
    if(!bAppearanceReady || !bModelReady || Elapsed<NextAt || FScreenshotRequest::IsScreenshotRequested()) return;
    AFarmPOI* Farm=nullptr;AWindFarmPOI* WindFarm=nullptr;
    for(TActorIterator<AFarmPOI> It(GetWorld());It;++It) Farm=*It;
    for(TActorIterator<AWindFarmPOI> It(GetWorld());It;++It) WindFarm=*It;
    if(!Farm || !WindFarm) {UE_LOG(LogTemp,Error,TEXT("POI_PROOF missing actor"));FPlatformMisc::RequestExitWithStatus(false,2);return;}
    auto View=[this](FVector Eye,FVector Target)
    {
        if(Menu.IsValid()) Fly();
        bMenuOpen=false;bNoclip=true;bHeldForLaunch=true;bInBackpack=true;bShowWindTrails=false;
        PlaneVisual->SetHiddenInGame(true,true);
        Eye.Z=FMath::Max(Eye.Z,double(ASlopeWorld::TerrainHeightCm(Eye.X,Eye.Y))+(WheatOnly?170.:250.));
        NoclipPosition=Eye;NoclipRotation=(Target-Eye).Rotation();
        if(auto* PC=Cast<APlayerController>(GetController())) if(auto* HUD=PC->GetHUD()) HUD->bShowHUD=false;
    };
    auto Capture=[](const TCHAR* Name,bool UI=false)
    {
        const FString Directory=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("../../docs/design/poi"));
        IFileManager::Get().MakeDirectory(*Directory,true);
        FScreenshotRequest::RequestScreenshot(Directory/Name,UI,false,false);
    };
    auto Click=[this](FName Tag)
    {
        const TSharedPtr<SFlightMenu> ActiveMenu=Menu;
        const auto Button=ActiveMenu.IsValid()?POIWidget(ActiveMenu.ToSharedRef(),Tag):nullptr;
        if(!Button || !Button->IsEnabled() || Button->GetType()!=TEXT("SButton")) return false;
        StaticCastSharedPtr<SButton>(Button)->SimulateClick();return true;
    };
    switch(MenuProofStep)
    {
    case 0:
    {
        SavedWeather=ValleyAir::Settings();
        auto W=SavedWeather;W.WindSpeedMps=5.;W.WindFromDegrees=235.;W.SolarMinutes=840;W.Sky=0;W.CloudCoverage=0.;
        ValleyAir::SetSettings(W);
        const auto Barn=Farm->GetComponentsByTag(UPrimitiveComponent::StaticClass(),TEXT("FarmBarn"));
        const auto Pump=Farm->GetComponentsByTag(USceneComponent::StaticClass(),TEXT("FarmPumpRotor"));
        const auto Crop=Farm->GetComponentsByTag(UPrimitiveComponent::StaticClass(),TEXT("FarmWheat"));
        const auto Towers=WindFarm->GetComponentsByTag(USceneComponent::StaticClass(),TEXT("WindTurbineTower"));
        const auto Rotors=WindFarm->GetComponentsByTag(USceneComponent::StaticClass(),TEXT("WindTurbineRotor"));
        const auto Nacelles=WindFarm->GetComponentsByTag(USceneComponent::StaticClass(),TEXT("WindTurbineNacelle"));
        const auto Beacons=WindFarm->GetComponentsByTag(USceneComponent::StaticClass(),TEXT("WindTurbineBeacon"));
        Good=Barn.Num()>0 && Crop.Num()>0 && Pump.Num()==1 && Towers.Num()==3 && Rotors.Num()==3 && Nacelles.Num()==3 && Beacons.Num()==3;
        for(auto* Component:Rotors) InitialRotors.Add(CastChecked<USceneComponent>(Component)->GetRelativeRotation().Quaternion());
        InitialRotors.Add(Pump.Num()?CastChecked<USceneComponent>(Pump[0])->GetRelativeRotation().Quaternion():FQuat::Identity);
        int32 SolidRotors=0,ClearRotorGaps=0,AircraftRotorHits=0;
        for(auto* C:Rotors) if(auto* Rotor=Cast<UProceduralMeshComponent>(C))
        {
            const FTransform Transform=Rotor->GetComponentTransform();
            const auto* Section=Rotor->GetProcMeshSection(0);
            bool HitBlade=false;
            if(Section) for(int32 I=0;I+2<Section->ProcIndexBuffer.Num() && !HitBlade;I+=3)
            {
                const FVector A=Section->ProcVertexBuffer[Section->ProcIndexBuffer[I]].Position;
                const FVector B=Section->ProcVertexBuffer[Section->ProcIndexBuffer[I+1]].Position;
                const FVector D=Section->ProcVertexBuffer[Section->ProcIndexBuffer[I+2]].Position;
                const FVector Centre=(A+B+D)/3.;
                if(Centre.Size()<1100. || Centre.Size()>2200.) continue;
                const FVector Normal=FVector::CrossProduct(B-A,D-A).GetSafeNormal();
                FHitResult Hit;
                HitBlade=Rotor->LineTraceComponent(Hit,Transform.TransformPosition(Centre+Normal*100.),
                    Transform.TransformPosition(Centre-Normal*100.),FCollisionQueryParams(SCENE_QUERY_STAT(POIRotor),true));
                if(HitBlade)
                {
                    FTransform Rest;FName Kind;
                    const FTransform From(FQuat::Identity,Transform.TransformPosition(Centre+Normal*250.));
                    const FTransform To(FQuat::Identity,Transform.TransformPosition(Centre-Normal*250.));
                    AircraftRotorHits+=SceneContact::SweepTopy(GetWorld(),this,From,To,Rest,Kind)
                        && Kind==TEXT("wind_turbine");
                }
            }
            SolidRotors+=HitBlade;
            FHitResult Gap;
            ClearRotorGaps+=!Rotor->LineTraceComponent(Gap,Transform.TransformPosition({-500.,1299.,750.}),
                Transform.TransformPosition({500.,1299.,750.}),FCollisionQueryParams(SCENE_QUERY_STAT(POIRotorGap),true));
        }
        Good=Good && SolidRotors==3 && ClearRotorGaps==3 && AircraftRotorHits==3;
        UE_LOG(LogTemp,Display,TEXT("POI_PROOF rotor_collisions=%d clear_blade_gaps=%d aircraft_rotor_hits=%d"),SolidRotors,ClearRotorGaps,AircraftRotorHits);
        bool BarnHit=false;
        const FVector Centre=POISites::FarmPoint({-14500.,-1000.,350.});
        const FVector Across=FRotator(0,POISites::FarmYaw(),0).RotateVector(FVector(3000,0,0));
        for(auto* C:Barn)
        {
            FHitResult Hit;
            BarnHit|=CastChecked<UPrimitiveComponent>(C)->LineTraceComponent(Hit,Centre-Across,Centre+Across,FCollisionQueryParams(SCENE_QUERY_STAT(POIBarn),true));
        }
        bool BarnAir=false;
        for(const auto& O:ValleyAir::GetFlowObstacles())
            if(FVector2D::Distance(FVector2D(O.CentreNED),FVector2D(Centre)*.01)<20.) BarnAir=true;
        int32 TreesInCrop=0;
        for(TActorIterator<ASlopeWorld> It(GetWorld());It;++It)
            for(auto* C:It->GetComponentsByTag(UInstancedStaticMeshComponent::StaticClass(),TEXT("tree")))
            {
                auto* Instances=CastChecked<UInstancedStaticMeshComponent>(C);
                for(int32 I=0;I<Instances->GetInstanceCount();++I)
                {
                    FTransform T;Instances->GetInstanceTransform(I,T,true);
                    if(POISites::Crop(T.GetLocation().X,T.GetLocation().Y)) ++TreesInCrop;
                }
            }
        Good=Good && BarnHit && BarnAir && TreesInCrop==0;
        UE_LOG(LogTemp,Display,TEXT("POI_PROOF scene barn=%d crop=%d pump=%d turbines=%d rotors=%d nacelles=%d beacons=%d barn_collision=%d barn_air=%d trees_in_crop=%d success=%d"),
            Barn.Num(),Crop.Num(),Pump.Num(),Towers.Num(),Rotors.Num(),Nacelles.Num(),Beacons.Num(),BarnHit,BarnAir,TreesInCrop,Good);
        View(POISites::FarmPoint({-11800.,-2300.,1500.}),POISites::FarmPoint({-14500.,-1000.,450.}));
        break;
    }
    case 1:
    {
        int32 Moving=0;
        const auto Rotors=WindFarm->GetComponentsByTag(USceneComponent::StaticClass(),TEXT("WindTurbineRotor"));
        for(int32 I=0;I<Rotors.Num() && I<InitialRotors.Num();++I)
            Moving+=CastChecked<USceneComponent>(Rotors[I])->GetRelativeRotation().Quaternion().AngularDistance(InitialRotors[I])>.02;
        const auto Pump=Farm->GetComponentsByTag(USceneComponent::StaticClass(),TEXT("FarmPumpRotor"));
        const bool PumpMoved=Pump.Num()==1 && InitialRotors.Num()==4
            && CastChecked<USceneComponent>(Pump[0])->GetRelativeRotation().Quaternion().AngularDistance(InitialRotors[3])>.02;
        Good=Good && Moving==3 && PumpMoved;
        UE_LOG(LogTemp,Display,TEXT("POI_PROOF animation turbine_rotors_moving=%d pump_moving=%d"),Moving,PumpMoved);
        Capture(TEXT("farm-barn.png"));break;
    }
    case 2: View(POISites::FarmPoint({-22000.,-24000.,17000.}),POISites::FarmPoint({-3000.,0.,0.}));break;
    case 3: Capture(TEXT("farm-wheat.png"));break;
    case 4:
    {
        const FVector Centre(POISites::WindFarmCentre(),POISites::TurbineCentre(1).Z);
        View(Centre+FVector(65000.,-85000.,45000.),Centre+FVector(0,0,4000.));break;
    }
    case 5: Capture(TEXT("wind-farm.png"));break;
    case 6:
    {
        const FVector Base=POISites::TurbineCentre(0);
        View(Base+FVector(-14000.,-18000.,5000.),Base+FVector(0,0,5200.));break;
    }
    case 7: Capture(TEXT("wind-turbine.png"));break;
    case 8:
    {
        auto W=ValleyAir::Settings();W.SolarMinutes=1200;ValleyAir::SetSettings(W);
        const FVector Centre(POISites::WindFarmCentre(),POISites::TurbineCentre(1).Z);
        View(Centre+FVector(-65000.,-85000.,25000.),Centre+FVector(0,0,6000.));break;
    }
    case 9:
        if(!WindFarm->BeaconCaptureReady()) {NextAt=Elapsed+.05f;return;}
        UE_LOG(LogTemp,Display,TEXT("POI_PROOF night_beacons_level=%.3f"),WindFarm->BeaconIntensity());
        Capture(TEXT("wind-farm-night.png"));break;
    case 10:
        ValleyAir::SetSettings(SavedWeather);
        OpenMenu();
        if(Menu.IsValid())
        {
            Menu->OpenMapFromFlight();
            if(Menu->CurrentMap()) Menu->CurrentMap()->FocusOn(POISites::WindFarmCentre()*.01,1150.);
            Good=Click(TEXT("MapSites")) && Good;
        }
        else Good=false;
        MenuWeatherTime=WeatherSeconds;MenuPumpAngle=Farm->PumpAngleDegrees();
        MenuRotors.Reset();
        for(auto* C:WindFarm->GetComponentsByTag(USceneComponent::StaticClass(),TEXT("WindTurbineRotor")))
            MenuRotors.Add(CastChecked<USceneComponent>(C)->GetRelativeRotation().Quaternion());
        break;
    case 11:
    {
        const auto Rotors=WindFarm->GetComponentsByTag(USceneComponent::StaticClass(),TEXT("WindTurbineRotor"));
        bool RotorsPaused=Rotors.Num()==3 && MenuRotors.Num()==3;
        for(int32 I=0;I<Rotors.Num() && I<MenuRotors.Num();++I)
            RotorsPaused=RotorsPaused && CastChecked<USceneComponent>(Rotors[I])->GetRelativeRotation().Quaternion().Equals(MenuRotors[I],1.e-8);
        Good=Good && FMath::IsNearlyEqual(MenuWeatherTime,WeatherSeconds,1.e-8)
            && FMath::IsNearlyEqual(MenuPumpAngle,Farm->PumpAngleDegrees(),1.e-8) && RotorsPaused;
        UE_LOG(LogTemp,Display,TEXT("POI_PROOF menu_weather_paused=%d pump_paused=%d turbines_paused=%d"),
            FMath::IsNearlyEqual(MenuWeatherTime,WeatherSeconds,1.e-8),FMath::IsNearlyEqual(MenuPumpAngle,Farm->PumpAngleDegrees(),1.e-8),RotorsPaused);
        Capture(TEXT("poi-map.png"),true);break;
    }
    case 12:
        Good=Click(TEXT("MapFarmVisit")) && Good;
        Good=!bMenuOpen && bNoclip && Good;
        UE_LOG(LogTemp,Display,TEXT("POI_PROOF farm_menu_visit=%d"),!bMenuOpen && bNoclip);
        break;
    case 13:
        OpenMenu();
        if(Menu.IsValid()) {Menu->OpenMapFromFlight();Good=Click(TEXT("MapSites")) && Good;}
        else Good=false;
        break;
    case 14:
        Good=Click(TEXT("MapWindFarmVisit")) && Good;
        Good=!bMenuOpen && bNoclip && Good;
        UE_LOG(LogTemp,Display,TEXT("POI_PROOF windfarm_menu_visit=%d"),!bMenuOpen && bNoclip);
        break;
    case 15:
        ValleyAir::SetSettings(SavedWeather);
        View(POISites::FarmPoint({-11800.,3000.,1300.}),POISites::FarmPoint({-13200.,1500.,700.}));
        break;
    case 16: Capture(TEXT("farm-windpump.png"));break;
    case 20:
        View(POISites::FarmPoint({-10000.,-6500.,175.}),POISites::FarmPoint({-8300.,-4200.,115.}));break;
    case 21: Capture(TEXT("wheat-ground.png"));break;
    case 22:
        View(POISites::FarmPoint({-7000.,-6000.,1900.}),POISites::FarmPoint({-4500.,-3500.,80.}));break;
    case 23: Capture(TEXT("wheat-near.png"));break;
    case 24:
        View(POISites::FarmPoint({-13000.,-13500.,6000.}),POISites::FarmPoint({-1500.,0.,80.}));break;
    case 25: Capture(TEXT("wheat-approach.png"));break;
    case 26:
        View(POISites::FarmPoint({-22000.,-24000.,17000.}),POISites::FarmPoint({-3000.,0.,0.}));break;
    case 27: Capture(TEXT("farm-wheat.png"));break;
    default:
        ValleyAir::SetSettings(SavedWeather);
        UE_LOG(LogTemp,Display,TEXT("POI_PROOF %s scope=%s"),Good?TEXT("PASS"):TEXT("FAIL"),WheatOnly?TEXT("wheat"):FarmOnly?TEXT("farm"):TEXT("full"));
        FPlatformMisc::RequestExitWithStatus(false,Good?0:2);return;
    }
    MenuProofStep=WheatOnly && MenuProofStep==1?20:FarmOnly && MenuProofStep==3?15:MenuProofStep+1;
    NextAt=Elapsed+6.f;
#endif
}
