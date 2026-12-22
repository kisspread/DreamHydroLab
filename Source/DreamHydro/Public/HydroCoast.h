// Shore profile, compensated bore and lip ordinates adapted from WateryJS 3218d93 (MIT).
// Copyright (c) 2026 Max Liebscher and WateryJS contributors. See ThirdParty/WateryJS/LICENSE.
#pragma once
#include "CoreMinimal.h"

namespace DreamHydro::Coast
{
    /** SI units. +X alongshore, +Y landward, Z up. The waterline at rest is Y=0. */
    DREAMHYDRO_API float Profile(float Landward);
    /** Dimensionless incoming broken wave including its compensating trough. */
    DREAMHYDRO_API float Bore(float SecondsFromArrival);

    struct FSwash
    {
        float Height;
        FVector2D Velocity;
        float Foam;
        float Roller;
    };

    /** A train of oblique incoming fronts running onto a uniform beach slope. */
    DREAMHYDRO_API FSwash Swash(float X, float Landward, float Seconds);

    /** One position along a peeling breaker. Station is monotone in material space only. */
    struct DREAMHYDRO_API FSection
    {
        float Base;
        float Height;
        float Flight;
        float Fold;
        FVector2D Point(float Station) const;
    };
}
