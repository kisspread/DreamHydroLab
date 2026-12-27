#pragma once
#include "CoreMinimal.h"

class AHydroLabStudy;
class UCameraComponent;

// The host owns the audio components. The core simulation has no mixer dependency.
class FHydroLabSound
{
public:
    FHydroLabSound();
    ~FHydroLabSound();
    void Open(AHydroLabStudy& Study,UCameraComponent& Camera,bool Film,bool Record);
    void StartCapture();
    void Toggle();
    bool Muted() const;
    void RenderFrame(int FrameInShot,int Length);
    void Finish(bool Dive);
private:
    struct FImpl;
    TUniquePtr<FImpl> Impl;
};

#if HYDROLAB_WITH_MAP && HYDROLAB_WITH_SFX
struct FHydroAcousticFrame;
class UWorld;

// One pair of real HydroLab MetaSound sources per world. The map does not
// require a Study actor, game mode override, dedicated camera or HUD.
class FHydroMapVoices
{
public:
    FHydroMapVoices();
    ~FHydroMapVoices();
    void Update(UWorld& World, const FHydroAcousticFrame& Frame, FVector Right, float Level);
    void Close();
#if WITH_DEV_AUTOMATION_TESTS
    int32 ActiveCount() const;
#endif
private:
    struct FImpl;
    TUniquePtr<FImpl> Impl;
};
#endif
