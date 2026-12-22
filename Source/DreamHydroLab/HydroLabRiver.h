#pragma once
#include "HydroLabMesh.h"

// The test landscape and the real DreamHydro solver share the same bed, stone sites and units.
// +S is downstream (-world X). River lateral coordinates are world Y.
struct FHydroLabCurrent
{
    FHydroRiverFlow Field;
    FHydroWhitewater Bubbles;
    TArray<FVector4f> Impacts;
    TArray<float> Sources, Head, Contact;
    static constexpr int Rows=341, Cols=129;
    static constexpr float Length=23.f,Width=9.2f;
    float Clock=0;
    bool Falls=false;
    void Setup(int Id);
    void Advance(float T);
    float Sample(float X,float Y,float T,FVector2D& Flow,FVector2D& Foam) const;
};
