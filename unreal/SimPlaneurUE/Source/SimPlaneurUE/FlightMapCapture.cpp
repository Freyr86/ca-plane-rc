#include "FlightMapCapture.h"
#include "SlopeWorld.h"
#include "SlopeFlightPawn.h"
#include "WeatherScene.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "EngineUtils.h"

AFlightMapCapture::AFlightMapCapture()
{
    PrimaryActorTick.bCanEverTick=false;
    Camera=CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("MapCamera"));
    SetRootComponent(Camera);
    Camera->ProjectionType=ECameraProjectionMode::Orthographic;
    Camera->bCaptureEveryFrame=false; Camera->bCaptureOnMovement=false;
    Camera->CaptureSource=ESceneCaptureSource::SCS_BaseColor;
    Camera->bAutoCalculateOrthoPlanes=false;
    Camera->bUpdateOrthoPlanes=false;
    Camera->MaxViewDistanceOverride=1800000.;
    Camera->LODDistanceFactor=.25f;
    Camera->ShowFlags.SetFog(false);
    Camera->ShowFlags.SetAtmosphere(false);
    Camera->ShowFlags.SetCloud(false);
    Camera->ShowFlags.SetDynamicShadows(false);
    Camera->ShowFlags.SetMotionBlur(false);
    Camera->ShowFlags.SetTemporalAA(false);
    Camera->ShowFlags.SetBloom(false);
    Camera->ShowFlags.SetEyeAdaptation(false);
    Camera->ShowFlags.SetScreenSpaceReflections(false);
    Camera->SetRelativeRotation(FRotator(-90.,0.,0.));
}

void AFlightMapCapture::Capture(FVector2D CentreMeters,double SpanMeters,double AspectRatio)
{
    if(!GetWorld() || !FMath::IsFinite(SpanMeters) || CentreMeters.ContainsNaN()) return;
    const double Aspect=FMath::Clamp(AspectRatio,.5,4.);
    const int32 Width=1536,Height=FMath::Clamp(FMath::RoundToInt(Width/Aspect),384,1536);
    if(!Target)
    {
        Target=NewObject<UTextureRenderTarget2D>(this);
        Target->RenderTargetFormat=RTF_RGBA8_SRGB;
        Target->ClearColor=FLinearColor(.08f,.15f,.12f);
        Target->InitAutoFormat(Width,Height);
        Target->UpdateResourceImmediate(true);
        Camera->TextureTarget=Target;
        for(TActorIterator<ASlopeFlightPawn> It(GetWorld());It;++It) Camera->HiddenActors.Add(*It);
        for(TActorIterator<AWeatherScene> It(GetWorld());It;++It) Camera->HiddenActors.Add(*It);
    }
    else if(Target->SizeY!=Height) Target->ResizeTarget(Width,Height);
    CapturedCentre=CentreMeters; CapturedSpan=FMath::Clamp(SpanMeters,80.,11200.);
    CapturedAspect=double(Width)/Height;
    double Highest=-BIG_NUMBER;
    // Dense local sampling prevents narrow crests escaping between samples.
    // At valley scale use the actual world bounds: being slightly higher has
    // no perspective effect and cannot clip a peak above the camera.
    const int NX=FMath::Clamp(FMath::CeilToInt(CapturedSpan/CapturedAspect/50.),16,64);
    const int NY=FMath::Clamp(FMath::CeilToInt(CapturedSpan/50.),16,64);
    for(int I=0;I<=NX;++I) for(int J=0;J<=NY;++J)
    {
        const double X=(CentreMeters.X+CapturedSpan/CapturedAspect*(double(I)/NX-.5))*100.;
        const double Y=(CentreMeters.Y+CapturedSpan*(double(J)/NY-.5))*100.;
        Highest=FMath::Max(Highest,double(ASlopeWorld::TerrainHeightCm(X,Y)));
    }
    if(CapturedSpan>=2000.) for(TActorIterator<ASlopeWorld> It(GetWorld());It;++It)
    {
        FVector Origin,Extent;It->GetActorBounds(true,Origin,Extent);
        Highest=FMath::Max(Highest,Origin.Z+Extent.Z);
    }
    // Tall POIs must fit below the orthographic camera, including a blade at
    // its uppermost position. Terrain height alone clips production turbines.
    const FBox2D Footprint(CentreMeters*100.-FVector2D(CapturedSpan/Aspect,CapturedSpan)*50.,
        CentreMeters*100.+FVector2D(CapturedSpan/Aspect,CapturedSpan)*50.);
    for(TActorIterator<AActor> It(GetWorld());It;++It) if(It->ActorHasTag(TEXT("SceneAirObstacleOwner")))
    {
        FVector Origin,Extent;It->GetActorBounds(false,Origin,Extent);
        if(Footprint.Intersect(FBox2D(FVector2D(Origin-Extent),FVector2D(Origin+Extent))))
            Highest=FMath::Max(Highest,Origin.Z+Extent.Z);
    }
    Camera->SetWorldLocationAndRotation(FVector(CentreMeters*100.,Highest+6000.),FRotator(-90.,0.,0.));
    Camera->OrthoWidth=CapturedSpan*100.;
    Camera->CaptureScene();
}
