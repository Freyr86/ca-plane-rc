#pragma once
#include "CoreMinimal.h"

// Shared placement for scenery, vegetation masks, map access and aerology.
// Positions/distances are Unreal centimetres; yaw is in degrees.
namespace POISites
{
    FVector2D FarmCentre();
    double FarmYaw();
    FVector2D FarmHalfSize();
    FVector FarmPoint(FVector Local);
    const TArray<FVector>& FarmTrack();

    constexpr int32 TurbineCount=3;
    FVector TurbineCentre(int32 Index);
    FVector2D WindFarmCentre();
    FVector WindFarmAccess();
    const TArray<FVector>& WindFarmTrack();

    // Only the field, courtyard, platforms and their actual access roads are
    // cleared. The surrounding hillsides retain their normal vegetation.
    bool Crop(double X,double Y);
    bool Clearing(double X,double Y);
    FVector WalkingPoint(bool Farm);
    FTransform Overview(bool Farm);
}
