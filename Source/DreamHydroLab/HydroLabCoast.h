#pragma once
#include "HydroLabMesh.h"

namespace LabCoast
{
    void Build(int Id,FHydroLabMesh& M);
    void Animate(int Id,float T,FHydroLabMesh& M);
    float Surface(int Id,float X,float Y,float T,FVector2D& Flow,FVector2D& Foam);
    void View(int Id,bool Alt,float T,FVector& Eye,FVector& Target);
}
