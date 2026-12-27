#pragma once

#include "CoreMinimal.h"

/** World-space horizontal velocity in m/s. Local rain exposure in [0,1]. */
struct FHydroEnvironment
{
    FVector2D Wind = FVector2D::ZeroVector;
    float Rain = 0.f;

    // Art-directed response of small waves. Long ocean swell is independent of local weather.
    float RippleScale() const
    {
        return FMath::Clamp(1.f + .045f * float(Wind.Size()) + .16f * Rain, 1.f, 1.8f);
    }
};
