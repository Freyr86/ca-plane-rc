#include "ValleyAir.h"
#include "ValleyThermals.h"
#include "ValleyLocalFlow.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
    ValleyAir::FWeatherSettings CurrentWeather;
}

FVector ValleyAir::SunDirection(int32 SolarMinutes)
{
    // Representative alpine summer day, latitude 46 N, solar declination +20 degrees.
    const double HourAngle=FMath::DegreesToRadians((SolarMinutes/60.-12.)*15.);
    constexpr double Latitude=46.*UE_PI/180., Declination=20.*UE_PI/180.;
    const double Meridian=FMath::Cos(Declination)*FMath::Cos(HourAngle);
    return FVector(FMath::Cos(Latitude)*FMath::Sin(Declination)-FMath::Sin(Latitude)*Meridian,
        -FMath::Cos(Declination)*FMath::Sin(HourAngle),
        FMath::Sin(Latitude)*FMath::Sin(Declination)+FMath::Cos(Latitude)*Meridian);
}

double ValleyAir::SolarHeating(const FWeatherSettings& Weather)
{
    constexpr double Transmission[]={1.12,1.,.24,.45,.28,.35,.16};
    static const double Reference=SunDirection(14*60).Z;
    const double Cover=FMath::IsFinite(Weather.CloudCoverage)?FMath::Clamp(Weather.CloudCoverage/.55,0.,1.):1.;
    return FMath::Max(0.,SunDirection(Weather.SolarMinutes).Z)/Reference
        *FMath::Lerp(Transmission[0],Transmission[FMath::Clamp(Weather.Sky,0,6)],Cover);
}

TArray<ValleyAir::FWeatherCell> ValleyAir::WeatherCells(double Seconds,const FWeatherSettings& Weather)
{
    // Stable cells shared by every observer. Wrapping is outside the playable
    // world by more than a cell radius, so no shower jumps across a pilot.
    static const FWeatherCell Sources[]={
        {{150.,80.},700.},{{3000.,2200.},850.},{{-1350.,-550.},620.},
        {{-2700.,2600.},780.},{{2600.,-2900.},900.},{{-4300.,-3500.},700.},
        {{4400.,4300.},760.},{{-4400.,4400.},850.},{{4500.,-4800.},780.}};
    const double Time=FMath::IsFinite(Seconds)?Seconds:0.;
    const double Wind=FMath::IsFinite(Weather.WindSpeedMps)?FMath::Clamp(Weather.WindSpeedMps,0.,10.):4.5;
    const double Bearing=FMath::DegreesToRadians(FMath::IsFinite(Weather.WindFromDegrees)?Weather.WindFromDegrees:12.);
    const FVector2D Drift=FVector2D(-FMath::Cos(Bearing),-FMath::Sin(Bearing))*(Wind*.18*Time);
    auto Wrap=[](double V) { double P=FMath::Fmod(V+7500.,15000.); if(P<0.) P+=15000.; return P-7500.; };
    TArray<FWeatherCell> Result;
    Result.Reserve(UE_ARRAY_COUNT(Sources));
    for(const auto& Source:Sources)
        Result.Add({{Wrap(Source.Centre.X+Drift.X),Wrap(Source.Centre.Y+Drift.Y)},Source.RadiusMeters});
    return Result;
}

double ValleyAir::CloudBaseAt(const FVector2D& XY,const FWeatherSettings& Weather)
{
    const double Base=FMath::IsFinite(Weather.CloudBaseMeters)?FMath::Clamp(Weather.CloudBaseMeters,80.,2500.):650.;
    if(!Weather.LowClouds || (Weather.Sky!=3 && Weather.Sky!=4) || XY.ContainsNaN()) return Base;
    // A low layer keeps its common altitude; only its lower fringe descends
    // over nearby ridges. Terrain above the layer naturally enters cloud.
    const double Ground=SurfaceAltitude(XY.X,XY.Y);
    return Base-45.*FMath::SmoothStep(Base-180.,Base-20.,Ground);
}

