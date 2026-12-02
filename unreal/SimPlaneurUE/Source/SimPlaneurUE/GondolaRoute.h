#pragma once
#include "CoreMinimal.h"

// Static scenery geometry, in Unreal centimetres. No transport simulation.
namespace Gondola
{
    extern const FVector2D Departure,Arrival,Forward,Right;
    extern const FVector2D PatchMin,PatchMax;
    constexpr double TerrainStep=250.,OuterTerrainStep=2500.;
    constexpr double TrackOffset=260.,CabinDrop=420.;
    constexpr double LineCabinClearance=350.;

    struct FStation
    {
        FVector2D Centre,Forward,Right;
        double FloorZ=0.,CableZ=0.;
        FVector Point(double Ahead,double Side,double AboveFloor=0.) const
        { return FVector(Centre+Forward*Ahead+Right*Side,FloorZ+AboveFloor); }
    };
    struct FSupport
    {
        FVector Ground,Cable;
        double T=0.;
        bool IsStation=false;
    };

    const FStation& Station(int32 Index);
    FVector2D Local(int32 StationIndex,float X,float Y);
    // Grade only the two station pads. Natural must be the unmodified height.
    float Height(float X,float Y,float Natural);
    // Vertex and triangle heights match the 2.5 m patch, including its snapped
    // 25 m boundary. Outside it, use the surrounding 25 m mountain triangles.
    float VertexHeight(float X,float Y);
    float SurfaceHeight(float X,float Y);
    bool Footprint(float X,float Y);
    bool Clearing(float X,float Y);
    bool InPatch(float X,float Y);

    // First/last entries are bullwheel centres; entries 1 and Num-2 are
    // horizontal station exit guides (also IsStation). Six pylons lie between.
    // Side=-1/+1 selects the descending/ascending cable strand.
    const TArray<FSupport>& Route();
    FVector CablePoint(int32 Span,double T,int32 Side=1);
    FVector CableTangent(int32 Span,double T,int32 Side=1);
    double SpanSag(int32 Span);
    FVector CabinAttachment();
    constexpr int32 CabinSpan=4;
    constexpr double CabinT=.5;
    double RequiredCabinClearance(float X,float Y);
}
