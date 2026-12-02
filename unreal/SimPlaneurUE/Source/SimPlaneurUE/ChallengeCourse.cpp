#include "ChallengeCourse.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

namespace
{
    const FLinearColor CylinderColours[]={
        FLinearColor(.04f,.78f,1.f),FLinearColor(1.f,.70f,.12f),FLinearColor(1.f,.30f,.035f),FLinearColor(.95f,.07f,.09f),
        FLinearColor(.62f,.15f,1.f),FLinearColor(.12f,.36f,1.f),FLinearColor(.12f,.88f,.24f),FLinearColor(.96f,.98f,1.f)};
    const TCHAR* CylinderColourNames[]={TEXT("Cyan"),TEXT("Or"),TEXT("Orange"),TEXT("Rouge"),TEXT("Violet"),TEXT("Bleu"),TEXT("Vert"),TEXT("Blanc")};
    bool Fail(FString* Why,const TCHAR* Message) {if(Why) *Why=Message; return false;}
    bool Finite(const FVector& V) {return FMath::IsFinite(V.X) && FMath::IsFinite(V.Y) && FMath::IsFinite(V.Z);}
    // Clip one swept segment to a finite cylinder. A tangent has no interior.
    bool Interval(const FChallengePoint& P,const FVector& A,const FVector& B,double& Enter,double& Exit)
    {
        Enter=0.; Exit=1.;
        const FVector D=B-A,O=A-P.Centre;
        const double AA=D.X*D.X+D.Y*D.Y,BB=2.*(O.X*D.X+O.Y*D.Y),CC=O.X*O.X+O.Y*O.Y-P.RadiusCm*P.RadiusCm;
        if(AA<1.e-12) {if(CC>0.) return false;}
        else
        {
            const double Disc=BB*BB-4.*AA*CC;
            if(Disc<=0.) return false;
            const double Root=FMath::Sqrt(Disc);
            Enter=FMath::Max(Enter,(-BB-Root)/(2.*AA));
            Exit=FMath::Min(Exit,(-BB+Root)/(2.*AA));
        }
        const double Top=P.CeilingCm>0.?P.Centre.Z+P.CeilingCm:1.e12;
        if(FMath::Abs(D.Z)<1.e-12)
        { if(A.Z<P.Centre.Z || A.Z>Top) return false; }
        else
        {
            const double Low=(P.Centre.Z-A.Z)/D.Z,High=(Top-A.Z)/D.Z;
            Enter=FMath::Max(Enter,FMath::Min(Low,High));
            Exit=FMath::Min(Exit,FMath::Max(Low,High));
        }
        return Exit+1.e-9>=Enter && Exit>=0. && Enter<=1.;
    }
    bool StartExit(const FChallengePoint& P,const FVector& A,const FVector& B,double& At)
    {
        const FVector D=B-A,O=A-P.Centre;
        const double AA=D.X*D.X+D.Y*D.Y,BB=2.*(O.X*D.X+O.Y*D.Y),CC=O.X*O.X+O.Y*O.Y-P.RadiusCm*P.RadiusCm;
        const double Disc=BB*BB-4.*AA*CC;
        if(AA<1.e-12 || Disc<=0.) return false;
        At=(-BB+FMath::Sqrt(Disc))/(2.*AA);
        if(At< -1.e-9 || At>1.+1.e-9) return false;
        At=FMath::Clamp(At,0.,1.);
        const FVector Crossing=FMath::Lerp(A,B,At);
        return Crossing.Z>=P.Centre.Z && (P.CeilingCm<=0. || Crossing.Z<=P.Centre.Z+P.CeilingCm);
    }
    bool ReadNumber(const TSharedPtr<FJsonObject>& O,const TCHAR* Key,double& Number)
    {return O && O->TryGetNumberField(Key,Number) && FMath::IsFinite(Number);}
    bool ReadOptionalBool(const TSharedPtr<FJsonObject>& O,const TCHAR* Key,bool& Value)
    {return !O->HasField(Key) || (O->HasTypedField<EJson::Boolean>(Key) && O->TryGetBoolField(Key,Value));}
    bool ReadOptionalOpacity(const TSharedPtr<FJsonObject>& O,const TCHAR* Key,double& Value)
    {return !O->HasField(Key) || (O->HasTypedField<EJson::Number>(Key) && ReadNumber(O,Key,Value) && Value>=0. && Value<=1.);}
    bool ReadAppearance(const TSharedPtr<FJsonObject>& O,FChallengeCourse& C)
    {
        // Version 1 files from before appearance settings keep the defaults.
        // Present fields must keep their JSON type; do not coerce strings.
        if(!ReadOptionalBool(O,TEXT("showMarkers"),C.bShowMarkers)
            || !ReadOptionalBool(O,TEXT("showCylinderFill"),C.bShowCylinderFill)) return false;
        if(O->HasField(TEXT("cylinderColour")))
        {
            double Index=0.;
            if(!O->HasTypedField<EJson::Number>(TEXT("cylinderColour")) || !ReadNumber(O,TEXT("cylinderColour"),Index)
                || Index<0. || Index>=ChallengeCourse::ColourCount() || FMath::FloorToDouble(Index)!=Index) return false;
            C.CylinderColour=static_cast<int32>(Index);
        }
        return ReadOptionalOpacity(O,TEXT("activeOpacity"),C.ActiveOpacity) && ReadOptionalOpacity(O,TEXT("otherOpacity"),C.OtherOpacity);
    }
}