double ValleyAir::RainAt(const FVector& Position,double Seconds,const FWeatherSettings& Weather)
{
    if((Weather.Sky!=5 && Weather.Sky!=6) || Weather.CloudCoverage<=.01 || Position.ContainsNaN()) return 0.;
    const double Strength=FMath::IsFinite(Weather.RainStrength)?FMath::Clamp(Weather.RainStrength,0.,1.):.65;
    if(Strength<=0.) return 0.;
    const FVector2D XY(Position.X,Position.Y);
    const double Altitude=-Position.Z, Ground=SurfaceAltitude(XY.X,XY.Y);
    if(Altitude<Ground-1.) return 0.;
    const double Ceiling=CloudBaseAt(XY,Weather);
    const double Vertical=1.-FMath::SmoothStep(Ceiling,Ceiling+100.,Altitude);
    if(Vertical<=0.) return 0.;
    double Dry=1.;
    for(const auto& Shower:WeatherCells(Seconds,Weather))
    {
        const double Distance=FVector2D::Distance(XY,Shower.Centre);
        Dry*=FMath::SmoothStep(Shower.RadiusMeters*.25,Shower.RadiusMeters,Distance);
    }
    return Strength*(1.-Dry)*Vertical;
}

ValleyAir::FWeatherSettings ValleyAir::Settings() { return CurrentWeather; }

void ValleyAir::SetSettings(const FWeatherSettings& Weather)
{
    CurrentWeather.SolarMinutes=FMath::Clamp(Weather.SolarMinutes,0,1439);
    CurrentWeather.Sky=FMath::Clamp(Weather.Sky,0,6);
    const FWeatherSettings Default;
    CurrentWeather.WindSpeedMps=FMath::IsFinite(Weather.WindSpeedMps) ? FMath::Clamp(Weather.WindSpeedMps,0.,10.) : Default.WindSpeedMps;
    CurrentWeather.WindFromDegrees=FMath::IsFinite(Weather.WindFromDegrees) ? FRotator::ClampAxis(Weather.WindFromDegrees) : Default.WindFromDegrees;
    CurrentWeather.ThermalStrength=FMath::IsFinite(Weather.ThermalStrength) ? FMath::Clamp(Weather.ThermalStrength,0.,2.) : Default.ThermalStrength;
    CurrentWeather.Turbulence=FMath::IsFinite(Weather.Turbulence) ? FMath::Clamp(Weather.Turbulence,0.,1.) : Default.Turbulence;
    CurrentWeather.CloudBaseMeters=FMath::IsFinite(Weather.CloudBaseMeters)?FMath::Clamp(Weather.CloudBaseMeters,80.,2500.):Default.CloudBaseMeters;
    CurrentWeather.CloudCoverage=FMath::IsFinite(Weather.CloudCoverage)?FMath::Clamp(Weather.CloudCoverage,0.,1.):Default.CloudCoverage;
    CurrentWeather.RainStrength=FMath::IsFinite(Weather.RainStrength)?FMath::Clamp(Weather.RainStrength,0.,1.):Default.RainStrength;
    CurrentWeather.LowClouds=Weather.LowClouds;
}

void ValleyAir::LoadSettings()
{
    FWeatherSettings Weather;
    GConfig->GetInt(TEXT("SimPlaneur.Weather"),TEXT("SolarMinutes"),Weather.SolarMinutes,GGameUserSettingsIni);
    GConfig->GetInt(TEXT("SimPlaneur.Weather"),TEXT("Sky"),Weather.Sky,GGameUserSettingsIni);
    GConfig->GetDouble(TEXT("SimPlaneur.Weather"),TEXT("WindSpeedMps"),Weather.WindSpeedMps,GGameUserSettingsIni);
    GConfig->GetDouble(TEXT("SimPlaneur.Weather"),TEXT("WindFromDegrees"),Weather.WindFromDegrees,GGameUserSettingsIni);
    GConfig->GetDouble(TEXT("SimPlaneur.Weather"),TEXT("ThermalStrength"),Weather.ThermalStrength,GGameUserSettingsIni);
    GConfig->GetDouble(TEXT("SimPlaneur.Weather"),TEXT("Turbulence"),Weather.Turbulence,GGameUserSettingsIni);
    GConfig->GetDouble(TEXT("SimPlaneur.Weather"),TEXT("CloudBaseMeters"),Weather.CloudBaseMeters,GGameUserSettingsIni);
    GConfig->GetDouble(TEXT("SimPlaneur.Weather"),TEXT("CloudCoverage"),Weather.CloudCoverage,GGameUserSettingsIni);
    GConfig->GetDouble(TEXT("SimPlaneur.Weather"),TEXT("RainStrength"),Weather.RainStrength,GGameUserSettingsIni);
    GConfig->GetBool(TEXT("SimPlaneur.Weather"),TEXT("LowClouds"),Weather.LowClouds,GGameUserSettingsIni);
    SetSettings(Weather);
}

