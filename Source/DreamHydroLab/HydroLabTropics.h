#pragma once
#include "HydroLabMesh.h"
#include "HydroWake.h"

namespace LabTropics
{
    FHydroWakeSource Route(float T);
    struct FField
    {
        FHydroWake Trail;
        TArray<FVector4f> RootChart;
        void Prepare(int Id,float T);
        float Surface(int Id,float X,float Y,float T,FVector2D& Flow,FVector2D& Foam) const;
    };
    void Build(int Id,FHydroLabMesh& M,FField& Field);
    void Animate(int Id,float T,FHydroLabMesh& M);
    void View(int Id,bool Alt,float T,FVector& Eye,FVector& Target);
}
