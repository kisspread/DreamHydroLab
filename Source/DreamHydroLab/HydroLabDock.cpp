#include "HydroLabDock.h"

#include "Core/Components/DreamRectBlock.h"
#include "Core/Components/DreamText.h"
#include "Core/Components/DreamWidget.h"
#include "Core/DreamScreenUISubsystem.h"
#include "DreamUIBPLibrary.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace HydroLabDockDesign
{
    constexpr float W = 840.f;
    constexpr float H = 114.f;
    constexpr float BottomGap = 18.f;
    const FColor Mint(157, 248, 225);
    const FColor Ink(8, 36, 41);
    const FColor White(238, 251, 250);
    const FColor Quiet(188, 213, 216);
    const FColor Base(30, 53, 61);
    const FColor Hover(49, 81, 89);

    struct FRegion
    {
        float Left, Top, Width, Height;
        const TCHAR* Label;
        bool Contains(float X, float Y) const
        {
            return X >= Left && X < Left + Width && Y >= Top && Y < Top + Height;
        }
    };

    // The index is the action id. Positions are design pixels from the top left.
    constexpr FRegion Regions[] = {
        {148, 12, 107, 37, TEXT("Lake")},
        {261, 12, 107, 37, TEXT("Rapids")},
        {374, 12, 107, 37, TEXT("Waterfall")},
        {487, 12, 107, 37, TEXT("Lagoon")},
        {600, 12, 107, 37, TEXT("Open sea")},
        {713, 12, 111, 37, TEXT("Ice edge")},
        {739, 71, 85, 32, TEXT("Pause")},
        {565, 71, 85, 32, TEXT("Reset  R")},
        {394, 71, 32, 32, TEXT("-")},
        {497, 71, 32, 32, TEXT("+")},
        {658, 71, 73, 32, TEXT("Hide  H")}
    };

    float DisplayScale(int Width, int Height)
    {
        const float Preferred = FMath::Max(1.f, Height / 900.f);
        return FMath::Min3(Preferred, Width / (W + 32.f), Height / (H + 2.f * BottomGap));
    }

    template<typename VisualType>
    VisualType* Add(UDreamWidget* Parent, const TCHAR* Name, const FRegion& Box)
    {
        UDreamWidget* Child = UDreamUIBPLibrary::ConstructWidget(Parent, Name, VisualType::StaticClass());
        Child->SetParent(Parent, false);
        const FVector2D Origin(0, 1);
        Child->SetHorizontalAndVerticalAnchorMinMax(Origin, Origin, false, false);
        Child->SetPivot(FVector2D(.5, .5));
        Child->SetAnchoredPositionAndSizeDelta(
            FVector2D(Box.Left + Box.Width * .5, -Box.Top - Box.Height * .5),
            FVector2D(Box.Width, Box.Height));
        return Child->GetVisual<VisualType>();
    }

    void Paint(UDreamRectBlock* Block, FColor Fill, float Radius)
    {
        Block->SetCornerRadiusUnitMode(EDreamRectBlockUnitMode::Value);
        Block->SetCornerRadius(FVector4(Radius, Radius, Radius, Radius));
        Block->SetBodyColor(Fill);
    }

    UDreamText* Label(UDreamWidget* Parent, const FRegion& Box, float Size, FColor Tint, bool bBold = false)
    {
        UDreamText* Text = Add<UDreamText>(Parent, Box.Label, Box);
        Text->SetFontSize(Size);
        Text->SetColor(Tint);
        if (bBold) Text->SetFontStyle(EDreamUITextFontStyle::Bold);
        Text->SetAutoWrapText(false);
        Text->SetText(FText::FromString(Box.Label));
        return Text;
    }
}

