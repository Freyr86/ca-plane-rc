#pragma once
#include "CoreMinimal.h"

// Positions, radius and ceiling are world centimetres. A zero ceiling is open.
struct FChallengePoint
{
    FVector Centre=FVector::ZeroVector;
    double RadiusCm=10000.;
    double CeilingCm=0.;
    bool Contains(const FVector& Position) const;
};

struct FChallengeCourse
{
    FString Id,Name;
    TArray<FChallengePoint> Points;
    double BestSeconds=0.;
    bool bShowMarkers=true,bShowCylinderFill=true;
    int32 CylinderColour=0;
    double ActiveOpacity=.14,OtherOpacity=.07; // Fractions in [0,1]; zero hides the zone.
    static FChallengeCourse New();
    bool Valid(FString* Why=nullptr) const;
    bool SameLayout(const FChallengeCourse& Other) const;
    bool SameAppearance(const FChallengeCourse& Other) const;
    double DistanceMeters() const;
};

struct FChallengeLibrary
{
    TArray<FChallengeCourse> Courses;
    static FString DefaultPath();
    bool Load(const FString& Path,FString* Why=nullptr);
    bool Save(const FString& Path,FString* Why=nullptr) const;
    const FChallengeCourse* Find(const FString& Id) const;
    bool Upsert(const FChallengeCourse& Course,FString* Why=nullptr);
    bool Remove(const FString& Id);
    bool Record(const FString& Id,double Seconds);
    // Prefer this overload: an old run cannot become the record of an edited route.
    bool Record(const FChallengeCourse& Course,double Seconds);
};

struct FChallengeRun
{
    enum class EState { Idle, Ready, Racing, Finished, Invalid };
    EState State=EState::Idle;
    FChallengeCourse Course; // Immutable route snapshot until Arm is called again.
    int32 NextPoint=0,Signals=0;
    double Elapsed=0.;
    TArray<double> Splits;
    FString Reason;
    void Arm(const FChallengeCourse& InCourse);
    bool Active() const {return State==EState::Ready || State==EState::Racing;}
    void Invalidate(const FString& Why);
    double Time() const {return Elapsed;}
    // Call only for actual flying simulation steps. No clock runs in menus.
    // Start: leave the first cylinder. Other points: enter in order.
    void Step(const FVector& Before,const FVector& After,double Dt);
    void Step(const FChallengeCourse& Expected,const FVector& Before,const FVector& After,double Dt);
};

namespace ChallengeCourse
{
    constexpr int32 MaxPoints=32,MaxCourses=64;
    constexpr double MapLimitCm=560000.,MinRadiusCm=500.,MaxRadiusCm=100000.;
    int32 ColourCount();
    FLinearColor Colour(int32 Index);
    FString ColourName(int32 Index);
    FString FormatTime(double Seconds);
    FString PointLabel(int32 Index,int32 Count);
}
