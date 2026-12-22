#pragma once
#include "CoreMinimal.h"

/** One sample of a powered hull trajectory, SI units in the horizontal plane. */
struct FHydroWakeSource
{
    FVector2f Centre;
    FVector2f Velocity;
};

/** Retarded wave and aeration samples. Rebuild once per frame from a motion history.
 *  Earlier packets continue spreading after the boat turns or stops. */
class DREAMHYDRO_API FHydroWake
{
public:
    void Rebuild(float Time, TFunctionRef<FHydroWakeSource(float)> History, float HalfLength=2.15f);
    float Sample(float X,float Y,FVector2D& Flow,FVector2D& Foam) const;
private:
    struct FPacket
    {
        FVector2f Bow, Prop, Direction;
        float Radius, Height, InverseLength, Energy, Age, Speed;
    };
    TArray<FPacket> Packets;
};
