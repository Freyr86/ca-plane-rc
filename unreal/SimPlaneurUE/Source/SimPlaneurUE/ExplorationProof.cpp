#include "SlopeFlightPawn.h"
#if !UE_BUILD_SHIPPING
#include "FlightMenu.h"
#include "FlightMap.h"
#include "FlightMapCapture.h"
#include "ChallengeCourseEditor.h"
#include "ValleyNature.h"
#include "ValleyLandscape.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "GondolaLaunch.h"
#include "Components/SceneComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/LineBatchComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/HUD.h"
#include "Misc/Paths.h"
#include "Misc/Parse.h"
#include "Misc/CommandLine.h"
#include "UnrealClient.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Input/SSpinBox.h"
#include "Widgets/Layout/SScrollBox.h"

namespace
{
    TSharedPtr<SWidget> ExplorationWidget(const TSharedRef<SWidget>& W,FName Tag)
    {
        if(W->GetTag()==Tag) return W;
        FChildren* Children=W->GetChildren();
        for(int I=0;Children && I<Children->Num();++I)
            if(auto Found=ExplorationWidget(Children->GetChildAt(I),Tag)) return Found;
        return nullptr;
    }
    TSharedPtr<SWidget> ExplorationWidgetType(const TSharedRef<SWidget>& W,FName Type)
    {
        if(W->GetType()==Type) return W;
        FChildren* Children=W->GetChildren();
        for(int I=0;Children && I<Children->Num();++I)
            if(auto Found=ExplorationWidgetType(Children->GetChildAt(I),Type)) return Found;
        return nullptr;
    }
}
#endif

