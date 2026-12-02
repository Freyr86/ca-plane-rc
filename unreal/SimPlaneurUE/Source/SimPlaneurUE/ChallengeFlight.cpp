#include "SlopeFlightPawn.h"
#include "Components/AudioComponent.h"
#include "Components/LineBatchComponent.h"
#include "Engine/World.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
    // Unit cylinders are made once. Position and scale follow the remaining
    // gates; an open gate fades at the top instead of suggesting a false ceiling.
    void CylinderSection(UProceduralMeshComponent* Mesh,int32 Section,bool Open)
    {
        constexpr int32 Segments=48;
        TArray<FVector> Vertices,Normals;
        TArray<int32> Triangles;
        TArray<FVector2D> UV;
        TArray<FLinearColor> Colours;
        const int32 Rings=Open?3:2;
        for(int32 Ring=0;Ring<Rings;++Ring)
        {
            const double Z=Ring==0?0.:Open && Ring==1?.8:1.;
            for(int32 Side=0;Side<=Segments;++Side)
            {
                const double Angle=Side*UE_TWO_PI/Segments;
                const FVector Radial(FMath::Cos(Angle),FMath::Sin(Angle),0.);
                Vertices.Add(Radial+FVector(0,0,Z));Normals.Add(Radial);
                UV.Add({double(Side)/Segments,Z});
                Colours.Add(FLinearColor(1,1,1,Open && Ring==Rings-1?0.f:1.f));
            }
        }
        for(int32 Ring=0;Ring<Rings-1;++Ring) for(int32 Side=0;Side<Segments;++Side)
        {
            const int32 A=Ring*(Segments+1)+Side,B=A+Segments+1;
            Triangles.Append({A,B,A+1,A+1,B,B+1});
        }
        if(!Open)
        {
            const int32 Centre=Vertices.Add({0,0,1});Normals.Add(FVector::UpVector);UV.Add({.5,.5});
            Colours.Add(FLinearColor::White);
            for(int32 Side=0;Side<Segments;++Side) Triangles.Append({Centre,Segments+1+Side,Segments+2+Side});
        }
        Mesh->CreateMeshSection_LinearColor(Section,Vertices,Triangles,Normals,UV,Colours,{},false);
        Mesh->SetMeshSectionVisible(Section,false);
    }
}

void ASlopeFlightPawn::InitializeChallenges()
{
    FString Why;
    if(!Courses.Load(FChallengeLibrary::DefaultPath(),&Why))
    {
        SiteNotice=Why;
        UE_LOG(LogTemp,Warning,TEXT("CHALLENGE_LOAD_FAILED %s"),*Why);
    }
    ChallengeLines=NewObject<ULineBatchComponent>(this,TEXT("ParcoursLibres"));
    ChallengeLines->SetMobility(EComponentMobility::Movable);
    ChallengeLines->SetupAttachment(SceneRoot);
    ChallengeLines->SetAbsolute(true,true,true);
    ChallengeLines->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ChallengeLines->SetCastShadow(false);
    ChallengeLines->RegisterComponent();
    auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/M_ChallengeCylinder.M_ChallengeCylinder"));
    if(!Material) {UE_LOG(LogTemp,Warning,TEXT("CHALLENGE_CYLINDER material unavailable"));return;}
    for(int32 Slot=0;Slot<ChallengeCourse::MaxPoints;++Slot)
    {
        auto* Mesh=NewObject<UProceduralMeshComponent>(this,*FString::Printf(TEXT("ChallengeVolume%d"),Slot));
        Mesh->SetupAttachment(SceneRoot);Mesh->SetAbsolute(true,true,true);
        Mesh->SetMobility(EComponentMobility::Movable);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetGenerateOverlapEvents(false);Mesh->SetCanEverAffectNavigation(false);
        Mesh->SetCastShadow(false);Mesh->bReceivesDecals=false;
        Mesh->SetHiddenInGame(true);Mesh->RegisterComponent();
        CylinderSection(Mesh,0,false);CylinderSection(Mesh,1,true);
        auto* Tint=UMaterialInstanceDynamic::Create(Material,this);
        Tint->SetScalarParameterValue(TEXT("Opacity"),Slot==0?.14f:.07f);
        Mesh->SetMaterial(0,Tint);Mesh->SetMaterial(1,Tint);
        ChallengeVolumes.Add(Mesh);
    }
}

