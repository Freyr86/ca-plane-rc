#include "PilotLocomotion.h"
#include "PilotMovement.h"
#include "SlopeFlightPawn.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Misc/ConfigCacheIni.h"
#include "Sound/SoundWaveProcedural.h"

FVector FPilotLocomotion::Advance(FVector Direction,double Speed,double Dt)
{
    Dt=FMath::Clamp(Dt,0.,.1);
    if(Dt<=0.) return FVector::ZeroVector;
    Direction.Z=0.;
    const FVector Target=Direction.GetClampedToMaxSize(1.)*FMath::Clamp(Speed,0.,1000.);
    const bool Braking=Target.IsNearlyZero() || FVector::DotProduct(Target,Velocity)<0.;
    const double Rate=Braking?22.:12.;
    const double Decay=FMath::Exp(-Rate*Dt);
    // Integrate the exponential analytically, rather than moving once at the
    // end-of-frame velocity; equal key holds travel equally at 30 or 144 Hz.
    const FVector Travel=Target*Dt+(Velocity-Target)*((1.-Decay)/Rate);
    Velocity=Target+(Velocity-Target)*Decay;
    if(Target.IsNearlyZero() && Velocity.SizeSquared()<.01) Velocity=FVector::ZeroVector;
    return Travel;
}

bool FPilotLocomotion::Observe(const FVector& Before,const FVector& After,double Dt,double MaximumSpeed)
{
    Dt=FMath::Clamp(Dt,0.,.1);
    if(Dt<=0.) return false;
    const double Distance=FVector::Dist2D(Before,After);
    const double Moving=FMath::Clamp(Distance/(Dt*FMath::Max(1.,MaximumSpeed)),0.,1.);
    Amplitude=FMath::Lerp(Amplitude,Moving,1.-FMath::Exp(-14.*Dt));
    const double Pace=FMath::Clamp((MaximumSpeed-PilotMovement::WalkSpeed)
        /double(PilotMovement::RunSpeed-PilotMovement::WalkSpeed),0.,1.);
    const double Stride=FMath::Lerp(160.,220.,Pace);
    Phase=FMath::Fmod(Phase+Distance/Stride*UE_TWO_PI,2.*UE_TWO_PI);
    // Only soften small changes at steps; never let the view sink far into
    // the body or lag behind a teleport between sites.
    GroundLag=FMath::Clamp((GroundLag+Before.Z-After.Z)*FMath::Exp(-14.*Dt),-12.,12.);
    SinceStep+=Distance;
    if(SinceStep<Stride) return false;
    SinceStep=FMath::Fmod(SinceStep,Stride);
    return true;
}

FVector FPilotLocomotion::CameraOffset(double Strength) const
{
    const double Gain=FMath::Clamp(Strength,0.,1.);
    return FVector(0.,1.5*Amplitude*FMath::Sin(Phase*.5),
        GroundLag+1.6*Amplitude*FMath::Sin(Phase))*Gain;
}

double FPilotLocomotion::CameraRoll(double Strength) const
{ return .24*Amplitude*FMath::Sin(Phase*.5)*FMath::Clamp(Strength,0.,1.); }

void ASlopeFlightPawn::InitializePilotLocomotion()
{
    GConfig->GetInt(TEXT("SimPlaneur.Exploration"),TEXT("CameraMotion"),WalkingCameraMotionLevel,GGameUserSettingsIni);
    WalkingCameraMotionLevel=FMath::Clamp(WalkingCameraMotionLevel,0,2);
    ResetPilotLocomotion();
    if(!GetWorld()->AllowAudioPlayback()) return;
    FootstepWave=NewObject<USoundWaveProcedural>(this);
    FootstepWave->SetSampleRate(24000);
    FootstepWave->NumChannels=1;
    FootstepWave->Duration=INDEFINITELY_LOOPING_DURATION;
    FootstepWave->bLooping=false;
    FootstepWave->SoundGroup=SOUNDGROUP_Effects;
    FootstepAudio=NewObject<UAudioComponent>(this);
    FootstepAudio->bAutoActivate=false;
    FootstepAudio->bStopWhenOwnerDestroyed=true;
    FootstepAudio->bAllowSpatialization=false;
    FootstepAudio->SetupAttachment(SceneRoot);
    FootstepAudio->SetSound(FootstepWave);
    FootstepAudio->RegisterComponent();
}

void ASlopeFlightPawn::SetWalkingCameraMotion(int32 Level)
{
    WalkingCameraMotionLevel=FMath::Clamp(Level,0,2);
    GConfig->SetInt(TEXT("SimPlaneur.Exploration"),TEXT("CameraMotion"),WalkingCameraMotionLevel,GGameUserSettingsIni);
    GConfig->Flush(false,GGameUserSettingsIni);
}

void ASlopeFlightPawn::ResetPilotLocomotion()
{
    PilotLocomotion.Reset();
    if(FootstepAudio) FootstepAudio->Stop();
    if(FootstepWave) FootstepWave->ResetAudio();
}

void ASlopeFlightPawn::PlayPilotFootstep(bool Sprint)
{
    if(!FootstepAudio || !FootstepWave || !IsWalking()) return;
    // A quiet, short filtered-noise footfall. No looping sound is left running
    // when standing still; variation comes from the number of actual steps.
    constexpr int32 Count=3600;
    TArray<int16> Samples; Samples.SetNumUninitialized(Count);
    PilotFootstepCount=(PilotFootstepCount+1)&0xFFFFF;
    FRandomStream Random(int32(17093u+uint32(PilotFootstepCount)*7919u));
    double Filter=0.;
    const double Pitch=Random.FRandRange(.93f,1.07f);
    for(int32 I=0;I<Count;++I)
    {
        const double T=double(I)/24000.;
        const double Attack=1.-FMath::Exp(-240.*T);
        const double Envelope=Attack*FMath::Exp(-31.*T)*FMath::Square(1.-double(I)/Count);
        Filter=FMath::Lerp(Filter,double(Random.FRandRange(-1.f,1.f)),.24);
        const double Heel=FMath::Sin(UE_TWO_PI*Pitch*(88.*T-155.*T*T))*FMath::Exp(-42.*T);
        Samples[I]=int16(FMath::Clamp((.78*Filter+.22*Heel)*Envelope*23000.,-32760.,32760.));
    }
    FootstepAudio->Stop(); FootstepWave->ResetAudio();
    FootstepWave->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()),Samples.Num()*sizeof(int16));
    FootstepAudio->SetVolumeMultiplier(Sprint?.20f:.13f);
    FootstepAudio->Play();
    FootstepAudio->FadeOut(.18f,0.f);
}
