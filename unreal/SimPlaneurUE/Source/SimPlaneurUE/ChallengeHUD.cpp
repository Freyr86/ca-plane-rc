#include "SimPlaneurHUD.h"
#include "SlopeFlightPawn.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"

void ASimPlaneurHUD::DrawChallenge(const ASlopeFlightPawn& Plane)
{
    if(!Plane.ChallengeEnabled()) return;
    const auto& R=Plane.ChallengeStatus();
    const auto& Course=R.Course;
    if(Course.Points.IsEmpty()) return;
    using S=FChallengeRun::EState;
    const float Scale=FMath::Clamp(Canvas->SizeX/1400.f,.75f,1.15f);
    const float W=340*Scale,X=Canvas->SizeX-W-18*Scale,Y=90*Scale;
    const FLinearColor Gold(1.f,.73f,.28f),Cream(.95f,.94f,.86f),Blue(.36f,.79f,.91f),Red(1.f,.42f,.30f);
    DrawRect(FLinearColor(.025f,.12f,.14f,.90f),X,Y,W,194*Scale);
    DrawRect(Gold,X,Y,3*Scale,194*Scale);
    auto Text=[&](FString Value,float DY,FLinearColor Colour,float Size=1.f)
    {
        float TW=0,TH=0;
        GetTextSize(Value,TW,TH,GEngine->GetSmallFont(),Scale*Size);
        while(TW>W-28*Scale && Value.Len()>3)
        {
            Value=Value.LeftChop(Value.EndsWith(TEXT("…"))?2:1)+TEXT("…");
            GetTextSize(Value,TW,TH,GEngine->GetSmallFont(),Scale*Size);
        }
        DrawText(Value,Colour,X+14*Scale,Y+DY*Scale,GEngine->GetSmallFont(),Scale*Size);
    };
    Text(TEXT("PARCOURS LIBRE"),10,Gold,.9f);
    Text(Course.Name,29,Cream,1.05f);
    FString Status;
    switch(R.State)
    {
    case S::Ready: Status=TEXT("PRÊT · ENTRER PUIS SORTIR DU DÉPART"); break;
    case S::Racing: Status=FString::Printf(TEXT("ZONE %d / %d · %s"),R.NextPoint+1,Course.Points.Num(),
        *ChallengeCourse::PointLabel(R.NextPoint,Course.Points.Num()).ToUpper()); break;
    case S::Finished: Status=TEXT("PARCOURS TERMINÉ · TEMPS FINAL"); break;
    case S::Invalid: Status=TEXT("PARCOURS INTERROMPU"); break;
    default: Status=TEXT("PRÉPARATION"); break;
    }
    Text(Status,52,R.State==S::Invalid?Red:Cream,.84f);
    Text(ChallengeCourse::FormatTime(R.Time()),72,Cream,1.9f);
    const int32 Legs=FMath::Max(1,Course.Points.Num()-1);
    const float Segment=308.f/Legs;
    for(int32 I=0;I<Legs;++I)
        DrawRect(I<R.NextPoint-1?Gold:FLinearColor(.15f,.30f,.32f),
            X+(14+I*Segment)*Scale,Y+111*Scale,(Segment-2)*Scale,3*Scale);
    const int32 Next=FMath::Clamp(R.NextPoint,0,Course.Points.Num()-1);
    const auto& Point=Course.Points[Next];
    const FVector Position=Plane.GetActorLocation();
    const double Horizontal=FMath::Max(0.,FVector::Dist2D(Position,Point.Centre)-Point.RadiusCm);
    const double Vertical=FMath::Max(FMath::Max(0.,Point.Centre.Z-Position.Z),
        Point.CeilingCm>0.?Position.Z-Point.Centre.Z-Point.CeilingCm:0.);
    const double Distance=FMath::Sqrt(Horizontal*Horizontal+Vertical*Vertical)*.01;
    if(R.State==S::Invalid) Text(R.Reason,124,Red,.84f);
    else if(R.State==S::Finished) Text(R.Reason.IsEmpty()?FString::Printf(TEXT("%d zones · %.2f km"),Course.Points.Num(),Course.DistanceMeters()*.001)
        :R.Reason,124,Gold,.86f);
    else if(R.State==S::Ready && Point.Contains(Position)) Text(TEXT("Ressors sur le côté du cylindre pour démarrer"),124,Gold,.82f);
    else Text(FString::Printf(TEXT("%s à %.0f m · rayon %.0f m"),
        *ChallengeCourse::PointLabel(Next,Course.Points.Num()),Distance,Point.RadiusCm*.01),124,Blue,.86f);
    const bool NewBest=R.State==S::Finished && (Course.BestSeconds<=0. || R.Time()<Course.BestSeconds);
    const double Best=NewBest?R.Time():Course.BestSeconds;
    Text(Best>0.?FString::Printf(TEXT("%s %s"),NewBest?TEXT("Nouveau record :"):TEXT("Record personnel :"),
        *ChallengeCourse::FormatTime(Best)):TEXT("Record personnel : à établir"),146,NewBest?Gold:Cream,.86f);
    if(R.Active()) Text(Point.CeilingCm>0.?FString::Printf(TEXT("Plafond +%.0f m · Échap : menu parcours"),Point.CeilingCm*.01)
        :TEXT("Plafond libre · Échap : menu parcours"),171,Blue,.79f);
    else Text(TEXT("Échap · Parcours pour recommencer ou quitter"),171,Blue,.79f);

    if(!R.Active() || !Course.bShowMarkers) return;
    for(int32 Index=Next;Index<Course.Points.Num();++Index)
    {
        const double Opacity=Index==Next?Course.ActiveOpacity:Course.OtherOpacity;
        if(Opacity<=0.) continue;
        const auto& P=Course.Points[Index];
        const double Top=P.CeilingCm>0.?P.Centre.Z+P.CeilingCm:P.Centre.Z+30000.;
        const FVector Label(P.Centre.X,P.Centre.Y,FMath::Clamp(Position.Z,P.Centre.Z+500.,Top));
        const FVector Screen=Project(Label);
        if(Screen.Z<=0 || Screen.X<8 || Screen.X>Canvas->SizeX-100 || Screen.Y<12 || Screen.Y>Canvas->SizeY-150) continue;
        const FString Name=Index==0?TEXT("DÉPART"):Index==Course.Points.Num()-1?TEXT("ARRIVÉE"):
            FString::Printf(TEXT("%d"),Index);
        auto Colour=ChallengeCourse::Colour(Course.CylinderColour);
        Colour.A=FMath::Min(1.f,float(FMath::Sqrt(Opacity)*1.8));
        DrawText(Name,Colour,Screen.X,Screen.Y,GEngine->GetMediumFont(),Scale*.9f);
    }
}
