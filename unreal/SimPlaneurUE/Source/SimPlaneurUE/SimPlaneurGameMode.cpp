#include "SimPlaneurGameMode.h"
#include "SlopeFlightPawn.h"
#include "SimPlaneurHUD.h"
#include "SlopeWorld.h"
#include "ValleyNature.h"
#include "FarmPOI.h"
#include "WindFarmPOI.h"
#include "ValleyFlowScene.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "CompatibilityMode.h"

ASimPlaneurGameMode::ASimPlaneurGameMode()
{
    DefaultPawnClass = ASlopeFlightPawn::StaticClass();
    HUDClass = ASimPlaneurHUD::StaticClass();
}

void ASimPlaneurGameMode::StartPlay()
{
    CompatibilityMode::Apply();
    Super::StartPlay();
    if (UWorld* World = GetWorld())
    {
        // Build landmarks before the valley registers its complete aerodynamic
        // scenery. Their layout is also used to clear procedural vegetation.
        World->SpawnActor<AFarmPOI>();
        World->SpawnActor<AWindFarmPOI>();
        World->SpawnActor<ASlopeWorld>(ASlopeWorld::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
        World->SpawnActor<AValleyNature>();
        APlayerController* Controller = UGameplayStatics::GetPlayerController(World, 0);
        if (Controller && !Controller->GetPawn())
        {
            ASlopeFlightPawn* Plane = World->SpawnActor<ASlopeFlightPawn>(ASlopeFlightPawn::StaticClass(), FVector(0.0f, 0.0f, 8000.0f), FRotator::ZeroRotator);
            Controller->Possess(Plane);
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("SimSmoke")) && FParse::Param(FCommandLine::Get(),TEXT("LocalAirProof")))
            FPlatformMisc::RequestExitWithStatus(false,ValleyAir::CheckSceneFlow()?0:2);
    }
}