void ASlopeFlightPawn::TestExploration(float Elapsed)
{
#if !UE_BUILD_SHIPPING
    static float NextAt=6.f;
    if(Elapsed>160.f) { UE_LOG(LogTemp,Error,TEXT("EXPLORATION_PROOF timeout step=%d"),MenuProofStep); FPlatformMisc::RequestExitWithStatus(false,3); return; }
    if(!bAppearanceReady || !bModelReady || Elapsed<NextAt || FScreenshotRequest::IsScreenshotRequested()) return;
    bool OK=true;
    auto Capture=[](const TCHAR* Name){FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir()/TEXT("Screenshots")/Name,true,false,false);};
    auto Click=[this](FName Tag)
    {
        const auto KeepMenu=Menu;
        const auto W=KeepMenu?ExplorationWidget(KeepMenu.ToSharedRef(),Tag):nullptr;
        if(W) W->UpdateAllAttributes();
        if(!W || !W->IsEnabled() || W->GetType()!=TEXT("SButton")) return false;
        StaticCastSharedPtr<SButton>(W)->SimulateClick(); return true;
    };
    if(FParse::Param(FCommandLine::Get(),TEXT("ChallengeVisualProof")))
    {
        // This branch uses its own disposable UserDir, supplied by the runner.
        // Only the demonstration course is changed; player courses are retained.
        static FChallengeCourse Demo;
        auto VisibleVolumes=[this]
        {
            int32 Count=0;
            for(const auto& Mesh:ChallengeVolumes) if(Mesh && !Mesh->bHiddenInGame) ++Count;
            return Count;
        };
        auto HiddenVolumes=[this]
        {
            if(ChallengeVolumes.IsEmpty()) return false;
            for(const auto& Mesh:ChallengeVolumes) if(!Mesh || !Mesh->bHiddenInGame) return false;
            return true;
        };
        auto HasLines=[this]{return ChallengeLines && !ChallengeLines->BatchedLines.IsEmpty();};
        auto Number=[this](FName Tag,double Value)
        {
            const auto Widget=Menu?ExplorationWidget(Menu.ToSharedRef(),Tag):nullptr;
            if(!Widget) return false;
            Widget->UpdateAllAttributes();if(!Widget->IsEnabled()) return false;
            StaticCastSharedPtr<SSpinBox<double>>(Widget)->SetValue(TAttribute<double>(Value),true);
            return true;
        };
        auto LoadDemo=[&]
        {
            OpenMenu();if(!Menu) return false;
            Menu->OpenChallenges();
            const auto Editor=Menu->CurrentCourseEditor();
            const auto Widget=ExplorationWidget(Menu.ToSharedRef(),TEXT("ChallengeLibrary"));
            if(!Editor || !Widget) return false;
            StaticCastSharedPtr<SComboBox<TSharedPtr<FString>>>(Widget)->SetSelectedItem(MakeShared<FString>(Demo.Id));
            return Editor->GetDraft().Id==Demo.Id && !Editor->IsDirty();
        };
        auto AimAtDemo=[this]
        {
            if(ChallengeRun.Course.Points.IsEmpty()) return;
            const FVector Eye=PilotPosition()+FVector(0,0,170.);
            const FRotator Look=(ChallengeRun.Course.Points[0].Centre+FVector(0,0,3500.)-Eye).Rotation();
            LaunchHeading=Look.Yaw;WalkPitch=Look.Pitch;
        };
        switch(MenuProofStep)
        {
        case 0:
        {
            FString Profile;
            if(!FParse::Value(FCommandLine::Get(),TEXT("UserDir="),Profile) || Profile.IsEmpty())
            {UE_LOG(LogTemp,Error,TEXT("CHALLENGE_VISUAL_PROOF requires an isolated -UserDir"));OK=false;break;}
            auto Weather=ValleyAir::Settings();Weather.SolarMinutes=12*60;Weather.Sky=0;Weather.CloudCoverage=0.;Weather.LowClouds=false;
            ValleyAir::SetSettings(Weather);bShowWindTrails=false;bShowInstruments=false;
            StopChallengeCourse();ResetFlight();
            if(auto* PC=Cast<APlayerController>(GetController())) if(auto* HUD=PC->GetHUD()) HUD->bShowHUD=true;
            const FVector Pilot=PilotPosition(),Forward=FRotator(0,LaunchHeading,0).Vector(),Right(-Forward.Y,Forward.X,0);
            Demo=FChallengeCourse::New();Demo.Name=TEXT("Découverte · cylindres transparents");
            const FVector Offsets[]={Forward*15000.,Forward*27000.+Right*9500.,Forward*42000.-Right*6000.};
            for(int32 I=0;I<3;++I)
            {
                const FVector P=Pilot+Offsets[I];
                Demo.Points.Add({ValleyNature::Ground(P.X,P.Y),I==2?500.:2500.,I==1?0.:10000.});
            }
            OK=Demo.Valid() && Courses.Upsert(Demo) && Courses.Save(FChallengeLibrary::DefaultPath()) && LoadDemo();
            if(OK) Menu->CurrentMap()->FocusOn(FVector2D(Pilot.X+Forward.X*22000.,Pilot.Y+Forward.Y*22000.)*.01,1150.);
            UE_LOG(LogTemp,Display,TEXT("CHALLENGE_VISUAL_PROOF fixture valid=%d radius_min=%.0f saved=%s"),
                OK,ChallengeCourse::MinRadiusCm,*FChallengeLibrary::DefaultPath());
            break;
        }
        case 1:
        {
            const auto Editor=Menu?Menu->CurrentCourseEditor():nullptr;
            if(!Editor) {OK=false;break;}
            bool Markers=Click(TEXT("ChallengeShowMarkers")) && !Editor->GetDraft().bShowMarkers && Editor->IsDirty();
            const auto FillButton=ExplorationWidget(Editor.ToSharedRef(),TEXT("ChallengeCylinderFill"));
            const auto ColourButton=ExplorationWidget(Editor.ToSharedRef(),TEXT("ChallengeColour4"));
            if(FillButton) FillButton->UpdateAllAttributes();
            if(ColourButton) ColourButton->UpdateAllAttributes();
            Markers=Markers && FillButton && !FillButton->IsEnabled() && ColourButton && !ColourButton->IsEnabled();
            Markers=Click(TEXT("ChallengeUndo")) && Editor->GetDraft().SameAppearance(Demo) && !Editor->IsDirty() && Markers;
            bool Fill=Click(TEXT("ChallengeCylinderFill")) && !Editor->GetDraft().bShowCylinderFill && Editor->IsDirty();
            Fill=Click(TEXT("ChallengeUndo")) && Editor->GetDraft().SameAppearance(Demo) && !Editor->IsDirty() && Fill;
            bool Colour=Click(TEXT("ChallengeColour4")) && Editor->GetDraft().CylinderColour==4 && Editor->IsDirty();
            Colour=Click(TEXT("ChallengeUndo")) && Editor->GetDraft().SameAppearance(Demo) && !Editor->IsDirty() && Colour;
            bool Opacity=Number(TEXT("ChallengeActiveOpacity"),32.) && FMath::IsNearlyEqual(Editor->GetDraft().ActiveOpacity,.32,1.e-6) && Editor->IsDirty();
            Opacity=Click(TEXT("ChallengeUndo")) && Editor->GetDraft().SameAppearance(Demo) && !Editor->IsDirty() && Opacity;
            Opacity=Number(TEXT("ChallengeOtherOpacity"),9.) && FMath::IsNearlyEqual(Editor->GetDraft().OtherOpacity,.09,1.e-6) && Editor->IsDirty() && Opacity;
            Opacity=Click(TEXT("ChallengeUndo")) && Editor->GetDraft().SameAppearance(Demo) && !Editor->IsDirty() && Opacity;
            Editor->SelectPoint(0);
            const auto RadiusWidget=ExplorationWidget(Editor.ToSharedRef(),TEXT("ChallengeRadius"));
            bool Radius=RadiusWidget.IsValid();
            if(Radius)
            {
                const auto Spin=StaticCastSharedPtr<SSpinBox<double>>(RadiusWidget);
                Radius=FMath::IsNearlyEqual(Spin->GetMinValue(),5.,.001);
                Spin->SetValue(TAttribute<double>(5.),true);
                Radius=Radius && Editor->GetDraft().Points[0].RadiusCm==500. && Editor->GetDraft().Valid() && Editor->IsDirty();
                Radius=Click(TEXT("ChallengeUndo")) && Editor->GetDraft().SameLayout(Demo) && !Editor->IsDirty() && Radius;
            }
            bool Persist=Click(TEXT("ChallengeColour4")) && Number(TEXT("ChallengeActiveOpacity"),32.) && Number(TEXT("ChallengeOtherOpacity"),9.)
                && Click(TEXT("ChallengeCylinderFill"))
                && Click(TEXT("ChallengeShowMarkers")) && Click(TEXT("ChallengeSave"));
            FChallengeLibrary Reload;Persist=Reload.Load(FChallengeLibrary::DefaultPath()) && Persist;
            const auto* Saved=Reload.Find(Demo.Id);
            Persist=Persist && Saved && !Saved->bShowMarkers && !Saved->bShowCylinderFill && Saved->CylinderColour==4
                && FMath::IsNearlyEqual(Saved->ActiveOpacity,.32,1.e-6) && FMath::IsNearlyEqual(Saved->OtherOpacity,.09,1.e-6);
            Persist=Click(TEXT("ChallengeNew")) && LoadDemo() && Persist;
            const auto Restored=Menu->CurrentCourseEditor();
            Persist=Persist && !Restored->GetDraft().bShowMarkers && !Restored->GetDraft().bShowCylinderFill
                && Restored->GetDraft().CylinderColour==4 && !Restored->IsDirty()
                && FMath::IsNearlyEqual(Restored->GetDraft().ActiveOpacity,.32,1.e-6) && FMath::IsNearlyEqual(Restored->GetDraft().OtherOpacity,.09,1.e-6);
            Persist=Click(TEXT("ChallengeShowMarkers")) && Click(TEXT("ChallengeCylinderFill")) && Click(TEXT("ChallengeSave")) && Persist;
            Demo=Restored->GetDraft();
            const auto Scroll=ExplorationWidgetType(Restored.ToSharedRef(),TEXT("SScrollBox"));
            const auto Swatch=ExplorationWidget(Restored.ToSharedRef(),TEXT("ChallengeColour4"));
            if(Scroll && Swatch) StaticCastSharedPtr<SScrollBox>(Scroll)->ScrollDescendantIntoView(Swatch,false);
            OK=Markers && Fill && Colour && Opacity && Radius && Persist && Scroll && Swatch;
            UE_LOG(LogTemp,Display,TEXT("CHALLENGE_VISUAL_PROOF ui markers=%d fill=%d colour=%d opacity=%d radius5m=%d persistence=%d"),Markers,Fill,Colour,Opacity,Radius,Persist);
            break;
        }
        case 2:Capture(TEXT("course-display-settings.png"));break;
        case 3:
            OK=Click(TEXT("ChallengeStart")) && !bMenuOpen && bChallengeEnabled && ChallengeRun.State==FChallengeRun::EState::Ready;
            AimAtDemo();break;
        case 4:
        {
            const int32 First=ChallengeRun.NextPoint,Remaining=ChallengeRun.Course.Points.Num()-First;
            bool Material=ChallengeVolumes.Num()>=Remaining && Remaining==3,Geometry=Material,Appearance=Material;
            for(int32 I=0;I<ChallengeVolumes.Num();++I)
            {
                auto* Mesh=ChallengeVolumes[I].Get();
                if(!Mesh) {Material=Geometry=Appearance=false;continue;}
                if(I>=Remaining) {Appearance=Appearance && Mesh->bHiddenInGame;continue;}
                const auto& Point=ChallengeRun.Course.Points[First+I];
                const bool Capped=Point.CeilingCm>0.;
                auto* Tint=Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0));
                Material=Material && Tint && Tint->GetBlendMode()==BLEND_Translucent
                    && FMath::IsNearlyEqual(Tint->K2_GetScalarParameterValue(TEXT("Opacity")),I==0?.32f:.09f,.0001f);
                Appearance=Appearance && !Mesh->bHiddenInGame && Tint
                    && Tint->K2_GetVectorParameterValue(TEXT("Tint")).Equals(ChallengeCourse::Colour(4),.001f);
                Geometry=Geometry && Mesh->GetCollisionEnabled()==ECollisionEnabled::NoCollision && !Mesh->CastShadow
                    && !Mesh->GetGenerateOverlapEvents() && Mesh->IsMeshSectionVisible(Capped?0:1)
                    && !Mesh->IsMeshSectionVisible(Capped?1:0)
                    && FMath::IsNearlyEqual(Mesh->GetComponentScale().X,Point.RadiusCm,.01);
                if(!Capped)
                {
                    const auto* Open=Mesh->GetProcMeshSection(1);
                    Geometry=Geometry && Open && !Open->bEnableCollision
                        && Open->ProcVertexBuffer.ContainsByPredicate([](const FProcMeshVertex& V){return V.Position.Z>.99 && V.Color.A==0;});
                }
            }
            OK=Material && Geometry && Appearance && VisibleVolumes()==Remaining && HasLines() && bChallengeEnabled && !bMenuOpen;
            UE_LOG(LogTemp,Display,TEXT("CHALLENGE_VISUAL_PROOF render translucent=%d capped_open_fade=%d colour=%d lines=%d visible=%d expected=%d"),
                Material,Geometry,Appearance,HasLines(),VisibleVolumes(),Remaining);
            Capture(TEXT("course-transparent-cylinders.png"));break;
        }
        case 5:
        {
            OpenMenu();UpdateChallengeVisuals();
            const bool MenuHidden=HiddenVolumes() && !HasLines();
            OK=LoadDemo() && Click(TEXT("ChallengeCylinderFill")) && Click(TEXT("ChallengeStart")) && !bMenuOpen && MenuHidden;
            AimAtDemo();
            UE_LOG(LogTemp,Display,TEXT("CHALLENGE_VISUAL_PROOF menu_hides_geometry=%d"),MenuHidden);
            break;
        }
        case 6:
        {
            const bool OutlinesOnly=HiddenVolumes() && HasLines() && !ChallengeRun.Course.bShowCylinderFill;
            // Keep fill enabled behind the master switch: hidden markers must
            // suppress both the translucent mesh and the independent outlines.
            OK=LoadDemo() && Click(TEXT("ChallengeCylinderFill")) && Click(TEXT("ChallengeShowMarkers"))
                && Click(TEXT("ChallengeStart")) && !bMenuOpen && OutlinesOnly;
            AimAtDemo();
            UE_LOG(LogTemp,Display,TEXT("CHALLENGE_VISUAL_PROOF fill_off_keeps_outlines=%d"),OutlinesOnly);
            break;
        }
        case 7:
            OK=HiddenVolumes() && !HasLines() && !ChallengeRun.Course.bShowMarkers && ChallengeRun.Course.bShowCylinderFill;
            Capture(TEXT("course-hidden-markers.png"));break;
        case 8:
        {
            OK=LoadDemo() && Click(TEXT("ChallengeShowMarkers")) && Number(TEXT("ChallengeActiveOpacity"),0.)
                && Number(TEXT("ChallengeOtherOpacity"),0.) && Click(TEXT("ChallengeStart")) && !bMenuOpen;
            AimAtDemo();break;
        }
        case 9:
        {
            const auto& Start=ChallengeRun.Course.Points[0];
            ChallengeRun.Step(Start.Centre+FVector(0,0,1000.),Start.Centre+FVector(Start.RadiusCm*2.,0,1000.),.5);
            UpdateChallengeVisuals();
            const bool Timed=ChallengeRun.State==FChallengeRun::EState::Racing && ChallengeRun.NextPoint==1
                && FMath::IsNearlyEqual(ChallengeRun.Time(),.25,1.e-6);
            OK=HiddenVolumes() && !HasLines() && ChallengeRun.Course.bShowMarkers && ChallengeRun.Course.bShowCylinderFill
                && ChallengeRun.Course.ActiveOpacity==0. && ChallengeRun.Course.OtherOpacity==0. && Timed;
            UE_LOG(LogTemp,Display,TEXT("CHALLENGE_VISUAL_PROOF opacity_zero hidden=%d lines=%d timing_unchanged=%d"),HiddenVolumes(),HasLines(),Timed);
            Capture(TEXT("course-zero-opacity.png"));break;
        }
        case 10:
        {
            OK=LoadDemo() && Number(TEXT("ChallengeActiveOpacity"),32.) && Number(TEXT("ChallengeOtherOpacity"),9.)
                && Click(TEXT("ChallengeStart")) && !bMenuOpen;
            UpdateChallengeVisuals();
            const bool Restored=VisibleVolumes()==Demo.Points.Num() && HasLines();
            const auto& Start=ChallengeRun.Course.Points[0];
            ChallengeRun.Step(Start.Centre+FVector(0,0,1000.),Start.Centre+FVector(Start.RadiusCm*2.,0,1000.),.5);
            UpdateChallengeVisuals();
            bool Progress=ChallengeRun.NextPoint==1 && VisibleVolumes()==Demo.Points.Num()-1;
            for(int32 I=0;I<Demo.Points.Num()-1 && Progress;++I)
            {
                const auto* Mesh=ChallengeVolumes[I].Get();
                auto* Tint=Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0));
                Progress=Mesh->GetComponentLocation().Equals(Demo.Points[I+1].Centre+FVector(0,0,30.),.01) && Tint
                    && FMath::IsNearlyEqual(Tint->K2_GetScalarParameterValue(TEXT("Opacity")),I==0?.32f:.09f,.0001f);
            }
            StopChallengeCourse();
            const bool Stopped=!bChallengeEnabled && HiddenVolumes() && !HasLines();
            OK=OK && Restored && Progress && Stopped;
            UE_LOG(LogTemp,Display,TEXT("CHALLENGE_VISUAL_PROOF restore=%d active_slot_follows_next=%d stop_hides_geometry=%d"),Restored,Progress,Stopped);
            break;
        }
        default:
            UE_LOG(LogTemp,Display,TEXT("CHALLENGE_VISUAL_PROOF PASS"));FPlatformMisc::RequestExitWithStatus(false,0);return;
        }
        if(!OK) {UE_LOG(LogTemp,Error,TEXT("CHALLENGE_VISUAL_PROOF failed step=%d"),MenuProofStep);FPlatformMisc::RequestExitWithStatus(false,2);return;}
        UE_LOG(LogTemp,Display,TEXT("CHALLENGE_VISUAL_PROOF step=%d"),MenuProofStep++);NextAt=Elapsed+3.f;return;
    }
    auto NatureView=[this](int Index)
    {
        if(Menu) Fly();
        const auto& Place=ValleyNature::Landmarks()[Index];
        FVector Target=ValleyNature::Ground(Place.Position.X,Place.Position.Y)+FVector(0,0,95);
        // Centre the terrestrial group using its real collision primitives.
        if(Index==1 || Index==2) for(TActorIterator<AValleyNature> It(GetWorld());It;++It)
        {
            double Best=12000.;
            for(auto* Part:It->GetComponentsByTag(UPrimitiveComponent::StaticClass(),TEXT("wildlife")))
                if(auto* P=Cast<UPrimitiveComponent>(Part))
                {const double D=FVector::Dist2D(P->Bounds.Origin,Target);if(D<Best){Best=D;Target=P->Bounds.Origin;}}
        }
        if(Index==3) for(TActorIterator<AValleyNature> It(GetWorld());It;++It)
            for(auto* Part:It->GetComponentsByTag(UPrimitiveComponent::StaticClass(),TEXT("NatureAnimal")))
                if(auto* P=Cast<UPrimitiveComponent>(Part))
                    if(FMath::Abs(P->Bounds.Origin.Z-Valley::WaterLevel)<100.) {Target=P->Bounds.Origin;break;}
        if(Index==0) for(TActorIterator<AValleyNature> It(GetWorld());It;++It)
            for(auto* Part:It->GetComponentsByTag(UInstancedStaticMeshComponent::StaticClass(),TEXT("NatureFlora")))
                if(auto* P=Cast<UInstancedStaticMeshComponent>(Part)) if(P->GetFName()==TEXT("NatureWildflowers"))
                {FTransform Plant;if(P->GetInstanceTransform(0,Plant,true)) Target=Plant.GetLocation()+FVector(0,0,15.);}
        bNoclip=true;bHeldForLaunch=true;bInBackpack=true;bShowWindTrails=false;
        PlaneVisual->SetHiddenInGame(true,true);
        NoclipPosition=Target+FVector(1000,-1450,470);
        if(Index==3)
        {
            const FVector2D Out=(Place.Position-FVector2D(Valley::LakeX,Valley::LakeY)).GetSafeNormal();
            NoclipPosition=Target+FVector(Out*-900.,350.);
        }
        if(Index==0) NoclipPosition=Target+FVector(220,-450,160);
        NoclipPosition.Z=FMath::Max(NoclipPosition.Z,ValleyNature::Ground(NoclipPosition.X,NoclipPosition.Y).Z+180.);
        NoclipRotation=(Target-NoclipPosition).Rotation();
        if(auto* PC=Cast<APlayerController>(GetController())) if(auto* HUD=PC->GetHUD()) HUD->bShowHUD=false;
    };
    if(FParse::Param(FCommandLine::Get(),TEXT("NatureReview")))
    {
        switch(MenuProofStep)
        {
        case 0:
            OpenMenu();Menu->OpenMapFromFlight();
            break;
        case 1:Capture(TEXT("exploration-nature-map-menu.png"));break;
        case 2:NatureView(0);break;
        case 3:Capture(TEXT("exploration-wildflowers.png"));break;
        default:UE_LOG(LogTemp,Display,TEXT("NATURE_REVIEW PASS"));FPlatformMisc::RequestExitWithStatus(false,0);return;
        }
        ++MenuProofStep;NextAt=Elapsed+5.f;return;
    }
    switch(MenuProofStep)
    {
    case 0:
    {
        auto Weather=ValleyAir::Settings();Weather.SolarMinutes=12*60;Weather.Sky=0;Weather.CloudCoverage=0.;Weather.LowClouds=false;
        ValleyAir::SetSettings(Weather);bShowWindTrails=false;
        OpenMenu();Menu->OpenMapFromFlight();Menu->CurrentMap()->FocusOn({-550.,-1250.},6500.);
        int32 Animals=0,Birds=0,Flora=0;
        for(TActorIterator<AValleyNature> It(GetWorld());It;++It)
        {Animals+=It->GetComponentsByTag(UPrimitiveComponent::StaticClass(),TEXT("NatureAnimal")).Num();Birds+=It->GetComponentsByTag(UPrimitiveComponent::StaticClass(),TEXT("NatureBird")).Num();Flora+=It->GetComponentsByTag(UPrimitiveComponent::StaticClass(),TEXT("NatureFlora")).Num();}
        OK=Animals>=6 && Birds==3 && Flora>0;
        UE_LOG(LogTemp,Display,TEXT("EXPLORATION_PROOF nature animal_components=%d birds=%d flora_groups=%d"),Animals,Birds,Flora);
        break;
    }
    case 1:
    {
        int32 Colours=0;TSet<uint32> Unique;
        for(TActorIterator<AFlightMapCapture> It(GetWorld());It;++It) if(auto* Texture=It->Texture())
        {
            TArray<FColor> Pixels;Texture->GameThread_GetRenderTargetResource()->ReadPixels(Pixels);
            for(int I=0;I<Pixels.Num();I+=97) {const auto C=Pixels[I];Unique.Add(C.ToPackedARGB());if(C.G>C.B+5 && C.G>20) ++Colours;}
        }
        const FVector2D MapSize=Menu->CurrentMap()->GetCachedGeometry().GetAbsoluteSize();
        const FVector2D ViewSize=Menu->GetCachedGeometry().GetAbsoluteSize();
        OK=Unique.Num()>20 && Colours>100 && MapSize.X>=ViewSize.X*.99 && MapSize.Y>=ViewSize.Y*.99;
        UE_LOG(LogTemp,Display,TEXT("EXPLORATION_PROOF fullscreen map=%s viewport=%s"),*MapSize.ToString(),*ViewSize.ToString());
        UE_LOG(LogTemp,Display,TEXT("EXPLORATION_PROOF map colours=%d vegetation_pixels=%d"),Unique.Num(),Colours);
        Capture(TEXT("map-fullscreen.png"));break;
    }
    case 2: Menu->CurrentMap()->FocusOn(GondolaLaunch::Pilot*.01,750.);OK=Click(TEXT("MapSites"));break;
    case 3: Capture(TEXT("map-fullscreen-sites.png"));break;
    case 4:
    {
        Menu->OpenChallenges();Menu->CurrentMap()->FocusOn({-400.,-800.},3200.);
        const auto Editor=Menu->CurrentCourseEditor();
        for(const FVector2D P:{FVector2D(0,-80000),FVector2D(-70000,-140000),FVector2D(-90000,-10000)})
            Editor->MapClick(ValleyNature::Ground(P.X,P.Y));
        const FVector Old=Editor->GetDraft().Points[1].Centre;
        Editor->BeginPointDrag(1);Editor->DragPoint(Old+FVector(5000,0,0));Editor->EndPointDrag();
        OK=Click(TEXT("ChallengeUndo")) && Editor->GetDraft().Points[1].Centre.Equals(Old,.01) && Editor->GetDraft().Valid();
        OK=Click(TEXT("ChallengeSave")) && OK;
        FChallengeLibrary ReadBack;OK=ReadBack.Load(FChallengeLibrary::DefaultPath()) && ReadBack.Find(Editor->GetDraft().Id) && !Editor->IsDirty() && OK;
        const FString SavedId=Editor->GetDraft().Id;
        auto LibraryWidget=ExplorationWidget(Menu.ToSharedRef(),TEXT("ChallengeLibrary"));
        auto Selected=StaticCastSharedPtr<SComboBox<TSharedPtr<FString>>>(LibraryWidget)->GetSelectedItem();
        OK=Click(TEXT("ChallengeNew")) && Editor->GetDraft().Points.IsEmpty() && OK;
        LibraryWidget=ExplorationWidget(Menu.ToSharedRef(),TEXT("ChallengeLibrary"));
        StaticCastSharedPtr<SComboBox<TSharedPtr<FString>>>(LibraryWidget)->SetSelectedItem(Selected);
        OK=Editor->GetDraft().Id==SavedId && Editor->GetDraft().Points.Num()==3 && !Editor->IsDirty() && OK;
        UE_LOG(LogTemp,Display,TEXT("EXPLORATION_PROOF editor drag_undo_save_reload=%d"),OK);break;
    }
    case 5: Capture(TEXT("course-fullscreen.png"));break;
    case 6:
    {
        const auto Editor=Menu->CurrentCourseEditor();
        Editor->BeginPointDrag(1);Editor->DragPoint(Editor->GetDraft().Points[1].Centre+FVector(1000,0,0));Editor->EndPointDrag();
        Editor->RequestClose();
        OK=Menu->CurrentCourseEditor()==Editor && Click(TEXT("ChallengeKeepEditing"));
        OK=Click(TEXT("ChallengeStart")) && !bMenuOpen && bChallengeEnabled && ChallengeRun.State==FChallengeRun::EState::Ready && OK;
        bShowInstruments=false;
        if(!ChallengeRun.Course.Points.IsEmpty())
        {
            const FRotator Look=(ChallengeRun.Course.Points[0].Centre+FVector(0,0,6500)-PilotPosition()).Rotation();
            LaunchHeading=Look.Yaw;WalkPitch=Look.Pitch;
        }
        break;
    }
    case 7:
        OK=bChallengeEnabled && ChallengeRun.State==FChallengeRun::EState::Ready
            && ChallengeLines && !ChallengeLines->BatchedLines.IsEmpty();
        Capture(TEXT("exploration-course-hud.png"));break;
    case 8:
    {
        // Exercise the pawn integration with a known 200 m course. Calls are
        // synchronous within this frame, so natural flight cannot advance the
        // fixture between its measured segments.
        auto Fixture=FChallengeCourse::New();Fixture.Name=TEXT("Vérification chronométrage parcours");
        for(double X:{0.,10000.,20000.}) Fixture.Points.Add({FVector(X,0,100000.),2000.,0.});
        OK=Courses.Upsert(Fixture) && OK;
        StartChallengeCourse(Fixture);
        auto Pose=[](double X) {return FTransform(FRotator::ZeroRotator,FVector(X,0,101000.));};
        ChallengePhysics(Pose(0),Pose(5000),5.);
        const bool Held=ChallengeRun.State==FChallengeRun::EState::Ready && ChallengeRun.Time()==0.;
        bHeldForLaunch=false;bInBackpack=false;bNoclip=false;ThrowSeconds=-1.f;
        Flight.LaunchFrom(Pose(0),FVector(10,0,0));
        ChallengePhysics(Pose(0),Pose(5000),5.);
        const bool Started=ChallengeRun.State==FChallengeRun::EState::Racing && ChallengeRun.NextPoint==1
            && FMath::IsNearlyEqual(ChallengeRun.Time(),3.,1.e-6);
        OpenMenu();
        ChallengePhysics(Pose(5000),Pose(15000),10.);
        const bool Paused=bMenuOpen && ChallengeRun.NextPoint==1 && FMath::IsNearlyEqual(ChallengeRun.Time(),3.,1.e-6);
        Fly();
        ChallengePhysics(Pose(5000),Pose(15000),10.);
        const bool Ordered=ChallengeRun.NextPoint==2 && FMath::IsNearlyEqual(ChallengeRun.Time(),13.,1.e-6);
        ChallengePhysics(Pose(15000),Pose(25000),10.);
        ChallengePhysics(Pose(25000),Pose(35000),10.);
        const bool Finished=ChallengeRun.State==FChallengeRun::EState::Finished && ChallengeRun.Signals==3
            && FMath::IsNearlyEqual(ChallengeRun.Time(),16.,1.e-6);
        FChallengeLibrary ReadBack;const bool Read=ReadBack.Load(FChallengeLibrary::DefaultPath());
        const auto* Saved=ReadBack.Find(Fixture.Id);
        const bool Recorded=Read && Saved && FMath::IsNearlyEqual(Saved->BestSeconds,16.,1.e-6);
        ChallengeRun.Arm(Fixture);ResetFlight();
        const bool ResetInvalid=ChallengeRun.State==FChallengeRun::EState::Invalid;
        ChallengeRun.Arm(Fixture);ToggleNoclip();
        const bool NoclipInvalid=ChallengeRun.State==FChallengeRun::EState::Invalid && bNoclip;
        // Remove only this synthetic test course; retain the editor-created
        // course used by the screenshots and any pre-existing player courses.
        const bool Clean=Courses.Remove(Fixture.Id) && Courses.Save(FChallengeLibrary::DefaultPath());
        OK=Held && Started && Paused && Ordered && Finished && Recorded && ResetInvalid && NoclipInvalid && Clean && OK;
        UE_LOG(LogTemp,Display,TEXT("EXPLORATION_PROOF course held=%d start=%d pause=%d order=%d finish=%d record=%d reset=%d noclip=%d cleanup=%d"),
            Held,Started,Paused,Ordered,Finished,Recorded,ResetInvalid,NoclipInvalid,Clean);
        StopChallengeCourse();ResetFlight();
        for(TActorIterator<AValleyNature> It(GetWorld());It;++It)
        {
            FString Failure;const bool Encounters=It->VerifyEncountersForProof(Failure);
            UE_LOG(LogTemp,Display,TEXT("EXPLORATION_PROOF encounters=%d %s"),Encounters,*Failure);OK=Encounters && OK;
        }
        OpenMenu();Menu->OpenChallenges();Menu->CurrentMap()->FocusOn({-400.,-800.},3200.);
        const auto Combo=StaticCastSharedPtr<SComboBox<TSharedPtr<FString>>>(ExplorationWidget(Menu.ToSharedRef(),TEXT("ChallengeLibrary")));
        if(!Courses.Courses.IsEmpty()) Combo->SetSelectedItem(MakeShared<FString>(Courses.Courses[0].Id));
        OK=Click(TEXT("ChallengeCollapse")) && OK;
        break;
    }
    case 9: Capture(TEXT("course-fullscreen-collapsed.png"));break;
    case 10:
    {
        const FVector2D Centre=Menu->CurrentMap()->ViewCentre();const double Span=Menu->CurrentMap()->ViewSpan();
        OK=Click(TEXT("ChallengeExpand"));
        const auto Editor=Menu->CurrentCourseEditor();Editor->RequestClose();
        OK=!Menu->CurrentCourseEditor() && Menu->CurrentMap()->ViewCentre().Equals(Centre,.01)
            && FMath::IsNearlyEqual(Menu->CurrentMap()->ViewSpan(),Span,.01) && OK;
        UE_LOG(LogTemp,Display,TEXT("EXPLORATION_PROOF editor_return_preserves_view=%d"),OK);
        break;
    }
    case 11:
        UE_LOG(LogTemp,Display,TEXT("EXPLORATION_PROOF PASS"));FPlatformMisc::RequestExitWithStatus(false,0);return;
    }
    if(!OK) {UE_LOG(LogTemp,Error,TEXT("EXPLORATION_PROOF failed step=%d"),MenuProofStep);FPlatformMisc::RequestExitWithStatus(false,2);return;}
    UE_LOG(LogTemp,Display,TEXT("EXPLORATION_PROOF step=%d"),MenuProofStep++);NextAt=Elapsed+5.f;
#endif
}
