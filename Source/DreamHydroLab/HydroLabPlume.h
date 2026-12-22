#pragma once

#include "DreamPipelineGPU.h"
#include "HydroLabRiver.h"

/** Translates the dimensioned pool survey to the local grid used by Plunge.dcomp. */
class FHydroLabPlume
{
public:
    bool Step(const FHydroLabCurrent& Pool, UTextureRenderTarget2D* Target, FString& Error);
    void Reset() { LastTime.Reset(); }

#if WITH_DEV_AUTOMATION_TESTS
    bool Inspect(TArray<uint8>& Bytes, FString& Error) const
    {
        return Pipeline.SnapshotSync(TEXT("Bubbles"), Bytes, Error);
    }
    bool InspectFoam(TArray<uint8>& Bytes, FString& Error) const
    {
        return Pipeline.SnapshotSync(TEXT("Foam"), Bytes, Error);
    }
#endif

private:
    FDreamPipelineGPU Pipeline;
    TOptional<float> LastTime;
};
