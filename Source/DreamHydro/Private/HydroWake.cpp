// Ring speed and dispersion adapted from WateryJS src/skiff/wake.js (3218d93).
// Copyright (c) 2026 Max Liebscher and WateryJS contributors. See ThirdParty/WateryJS/LICENSE.
#include "HydroWake.h"

void FHydroWake::Rebuild(float Time,TFunctionRef<FHydroWakeSource(float)> History,float HalfLength)
{
    constexpr float Interval=.16f;
    constexpr int32 Count=44;
    Packets.Reset(Count);
    if (!FMath::IsFinite(Time) || !(HalfLength>0)) return;
    const float First=FMath::FloorToFloat(Time/Interval)*Interval;
    for (int32 I=0; I<Count; ++I)
    {
        const float Birth=First-I*Interval;
        const auto Source=History(Birth);
        const float U=Source.Velocity.Size();
        if (!(U>.6f) || !FMath::IsFinite(U) || Source.Centre.ContainsNaN()) continue;
        const FVector2f D=Source.Velocity/U;
        const float Age=FMath::Max(0.f,Time-Birth);
        const float Radius=.62f+.3f*U*Age;
        const float Length=FMath::Clamp(.085f*U*U,.55f,3.4f)*(1.f+.06f*Age);
        const float Energy=FMath::SmoothStep(.6f,2.8f,U)*(1-.35f*FMath::SmoothStep(4.5f,8.f,U))
            *FMath::SmoothStep(0.f,Interval,Age)*(1-FMath::SmoothStep(5.6f,6.88f,Age));
        const float Amp=.062f*Energy*U*Interval*expf(-Age/5.5f)/(1+.2f*Radius);
        Packets.Add(FPacket{Source.Centre+D*(HalfLength*.76f),Source.Centre-D*(HalfLength+.18f),D,
                          Radius,Amp,1.f/Length,Energy*expf(-.48f*Age),Age,U});
    }
}

float FHydroWake::Sample(float X,float Y,FVector2D& Flow,FVector2D& Foam) const
{
    const FVector2f P(X,Y);
    float H=0, Aeration=0, White=0;
    FVector2f Current=FVector2f::ZeroVector;
    for (const auto& Q : Packets)
    {
        const FVector2f A=P-Q.Bow;
        const float R2=A.SizeSquared();
        if (R2<FMath::Square(Q.Radius+1.5f) && R2>FMath::Square(FMath::Max(0.f,Q.Radius-3.5f)))
        {
            const float R=sqrtf(R2+.0001f);
            const float Phase=(R-Q.Radius)*Q.InverseLength;
            const float Lobe=(A.X*Q.Direction.Y-A.Y*Q.Direction.X)/R;
            const float W=expf(-FMath::Square(Phase*(Phase>0?3.33f:1.05f)));
            H+=Q.Height*Lobe*Lobe*W*cosf(6.2831853f*Phase);
            White+=Q.Energy*Lobe*Lobe*W*.38f;
        }
        const FVector2f B=P-Q.Prop;
        const float W=.32f+.27f*Q.Age;
        if (B.SizeSquared()>9*W*W) continue;
        const float Across=B.X*Q.Direction.Y-B.Y*Q.Direction.X;
        const float Along=FVector2f::DotProduct(B,Q.Direction);
        const float Power=Q.Energy*Q.Speed*.16f*expf(-FMath::Square(Along/.56f));
        const float Jet=Power*expf(-FMath::Square(Across/W));
        Aeration+=Jet;
        White+=Power*expf(-FMath::Square((fabsf(Across)-W*.78f)/(.18f+.43f*W)));
        Current-=Q.Direction*Jet;
    }
    Flow=FVector2D(Current);
    Foam=FVector2D(FMath::Min(1.f,White),FMath::Min(1.f,Aeration));
    return H;
}
