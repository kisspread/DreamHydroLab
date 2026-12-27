#include "HydroAcoustics.h"

bool FHydroAcousticFrame::Add(FName Kind, FVector PositionM, float SpeedMS, float EnergyJ, float Fill,
    int32 Contacts, bool bEstimated, FName Medium)
{
    if (Sources.Num()>=MaxSources || !IsActive() || !FMath::IsFinite(WindowSeconds) ||
        Kind.IsNone() || PositionM.ContainsNaN() || !FMath::IsFinite(SpeedMS) || SpeedMS<0 ||
        !FMath::IsFinite(EnergyJ) || EnergyJ<=0 || !FMath::IsFinite(Fill) || Contacts<0) return false;
    Sources.Add(FHydroAcousticSource{Kind,Medium,PositionM,SpeedMS,EnergyJ,
        FMath::Clamp(Fill,0.f,1.f),Contacts,bEstimated});
    return true;
}
