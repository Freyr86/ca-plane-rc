#include "FlightMap.h"
#include "POISites.h"
#include "Airfield.h"
#include "CirqueLandscape.h"
#include "CirqueSite.h"
#include "GondolaRoute.h"
#include "GondolaLaunch.h"
#include "ValleyLandscape.h"
#include "FlightMapCapture.h"
#include "ChallengeCourseEditor.h"
#include "SlopeFlightPawn.h"
#include "SlopeWorld.h"
#include "Engine/World.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

void SFlightMap::Construct(const FArguments& Args)
{
    Plane=Args._Plane;
    bTall=Args._Tall;
    if(Plane.IsValid() && Plane->GetWorld()) Capture=Plane->GetWorld()->SpawnActor<AFlightMapCapture>();
    MapBrush.DrawAs=ESlateBrushDrawType::Image;
    SetClipping(EWidgetClipping::ClipToBounds);
    SetCursor(EMouseCursor::GrabHand);
    Recenter();
}

SFlightMap::~SFlightMap()
{
    if(Capture.IsValid()) Capture->Destroy();
}

void SFlightMap::Refresh() { bPending=true; CaptureAt=0.; }

void SFlightMap::Tick(const FGeometry& G,double Time,float Delta)
{
    SLeafWidget::Tick(G,Time,Delta);
    ClampView();
    if(!Capture.IsValid() || G.GetLocalSize().X<1. || G.GetLocalSize().Y<1.) return;
    const double Aspect=G.GetLocalSize().X/G.GetLocalSize().Y;
    if(!RequestedCentre.Equals(Centre,.001) || RequestedSpan!=Span || FMath::Abs(RequestedAspect-Aspect)>.01)
    {
        RequestedCentre=Centre; RequestedSpan=Span; RequestedAspect=Aspect;
        bPending=true; CaptureAt=Time+.16;
    }
    // Refresh stationary views occasionally too: wildlife and placed equipment
    // remain current, while the map costs no capture work during flight.
    if(!bPending && Time-LastCapture>5.) Refresh();
    if(bPending && Time>=CaptureAt)
    {
        Capture->Capture(Centre,Span,Aspect);
        MapBrush.SetResourceObject(Capture->Texture());
        MapBrush.ImageSize=FVector2D(1536,1536/Aspect);
        LastCapture=Time; bPending=false;
    }
}

void SFlightMap::FocusOn(FVector2D PositionMeters,double WidthMeters)
{
    Centre=PositionMeters; Span=FMath::Clamp(WidthMeters,80.,11200.);
    ClampView(); Refresh();
}

void SFlightMap::Recenter()
{
    if(!Plane.IsValid()) return;
    Centre=Plane->MapPositionXY();
    ClampView();
    bHasCursor=false;
}

FVector SFlightMap::GroundAt(FVector2D Local) const
{
    const FVector2D P=WorldAt(Local)*100.;
    FVector Ground=CirqueSite::Ground(P.X,P.Y);
    if(Valley::ShoreDistance(P.X,P.Y)<0.) Ground.Z=FMath::Max(Ground.Z,double(Valley::WaterLevel));
    return Ground;
}

int32 SFlightMap::PointAt(FVector2D Local) const
{
    const auto Editor=CourseEditor.Pin();
    if(!Editor) return INDEX_NONE;
    const double Scale=GetCachedGeometry().GetLocalSize().X/Span;
    const FVector2D P=WorldAt(Local)*100.;
    int32 Best=INDEX_NONE; double Nearest=15.;
    const auto& Points=Editor->GetDraft().Points;
    for(int I=0;I<Points.Num();++I)
    {
        const double D=FVector2D::Distance(FVector2D(Points[I].Centre),P)*.01*Scale;
        if(D<Nearest) { Nearest=D; Best=I; }
    }
    return Best;
}

