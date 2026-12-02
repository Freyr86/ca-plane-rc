#include "ChallengeCourseEditor.h"
#include "Styling/CoreStyle.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SSpinBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    const FLinearColor Ink(.009f,.078f,.076f),Paper(1.f,.886f,.65f),Sand(.91f,.76f,.49f),Gold(.91f,.63f,.29f),Coral(.85f,.142f,.077f);
    FText Text(const FString& S) {return FText::FromString(S);}
    TSharedRef<STextBlock> Label(const FString& S,int32 Size=11,FLinearColor Colour=Ink)
    {return SNew(STextBlock).Text(Text(S)).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"),Size)).ColorAndOpacity(Colour).AutoWrapText(true);}
    const FButtonStyle& ButtonStyle(bool Primary=false)
    {
        static const auto Make=[](FLinearColor C)
        {
            FButtonStyle S; S.SetNormal(FSlateColorBrush(C)).SetHovered(FSlateColorBrush(Gold)).SetPressed(FSlateColorBrush(Sand));
            S.SetNormalPadding(FMargin(0)).SetPressedPadding(FMargin(0)); return S;
        };
        static const FButtonStyle Normal=Make(Sand),Main=Make(Coral); return Primary?Main:Normal;
    }
    const FSpinBoxStyle& NumberFieldStyle()
    {
        static const FSpinBoxStyle Field=[]{
            auto S=FCoreStyle::Get().GetWidgetStyle<FSpinBoxStyle>("SpinBox");
            S.SetBackgroundBrush(FSlateColorBrush(Sand)).SetHoveredBackgroundBrush(FSlateColorBrush(Gold))
                .SetActiveBackgroundBrush(FSlateColorBrush(Gold)).SetInactiveFillBrush(FSlateColorBrush(Sand))
                .SetHoveredFillBrush(FSlateColorBrush(Gold)).SetActiveFillBrush(FSlateColorBrush(Gold))
                .SetForegroundColor(Ink);
            S.ArrowsImage.TintColor=Ink;
            return S;
        }();
        return Field;
    }
    const FEditableTextBoxStyle& NameFieldStyle()
    {
        static const FEditableTextBoxStyle Field=[]{
            auto S=FCoreStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>("NormalEditableTextBox");
            S.SetBackgroundImageNormal(FSlateColorBrush(Sand)).SetBackgroundImageHovered(FSlateColorBrush(Gold))
                .SetBackgroundImageFocused(FSlateColorBrush(Paper)).SetBackgroundImageReadOnly(FSlateColorBrush(Sand))
                .SetForegroundColor(Ink).SetFocusedForegroundColor(Ink).SetReadOnlyForegroundColor(Ink)
                .SetPadding(FMargin(7,6));
            return S;
        }();
        return Field;
    }
    const FComboBoxStyle& LibraryStyle()
    {
        static const FComboBoxStyle Field=[]{
            auto S=FCoreStyle::Get().GetWidgetStyle<FComboBoxStyle>("ComboBox");
            S.ComboButtonStyle.SetButtonStyle(ButtonStyle()).SetMenuBorderBrush(FSlateColorBrush(Paper));
            S.ComboButtonStyle.DownArrowImage.TintColor=Ink;
            return S;
        }();
        return Field;
    }
    const FTableRowStyle& LibraryRowStyle()
    {
        static const FTableRowStyle Row=[]{
            auto S=FCoreStyle::Get().GetWidgetStyle<FTableRowStyle>("ComboBox.Row");
            S.SetEvenRowBackgroundBrush(FSlateColorBrush(Paper)).SetOddRowBackgroundBrush(FSlateColorBrush(Paper))
                .SetEvenRowBackgroundHoveredBrush(FSlateColorBrush(Gold)).SetOddRowBackgroundHoveredBrush(FSlateColorBrush(Gold))
                .SetActiveBrush(FSlateColorBrush(Sand)).SetInactiveBrush(FSlateColorBrush(Sand))
                .SetActiveHoveredBrush(FSlateColorBrush(Gold)).SetInactiveHoveredBrush(FSlateColorBrush(Gold))
                .SetTextColor(Ink).SetSelectedTextColor(Ink);
            return S;
        }();
        return Row;
    }
    TSharedRef<SButton> Button(FName Tag,const FString& S,TFunction<void()> Action,bool Primary=false)
    {
        return SNew(SButton).Tag(Tag).ButtonStyle(&ButtonStyle(Primary)).ContentPadding(FMargin(7,6))
            .OnClicked_Lambda([Action]{Action();return FReply::Handled();})
            [Label(S,11,Primary?Paper:Ink)];
    }
    TSharedRef<SButton> EnabledButton(FName Tag,const FString& S,TFunction<void()> Action,TFunction<bool()> Enabled)
    {
        auto B=Button(Tag,S,Action);
        B->SetEnabled(TAttribute<bool>::CreateLambda([Enabled]{return Enabled();}));
        return B;
    }
    // Opaque interaction surface: empty panel space must not place or zoom a
    // zone on the map below it. Controls still receive their events first.
    class SChallengePanelSurface : public SBorder
    {
    public:
        virtual FReply OnMouseButtonDown(const FGeometry&,const FPointerEvent&) override {return FReply::Handled();}
        virtual FReply OnMouseButtonUp(const FGeometry&,const FPointerEvent&) override {return FReply::Handled();}
        virtual FReply OnMouseButtonDoubleClick(const FGeometry&,const FPointerEvent&) override {return FReply::Handled();}
        virtual FReply OnMouseMove(const FGeometry&,const FPointerEvent&) override {return FReply::Handled();}
        virtual FReply OnMouseWheel(const FGeometry&,const FPointerEvent&) override {return FReply::Handled();}
    };
    const FSlateBrush* FloatingPanelBrush()
    {
        static const FSlateRoundedBoxBrush Brush(Paper,10.f,Ink,1.f);
        return &Brush;
    }
    const FSlateBrush* ColourChipBrush()
    {
        static const FSlateRoundedBoxBrush Brush(FLinearColor::White,9.f);
        return &Brush;
    }
    bool PositionOK(const FVector& P)
    {return FMath::IsFinite(P.X) && FMath::IsFinite(P.Y) && FMath::IsFinite(P.Z)
        && FMath::Abs(P.X)<=ChallengeCourse::MapLimitCm && FMath::Abs(P.Y)<=ChallengeCourse::MapLimitCm;}
}