bool FChallengePoint::Contains(const FVector& P) const
{
    return Finite(P) && FVector::DistSquared2D(P,Centre)<=RadiusCm*RadiusCm
        && P.Z>=Centre.Z && (CeilingCm<=0. || P.Z<=Centre.Z+CeilingCm);
}

FChallengeCourse FChallengeCourse::New()
{
    FChallengeCourse C; C.Id=FGuid::NewGuid().ToString(EGuidFormats::Digits); C.Name=TEXT("Nouveau parcours"); return C;
}

bool FChallengeCourse::Valid(FString* Why) const
{
    FGuid Guid;
    if(!FGuid::ParseExact(Id,EGuidFormats::Digits,Guid) || !Guid.IsValid()) return Fail(Why,TEXT("Identifiant du parcours invalide."));
    if(Name.TrimStartAndEnd().IsEmpty() || Name.Len()>64) return Fail(Why,TEXT("Donne un nom au parcours (64 caractères maximum)."));
    if(CylinderColour<0 || CylinderColour>=ChallengeCourse::ColourCount()) return Fail(Why,TEXT("Choisis une couleur de cylindre dans la palette."));
    if(!FMath::IsFinite(ActiveOpacity) || !FMath::IsFinite(OtherOpacity) || ActiveOpacity<0. || ActiveOpacity>1. || OtherOpacity<0. || OtherOpacity>1.)
        return Fail(Why,TEXT("L’opacité des zones doit être comprise entre 0 et 100 %."));
    if(Points.Num()<2 || Points.Num()>ChallengeCourse::MaxPoints) return Fail(Why,TEXT("Pose au moins un départ et une arrivée, jusqu’à 32 zones."));
    for(int32 I=0;I<Points.Num();++I)
    {
        const auto& P=Points[I];
        if(!Finite(P.Centre) || !FMath::IsFinite(P.RadiusCm) || !FMath::IsFinite(P.CeilingCm)) return Fail(Why,TEXT("Une zone contient une valeur invalide."));
        if(P.RadiusCm<ChallengeCourse::MinRadiusCm || P.RadiusCm>ChallengeCourse::MaxRadiusCm) return Fail(Why,TEXT("Le rayon doit être compris entre 5 et 1 000 m."));
        if(FMath::Abs(P.Centre.X)+P.RadiusCm>ChallengeCourse::MapLimitCm || FMath::Abs(P.Centre.Y)+P.RadiusCm>ChallengeCourse::MapLimitCm
            || P.Centre.Z< -100000. || P.Centre.Z>1000000.) return Fail(Why,TEXT("Une zone dépasse les limites de la carte."));
        if(P.CeilingCm!=0. && (P.CeilingCm<500. || P.CeilingCm>300000.)) return Fail(Why,TEXT("Le plafond doit être libre, ou compris entre 5 et 3 000 m au-dessus du sol."));
        if(I>0 && FVector::Dist2D(P.Centre,Points[I-1].Centre)<=P.RadiusCm+Points[I-1].RadiusCm+100.)
            return Fail(Why,TEXT("Écarte les zones consécutives : leurs cercles ne doivent pas se toucher."));
    }
    if(!FMath::IsFinite(BestSeconds) || BestSeconds<0. || BestSeconds>86400.) return Fail(Why,TEXT("Temps enregistré invalide."));
    if(Why) Why->Empty(); return true;
}

