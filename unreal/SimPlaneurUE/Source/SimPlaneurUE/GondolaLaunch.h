#pragma once
#include "CoreMinimal.h"

// Flight site beside the upper terminal, in Unreal centimetres.
namespace GondolaLaunch
{
    extern const FVector2D Pilot,Forward,Right,Sock,Bench,AccessStart,AccessEnd;
    extern const float Heading;
    inline FVector2D Point(double Ahead,double Side) { return Pilot+Forward*Ahead+Right*Side; }

    // Apply after station grading. Datums use original relief only, so callers
    // may safely reach this function through Gondola::SurfaceHeight().
    float Height(float X,float Y,float Existing);
    float SurfaceBlend(float X,float Y);
    bool Clearing(float X,float Y);
    bool ShortGrass(float X,float Y);
    bool Footprint(float X,float Y);
    FVector Ground(float X,float Y);
}