void SChallengeCourseEditor::Construct(const FArguments& Args)
{
    Library=Args._Library?Args._Library:&OwnLibrary;
    Filename=Args._Filename.IsEmpty()?FChallengeLibrary::DefaultPath():Args._Filename;
    if(!Args._Library) Library->Load(Filename,&Message);
    StartCourse=Args._OnStartCourse; Close=Args._OnClose; Changed=Args._OnChanged;
    Draft=FChallengeCourse::New(); Baseline=Draft;
    bFullscreen=Args._Fullscreen;
    if(bFullscreen)
    {
        ChildSlot
        [SNew(SOverlay)
            +SOverlay::Slot()[Args._Map.IsValid()?Args._Map.ToSharedRef():SNullWidget::NullWidget]
            +SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Fill).Padding(24,64,24,116)
            [SNew(SBox).WidthOverride(310)
                .Visibility_Lambda([this]{return bPanelCollapsed?EVisibility::Collapsed:EVisibility::Visible;})
                [SNew(SChallengePanelSurface).BorderImage(FloatingPanelBrush()).Padding(12)
                    [SNew(SVerticalBox)
                        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,10)
                        [SNew(SHorizontalBox)
                            +SHorizontalBox::Slot().FillWidth(1.).VAlign(VAlign_Center)
                            [SNew(STextBlock).Text(Text(TEXT("ÉDITEUR DE PARCOURS")))
                                .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"),12)).ColorAndOpacity(Ink)]
                            +SHorizontalBox::Slot().AutoWidth().Padding(6,0,0,0)
                            [Button(TEXT("ChallengeCollapse"),TEXT("Réduire"),[this]{bPanelCollapsed=true;})]]
                        +SVerticalBox::Slot().FillHeight(1.)[SAssignNew(Panel,SBox)]]]]
            +SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(24,64,24,0)
            [SNew(SBox).Visibility_Lambda([this]{return bPanelCollapsed?EVisibility::Visible:EVisibility::Collapsed;})
                [Button(TEXT("ChallengeExpand"),TEXT("Modifier le parcours"),[this]{bPanelCollapsed=false;})]]
            +SOverlay::Slot().VAlign(VAlign_Bottom)
            [Args._BottomTools.IsValid()?Args._BottomTools.ToSharedRef():SNullWidget::NullWidget]
        ];
        BuildPanel();return;
    }
    ChildSlot
    [SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,6)
        [SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1.)[Button(TEXT("ChallengePlace"),TEXT("Ajouter des zones"),[this]{bPlacing=true;Notify();})]
            +SHorizontalBox::Slot().FillWidth(1.).Padding(5,0)[Button(TEXT("ChallengeSelect"),TEXT("Sélectionner / déplacer"),[this]{bPlacing=false;Notify();})]
            +SHorizontalBox::Slot().AutoWidth()[EnabledButton(TEXT("ChallengeUndo"),TEXT("Annuler le geste"),[this]{UndoEdit();},
                [this]{return !Undo.IsEmpty() && Pending==EPending::None;})]]
        +SVerticalBox::Slot().AutoHeight().Padding(0,0,0,5)
        [SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"),11)).ColorAndOpacity(Ink).AutoWrapText(true)
            .Text_Lambda([this]{return Text(bPlacing?TEXT("Ajout : clique sur la carte. Glisse une zone pour la déplacer ; glisse le fond pour déplacer la carte.")
                :TEXT("Sélection : clique sur une zone ou glisse-la. Molette pour zoomer ; glisser le fond pour parcourir la carte."));})]
        +SVerticalBox::Slot().AutoHeight()
        [SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1.)
            [SNew(SBox).HeightOverride(420)[Args._Map.IsValid()?Args._Map.ToSharedRef():SNullWidget::NullWidget]]
            +SHorizontalBox::Slot().AutoWidth().Padding(10,0,0,0)
            [SNew(SBox).WidthOverride(270).HeightOverride(420)[SAssignNew(Panel,SBox)]]]
        +SVerticalBox::Slot().AutoHeight().Padding(0,7,0,0)
        [SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"),11)).ColorAndOpacity(Ink).AutoWrapText(true)
            .Text_Lambda([this]{return Text(Status());})]
    ];
    BuildPanel();
}