void FHydroLabDock::Create(APlayerController* PC)
{
    using namespace HydroLabDockDesign;
    Destroy();
    if (!IsValid(PC) || !PC->IsLocalController() || !PC->GetWorld()) return;
    UDreamScreenUISubsystem* Screen = PC->GetWorld()->GetSubsystem<UDreamScreenUISubsystem>();
    if (!Screen) return;
    UDreamWidget* Root = UDreamUIBPLibrary::ConstructWidget(PC, TEXT("Hydro Lab"), nullptr);
    if (!Root) return;
    Player = PC;
    Page = Root;
    Screen->AddToViewport(Root, 20);
    Root->SetRaycastable(EDreamWidgetRaycastableType::Disabled);

    UDreamWidget* Dock = UDreamUIBPLibrary::ConstructWidget(Root, TEXT("Dock"), UDreamRectBlock::StaticClass());
    Panel = Dock;
    Dock->SetParent(Root, false);
    const FVector2D Bottom(.5, 0);
    Dock->SetHorizontalAndVerticalAnchorMinMax(Bottom, Bottom, false, false);
    Dock->SetPivot(FVector2D(.5, .5));
    Dock->SetSizeDelta(FVector2D(W, H));
    UDreamRectBlock* Surface = Dock->GetVisual<UDreamRectBlock>();
    Paint(Surface, FColor(11, 31, 38, 242), 20);
    Surface->SetEnableBorder(true);
    Surface->SetBorderWidth(1.f);
    Surface->SetBorderColor(FColor(188, 247, 235, 45));
    Surface->SetEnableOuterShadow(true);
    Surface->SetOuterShadowColor(FColor(0, 10, 18, 72));
    Surface->SetOuterShadowBlur(14.f);
    Surface->SetOuterShadowDistance(3.f);

    // A small waveform, independent of any installed symbol font.
    constexpr float Heights[] = {8, 16, 23, 14, 9};
    for (int I = 0; I < int(UE_ARRAY_COUNT(Heights)); ++I)
    {
        const FRegion Bar{20.f + 5.f * I, 30.f - Heights[I] * .5f, 3, Heights[I], TEXT("Wave")};
        Paint(Add<UDreamRectBlock>(Dock, Bar.Label, Bar), Mint, 1.5f);
    }
    Label(Dock, {47, 12, 92, 37, TEXT("Hydro Lab")}, 18, White, true);
    Paint(Add<UDreamRectBlock>(Dock, TEXT("Rule"), {16, 60, 808, 1, nullptr}), FColor(180, 235, 230, 43), 0);
    Hint=Label(Dock, {14, 70, 310, 34, TEXT("Drag to orbit    /    Scroll to zoom    /    Click for ripples")}, 12, Quiet);
    Label(Dock, {332, 71, 58, 32, TEXT("Waves")}, 14, White);
    WaveAmount = Label(Dock, {426, 71, 71, 32, TEXT("1.00x")}, 14, Mint, true);
    Paint(Add<UDreamRectBlock>(Dock, TEXT("Divider"), {546, 75, 1, 24, nullptr}), FColor(180, 235, 230, 50), 0);

    for (int I = 0; I < int(UE_ARRAY_COUNT(Regions)); ++I)
    {
        const FRegion& Box = Regions[I];
        UDreamRectBlock* Background = Add<UDreamRectBlock>(Dock, Box.Label, Box);
        Paint(Background, Base, I == 6 ? 16.f : 9.f);
        Buttons[I] = Background;
        const float Size = I < 6 ? 15.f : (I == 8 || I == 9 ? 21.f : 14.f);
        Captions[I] = Label(Dock, Box, Size, White, I <= 6);
    }
    Update(0, false, false, 1.f);
}

int FHydroLabDock::Hit(float X, float Y, int Width, int Height) const
{
    using namespace HydroLabDockDesign;
    if (!Panel.IsValid() || bLastHidden || Width <= 0 || Height <= 0) return -1;
    const float Scale = DisplayScale(Width, Height);
    X = (X - Width * .5f) / Scale + W * .5f;
    Y = (Y - Height) / Scale + H + BottomGap;
    if (X < 0 || X >= W || Y < 0 || Y >= H) return -1;
    for (int I = 0; I < int(UE_ARRAY_COUNT(Regions)); ++I)
    {
        if (Regions[I].Contains(X, Y)) return I;
    }
    return 11;
}

