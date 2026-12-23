#pragma once

#include "CoreMinimal.h"

namespace HydroControls
{
    constexpr int Count = 12;
    enum EAction : int
    {
        Pause = Count, Reset, Smaller, Larger, Hide, Mute, ButtonCount,
        Dive = ButtonCount, Waterline, Alternate, Thickness, ActionCount
    };
}

class APlayerController;
class UDreamWidget;
class UDreamText;
class UDreamRectBlock;

// The screen subsystem owns the hierarchy. The study actor polls the same
// physical mouse coordinates for this dock, camera drags and water impacts.
class FHydroLabDock
{
public:
    void Create(APlayerController* PC);
    void Update(int Scene, bool bPaused, bool bHidden, float WaveScale, float IceMM=16.f, bool bMuted=false);
    int Hit(float X, float Y, int Width, int Height) const;
    void Destroy();

private:
    TWeakObjectPtr<APlayerController> Player;
    TWeakObjectPtr<UDreamWidget> Page;
    TWeakObjectPtr<UDreamWidget> Panel;
    TWeakObjectPtr<UDreamRectBlock> Buttons[HydroControls::ButtonCount];
    TWeakObjectPtr<UDreamText> Captions[HydroControls::ButtonCount];
    TWeakObjectPtr<UDreamText> WaveAmount;
    TWeakObjectPtr<UDreamText> Hint;
    TWeakObjectPtr<UDreamText> Counter;
    int LastScene = -1;
    int LastHover = -1;
    bool bLastMuted=false;
    bool bLastPaused = false;
    bool bLastHidden = false;
    float LastIce=-1.f;
    float LastWave = -1.f;
};
