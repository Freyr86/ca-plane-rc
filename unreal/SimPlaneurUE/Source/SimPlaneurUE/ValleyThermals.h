#pragma once
#include "ValleyAir.h"

namespace ValleyAir
{
    struct FThermalAir
    {
        double LiftMps=0.;
        FVector TurbulenceNED=FVector::ZeroVector;
    };

    // Metres, north/east/down; pure sampling, including negative/history times.
    // Includes solar/land-cover strength and ground attenuation exactly once.
    FThermalAir SampleThermals(const FVector& PositionNED,double Seconds,const FWeatherSettings& Weather);

    // The dry wheat field supplies the source of its existing 450 m grid cell.
    // It uses the same emissions, transport and sunlight gates as every source.
    FIntPoint FarmThermalCell();

    enum class EThermalPhase : uint8 { Dormant,Growing,Feeding,Detached,Dissipating };
    struct FThermalEventInfo
    {
        bool Valid=false,WaterSource=false;
        EThermalPhase Phase=EThermalPhase::Dormant;
        FVector2D SourceMeters=FVector2D::ZeroVector;
        FVector CentreNED=FVector::ZeroVector;
        double BirthSeconds=0.,DetachSeconds=0.,EndSeconds=0.;
        double SourceAltitudeMeters=0.,MixingTopMetersMSL=0.,CoreRadiusMeters=0.;
        double SourceHeating=0.,PeakLiftMps=0.,Envelope=0.;
    };
    // Diagnostic of one reproducible emission, useful for pilot scenarios and
    // tests. Cell size is 450 m. Event indices may be negative.
    FThermalEventInfo DescribeThermalEvent(FIntPoint Cell,int64 EventIndex,double Seconds,
        const FWeatherSettings& Weather,double HeightAboveSourceMeters=60.);
    FThermalAir SampleThermalEvent(FIntPoint Cell,int64 EventIndex,const FVector& PositionNED,
        double Seconds,const FWeatherSettings& Weather);

    struct FThermalQueryStats
    {
        int32 CellsVisited=0,SourcesInHalo=0,EventsEvaluated=0,ProfilesEvaluated=0;
    };
    FThermalAir SampleThermalsMeasured(const FVector& PositionNED,double Seconds,
        const FWeatherSettings& Weather,FThermalQueryStats& Stats);
}