void FHydroLabDock::Update(int Scene, bool bPaused, bool bHidden, float WaveScale, float IceMM)
{
    using namespace HydroLabDockDesign;
    APlayerController* PC = Player.Get();
    UDreamWidget* Dock = Panel.Get();
    UDreamWidget* Root = Page.Get();
    if (!PC || !Root || !Dock) return;
    if (bHidden != bLastHidden)
    {
        Dock->SetVisibility(bHidden ? EDreamWidgetVisibility::Hidden : EDreamWidgetVisibility::Visible);
        bLastHidden = bHidden;
    }
    if (bHidden) return;
    int32 Width = 0, Height = 0;
    PC->GetViewportSize(Width, Height);
    if (Width <= 0 || Height <= 0) return;

    // DreamGUI may scale its canvas independently from physical viewport pixels.
    const float Scale = DisplayScale(Width, Height);
    const float SX = Scale * Root->GetWidth() / Width;
    const float SY = Scale * Root->GetHeight() / Height;
    if (SX > 0 && SY > 0)
    {
        Dock->SetRelativeScale(FVector(1, SX, SY));
        Dock->SetAnchoredPosition(FVector2D(0, (BottomGap + H * .5f) * SY));
    }
    float X, Y;
    const int Hot = PC->GetMousePosition(X, Y) ? Hit(X, Y, Width, Height) : -1;
    if (Hot == LastHover && Scene == LastScene && bPaused == bLastPaused && LastWave == WaveScale && LastIce==IceMM) return;
    if (LastWave != WaveScale && WaveAmount.IsValid())
        WaveAmount->SetText(FText::FromString(FString::Printf(TEXT("%.2fx"), WaveScale)));
    if (bPaused != bLastPaused && Captions[6].IsValid())
        Captions[6]->SetText(FText::FromString(bPaused ? TEXT("Play") : TEXT("Pause")));
    for (int I = 0; I < int(UE_ARRAY_COUNT(Regions)); ++I)
    {
        const bool bDisabled = (I == 8 && WaveScale <= .25f) || (I == 9 && WaveScale >= 2.f);
        const bool bAccent = I == Scene || I == 6;
        const bool bHot = I == Hot && !bDisabled;
        const FColor Fill = bAccent ? (bHot ? White : Mint) : (bHot ? Hover : Base);
        const FColor Tint = bDisabled ? FColor(95, 122, 126) : (bAccent ? Ink : White);
        if (Buttons[I].IsValid()) Buttons[I]->SetBodyColor(Fill);
        if (Captions[I].IsValid()) Captions[I]->SetColor(Tint);
    }
    if (Hint.IsValid() && (Scene!=LastScene || IceMM!=LastIce))
    {
        FString Message=TEXT("Drag to orbit    /    Scroll to zoom    /    V  Camera");
        if(Scene==0) Message=TEXT("V  Camera      D  Dive      X  Waterline");
        if(Scene==5) Message=FString::Printf(TEXT("V  Camera     I  Ice thickness    %.0f mm"),IceMM);
        Hint->SetText(FText::FromString(Message));
    }
    LastIce=IceMM;
    LastScene = Scene;
    LastHover = Hot;
    LastWave = WaveScale;
    bLastPaused = bPaused;
}

void FHydroLabDock::Destroy()
{
    if (UDreamWidget* Root = Page.Get())
    {
        if (UWorld* World = Root->GetWorld())
            if (UDreamScreenUISubsystem* Screen = World->GetSubsystem<UDreamScreenUISubsystem>())
                Screen->RemoveFromViewport(Root);
    }
    *this = FHydroLabDock();
}