bool FChallengeCourse::SameLayout(const FChallengeCourse& Other) const
{
    if(Points.Num()!=Other.Points.Num()) return false;
    for(int32 I=0;I<Points.Num();++I)
        if(!Points[I].Centre.Equals(Other.Points[I].Centre,.01) || FMath::Abs(Points[I].RadiusCm-Other.Points[I].RadiusCm)>.01
            || FMath::Abs(Points[I].CeilingCm-Other.Points[I].CeilingCm)>.01) return false;
    return true;
}
bool FChallengeCourse::SameAppearance(const FChallengeCourse& Other) const
{return bShowMarkers==Other.bShowMarkers && bShowCylinderFill==Other.bShowCylinderFill && CylinderColour==Other.CylinderColour
    && ActiveOpacity==Other.ActiveOpacity && OtherOpacity==Other.OtherOpacity;}

double FChallengeCourse::DistanceMeters() const
{
    double Length=0.;
    for(int32 I=1;I<Points.Num();++I) Length+=FVector::Dist2D(Points[I-1].Centre,Points[I].Centre)*.01;
    return Length;
}

FString FChallengeLibrary::DefaultPath() {return FPaths::ProjectSavedDir()/TEXT("Courses/Challenges.json");}
const FChallengeCourse* FChallengeLibrary::Find(const FString& Id) const
{return Courses.FindByPredicate([&](const auto& C){return C.Id==Id;});}

bool FChallengeLibrary::Load(const FString& Path,FString* Why)
{
    // Read into a temporary collection: a damaged file never clears a live library.
    if(!IFileManager::Get().FileExists(*Path)) {Courses.Empty(); if(Why) Why->Empty(); return true;}
    if(IFileManager::Get().FileSize(*Path)>1024*1024) return Fail(Why,TEXT("Le fichier de parcours est trop volumineux."));
    FString Text;
    if(!FFileHelper::LoadFileToString(Text,*Path)) return Fail(Why,TEXT("Impossible de lire les parcours enregistrés."));
    TSharedPtr<FJsonObject> Root;
    if(!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Root) || !Root) return Fail(Why,TEXT("Le fichier de parcours est endommagé."));
    double Version=0.; const TArray<TSharedPtr<FJsonValue>>* Items=nullptr;
    if(!ReadNumber(Root,TEXT("version"),Version) || Version!=1. || !Root->TryGetArrayField(TEXT("courses"),Items)
        || Items->Num()>ChallengeCourse::MaxCourses) return Fail(Why,TEXT("Format de parcours non pris en charge."));
    TArray<FChallengeCourse> Loaded; TSet<FString> Ids;
    for(const auto& Item:*Items)
    {
        const TSharedPtr<FJsonObject>* O=nullptr;
        if(!Item || !Item->TryGetObject(O)) return Fail(Why,TEXT("Un parcours enregistré est invalide."));
        FChallengeCourse C; const TArray<TSharedPtr<FJsonValue>>* Points=nullptr;
        if(!(*O)->TryGetStringField(TEXT("id"),C.Id) || !(*O)->TryGetStringField(TEXT("name"),C.Name)
            || !ReadNumber(*O,TEXT("bestSeconds"),C.BestSeconds) || !(*O)->TryGetArrayField(TEXT("points"),Points)
            || Points->Num()>ChallengeCourse::MaxPoints) return Fail(Why,TEXT("Un parcours enregistré est incomplet."));
        if(!ReadAppearance(*O,C)) return Fail(Why,TEXT("Les options d’affichage d’un parcours enregistré sont invalides."));
        for(const auto& Point:*Points)
        {
            const TSharedPtr<FJsonObject>* P=nullptr; FChallengePoint V;
            if(!Point || !Point->TryGetObject(P) || !ReadNumber(*P,TEXT("x"),V.Centre.X) || !ReadNumber(*P,TEXT("y"),V.Centre.Y)
                || !ReadNumber(*P,TEXT("z"),V.Centre.Z) || !ReadNumber(*P,TEXT("radiusCm"),V.RadiusCm)
                || !ReadNumber(*P,TEXT("ceilingCm"),V.CeilingCm)) return Fail(Why,TEXT("Une zone enregistrée est invalide."));
            C.Points.Add(V);
        }
        if(!C.Valid(Why) || Ids.Contains(C.Id)) return Fail(Why,TEXT("Un parcours enregistré est invalide ou dupliqué."));
        Ids.Add(C.Id); Loaded.Add(MoveTemp(C));
    }
    Courses=MoveTemp(Loaded); if(Why) Why->Empty(); return true;
}

