#pragma once
#include "ValleyAir.h"

namespace ValleyAir
{
    // Axis-aligned envelope, entirely SI/NED. Porosity 0 is a solid building;
    // 1 passes the wind unchanged. Trees/canopy cells normally lie in between.
    struct FFlowObstacle
    {
        FVector CentreNED=FVector::ZeroVector;
        FVector HalfSize=FVector::ZeroVector;
        double Porosity=.35;
        uint32 Seed=0;
    };
    // Install/remove on the game thread while the scenery is being prepared.
    // Sampling is read-only; it performs no traces and no full obstacle scan.
    void SetFlowObstacles(const TArray<FFlowObstacle>& Obstacles);
    void ClearFlowObstacles();
    const TArray<FFlowObstacle>& GetFlowObstacles();

    struct FLocalFlow
    {
        FVector MeanDeltaNED=FVector::ZeroVector;
        FVector TurbulenceNED=FVector::ZeroVector;
        double Shelter=0.;
    };
    FLocalFlow SampleLocalFlow(const FVector& PositionNED,double Seconds,
        const FWeatherSettings& Weather,const FVector& UndisturbedFlow);
}
