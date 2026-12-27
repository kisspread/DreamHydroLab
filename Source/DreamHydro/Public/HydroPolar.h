// Ice pack damping and seasonal cycle adapted from WateryJS src/ice/pack-field.js
// and demo/pack/study.js. Copyright (c) 2026 Max Liebscher and WateryJS contributors (MIT).
#pragma once
#include "CoreMinimal.h"

/** Ice-borne waves, units in metres and seconds. The caller supplies the ice edge or impact origin. */
struct DREAMHYDRO_API FHydroPolar
{
    static float Freeze(float Seconds);
    static float Melt(float Seconds);
    static float Attenuation(float Inside, float Frozen);
    static float Swell(float X, float Y, float Seconds, float Gain);

    /** Outward travelling wave packet and breaking front. Age starts at impact. */
    static float Burst(float Radius, float Age, float Wavelength, float Height, float& Foam);
};
