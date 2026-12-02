#pragma once

#include "CoreMinimal.h"

class AActor;

namespace GondolaVisual
{
    // Coordinates are centimetres. PlatformCentre is the top of the walkable
    // slab; the terminal sheave is 500 cm above it, with lanes at +/-260 cm.
    void BuildStation(AActor* Owner,const FVector& PlatformCentre,const FVector& TowardLine,bool Arrival);

    // The cabin stays vertical. Its clamp meets CableAttachment and its floor
    // is 420 cm below the cable, independently of the slope of AlongLine.
    void BuildCabin(AActor* Owner,const FVector& CableAttachment,const FVector& AlongLine);
}
