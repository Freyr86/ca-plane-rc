#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FarmPOI.generated.h"

class USceneComponent;
class UMaterialInstanceDynamic;

// A permanent exploration landmark. Wheat is visual vegetation, while the
// site's heat source is sampled by the common atmospheric model.
UCLASS()
class SIMPLANEURUE_API AFarmPOI : public AActor
{
    GENERATED_BODY()
public:
    AFarmPOI();
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void Tick(float DeltaSeconds) override;
    int32 WheatStems() const {return StemCount;}
    double PumpAngleDegrees() const {return RotorAngle;}
    double PumpRPM() const {return RotorSpeed/6.;}
    FVector BarnPosition() const {return BarnCentre;}

private:
    UPROPERTY(Transient) TObjectPtr<USceneComponent> PumpYaw;
    UPROPERTY(Transient) TObjectPtr<USceneComponent> PumpRotor;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> WheatMaterial;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> DistantWheatMaterial;
    int32 StemCount=0;
    double RotorAngle=0.,RotorSpeed=0.,YawDegrees=0.;
    double LastWeatherSeconds=-1.;
    FVector BarnCentre=FVector::ZeroVector;
    void BuildBarn();
    void BuildField();
    void BuildPump();
    void UpdateWheatWeather(double WeatherSeconds);
};
