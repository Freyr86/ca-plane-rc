#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FlightMapCapture.generated.h"

class USceneCaptureComponent2D;
class UTextureRenderTarget2D;

// One on-demand orthographic view of the current scene. No second world and
// no persistent screenshot that can become stale after scenery changes.
UCLASS()
class SIMPLANEURUE_API AFlightMapCapture : public AActor
{
    GENERATED_BODY()
public:
    AFlightMapCapture();
    void Capture(FVector2D CentreMeters,double SpanMeters,double Aspect);
    UTextureRenderTarget2D* Texture() const { return Target; }
    FVector2D Centre() const { return CapturedCentre; }
    double Span() const { return CapturedSpan; }
    double Aspect() const { return CapturedAspect; }
    bool Ready() const { return CapturedSpan>0.; }
private:
    UPROPERTY() TObjectPtr<USceneCaptureComponent2D> Camera;
    UPROPERTY() TObjectPtr<UTextureRenderTarget2D> Target;
    FVector2D CapturedCentre=FVector2D::ZeroVector;
    double CapturedSpan=0.,CapturedAspect=1.;
};
