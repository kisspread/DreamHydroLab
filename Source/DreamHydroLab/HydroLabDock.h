#pragma once

#include "CoreMinimal.h"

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
    void Update(int Scene, bool bPaused, bool bHidden, float WaveScale, float IceMM=16.f);
    int Hit(float X, float Y, int Width, int Height) const;
    void Destroy();

private:
    TWeakObjectPtr<APlayerController> Player;
    TWeakObjectPtr<UDreamWidget> Page;
    TWeakObjectPtr<UDreamWidget> Panel;
    TWeakObjectPtr<UDreamRectBlock> Buttons[11];
    TWeakObjectPtr<UDreamText> Captions[11];
    TWeakObjectPtr<UDreamText> WaveAmount;
    TWeakObjectPtr<UDreamText> Hint;
    int LastScene = -1;
    int LastHover = -1;
    bool bLastPaused = false;
    bool bLastHidden = false;
    float LastIce=-1.f;
    float LastWave = -1.f;
};
