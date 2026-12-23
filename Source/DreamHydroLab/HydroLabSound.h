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