bool SChallengeCourseEditor::IsDirty() const
{return Draft.Id!=Baseline.Id || Draft.Name!=Baseline.Name || !Draft.SameLayout(Baseline) || !Draft.SameAppearance(Baseline);}
void SChallengeCourseEditor::Notify() {if(Changed) Changed();}
void SChallengeCourseEditor::Remember()
{
    Undo.Add({Draft,Selected}); if(Undo.Num()>40) Undo.RemoveAt(0);
    Message.Empty(); Pending=EPending::None;
}
void SChallengeCourseEditor::UndoEdit()
{
    if(Undo.IsEmpty()) return;
    const auto Last=Undo.Pop(); Draft=Last.Course; Selected=Last.Selected;
    bDragging=false; Message=TEXT("Dernier geste annulé."); BuildPanel(); Notify();
}
void SChallengeCourseEditor::NewDraft()
{
    Draft=FChallengeCourse::New(); Baseline=Draft; Selected=INDEX_NONE; bPlacing=true; Undo.Empty();
    Message=TEXT("Pose le départ, les balises, puis l’arrivée."); BuildPanel(); Notify();
}

void SChallengeCourseEditor::BuildPanel()
{
    SavedIds.Empty(); for(const auto& C:Library->Courses) SavedIds.Add(MakeShared<FString>(C.Id));
    TSharedPtr<SVerticalBox> Body,Actions;
    Panel->SetContent(SNew(SVerticalBox)
        +SVerticalBox::Slot().FillHeight(1.)[SNew(SScrollBox)+SScrollBox::Slot()[SAssignNew(Body,SVerticalBox)]]
        +SVerticalBox::Slot().AutoHeight().Padding(0,6,0,0)[SAssignNew(Actions,SVerticalBox)]);
    auto Add=[&](TSharedRef<SWidget> W,float Gap=6.f){Body->AddSlot().AutoHeight().Padding(0,0,0,Gap)[W];};
    if(Pending!=EPending::None)
    {
        Add(Label(Pending==EPending::Delete?TEXT("Supprimer ce parcours enregistré, son record et les modifications en cours ?"):
            TEXT("Le brouillon n’est pas enregistré. Abandonner les modifications ?"),11,Coral));
        Add(SNew(SHorizontalBox)
            +SHorizontalBox::Slot()[Button(TEXT("ChallengeConfirm"),Pending==EPending::Delete?TEXT("Supprimer"):TEXT("Abandonner"),[this]{PerformPending();},true)]
            +SHorizontalBox::Slot().Padding(5,0,0,0)[Button(TEXT("ChallengeKeepEditing"),TEXT("Continuer l’édition"),[this]{Pending=EPending::None;BuildPanel();})]);
        return;
    }
    if(bFullscreen)
    {
        Add(SNew(SHorizontalBox)
            +SHorizontalBox::Slot().FillWidth(1.)
            [SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"))).Padding(2)
                .BorderBackgroundColor_Lambda([this]{return bPlacing?Coral:Paper;})
                [Button(TEXT("ChallengePlace"),TEXT("＋ Ajouter"),[this]{bPlacing=true;Notify();})]]
            +SHorizontalBox::Slot().FillWidth(1.).Padding(5,0,0,0)
            [SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"))).Padding(2)
                .BorderBackgroundColor_Lambda([this]{return bPlacing?Paper:Coral;})
                [Button(TEXT("ChallengeSelect"),TEXT("Sélectionner"),[this]{bPlacing=false;Notify();})]]);
        Add(EnabledButton(TEXT("ChallengeUndo"),TEXT("↶ Annuler le geste"),[this]{UndoEdit();},
            [this]{return !Undo.IsEmpty() && Pending==EPending::None;}));
        Add(SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"),10)).ColorAndOpacity(Ink).AutoWrapText(true)
            .Text_Lambda([this]{return Text(bPlacing?TEXT("Clique sur la carte pour ajouter. Glisse une zone pour la déplacer.")
                :TEXT("Clique sur une zone pour la régler, ou glisse-la pour la déplacer."));}),9);
    }
    Add(Label(TEXT("PARCOURS ENREGISTRÉS"),10));
    TSharedPtr<FString> CurrentId;
    for(const auto& Id:SavedIds) if(*Id==Draft.Id) {CurrentId=Id;break;}
    Add(SNew(SComboBox<TSharedPtr<FString>>).Tag(TEXT("ChallengeLibrary")).OptionsSource(&SavedIds)
        .ComboBoxStyle(&LibraryStyle()).ItemStyle(&LibraryRowStyle()).ForegroundColor(Ink).ContentPadding(FMargin(7,6))
        .InitiallySelectedItem(CurrentId)
        .OnGenerateWidget_Lambda([this](TSharedPtr<FString> Id)
        {const auto* C=Id?Library->Find(*Id):nullptr;return Label(C?C->Name:TEXT("Parcours"));})
        .OnSelectionChanged_Lambda([this](TSharedPtr<FString> Id,ESelectInfo::Type)
        {
            // Keyboard/gamepad validation also uses Direct. Initial selection
            // does not fire this delegate; Request ignores the current draft.
            if(Id) Request(EPending::Load,*Id);
        })
        [Label(CurrentId?Library->Find(*CurrentId)->Name:SavedIds.IsEmpty()?TEXT("Aucun parcours enregistré"):TEXT("Choisir un parcours…"))]);
    Add(SNew(SHorizontalBox)
        +SHorizontalBox::Slot()[Button(TEXT("ChallengeNew"),TEXT("Nouveau"),[this]{Request(EPending::New);})]
        +SHorizontalBox::Slot().Padding(5,0,0,0)[EnabledButton(TEXT("ChallengeDelete"),TEXT("Supprimer"),[this]{Request(EPending::Delete,Draft.Id);},
            [this]{return Library->Find(Draft.Id)!=nullptr;})]);
    Add(Label(TEXT("NOM DU PARCOURS"),10));
    Add(SNew(SEditableTextBox).Tag(TEXT("ChallengeName")).Style(&NameFieldStyle()).Text(Text(Draft.Name))
        .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"),12))
        .OnVerifyTextChanged_Lambda([](const FText& Value,FText& Error)
        {if(Value.ToString().Len()>64) {Error=Text(TEXT("64 caractères maximum."));return false;}return true;})
        .OnTextChanged_Lambda([this](const FText& Value)
        {
            const FString Name=Value.ToString().Left(64);
            if(Name!=Draft.Name)
            {if(!bEditingName) {Remember();bEditingName=true;} Draft.Name=Name;Notify();}
        })
        .OnTextCommitted_Lambda([this](const FText&,ETextCommit::Type)
        {Draft.Name=Draft.Name.TrimStartAndEnd();bEditingName=false;Notify();}));
    Add(Label(TEXT("AFFICHAGE DU PARCOURS"),10));
    auto Toggle=[&](FName ToggleTag,const TCHAR* Caption,TFunction<bool()> Value,TFunction<void()> Change,TAttribute<bool> Enabled)
    {
        return SNew(SButton).Tag(ToggleTag).ButtonStyle(&ButtonStyle()).ContentPadding(FMargin(7,6)).IsEnabled(Enabled)
            .OnClicked_Lambda([Change]{Change();return FReply::Handled();})
            [SNew(SHorizontalBox)
                +SHorizontalBox::Slot().FillWidth(1.).VAlign(VAlign_Center)[Label(Caption,11)]
                +SHorizontalBox::Slot().AutoWidth().Padding(7,0,0,0).VAlign(VAlign_Center)
                [SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"),11)).ColorAndOpacity(Ink)
                    .Text_Lambda([Value]{return Text(Value()?TEXT("Oui"):TEXT("Non"));})]];
    };
    Add(Toggle(TEXT("ChallengeShowMarkers"),TEXT("Afficher les zones en vol"),
        [this]{return Draft.bShowMarkers;},[this]{SetShowMarkers(!Draft.bShowMarkers);},true));
    Add(Toggle(TEXT("ChallengeCylinderFill"),TEXT("Cylindres transparents"),
        [this]{return Draft.bShowCylinderFill;},[this]{SetCylinderFill(!Draft.bShowCylinderFill);},
        TAttribute<bool>::CreateLambda([this]{return Draft.bShowMarkers;})));
    for(int32 Index=0;Index<2;++Index)
    {
        Add(Label(Index==0?TEXT("OPACITÉ · ZONE À FRANCHIR (%)"):TEXT("OPACITÉ · AUTRES ZONES (%)"),10));
        Add(SNew(SSpinBox<double>).Tag(Index==0?TEXT("ChallengeActiveOpacity"):TEXT("ChallengeOtherOpacity"))
            .Style(&NumberFieldStyle()).MinValue(0.).MaxValue(100.).Delta(1.)
            .Value_Lambda([this,Index]{return (Index==0?Draft.ActiveOpacity:Draft.OtherOpacity)*100.;})
            .IsEnabled_Lambda([this]{return Draft.bShowMarkers;})
            .OnBeginSliderMovement_Lambda([this,Index]{Remember();bSlidingOpacity[Index]=true;})
            .OnValueChanged_Lambda([this,Index](double Percent){if(bSlidingOpacity[Index]) SetOpacity(Index==0,Percent);})
            .OnValueCommitted_Lambda([this,Index](double Percent,ETextCommit::Type){SetOpacity(Index==0,Percent);})
            .OnEndSliderMovement_Lambda([this,Index](double){bSlidingOpacity[Index]=false;Notify();}));
    }
    Add(Label(TEXT("0 % masque la zone en vol."),10));
    Add(SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"),10)).ColorAndOpacity(Ink)
        .Text_Lambda([this]{return Text(TEXT("COULEUR DES ZONES · ")+ChallengeCourse::ColourName(Draft.CylinderColour));}));
    for(int32 First=0;First<ChallengeCourse::ColourCount();First+=4)
    {
        auto Row=SNew(SHorizontalBox);
        for(int32 Index=First;Index<FMath::Min(First+4,ChallengeCourse::ColourCount());++Index)
        {
            const FString Name=ChallengeCourse::ColourName(Index);
            Row->AddSlot().FillWidth(1.).Padding(Index==First?0.f:3.f,0,0,0)
            [SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"))).Padding(2)
                .BorderBackgroundColor_Lambda([this,Index]{return Draft.CylinderColour==Index?Ink:Paper;})
                [SNew(SButton).Tag(FName(*FString::Printf(TEXT("ChallengeColour%d"),Index)))
                    .ButtonStyle(&ButtonStyle()).ContentPadding(FMargin(3,4))
                    .IsEnabled_Lambda([this]{return Draft.bShowMarkers;})
                    .ToolTipText(Text(Name))
                    .OnClicked_Lambda([this,Index]{SetCylinderColour(Index);return FReply::Handled();})
                    [SNew(SVerticalBox)
                        +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
                        [SNew(SBox).WidthOverride(18).HeightOverride(18)
                            [SNew(SBorder).BorderImage(ColourChipBrush()).BorderBackgroundColor(ChallengeCourse::Colour(Index)).Padding(0)]]
                        +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0,3,0,0)[Label(Name,10)]]]];
        }
        Add(Row,3);
    }
    Add(Label(TEXT("Les zones restent modifiables sur la carte, même si elles sont masquées en vol."),10),9);
    Add(SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"),11)).ColorAndOpacity(Ink)
        .Text_Lambda([this]{return Text(FString::Printf(TEXT("%d zones · %.2f km entre centres%s"),Draft.Points.Num(),Draft.DistanceMeters()*.001,
            IsDirty()?TEXT(" · modifié"):TEXT("")));}));
    Add(SNew(SBox).MaxDesiredHeight(112)[SNew(SScrollBox)+SScrollBox::Slot()[SAssignNew(PointRows,SVerticalBox)]]);
    BuildPoints();
    Add(SNew(SHorizontalBox)
        +SHorizontalBox::Slot()[EnabledButton(TEXT("ChallengeEarlier"),TEXT("↑ Avant"),[this]{Reorder(-1);},[this]{return Selected>0;})]
        +SHorizontalBox::Slot().Padding(4,0)[EnabledButton(TEXT("ChallengeLater"),TEXT("↓ Après"),[this]{Reorder(1);},
            [this]{return Selected>=0 && Selected<Draft.Points.Num()-1;})]
        +SHorizontalBox::Slot()[EnabledButton(TEXT("ChallengeRemovePoint"),TEXT("Retirer"),[this]{RemovePoint();},
            [this]{return Draft.Points.IsValidIndex(Selected);})]);
    Add(Label(TEXT("RAYON DE LA ZONE · MÈTRES"),10));
    Add(SNew(SSpinBox<double>).Tag(TEXT("ChallengeRadius")).Style(&NumberFieldStyle())
        .MinValue(ChallengeCourse::MinRadiusCm*.01).MaxValue(ChallengeCourse::MaxRadiusCm*.01).Delta(1.)
        .Value_Lambda([this]{return Draft.Points.IsValidIndex(Selected)?Draft.Points[Selected].RadiusCm*.01:100.;})
        .IsEnabled_Lambda([this]{return Draft.Points.IsValidIndex(Selected);})
        .OnBeginSliderMovement_Lambda([this]{Remember();bSlidingRadius=true;})
        .OnValueChanged_Lambda([this](double V){if(bSlidingRadius) SetRadius(V);})
        .OnValueCommitted_Lambda([this](double V,ETextCommit::Type){SetRadius(V);})
        .OnEndSliderMovement_Lambda([this](double){bSlidingRadius=false;Notify();}));
    Add(Label(TEXT("PLAFOND AU-DESSUS DU SOL AU CENTRE · MÈTRES"),10));
    Add(SNew(SSpinBox<double>).Tag(TEXT("ChallengeCeiling")).Style(&NumberFieldStyle()).MinValue(0.).MaxValue(3000.).Delta(25.)
        .Value_Lambda([this]{return Draft.Points.IsValidIndex(Selected)?Draft.Points[Selected].CeilingCm*.01:0.;})
        .IsEnabled_Lambda([this]{return Draft.Points.IsValidIndex(Selected);})
        .OnBeginSliderMovement_Lambda([this]{Remember();bSlidingCeiling=true;})
        .OnValueChanged_Lambda([this](double V){if(bSlidingCeiling) SetCeiling(V);})
        .OnValueCommitted_Lambda([this](double V,ETextCommit::Type){SetCeiling(V);})
        .OnEndSliderMovement_Lambda([this](double){bSlidingCeiling=false;Notify();}));
    Add(Label(TEXT("0 = sans plafond. La hauteur est mesurée au centre ; le plafond reste horizontal."),10));
    Add(Label(TEXT("Départ : sortir du premier cercle. Balises puis arrivée : entrer dans les cercles dans l’ordre."),10));
    Actions->AddSlot().AutoHeight().Padding(0,0,0,5)[SNew(SHorizontalBox)
        +SHorizontalBox::Slot()[Button(TEXT("ChallengeSave"),TEXT("Enregistrer"),[this]{SaveDraft();})]
        +SHorizontalBox::Slot().Padding(5,0,0,0)[Button(TEXT("ChallengeStart"),TEXT("Préparer la course"),[this]
        {
            const auto KeepAlive=SharedThis(this);
            if(SaveDraft() && StartCourse) {const FChallengeCourse Snapshot=Draft;StartCourse(Snapshot);}
        },true)]];
    Actions->AddSlot().AutoHeight()[Button(TEXT("ChallengeClose"),TEXT("Fermer l’éditeur"),[this]{RequestClose();})];
    if(bFullscreen)
        Actions->AddSlot().AutoHeight().Padding(0,7,0,0)
        [SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"),10)).ColorAndOpacity(Ink).AutoWrapText(true)
            .Text_Lambda([this]{return Text(Status());})];
}

