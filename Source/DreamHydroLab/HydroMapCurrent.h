#pragma once

#if HYDROLAB_WITH_MAP
#include "DreamMapRiver.h"
#include "HydroRiverFlow.h"
#include "HydroWhitewater.h"

namespace HydroMap
{
// All solver values use metres. Only the survey and rendering adapters see UE centimetres.
struct FCurrent
{
    FHydroRiverFlow Field;
    FHydroWhitewater Whitewater;
    float Length = 0.f;
    float Width = 0.f;
    float Discharge = 0.f;
    TArray<float> SectionDischarge; // total m³/s per row when tributaries are present
    TArray<float> Contact;
    TArray<float> Head;
    TArray<float> Injection;

    bool Bake(const DreamMapRiver::FSurvey& Data, FString& Problem, bool bVisual);
    bool Moving() const { return Field.bOpen && (Discharge > 0.f || !SectionDischarge.IsEmpty()); }
    bool Advance(float Dt);
    void ReadFroth(TArray<uint8>& Pixels) const;
};
}
#endif