void SFlightMap::ClampView()
{
    const FVector2D Size=GetCachedGeometry().GetLocalSize();
    const double HalfHeight=FMath::Min(5600.,.5*Span*Size.Y/FMath::Max(1.,Size.X));
    Centre.X=FMath::Clamp(Centre.X,-5600.+HalfHeight,5600.-HalfHeight);
    Centre.Y=FMath::Clamp(Centre.Y,-5600.+Span*.5,5600.-Span*.5);
}

FVector2D SFlightMap::WorldAt(FVector2D Local) const
{
    const FVector2D Size=GetCachedGeometry().GetLocalSize();
    const FVector2D D=(Local-.5*Size)*(Span/FMath::Max(1.,Size.X));
    return Centre+FVector2D(-D.Y,D.X);
}

FString SFlightMap::Coordinates() const
{
    const FVector2D P=bHasCursor && IsHovered() ? WorldAt(CursorLocal) : Centre;
    return FString::Printf(TEXT("%s     X  %+.0f m      Y  %+.0f m"),bHasCursor && IsHovered()?TEXT("POINTEUR"):TEXT("CENTRE"),P.X,P.Y);
}

void SFlightMap::Zoom(double Factor,FVector2D Anchor)
{
    const FVector2D Before=WorldAt(Anchor);
    Span=FMath::Clamp(Span*Factor,80.,11200.);
    Centre+=Before-WorldAt(Anchor);
    ClampView();
}

FReply SFlightMap::OnMouseWheel(const FGeometry& G,const FPointerEvent& E)
{
    CursorLocal=G.AbsoluteToLocal(E.GetScreenSpacePosition());
    bHasCursor=true;
    Zoom(FMath::Pow(.75,E.GetWheelDelta()),CursorLocal);
    return FReply::Handled();
}
FReply SFlightMap::OnMouseButtonDown(const FGeometry& G,const FPointerEvent& E)
{
    if(E.GetEffectingButton()!=EKeys::LeftMouseButton && E.GetEffectingButton()!=EKeys::RightMouseButton) return FReply::Unhandled();
    PressStart=DragStart=G.AbsoluteToLocal(E.GetScreenSpacePosition());
    bRightDrag=E.GetEffectingButton()==EKeys::RightMouseButton; bDragged=false;
    DragPoint=bRightDrag?INDEX_NONE:PointAt(DragStart);
    if(DragPoint!=INDEX_NONE) if(auto Editor=CourseEditor.Pin()) Editor->BeginPointDrag(DragPoint);
    return FReply::Handled().CaptureMouse(SharedThis(this));
}
FReply SFlightMap::OnMouseMove(const FGeometry& G,const FPointerEvent& E)
{
    CursorLocal=G.AbsoluteToLocal(E.GetScreenSpacePosition());
    bHasCursor=true;
    if(HasMouseCapture())
    {
        bDragged|=(CursorLocal-PressStart).Size()>4.;
        if(DragPoint!=INDEX_NONE)
        {
            if(bDragged) if(auto Editor=CourseEditor.Pin()) Editor->DragPoint(GroundAt(CursorLocal));
        }
        else Centre+=WorldAt(DragStart)-WorldAt(CursorLocal);
        DragStart=CursorLocal;
        ClampView();
    }
    return FReply::Handled();
}
FReply SFlightMap::OnMouseButtonUp(const FGeometry& G,const FPointerEvent& E)
{
    if(HasMouseCapture() && E.GetEffectingButton()==(bRightDrag?EKeys::RightMouseButton:EKeys::LeftMouseButton))
    {
        if(auto Editor=CourseEditor.Pin())
        {
            if(DragPoint!=INDEX_NONE) Editor->EndPointDrag(true);
            else if(!bDragged && !bRightDrag) Editor->MapClick(GroundAt(G.AbsoluteToLocal(E.GetScreenSpacePosition())));
        }
        DragPoint=INDEX_NONE;
        return FReply::Handled().ReleaseMouseCapture();
    }
    return FReply::Unhandled();
}

void SFlightMap::OnMouseCaptureLost(const FCaptureLostEvent&)
{
    if(DragPoint!=INDEX_NONE) if(auto Editor=CourseEditor.Pin()) Editor->EndPointDrag(false);
    DragPoint=INDEX_NONE;
}

