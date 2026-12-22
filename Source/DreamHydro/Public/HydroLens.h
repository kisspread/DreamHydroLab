#pragma once

#include "CoreMinimal.h"

/** Camera measurement against an ascending rectilinear grid. Caller specifies units.
 * Each quad is split along the diagonal from (i,j) to (i+1,j+1).
 */
struct DREAMHYDRO_API FHydroLens
{
    static bool SurfaceAt(TConstArrayView<FVector> Vertices, int32 Width, FVector2D XY, double& Z, FVector2D* Gradient = nullptr);

    // 0 = ordinary view, .5 = waterline, 1 = submerged. Independent of simulation pause.
    float Progress = 0;
    float Target = 0;
    void Advance(float Seconds);
    void Adjust(float Direction,float Seconds);
    float Clearance(float Above,float Below) const;
};