void SChallengeCourseEditor::BuildPoints()
{
    if(!PointRows.IsValid()) return;
    PointRows->ClearChildren();
    for(int32 I=0;I<Draft.Points.Num();++I)
        PointRows->AddSlot().AutoHeight().Padding(0,0,0,2)
        [SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
            .BorderBackgroundColor_Lambda([this,I]{return I==Selected?Coral:Paper;}).Padding(2)
            [Button(FName(*FString::Printf(TEXT("ChallengePoint%d"),I)),FString::Printf(TEXT("%02d  ·  %s"),I+1,*ChallengeCourse::PointLabel(I,Draft.Points.Num())),
                [this,I]{SelectPoint(I);})]];
}
void SChallengeCourseEditor::MapClick(FVector P)
{
    if(!IsPlacing() || !PositionOK(P)) return;
    if(Draft.Points.Num()>=ChallengeCourse::MaxPoints) {Message=TEXT("Maximum : 32 zones par parcours.");return;}
    Remember(); FChallengePoint Point; Point.Centre=P;
    if(Draft.Points.IsValidIndex(Selected)) {Point.RadiusCm=Draft.Points[Selected].RadiusCm;Point.CeilingCm=Draft.Points[Selected].CeilingCm;}
    Selected=Draft.Points.Add(Point); BuildPoints(); Notify();
}
void SChallengeCourseEditor::SelectPoint(int32 Index)
{if(Pending==EPending::None && Draft.Points.IsValidIndex(Index)) {Selected=Index;Notify();}}
void SChallengeCourseEditor::BeginPointDrag(int32 Index)
{
    if(Pending!=EPending::None || !Draft.Points.IsValidIndex(Index)) return;
    SelectPoint(Index); Remember(); bDragging=true;
}
void SChallengeCourseEditor::DragPoint(FVector P)
{if(bDragging && Draft.Points.IsValidIndex(Selected) && PositionOK(P)) {Draft.Points[Selected].Centre=P;Notify();}}
void SChallengeCourseEditor::EndPointDrag(bool Commit)
{
    if(!bDragging) return;
    if(!Undo.IsEmpty())
    {
        if(!Commit) {const auto Previous=Undo.Pop();Draft=Previous.Course;Selected=Previous.Selected;}
        else if(Draft.SameLayout(Undo.Last().Course) && Draft.SameAppearance(Undo.Last().Course)) Undo.Pop();
    }
    bDragging=false; Notify();
}
void SChallengeCourseEditor::RemovePoint()
{
    if(!Draft.Points.IsValidIndex(Selected)) return;
    Remember();Draft.Points.RemoveAt(Selected);Selected=FMath::Min(Selected,Draft.Points.Num()-1);BuildPoints();Notify();
}
void SChallengeCourseEditor::Reorder(int32 Step)
{
    if(!Draft.Points.IsValidIndex(Selected) || !Draft.Points.IsValidIndex(Selected+Step)) return;
    Remember();Draft.Points.Swap(Selected,Selected+Step);Selected+=Step;BuildPoints();Notify();
}
void SChallengeCourseEditor::SetRadius(double Meters)
{
    if(!Draft.Points.IsValidIndex(Selected) || !FMath::IsFinite(Meters)) return;
    const double Value=FMath::Clamp(Meters,ChallengeCourse::MinRadiusCm*.01,ChallengeCourse::MaxRadiusCm*.01)*100.;
    if(FMath::Abs(Draft.Points[Selected].RadiusCm-Value)<.01) return;
    if(!bSlidingRadius) Remember(); Draft.Points[Selected].RadiusCm=Value;Notify();
}
void SChallengeCourseEditor::SetCeiling(double Meters)
{
    if(!Draft.Points.IsValidIndex(Selected) || !FMath::IsFinite(Meters)) return;
    const double Value=Meters<=0.?0.:FMath::Clamp(Meters,5.,3000.)*100.;
    if(FMath::Abs(Draft.Points[Selected].CeilingCm-Value)<.01) return;
    if(!bSlidingCeiling) Remember(); Draft.Points[Selected].CeilingCm=Value;Notify();
}

