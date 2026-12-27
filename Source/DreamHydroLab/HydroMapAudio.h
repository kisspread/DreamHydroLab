#pragma once

#if HYDROLAB_WITH_MAP
#include "HydroMapCurrent.h"
#include "HydroAcoustics.h"

namespace HydroMap
{
struct FEmitter
{
    FVector LocationM = FVector::ZeroVector;
    float Speed = 0.f;
    float Foam = 0.f;
    float Contact = 0.f;
    float Volume = 0.f;
    FVector2f Direction = FVector2f(1.f,0.f);
};

void SurveySound(const DreamMapRiver::FSurvey& Data, const FCurrent& Current, TArray<FEmitter>& Out);
float Observe(TConstArrayView<FEmitter> Sources, const FVector& EarM, float T, float Dt,
              FHydroAcousticFrame& Out);
TSharedPtr<DreamMapRiver::IAcoustics> AttachSound(AActor& Terrain,
    const DreamMapRiver::FSurvey& Data, const FCurrent* Existing, FString& Problem);
#if HYDROLAB_WITH_SFX && WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
bool CheckAudition(AActor& Terrain,DreamMapRiver::FSurvey Survey,FString& Problem);
bool InspectPlayback(UWorld& World, FVector Location, FEmitter& Nearest, int32& Voices);
#endif
}
#endif
