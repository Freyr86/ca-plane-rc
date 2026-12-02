#pragma once

#include "CoreMinimal.h"

class AActor;

namespace ValleyAir
{
    // Build once from the scenery actually placed in the world. Never walk
    // rendering components or collision geometry from the flight sampling path.
    void RegisterSceneFlow(const AActor& Scenery);
    void UnregisterSceneFlow(const AActor& Scenery);
    bool CheckSceneFlow();
}