void ASlopeFlightPawn::StartChallengeCourse(const FChallengeCourse& Course)
{
    FString Why;
    if(!Course.Valid(&Why)) { SiteNotice=Why; return; }
    if(!bModelReady || !bAppearanceReady) { SiteNotice=TEXT("Le planeur se charge. Réessaie dans un instant."); return; }
    if(bNoclip) { SiteNotice=TEXT("Quitte l’exploration libre avant de préparer une course."); return; }
    // Ending a lesson restores the player's aircraft and site. Arm after that
    // restoration, which can itself reset the flight.
    const FChallengeCourse Snapshot=Course;
    if(IsTutorialActive()) EndFirstFlightTutorial();
    if(!bModelReady || !bAppearanceReady) { SiteNotice=TEXT("Le planeur se charge. Réessaie dans un instant."); return; }
    bF3FEnabled=false; F3FPlacement=0;
    F3FRun.Invalidate(TEXT("Parcours libre sélectionné"));
    if(F3FAudio) F3FAudio->Stop();
    ChallengeRun.Arm(Snapshot);
    bChallengeEnabled=ChallengeRun.Active();
    SiteNotice=TEXT("Parcours prêt · entre dans le cylindre de départ, puis ressors pour lancer le chrono.");
    Fly();
    UpdateChallengeVisuals();
}

void ASlopeFlightPawn::StopChallengeCourse()
{
    bChallengeEnabled=false;
    ChallengeRun.Invalidate(TEXT("Parcours désactivé"));
    if(ChallengeLines) ChallengeLines->Flush();
    for(const auto& Mesh:ChallengeVolumes) if(Mesh) Mesh->SetHiddenInGame(true);
}

void ASlopeFlightPawn::ChallengePhysics(const FTransform& Before,const FTransform& After,double Dt)
{
    if(!bChallengeEnabled || !ChallengeRun.Active() || bMenuOpen || bNoclip
        || bHeldForLaunch || bInBackpack || IsThrowing() || bGroundPhysics || Flight.IsStopped()) return;
    const int32 PreviousSignals=ChallengeRun.Signals;
    ChallengeRun.Step(Before.GetLocation(),After.GetLocation(),Dt);
    if(ChallengeRun.Signals!=PreviousSignals)
    {
        if(F3FAudio)
        {
            const bool Finished=ChallengeRun.State==FChallengeRun::EState::Finished;
            F3FAudio->Stop(); F3FAudio->SetVolumeMultiplier(.18f);
            F3FAudio->SetPitchMultiplier(Finished?.8f:1.25f);
            F3FAudio->Play();
            F3FBeepUntil=FPlatformTime::Seconds()+(Finished?.65:.16);
        }
        UE_LOG(LogTemp,Display,TEXT("CHALLENGE_ZONE id=%s passed=%d seconds=%.3f"),
            *ChallengeRun.Course.Id,ChallengeRun.Signals,ChallengeRun.Time());
    }
    if(ChallengeRun.State!=FChallengeRun::EState::Finished) return;
    const bool Record=Courses.Record(ChallengeRun.Course,ChallengeRun.Time());
    SiteNotice=FString::Printf(TEXT("%s · %s%s"),*ChallengeRun.Course.Name,
        *ChallengeCourse::FormatTime(ChallengeRun.Time()),Record?TEXT(" · nouveau record"):TEXT(""));
    if(Record)
    {
        FString Why;
        if(!Courses.Save(FChallengeLibrary::DefaultPath(),&Why))
        {
            ChallengeRun.Reason=TEXT("Record conservé en session · sauvegarde impossible");
            SiteNotice+=TEXT(" · record conservé pour cette session ; enregistrement impossible");
            UE_LOG(LogTemp,Warning,TEXT("CHALLENGE_SAVE_FAILED %s"),*Why);
        }
    }
    UE_LOG(LogTemp,Display,TEXT("CHALLENGE_FINISHED id=%s seconds=%.3f record=%d"),
        *ChallengeRun.Course.Id,ChallengeRun.Time(),Record);
}

