#pragma once

#include "HydroAcoustics.h"

struct FHydroLabMesh;
struct FHydroLabCurrent;
struct FDreamSFXZone;

DECLARE_MULTICAST_DELEGATE_TwoParams(FHydroLabZones,const FHydroAcousticFrame&,const TArray<FDreamSFXZone>&);

/** Game-thread sampling and notification. World location inputs use UE centimetres. */
class DREAMHYDROLAB_API FHydroLabAcoustics : public FHydroAcousticEvent
{
public:
    void Update(int32 Id, float Time, bool bPaused, FVector ListenerCm, float DepthM,
        const FHydroLabMesh& Grid, TConstArrayView<FVector2D> Flow, TConstArrayView<FVector2D> Foam,
        const FHydroLabCurrent& Current, TConstArrayView<FVector3f> Touches, float IceMM);
    void Reset();
    // Zones are owned by the publisher for the duration of the synchronous callback.
    FHydroLabZones OnZones;
    static bool SupportsZones();
    const FHydroAcousticFrame& Latest() const { return Last; }

private:
    void Publish();
    FHydroAcousticFrame Last;
    TOptional<float> PreviousTime;
    int32 PreviousStudy=INDEX_NONE;
};
