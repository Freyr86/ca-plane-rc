#include "PilotLocomotion.h"
#include "PilotMovement.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPilotLocomotionTest,"SimPlaneur.Pilot.Locomotion",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPilotLocomotionTest::RunTest(const FString&)
{
    auto Travel=[](int32 Hz,FVector Direction)
    {
        FPilotLocomotion State; FVector Position=FVector::ZeroVector;
        for(int32 I=0;I<Hz*2;++I) Position+=State.Advance(Direction,PilotMovement::WalkSpeed,1./Hz);
        return Position;
    };
    const FVector At30=Travel(30,FVector::ForwardVector),At144=Travel(144,FVector::ForwardVector);
    TestTrue(TEXT("Equal key holds cover equal distance across frame rates"),At30.Equals(At144,.01));
    TestTrue(TEXT("Acceleration is brief but is not an instantaneous jump to speed"),At30.X>680. && At30.X<710.);
    TestTrue(TEXT("Diagonal input cannot exceed straight movement speed"),
        FMath::IsNearlyEqual(Travel(60,{1,1,0}).Size(),At30.Size(),.01));

    FPilotLocomotion State;
    for(int32 I=0;I<60;++I) State.Advance(FVector::ForwardVector,PilotMovement::WalkSpeed,1./60.);
    FVector Stop=FVector::ZeroVector;
    for(int32 I=0;I<60;++I) Stop+=State.Advance(FVector::ZeroVector,PilotMovement::WalkSpeed,1./60.);
    TestTrue(TEXT("Releasing the key brakes within twenty centimetres"),Stop.X>0. && Stop.X<20.);
    TestTrue(TEXT("No velocity remains once standing still"),State.Velocity.IsNearlyZero(.01));
    const FVector Idle=State.Advance(FVector::ZeroVector,PilotMovement::WalkSpeed,.1);
    TestTrue(TEXT("The stopped pilot does not keep sliding"),Idle.IsNearlyZero(.001));
    TestTrue(TEXT("Zero time does not move the pilot"),State.Advance(FVector::ForwardVector,PilotMovement::WalkSpeed,0.).IsNearlyZero());

    for(int32 I=0;I<60;++I) State.Advance(FVector::ForwardVector,PilotMovement::WalkSpeed,1./60.);
    State.Block();
    const FVector Restart=State.Advance(FVector::ForwardVector,PilotMovement::WalkSpeed,.02);
    TestTrue(TEXT("Blocked movement loses momentum instead of storing a burst"),Restart.X>0. && Restart.X<1.);
    TestTrue(TEXT("Walking and sprinting use human-scale speeds"),
        PilotMovement::WalkSpeed>=200.f && PilotMovement::WalkSpeed<=400.f
        && PilotMovement::RunSpeed<=850.f && PilotMovement::RunSpeed>PilotMovement::WalkSpeed);
    TestEqual(TEXT("Holding sprint does not accelerate movement while flying"),
        PilotMovement::Speed(true,true),PilotMovement::FlightSpeed);

    FPilotLocomotion Gait;
    int32 Steps=0; double FirstFootfall=0.; FVector Position=FVector::ZeroVector;
    for(int32 I=0;I<120;++I)
    {
        const FVector Before=Position; Position+=FVector(5,0,0);
        if(Gait.Observe(Before,Position,5./PilotMovement::WalkSpeed,PilotMovement::WalkSpeed))
        { if(!Steps) FirstFootfall=Position.X; ++Steps; }
    }
    TestTrue(TEXT("Footfalls follow actual distance travelled"),Steps==3);
    TestTrue(TEXT("Increasing walk speed preserves a walking stride"),FMath::IsNearlyEqual(FirstFootfall,160.));
    TestTrue(TEXT("The camera motion option fully removes gait offset and roll"),
        Gait.CameraOffset(0.).IsNearlyZero() && Gait.CameraRoll(0.)==0.);
    bool Phantom=false;
    for(int32 I=0;I<180;++I) Phantom |= Gait.Observe(Position,Position,1./60.,PilotMovement::WalkSpeed);
    TestFalse(TEXT("Standing against a wall cannot generate footsteps"),Phantom);
    TestTrue(TEXT("Camera motion settles while standing still"),Gait.CameraOffset(1.).IsNearlyZero(.001));
    Gait.Observe(Position,Position+FVector(5,0,50),1./60.,PilotMovement::WalkSpeed);
    TestTrue(TEXT("Step smoothing never lowers the eyes more than twelve centimetres"),Gait.CameraOffset(1.).Z>=-14.);
    Gait.Reset();
    TestTrue(TEXT("Changing site or camera removes old motion"),Gait.Velocity.IsNearlyZero() && Gait.CameraOffset(1.).IsNearlyZero());
    return !HasAnyErrors();
}
#endif