void ASlopeFlightPawn::UpdateChallengeVisuals()
{
    if(!ChallengeLines) return;
    ChallengeLines->Flush();
    const auto& Course=ChallengeRun.Course;
    if(!bChallengeEnabled || bMenuOpen || bNoclip || !ChallengeRun.Active() || !Course.bShowMarkers)
    {
        for(const auto& Mesh:ChallengeVolumes) if(Mesh) Mesh->SetHiddenInGame(true);
        return;
    }
    const int32 First=ChallengeRun.NextPoint;
    for(int32 Slot=0;Slot<ChallengeVolumes.Num();++Slot)
        if(!Course.bShowCylinderFill || !Course.Points.IsValidIndex(First+Slot)
            || (Slot==0?Course.ActiveOpacity:Course.OtherOpacity)<=0.) ChallengeVolumes[Slot]->SetHiddenInGame(true);
    const FLinearColor SelectedColour=ChallengeCourse::Colour(Course.CylinderColour);
    if(ChallengeVisualColour!=Course.CylinderColour || ChallengeVisualActiveOpacity!=Course.ActiveOpacity
        || ChallengeVisualOtherOpacity!=Course.OtherOpacity)
    {
        for(int32 Slot=0;Slot<ChallengeVolumes.Num();++Slot)
            if(auto* Tint=Cast<UMaterialInstanceDynamic>(ChallengeVolumes[Slot]->GetMaterial(0)))
            {
                Tint->SetVectorParameterValue(TEXT("Tint"),SelectedColour);
                Tint->SetScalarParameterValue(TEXT("Opacity"),float(Slot==0?Course.ActiveOpacity:Course.OtherOpacity));
            }
        ChallengeVisualColour=Course.CylinderColour;
        ChallengeVisualActiveOpacity=Course.ActiveOpacity;ChallengeVisualOtherOpacity=Course.OtherOpacity;
    }
    auto Line=[&](const FVector& A,const FVector& B,FLinearColor Colour,float Width)
    { ChallengeLines->DrawLine(A,B,Colour,0,Width,0.f); };
    // Course settings distinguish the gate to cross from every remaining gate.
    // Open cylinders have no cap or ceiling ring; their surface fades out above.
    for(int32 Index=First;Index<Course.Points.Num();++Index)
    {
        const auto& P=Course.Points[Index];
        const bool Current=Index==First;
        const double Opacity=Current?Course.ActiveOpacity:Course.OtherOpacity;
        if(Opacity<=0.) continue;
        const float Strength=FMath::Min(1.f,float(FMath::Sqrt(Opacity)*1.8));
        const FLinearColor Colour=SelectedColour*Strength;
        const float Width=Current?1.8f:1.f;
        const double Bottom=P.Centre.Z+30.;
        const double Top=P.CeilingCm>0.?P.Centre.Z+P.CeilingCm:
            FMath::Max(P.Centre.Z+15000.,GetActorLocation().Z+5000.);
        const double Guide=FMath::Clamp(GetActorLocation().Z,Bottom,Top);
        if(Course.bShowCylinderFill && ChallengeVolumes.IsValidIndex(Index-First))
        {
            auto* Mesh=ChallengeVolumes[Index-First].Get();
            Mesh->SetWorldLocationAndRotation(FVector(P.Centre.X,P.Centre.Y,Bottom),FRotator::ZeroRotator);
            Mesh->SetWorldScale3D(FVector(P.RadiusCm,P.RadiusCm,Top-Bottom));
            for(int32 Section=0;Section<2;++Section)
            {
                const bool Visible=Section==0?P.CeilingCm>0.:P.CeilingCm<=0.;
                if(Mesh->GetProcMeshSection(Section)->bSectionVisible!=Visible) Mesh->SetMeshSectionVisible(Section,Visible);
            }
            Mesh->SetHiddenInGame(false);
        }
        auto Ring=[&](double Height,FLinearColor Tint,float Thickness)
        {
            for(int32 Segment=0;Segment<48;++Segment)
            {
                const double A=Segment*UE_TWO_PI/48.,B=(Segment+1)*UE_TWO_PI/48.;
                Line(FVector(P.Centre.X+P.RadiusCm*FMath::Cos(A),P.Centre.Y+P.RadiusCm*FMath::Sin(A),Height),
                    FVector(P.Centre.X+P.RadiusCm*FMath::Cos(B),P.Centre.Y+P.RadiusCm*FMath::Sin(B),Height),Tint,Thickness);
            }
        };
        Ring(Bottom,Colour,Width);
        if(P.CeilingCm>0.) Ring(Top,Colour*.70f,Width);
        if(Current && Guide>Bottom+500. && Guide<Top-500.) Ring(Guide,Colour*.55f,1.f);
        for(int32 Rail=0;Rail<8;++Rail)
        {
            const double Angle=Rail*UE_TWO_PI/8.;
            const FVector Foot(P.Centre.X+P.RadiusCm*FMath::Cos(Angle),P.Centre.Y+P.RadiusCm*FMath::Sin(Angle),Bottom);
            Line(Foot,FVector(Foot.X,Foot.Y,Top),Colour*.55f,1.f);
        }
    }
}
