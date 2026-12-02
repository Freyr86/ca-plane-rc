#pragma once
#include "Widgets/SLeafWidget.h"
#include "Styling/SlateBrush.h"

class ASlopeFlightPawn;
class AFlightMapCapture;
class SChallengeCourseEditor;

class SFlightMap : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SFlightMap) : _Tall(false) {} SLATE_ARGUMENT(ASlopeFlightPawn*, Plane) SLATE_ARGUMENT(bool,Tall) SLATE_END_ARGS()
    void Construct(const FArguments& Args);
    virtual ~SFlightMap();
    void Tick(const FGeometry&,double,float) override;
    void FocusOn(FVector2D PositionMeters,double WidthMeters);
    void Refresh();
    void SetChallengeEditor(TWeakPtr<SChallengeCourseEditor> Editor) { CourseEditor=Editor; }
    void Zoom(double Factor, FVector2D Anchor);
    void Recenter();
    FString Coordinates() const;
    FVector2D ViewCentre() const { return Centre; }
    double ViewSpan() const { return Span; }
    FVector2D ComputeDesiredSize(float) const override { return {660,bTall?390.:305.}; }
    int32 OnPaint(const FPaintArgs&,const FGeometry&,const FSlateRect&,FSlateWindowElementList&,int32,const FWidgetStyle&,bool) const override;
    FReply OnMouseWheel(const FGeometry&,const FPointerEvent&) override;
    FReply OnMouseButtonDown(const FGeometry&,const FPointerEvent&) override;
    FReply OnMouseButtonUp(const FGeometry&,const FPointerEvent&) override;
    FReply OnMouseMove(const FGeometry&,const FPointerEvent&) override;
    void OnMouseCaptureLost(const FCaptureLostEvent&) override;
private:
    TWeakObjectPtr<ASlopeFlightPawn> Plane;
    TWeakObjectPtr<AFlightMapCapture> Capture;
    TWeakPtr<SChallengeCourseEditor> CourseEditor;
    FSlateBrush MapBrush;
    FVector2D Centre, CursorLocal, DragStart, PressStart;
    FVector2D RequestedCentre=FVector2D(MAX_dbl,MAX_dbl);
    double RequestedSpan=0.,RequestedAspect=0.,CaptureAt=0.,LastCapture=0.;
    bool bHasCursor=false,bTall=false,bDragged=false,bRightDrag=false,bPending=true;
    int32 DragPoint=INDEX_NONE;
    double Span=3000.; // Width in metres. World X points north, Y east.
    FVector2D WorldAt(FVector2D Local) const;
    FVector GroundAt(FVector2D Local) const;
    int32 PointAt(FVector2D Local) const;
    void ClampView();
};
