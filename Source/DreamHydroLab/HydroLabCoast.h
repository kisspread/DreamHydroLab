#pragma once
#include "HydroLabMesh.h"

namespace LabCoast
{
    void Build(int Id,FHydroLabMesh& M);
    void Animate(int Id,float T,FHydroLabMesh& M);
    float Surface(int Id,float X,float Y,float T,FVector2D& Flow,FVector2D& Foam);
    /** Weighted centre (metres), impact speed (m/s), and active lip fraction [0,1]. */
    float Breaking(float Time,FVector& PositionM,float& ImpactSpeedMS);
    void View(int Id,bool Alt,float T,FVector& Eye,FVector& Target);
}
