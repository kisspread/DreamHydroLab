#pragma once

#include "DreamPipelineGPU.h"

class FHydroLabWind
{
public:
    bool Open(bool bStream, FString& Error);
    bool Update(float Seconds, UTextureRenderTarget2D* Target, FString& Error);
#if WITH_DEV_AUTOMATION_TESTS
    bool Readback(TArray<uint8>& Bytes, FString& Error) const
    {
        return Pipeline.SnapshotTextureSync(TEXT("Atlas"), 0, Bytes, Error);
    }
#endif

private:
    FDreamPipelineGPU Pipeline;
    TArray<uint8> Samples;
    bool bStreaming = false;
    TOptional<float> LastTime;
};
