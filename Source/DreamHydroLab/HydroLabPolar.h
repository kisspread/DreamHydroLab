#pragma once

#include "HydroLabMesh.h"
#include "DreamPipelineGPU.h"

namespace LabPolar
{
    class FPack
    {
    public:
        bool Update(float Time, UTextureRenderTarget2D* Output, FString& Error);
#if WITH_DEV_AUTOMATION_TESTS
        bool Readback(TArray<uint8>& Bytes, FString& Error) const
        {
            return Pipeline.SnapshotTextureSync(TEXT("Poses"),0,Bytes,Error);
        }
#endif
    private:
        FDreamPipelineGPU Pipeline;
        TOptional<float> LastTime;
    };
    void Build(int Id, FHydroLabMesh& M, bool bGpuPack=false);
    void Animate(int Id, float T, FHydroLabMesh& M, bool bGpuPack=false);
    float Surface(int Id, float X, float Y, float T, FVector2D& Flow, FVector2D& Foam);
    void View(int Id, bool Alt, float T, FVector& Eye, FVector& Target);
}