bool FChallengeLibrary::Save(const FString& Path,FString* Why) const
{
    if(Courses.Num()>ChallengeCourse::MaxCourses) return Fail(Why,TEXT("La bibliothèque est pleine (64 parcours)."));
    auto Root=MakeShared<FJsonObject>(); Root->SetNumberField(TEXT("version"),1);
    TArray<TSharedPtr<FJsonValue>> Items;
    TSet<FString> Ids;
    for(const auto& C:Courses)
    {
        if(!C.Valid(Why)) return false;
        if(Ids.Contains(C.Id)) return Fail(Why,TEXT("Deux parcours portent le même identifiant."));
        Ids.Add(C.Id);
        auto O=MakeShared<FJsonObject>(); O->SetStringField(TEXT("id"),C.Id); O->SetStringField(TEXT("name"),C.Name);
        O->SetNumberField(TEXT("bestSeconds"),C.BestSeconds);
        O->SetBoolField(TEXT("showMarkers"),C.bShowMarkers);O->SetBoolField(TEXT("showCylinderFill"),C.bShowCylinderFill);
        O->SetNumberField(TEXT("cylinderColour"),C.CylinderColour);
        O->SetNumberField(TEXT("activeOpacity"),C.ActiveOpacity);O->SetNumberField(TEXT("otherOpacity"),C.OtherOpacity);
        TArray<TSharedPtr<FJsonValue>> Points;
        for(const auto& P:C.Points)
        {
            auto V=MakeShared<FJsonObject>();
            V->SetNumberField(TEXT("x"),P.Centre.X); V->SetNumberField(TEXT("y"),P.Centre.Y); V->SetNumberField(TEXT("z"),P.Centre.Z);
            V->SetNumberField(TEXT("radiusCm"),P.RadiusCm); V->SetNumberField(TEXT("ceilingCm"),P.CeilingCm);
            Points.Add(MakeShared<FJsonValueObject>(V));
        }
        O->SetArrayField(TEXT("points"),Points); Items.Add(MakeShared<FJsonValueObject>(O));
    }
    Root->SetArrayField(TEXT("courses"),Items);
    FString Text; if(!FJsonSerializer::Serialize(Root,TJsonWriterFactory<>::Create(&Text))) return Fail(Why,TEXT("Impossible de préparer les parcours."));
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path),true);
    const FString Temp=Path+TEXT(".tmp");
    if(!FFileHelper::SaveStringToFile(Text,*Temp,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)
        || !IFileManager::Get().Move(*Path,*Temp,true,true,false,true)) return Fail(Why,TEXT("Enregistrement impossible. Les modifications restent ouvertes."));
    if(Why) Why->Empty(); return true;
}