int32 SFlightMap::OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,FSlateWindowElementList& Draw,int32 L,const FWidgetStyle&,bool) const
{
    const FVector2f Size(G.GetLocalSize());
    const double Scale=Size.X/Span;
    auto Px=[&](double X,double Y){return FVector2f(Size.X*.5+(Y-Centre.Y)*Scale,Size.Y*.5-(X-Centre.X)*Scale);};
    auto Box=[&](int Depth,FVector2f P,FVector2f S,const FSlateBrush* Brush,FLinearColor Tint){
        FSlateDrawElement::MakeBox(Draw,L+Depth,G.ToPaintGeometry(S,FSlateLayoutTransform(P)),Brush,ESlateDrawEffect::None,Tint);
    };
    auto Label=[&](int Depth,FVector2f P,const FString& S,FLinearColor Tint){
        FSlateDrawElement::MakeText(Draw,L+Depth,G.ToPaintGeometry(FVector2f(160,18),FSlateLayoutTransform(P)),S,FCoreStyle::GetDefaultFontStyle("Bold",9),ESlateDrawEffect::None,Tint);
    };
    const auto White=FCoreStyle::Get().GetBrush("WhiteBrush");
    const FLinearColor Dark(.009f,.026f,.031f,.91f), Grid(.04f,.11f,.14f,.37f);
    Box(0,{0,0},Size,White,Dark);
    if(Capture.IsValid() && Capture->Ready())
    {
        const auto C=Capture->Centre(); const double W=Capture->Span(),H=W/Capture->Aspect();
        // BaseColor captures deliberately store alpha=0; the map is opaque.
        FSlateDrawElement::MakeBox(Draw,L+1,G.ToPaintGeometry(FVector2f(W*Scale,H*Scale),FSlateLayoutTransform(Px(C.X+H*.5,C.Y-W*.5))),
            &MapBrush,ESlateDrawEffect::IgnoreTextureAlpha,FLinearColor::White);
    }
    const double Target=95./Scale, Decade=FMath::Pow(10.,FMath::FloorToDouble(FMath::LogX(10.,Target)));
    const double Ratio=Target/Decade, Step=Decade*(Ratio<=1.?1.:Ratio<=2.?2.:Ratio<=5.?5.:10.);
    const double West=Centre.Y-Span*.5, South=Centre.X-Size.Y*.5/Scale;
    for(double Y=Step*FMath::CeilToDouble(West/Step);Y<=West+Span;Y+=Step)
    {
        const float U=Px(Centre.X,Y).X;
        Box(3,{U,0},{1,Size.Y},White,Grid);
        Box(4,{U+2,2},{61,16},White,Dark);
        Label(5,{U+4,2},FString::Printf(TEXT("Y %+.0f"),Y),FLinearColor::White);
    }
    for(double X=Step*FMath::CeilToDouble(South/Step);X<=South+Size.Y/Scale;X+=Step)
    {
        const float V=Px(X,Centre.Y).Y;
        Box(3,{0,V},{Size.X,1},White,Grid);
        if(V>18){Box(4,{2,V},{61,16},White,Dark);Label(5,{4,V},FString::Printf(TEXT("X %+.0f"),X),FLinearColor::White);}
    }
    TArray<FBox2D> Labels;
    auto Mark=[&](FVector2D World,const TCHAR* Name,FLinearColor Color,float Offset){
        const FVector2f P=Px(World.X,World.Y);
        if(P.X<0 || P.Y<0 || P.X>Size.X || P.Y>Size.Y) return;
        Box(6,P-FVector2f(4),FVector2f(8),White,Dark);
        Box(7,P-FVector2f(2.5f),FVector2f(5),White,Color);
        const float Width=FMath::Max(80.f,FCString::Strlen(Name)*6.f+12.f);
        FVector2f TextPos(FMath::Clamp(P.X+6.f,7.f,Size.X-Width-7.f),0);
        for(int Trial=0;Trial<15;++Trial)
        {
            const float Shift=Trial==0?0.f:((Trial+1)/2)*20.f*(Trial%2?1.f:-1.f);
            TextPos.Y=FMath::Clamp(P.Y+Offset+Shift,20.f,Size.Y-48.f);
            const FBox2D Bounds(FVector2D(TextPos)-FVector2D(2),FVector2D(TextPos)+FVector2D(Width+2,18));
            if(Labels.ContainsByPredicate([&](const auto& R){return R.Intersect(Bounds);}) && Trial<14) continue;
            Labels.Add(Bounds); break;
        }
        if(FMath::Abs(TextPos.Y-P.Y)>20.f)
            FSlateDrawElement::MakeLines(Draw,L+6,G.ToPaintGeometry(),{P,TextPos+FVector2f(0,8)},ESlateDrawEffect::None,Color,true,1.f);
        Box(6,TextPos,{Width,16},White,Dark);
        Label(7,TextPos+FVector2f(3,0),Name,Color);
    };
    Mark({ASlopeWorld::PilotX*.01,ASlopeWorld::PilotY*.01},TEXT("01  Prairie"),FLinearColor(1,.80f,.36f),-18);
    Mark({ASlopeWorld::ChaletX*.01,ASlopeWorld::ChaletY*.01},TEXT("02  Chalet"),FLinearColor(1,.80f,.36f),-18);
    const FVector2D NW=Airfield::Point(-Airfield::HalfLength,0)*.01, SE=Airfield::Point(Airfield::HalfLength,0)*.01;
    FSlateDrawElement::MakeLines(Draw,L+5,G.ToPaintGeometry(),{Px(NW.X,NW.Y),Px(SE.X,SE.Y)},ESlateDrawEffect::None,
        FLinearColor(.45f,.70f,.28f),true,FMath::Max(2.f,float(2*Airfield::HalfWidth*.01*Scale)));
    Mark(Airfield::Centre*.01,TEXT("03  Piste"),FLinearColor(1,.80f,.36f),-18);
    Mark({Cirque::CenterX*.01,Cirque::CenterY*.01},TEXT("Cirque des falaises"),FLinearColor(.91f,.88f,.72f),-18);
    Mark(CirqueSite::Pilot*.01,TEXT("04  Belvédère du cirque"),FLinearColor(1,.80f,.36f),-18);
    const FVector2D GondolaStart=Gondola::Departure*.01, GondolaEnd=Gondola::Arrival*.01;
    const FLinearColor GondolaColour(1.f,.53f,.34f);
    FSlateDrawElement::MakeLines(Draw,L+5,G.ToPaintGeometry(),
        {Px(GondolaStart.X,GondolaStart.Y),Px(GondolaEnd.X,GondolaEnd.Y)},ESlateDrawEffect::None,GondolaColour,true,2.f);
    Mark(GondolaStart,TEXT("Télécabine · départ"),GondolaColour,-18);
    // The summit label also identifies the nearby upper terminal at map scale.
    Mark(GondolaLaunch::Pilot*.01,TEXT("05 Sommet · vol de pente"),FLinearColor(1,.80f,.36f),2);
    Mark({Valley::LakeX*.01,Valley::LakeY*.01},TEXT("Lac des Alpages"),FLinearColor(.46f,.82f,1.f),-18);
    Mark({-740.,85.},TEXT("Maison du lac · ponton"),FLinearColor(1,.80f,.36f),2);
    Mark(POISites::FarmCentre()*.01,TEXT("Ferme · champ de blé"),FLinearColor(.98f,.70f,.24f),-18);
    Mark(POISites::WindFarmCentre()*.01,TEXT("Parc éolien"),FLinearColor(.82f,.92f,.99f),-18);
    const TCHAR* TurbineNames[]={TEXT("Éolienne 1"),TEXT("Éolienne 2"),TEXT("Éolienne 3")};
    if(Span<1800.) for(int32 I=0;I<3;++I)
        Mark(FVector2D(POISites::TurbineCentre(I))*.01,TurbineNames[I],FLinearColor(.82f,.92f,.99f),2);
    if(Plane->F3FCourse().Valid())
    {
        const auto& C=Plane->F3FCourse();
        Mark(FVector2D(C.A*.01),TEXT("F3F A"),FLinearColor(1,.7f,.25f),-18);
        Mark(FVector2D(C.B*.01),TEXT("F3F B"),FLinearColor(.3f,.8f,1.f),-18);
        const FVector AP=C.A*.01, BP=C.B*.01;
        FSlateDrawElement::MakeLines(Draw,L+5,G.ToPaintGeometry(),{Px(AP.X,AP.Y),Px(BP.X,BP.Y)},ESlateDrawEffect::None,FLinearColor(1,.7f,.25f),true,2.f);
    }
    int32 Bungees=0,Winches=0;
    for(const auto& E:Plane->InstalledEquipment())
    {
        const bool Bungee=E.Type==ELaunchEquipment::Bungee;
        if(Bungee) ++Bungees; else ++Winches;
        const FVector2D A(E.Anchor*.01),D(E.Departure*.01);
        const FVector2f AP=Px(A.X,A.Y),DP=Px(D.X,D.Y);
        const FLinearColor Colour=ASlopeFlightPawn::EquipmentColour(E.Colour);
        FSlateDrawElement::MakeLines(Draw,L+5,G.ToPaintGeometry(),{AP,DP},ESlateDrawEffect::None,Colour,true,2.f);
        const FString Name=FString::Printf(TEXT("%s #%d"),Bungee?TEXT("Élastique"):TEXT("Treuil"),E.Id);
        Mark(A,*Name,Colour,-18);
        // Distinct endpoints become readable as the map is zoomed in.
        if((AP-DP).Size()>26.f) Mark(D,TEXT("Départ"),FLinearColor(.5f,1.f,.65f),2);
        else Box(7,DP-FVector2f(2),FVector2f(4),White,FLinearColor(.5f,1.f,.65f));
    }
    const FVector2D Pilot(Plane->PilotPosition()*.01);
    Mark(Pilot,TEXT("Pilote"),FLinearColor(.65f,1.f,.87f),1);
    if(Plane->IsNoclip() || !Plane->IsHeldForLaunch())
        Mark(Plane->MapPositionXY(),Plane->IsNoclip()?TEXT("Caméra"):TEXT("Planeur"),FLinearColor(.62f,.86f,1.f),18);
    const auto Editor=CourseEditor.Pin();
    const FChallengeCourse& Course=Editor?Editor->GetDraft():Plane->ActiveChallengeCourse();
    for(int I=0;(Editor || Plane->ChallengeEnabled()) && I<Course.Points.Num();++I)
    {
        const auto& P=Course.Points[I];
        const FVector2f Point=Px(P.Centre.X*.01,P.Centre.Y*.01);
        const FLinearColor Colour=ChallengeCourse::Colour(Course.CylinderColour);
        if(I>0)
        {
            const FVector A=Course.Points[I-1].Centre*.01;
            FSlateDrawElement::MakeLines(Draw,L+10,G.ToPaintGeometry(),{Px(A.X,A.Y),Point},ESlateDrawEffect::None,Colour,true,2.f);
        }
        TArray<FVector2f> Circle;
        const double Radius=P.RadiusCm*.01*Scale;
        for(int K=0;K<=64;++K) Circle.Add(Point+FVector2f(FMath::Cos(K*UE_TWO_PI/64.)*Radius,FMath::Sin(K*UE_TWO_PI/64.)*Radius));
        FSlateDrawElement::MakeLines(Draw,L+11,G.ToPaintGeometry(),Circle,ESlateDrawEffect::None,Colour,true,Editor && Editor->SelectedPoint()==I?3.f:1.5f);
        if(Point.X>=0 && Point.Y>=0 && Point.X<=Size.X && Point.Y<=Size.Y)
        {
            Box(12,Point-FVector2f(10),FVector2f(20),White,Dark);
            Label(13,Point-FVector2f(5,8),FString::FromInt(I+1),Colour);
        }
    }
    return L+13;
}
