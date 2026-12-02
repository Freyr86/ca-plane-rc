#pragma once
#include "Widgets/SCompoundWidget.h"
#include "ChallengeCourse.h"

class SBox;
class SVerticalBox;

class SChallengeCourseEditor : public SCompoundWidget
{
public:
    SLATE_BEGIN_ARGS(SChallengeCourseEditor) : _Library(nullptr), _Fullscreen(false) {}
        SLATE_ARGUMENT(FChallengeLibrary*,Library)
        SLATE_ARGUMENT(TSharedPtr<SWidget>,Map)
        SLATE_ARGUMENT(bool,Fullscreen)
        SLATE_ARGUMENT(TSharedPtr<SWidget>,BottomTools)
        SLATE_ARGUMENT(FString,Filename)
        SLATE_ARGUMENT(TFunction<void(const FChallengeCourse&)>,OnStartCourse)
        SLATE_ARGUMENT(TFunction<void()>,OnClose)
        SLATE_ARGUMENT(TFunction<void()>,OnChanged)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args);
    const FChallengeCourse& GetDraft() const {return Draft;}
    int32 SelectedPoint() const {return Selected;}
    bool IsPlacing() const {return bPlacing && Pending==EPending::None;}
    bool IsDirty() const;
    void MapClick(FVector Position);
    void SelectPoint(int32 Index);
    void BeginPointDrag(int32 Index);
    void DragPoint(FVector Position);
    void EndPointDrag(bool Commit=true);
    void RequestClose();

private:
    enum class EPending { None,New,Load,Close,Delete };
    struct FSnapshot {FChallengeCourse Course; int32 Selected=INDEX_NONE;};
    FChallengeLibrary OwnLibrary;
    FChallengeLibrary* Library=nullptr;
    FString Filename,Message,PendingId;
    FChallengeCourse Draft,Baseline;
    int32 Selected=INDEX_NONE;
    bool bPlacing=true,bDragging=false,bSlidingRadius=false,bSlidingCeiling=false,bEditingName=false;
    bool bSlidingOpacity[2]={false,false};
    bool bFullscreen=false,bPanelCollapsed=false;
    TArray<FSnapshot> Undo;
    EPending Pending=EPending::None;
    TSharedPtr<SBox> Panel;
    TSharedPtr<SVerticalBox> PointRows;
    TArray<TSharedPtr<FString>> SavedIds;
    TFunction<void(const FChallengeCourse&)> StartCourse;
    TFunction<void()> Close,Changed;
    void BuildPanel();
    void BuildPoints();
    void Notify();
    void Remember();
    void UndoEdit();
    void NewDraft();
    void Request(EPending Action,const FString& Id=FString());
    void PerformPending();
    bool SaveDraft();
    void RemovePoint();
    void Reorder(int32 Step);
    void SetRadius(double Meters);
    void SetCeiling(double Meters);
    void SetShowMarkers(bool Show);
    void SetCylinderFill(bool Show);
    void SetCylinderColour(int32 Index);
    void SetOpacity(bool Active,double Percent);
    FString Status() const;
};
