#pragma once

#include "CoreMinimal.h"

/** Mechanical input to a sound renderer. Coordinates are world metres.
 * Energy is integrated over the frame interval. It is not radiated sound energy. */
struct FHydroAcousticSource
{
    FName Kind;
    FName Medium;
    FVector PositionM = FVector::ZeroVector;
    float SpeedMS = 0;
    float EnergyJ = 0;
    float Fill = 0;
    int32 Contacts = 0;
    bool bEstimated = true;
};

/** A bounded game-thread observation. Default construction is a silence message. */
struct DREAMHYDRO_API FHydroAcousticFrame
{
    static constexpr int32 MaxSources = 16;
    int32 Study = INDEX_NONE;
    float Time = 0;
    float WindowSeconds = 0;
    FVector ListenerM = FVector::ZeroVector;
    float DepthM = 0; // Positive below the local free surface.
    float Immersion = 0;
    float FlowMS = 0;
    float CrestM = 0;
    float HeightRmsM = 0;
    float Foam = 0;
    float AerationProxy = 0; // Coverage/contact estimate, not volumetric gas fraction.
    float Breaking = 0;
    float PlungeWatts = 0; // Integrated over the sampled, capped impact band.
    float HullSpeedMS = 0;
    float IceLoad = 0;
    float Frozen = 0;
    TArray<FHydroAcousticSource,TInlineAllocator<MaxSources>> Sources;

    bool IsActive() const { return WindowSeconds>0; }
    bool Add(FName Kind, FVector PositionM, float SpeedMS, float EnergyJ, float Fill,
        int32 Contacts=0, bool bEstimated=true, FName Medium=TEXT("Water"));

    /** Optional adapter. Instantiate with TArray<FDreamSFXParticleEvent> in the listening module.
     * Conversions happen once, at the engine boundary. An empty frame clears the batch. */
    template<typename EventType>
    void ToParticleEvents(TArray<EventType>& Out) const
    {
        Out.Reset();
        if (!IsActive()) return;
        Out.Reserve(Sources.Num());
        for (const FHydroAcousticSource& S : Sources)
        {
            auto& E=Out.AddDefaulted_GetRef();
            E.Position=S.PositionM*100.;
            E.Normal=FVector::UpVector;
            E.Kind=S.Kind;
            E.Medium=S.Medium;
            E.SpeedCmS=S.SpeedMS*100.f;
            E.EnergyJ=S.EnergyJ;
            E.WindowSeconds=WindowSeconds;
            E.EventsPerSecond=S.Contacts/WindowSeconds;
            E.Fill=S.Fill;
        }
    }
};

DECLARE_MULTICAST_DELEGATE_OneParam(FHydroAcousticEvent, const FHydroAcousticFrame&);