bool FChallengeLibrary::Upsert(const FChallengeCourse& Course,FString* Why)
{
    if(!Course.Valid(Why)) return false;
    for(auto& C:Courses) if(C.Id==Course.Id)
    {
        const double Best=C.SameLayout(Course)?C.BestSeconds:0.;
        C=Course; C.Name=C.Name.TrimStartAndEnd(); C.BestSeconds=Best; return true;
    }
    if(Courses.Num()>=ChallengeCourse::MaxCourses) return Fail(Why,TEXT("La bibliothèque est pleine (64 parcours)."));
    auto& C=Courses.Add_GetRef(Course); C.Name=C.Name.TrimStartAndEnd(); C.BestSeconds=0.; return true;
}
bool FChallengeLibrary::Remove(const FString& Id) {return Courses.RemoveAll([&](const auto& C){return C.Id==Id;})>0;}
bool FChallengeLibrary::Record(const FString& Id,double Seconds)
{
    if(!FMath::IsFinite(Seconds) || Seconds<=0. || Seconds>86400.) return false;
    for(auto& C:Courses) if(C.Id==Id && (C.BestSeconds<=0. || Seconds<C.BestSeconds)) {C.BestSeconds=Seconds; return true;}
    return false;
}
bool FChallengeLibrary::Record(const FChallengeCourse& Course,double Seconds)
{
    const auto* Existing=Find(Course.Id);
    return Existing && Existing->SameLayout(Course) && Record(Course.Id,Seconds);
}

void FChallengeRun::Arm(const FChallengeCourse& InCourse)
{
    FChallengeCourse Snapshot=InCourse;
    *this=FChallengeRun(); Course=MoveTemp(Snapshot);
    State=Course.Valid(&Reason)?EState::Ready:EState::Invalid;
}
void FChallengeRun::Invalidate(const FString& Why)
{if(Active()) {State=EState::Invalid; Reason=Why;}}

void FChallengeRun::Step(const FChallengeCourse& Expected,const FVector& A,const FVector& B,double Dt)
{
    if(Expected.Id!=Course.Id || !Expected.SameLayout(Course)) {Invalidate(TEXT("Le parcours a été modifié.")); return;}
    Step(A,B,Dt);
}
void FChallengeRun::Step(const FVector& A,const FVector& B,double Dt)
{
    if(!Active() || !Finite(A) || !Finite(B) || !FMath::IsFinite(Dt) || Dt<=0.) return;
    const double BeforeTime=Elapsed;
    double Cursor=0.;
    bool Started=false;
    if(State==EState::Ready)
    {
        // Leaving through the roof is not a valid start: leave the horizontal
        // start circle while still in its permitted height range.
        if(!StartExit(Course.Points[0],A,B,Cursor)) return;
        State=EState::Racing; NextPoint=1; ++Signals; Started=true;
        Elapsed=0.; Splits.Add(0.);
    }
    const double StartFraction=Cursor;
    const double StartTime=Started?0.:BeforeTime;
    while(State==EState::Racing && NextPoint<Course.Points.Num())
    {
        double Enter=0.,Exit=0.;
        if(!Interval(Course.Points[NextPoint],A,B,Enter,Exit) || Enter+1.e-9<Cursor) break;
        // An aircraft already inside the next zone must leave and re-enter.
        if(Enter<=Cursor+1.e-9 && Course.Points[NextPoint].Contains(FMath::Lerp(A,B,Cursor))) break;
        Cursor=Enter;
        Elapsed=StartTime+(Cursor-StartFraction)*Dt; Splits.Add(Elapsed); ++Signals; ++NextPoint;
        if(NextPoint==Course.Points.Num()) {State=EState::Finished; return;}
    }
    Elapsed=StartTime+(1.-StartFraction)*Dt;
}

int32 ChallengeCourse::ColourCount() {return UE_ARRAY_COUNT(CylinderColours);}
FLinearColor ChallengeCourse::Colour(int32 Index)
{return CylinderColours[Index>=0 && Index<ColourCount()?Index:0];}
FString ChallengeCourse::ColourName(int32 Index)
{return CylinderColourNames[Index>=0 && Index<ColourCount()?Index:0];}

FString ChallengeCourse::FormatTime(double Seconds)
{
    const int32 Centiseconds=FMath::Max(0,FMath::RoundToInt(Seconds*100.));
    return FString::Printf(TEXT("%02d:%02d.%02d"),Centiseconds/6000,(Centiseconds/100)%60,Centiseconds%100);
}
FString ChallengeCourse::PointLabel(int32 Index,int32 Count)
{
    if(Index==0) return TEXT("Départ");
    if(Index==Count-1) return TEXT("Arrivée");
    return FString::Printf(TEXT("Balise %d"),Index);
}
