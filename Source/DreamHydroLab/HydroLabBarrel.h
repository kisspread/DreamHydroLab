#pragma once

#include "DreamPipelineGPU.h"
#include "HydroLabMesh.h"

namespace LabCoast
{
    /** Build once at selection. The vertex shader reads packed offsets via UV0. */
    void BuildBarrel(FHydroLabMesh& M);

    class FBarrel
    {
    public:
        bool Update(float Time,UTextureRenderTarget2D* Output,FString& Error);
#if WITH_DEV_AUTOMATION_TESTS
        bool Readback(TArray<uint8>& Bytes,FString& Error) const
        {
            return Pipeline.SnapshotTextureSync(TEXT("Motion"),0,Bytes,Error);
        }
#endif
    private:
        FDreamPipelineGPU Pipeline;
        TOptional<float> LastTime;
    };

    namespace BarrelData
    {
        constexpr int Rows=270, Columns=139, Droplets=2450;
        constexpr int SheetCount=Rows*Columns, VertexCount=SheetCount+Droplets*4;
        constexpr int Width=512, Height=128;
        static_assert(VertexCount<=Width*Height);

        // Use one deterministic sequence for the CPU fallback, WPO rest positions
        // and initial GPU upload. Keep draw order independent of compiler argument order.
        struct FDrop
        {
            float Phase,Along,Station,Radius;
            FVector3f Velocity;
            FDrop(int Id,FRandomStream& R)
            {
                Phase=R.FRand();
                Along=R.FRandRange(-6.8f,3.6f);
                Station=.414f+.061f*R.FRand();
                Velocity.Z=R.FRandRange(-.89f,.35f)+(Id%3?1.94f:0.f);
                Velocity.Y=R.FRandRange(-.34f,1.98f);
                Velocity.X=R.FRandRange(-.83f,.83f);
                Radius=R.FRandRange(.0015f,.008f);
            }
        };
    }
}