void SChallengeCourseEditor::SetShowMarkers(bool Show)
{
    if(Pending!=EPending::None || Draft.bShowMarkers==Show) return;
    Remember();Draft.bShowMarkers=Show;Notify();
}
void SChallengeCourseEditor::SetCylinderFill(bool Show)
{
    if(Pending!=EPending::None || !Draft.bShowMarkers || Draft.bShowCylinderFill==Show) return;
    Remember();Draft.bShowCylinderFill=Show;Notify();
}
void SChallengeCourseEditor::SetCylinderColour(int32 Index)
{
    if(Pending!=EPending::None || !Draft.bShowMarkers || Index<0 || Index>=ChallengeCourse::ColourCount()
        || Draft.CylinderColour==Index) return;
    Remember();Draft.CylinderColour=Index;Notify();
}
void SChallengeCourseEditor::SetOpacity(bool Active,double Percent)
{
    if(Pending!=EPending::None || !Draft.bShowMarkers || !FMath::IsFinite(Percent)) return;
    const double Value=FMath::Clamp(Percent,0.,100.)*.01;
    double& Current=Active?Draft.ActiveOpacity:Draft.OtherOpacity;
    if(FMath::Abs(Current-Value)<1.e-8) return;
    if(!bSlidingOpacity[Active?0:1]) Remember();
    Current=Value;Notify();
}