void ValleyAir::SaveSettings()
{
    GConfig->SetInt(TEXT("SimPlaneur.Weather"),TEXT("SolarMinutes"),CurrentWeather.SolarMinutes,GGameUserSettingsIni);
    GConfig->SetInt(TEXT("SimPlaneur.Weather"),TEXT("Sky"),CurrentWeather.Sky,GGameUserSettingsIni);
    GConfig->SetDouble(TEXT("SimPlaneur.Weather"),TEXT("WindSpeedMps"),CurrentWeather.WindSpeedMps,GGameUserSettingsIni);
    GConfig->SetDouble(TEXT("SimPlaneur.Weather"),TEXT("WindFromDegrees"),CurrentWeather.WindFromDegrees,GGameUserSettingsIni);
    GConfig->SetDouble(TEXT("SimPlaneur.Weather"),TEXT("ThermalStrength"),CurrentWeather.ThermalStrength,GGameUserSettingsIni);
    GConfig->SetDouble(TEXT("SimPlaneur.Weather"),TEXT("Turbulence"),CurrentWeather.Turbulence,GGameUserSettingsIni);
    GConfig->SetDouble(TEXT("SimPlaneur.Weather"),TEXT("CloudBaseMeters"),CurrentWeather.CloudBaseMeters,GGameUserSettingsIni);
    GConfig->SetDouble(TEXT("SimPlaneur.Weather"),TEXT("CloudCoverage"),CurrentWeather.CloudCoverage,GGameUserSettingsIni);
    GConfig->SetDouble(TEXT("SimPlaneur.Weather"),TEXT("RainStrength"),CurrentWeather.RainStrength,GGameUserSettingsIni);
    GConfig->SetBool(TEXT("SimPlaneur.Weather"),TEXT("LowClouds"),CurrentWeather.LowClouds,GGameUserSettingsIni);
    GConfig->Flush(false,GGameUserSettingsIni);
}

ValleyAir::FAirSample ValleyAir::Sample(const FVector& Position,double Seconds,const FWeatherSettings& Weather)
{
    FAirSample Result;
    const FVector2D XY(Position.X,Position.Y);
    const double Altitude=-Position.Z;
    const double AGL=FMath::Max(0.,Altitude-SurfaceAltitude(XY.X,XY.Y));
    // Logarithmic surface layer normalized at 10 m, capped above 120 m.
    const double Shear=FMath::Loge((FMath::Min(AGL,120.)+.08)/.08)/FMath::Loge(10.08/.08);
    const double Bearing=FMath::DegreesToRadians(Weather.WindFromDegrees);
    const FVector2D FlowTo(-FMath::Cos(Bearing),-FMath::Sin(Bearing));
    Result.VelocityNED=TerrainFlow(XY,AGL,FlowTo*(Weather.WindSpeedMps*Shear));
    const auto Local=SampleLocalFlow(Position,Seconds,Weather,Result.VelocityNED);
    Result.VelocityNED+=Local.MeanDeltaNED;
    // Ridge diagnostics include mean terrain separation and shelter. Gusts
    // stay separate, so the displayed components still sum to the sampled air.
    Result.RidgeLiftMps=-Result.VelocityNED.Z;
    const auto Thermal=SampleThermals(Position,Seconds,Weather);
    Result.ThermalLiftMps=Thermal.LiftMps;
    Result.VelocityNED.Z-=Result.ThermalLiftMps;
    // Irregular, advected background eddies at two scales. The same field is
    // sampled by both wings, instruments and trails, including historical times.
    // Local mechanical and convective gusts are added by their own models.
    const FVector2D Advected=XY-FlowTo*(Weather.WindSpeedMps*Seconds);
    const FVector NoisePosition(Advected.X*.018,Advected.Y*.018,Altitude*.018+Seconds*.025);
    auto Eddy=[&](const FVector& Offset)
    {
        return .72*FMath::PerlinNoise3D(NoisePosition+Offset)
            +.28*FMath::PerlinNoise3D(NoisePosition*2.71+Offset*1.37);
    };
    const double Amplitude=Weather.Turbulence*Weather.WindSpeedMps*(.3+.5*FMath::Exp(-AGL/65.))*FMath::SmoothStep(0.,5.,AGL);
    Result.TurbulenceNED=Amplitude*FVector(Eddy({13.2,6.8,32.1}),Eddy({49.5,2.7,8.3}),.7*Eddy({7.1,91.6,17.4}))
        +Local.TurbulenceNED+Thermal.TurbulenceNED;
    Result.VelocityNED+=Result.TurbulenceNED;
    return Result;
}
