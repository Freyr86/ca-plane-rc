#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ValleyNature.generated.h"

class UProceduralMeshComponent;

namespace ValleyNature
{
    enum class EKind : uint8 { Flowers, Wildlife, Birds, Shore };
    struct FLandmark
    {
        FName Id;
        FString Name;
        FVector2D Position; // Unreal centimetres; shared by scenery and map.
        EKind Kind=EKind::Flowers;
    };
    const TArray<FLandmark>& Landmarks();
    FVector Ground(float X,float Y);
    // Local flower clearings: full cover within 9 m, smoothly zero at 18 m.
    float FlowerCover(float X,float Y);

    // A conservative visibility gate: the entire encounter must be behind the
    // camera, and clear of camera, pilot and aircraft before its presence changes.
    bool CanChangePresence(FVector Centre,double Radius,FVector Eye,FVector Forward,FVector Pilot,FVector Aircraft);
    struct FEncounterSchedule
    {
        struct FSlot {bool Active=false; double ExpiresAt=0.,AvailableAt=0.;};
        FSlot Slots[4];
        double NextAt=0.;
        int32 Started=0,Retired=0;
        void Reset(FRandomStream& Random);
        int32 Occupancy() const;
        bool CanTry(double Now) const;
        bool Activate(int32 Group,double Now,FRandomStream& Random);
        void Retire(int32 Group,double Now,FRandomStream& Random);
    };
    struct FEncounterDebug
    {
        int32 Seed=0,PooledAnimals=0,PooledBirds=0,ActiveGroups=0,ActiveAnimals=0,ActiveBirds=0,Started=0,Retired=0;
        double Seconds=0.,NextAt=0.;
        bool Paused=true;
        TArray<FVector> VisiblePositions;
    };
}

// A deliberately small population. Foliage is instanced and distance culled;
// only three gliding birds, two ducks and four heads need animation updates.
UCLASS()
class SIMPLANEURUE_API AValleyNature : public AActor
{
    GENERATED_BODY()
public:
    AValleyNature();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    ValleyNature::FEncounterDebug GetEncounterDebug() const;
#if !UE_BUILD_SHIPPING
    bool VerifyEncountersForProof(FString& Failure);
#endif
private:
    struct FAnimal
    {
        TWeakObjectPtr<USceneComponent> Root;
        TWeakObjectPtr<UProceduralMeshComponent> Body;
        TWeakObjectPtr<UProceduralMeshComponent> Head;
        FVector Centre;
        float Bearing=0,Phase=0;
        int32 Group=0;
        bool Duck=false,Visible=false;
    };
    struct FBird
    {
        TWeakObjectPtr<UProceduralMeshComponent> Mesh;
        FVector Centre;
        double Radius=0,Phase=0,Rate=0;
        bool Visible=false;
    };
    TArray<FAnimal> Animals;
    TArray<FBird> Birds;
    struct FEncounter {FVector Centre=FVector::ZeroVector; double Radius=0.; int32 Count=0;};
    FEncounter Encounters[4];
    ValleyNature::FEncounterSchedule Schedule;
    FRandomStream EncounterRandom;
    int32 EncounterSeed=0;
    double EncounterSeconds=0.,CheckAt=0.,StableViewSeconds=0.;
    FVector LastEye=FVector::ZeroVector,LastForward=FVector::ForwardVector;
    bool bEncounterPaused=true,bHaveGameView=false;
    void BuildFlora();
    void BuildAnimals();
    bool FindEncounter(int32 Group,FVector Eye,FVector Forward,FVector Pilot,FVector Aircraft);
    void SetEncounterVisible(int32 Group,bool Visible);
    void UpdateEncounters(double Dt,FVector Eye,FVector Forward,FVector Pilot,FVector Aircraft,bool MenuOpen,bool Stable=true);
    void AnimateAnimals();
};