bool SChallengeCourseEditor::SaveDraft()
{
    const auto KeepAlive=SharedThis(this);
    FString Why;
    FChallengeLibrary Copy=*Library;
    if(!Copy.Upsert(Draft,&Why) || !Copy.Save(Filename,&Why)) {Message=Why;return false;}
    *Library=MoveTemp(Copy); Draft=*Library->Find(Draft.Id); Baseline=Draft;Undo.Empty();Pending=EPending::None;
    Message=TEXT("Parcours enregistré.");BuildPanel();Notify();return true;
}
void SChallengeCourseEditor::RequestClose() {const auto KeepAlive=SharedThis(this);Request(EPending::Close);}
void SChallengeCourseEditor::Request(EPending Action,const FString& Id)
{
    if(Action==EPending::Load && Id==Draft.Id) return;
    bPanelCollapsed=false;
    Pending=Action;PendingId=Id;
    if(Action==EPending::Delete || IsDirty()) BuildPanel();else PerformPending();
}
void SChallengeCourseEditor::PerformPending()
{
    const auto KeepAlive=SharedThis(this);
    const EPending Action=Pending;const FString Id=PendingId;Pending=EPending::None;
    if(Action==EPending::Close) {if(Close) Close();return;}
    if(Action==EPending::New) {NewDraft();return;}
    if(Action==EPending::Load)
    {
        if(const auto* C=Library->Find(Id)) {Draft=*C;Baseline=Draft;Selected=0;bPlacing=false;Undo.Empty();Message.Empty();BuildPanel();Notify();}
        return;
    }
    if(Action==EPending::Delete)
    {
        FChallengeLibrary Copy=*Library;
        if(!Copy.Remove(Id)) return;
        if(!Copy.Save(Filename,&Message)) {BuildPanel();return;}
        *Library=MoveTemp(Copy);NewDraft();Message=TEXT("Parcours supprimé.");
    }
}
FString SChallengeCourseEditor::Status() const
{
    if(!Message.IsEmpty()) return Message;
    FString Why;if(!Draft.Valid(&Why)) return Why;
    if(Draft.BestSeconds>0. && Draft.SameLayout(Baseline)) return TEXT("Meilleur temps : ")+ChallengeCourse::FormatTime(Draft.BestSeconds);
    return TEXT("Parcours prêt. Enregistre-le puis prépare la course.");
}
