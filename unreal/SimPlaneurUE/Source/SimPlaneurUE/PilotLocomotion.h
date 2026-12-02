#pragma once
#include "CoreMinimal.h"

// Walking response is independent of rendering. Camera gait follows distance
// actually travelled, so pressing against a wall cannot produce phantom steps.
struct FPilotLocomotion
{
    FVector Velocity=FVector::ZeroVector;
    double Phase=0.,Amplitude=0.,GroundLag=0.,SinceStep=0.;
    bool Tracking=false;
    void Reset() { *this=FPilotLocomotion(); }
    void Block() { Velocity=FVector::ZeroVector; }
    FVector Advance(FVector Direction,double Speed,double Dt);
    bool Observe(const FVector& Before,const FVector& After,double Dt,double MaximumSpeed);
    FVector CameraOffset(double Strength) const;
    double CameraRoll(double Strength) const;
};
