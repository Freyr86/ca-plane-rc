#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WindFarmPOI.generated.h"

class UProceduralMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class ASlopeFlightPawn;

// Three wind-driven machines, sharing the weather clock and night beacon phase.
// Terrain, access track and map locations come from the same POISites layout.
UCLASS()
class SIMPLANEURUE_API AWindFarmPOI : public AActor
{
    GENERATED_BODY()
public:
    AWindFarmPOI();
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void Tick(float DeltaSeconds) override;
    double BeaconIntensity() const {return BeaconLevel;}
    bool BeaconLit() const {return BeaconLevel>.2;}
    // Leave enough of the steady flash for the deferred screenshot/render frame.
    bool BeaconCaptureReady() const {return BeaconLevel>.9 && BeaconPhase<.40;}
    double RotorRPM() const {return CurrentRPM;}
    FVector TurbineHub(int32 Index) const;
    static constexpr double HubHeightCm=7200.;
    static constexpr double RotorRadiusCm=3500.;
private:
    struct FMachine
    {
        TWeakObjectPtr<USceneComponent> Yaw;
        TWeakObjectPtr<UProceduralMeshComponent> Rotor;
        TWeakObjectPtr<UProceduralMeshComponent> Beacon;
        TWeakObjectPtr<UProceduralMeshComponent> BeaconHalo;
        TWeakObjectPtr<UMaterialInstanceDynamic> Glow;
        TWeakObjectPtr<UPointLightComponent> Light;
        FVector Foot=FVector::ZeroVector;
        double Angle=0.,Bearing=0.;
    };
    TArray<FMachine> Machines;
    TWeakObjectPtr<ASlopeFlightPawn> Pilot;
    double PreviousWeatherSeconds=-1.,CurrentRPM=0.,BeaconLevel=0.,BeaconPhase=0.;
    void BuildSite();
};
