// See ThirdParty/WateryJS/LICENSE for the reference pack model.
#include "HydroPolar.h"

float FHydroPolar::Freeze(float Seconds)
{
    const float S=FMath::Fmod(Seconds,48.f);
    return FMath::SmoothStep(3.f,18.f,S)*(1.f-FMath::SmoothStep(23.f,39.f,S));
}

float FHydroPolar::Melt(float Seconds)
{
    const float S=FMath::Fmod(Seconds,48.f);
    return FMath::SmoothStep(23.f,33.f,S)*(1.f-FMath::SmoothStep(40.f,48.f,S));
}

float FHydroPolar::Attenuation(float Inside, float Frozen)
{
    const float Solid=FMath::SmoothStep(.35f,.95f,Frozen);
    const float Low=.36f*(1.f-.72f*Solid);
    return Low+(1.f-Low)*FMath::Exp(-FMath::Max(0.f,Inside)/(70.f-32.f*Solid));
}

float FHydroPolar::Swell(float X, float Y, float Seconds, float Gain)
{
    // Deep-water dispersion for three crossing waves (k in rad/m).
    return Gain*(.093f*FMath::Sin(.60f*X+.22f*Y-2.504f*Seconds)
        +.038f*FMath::Sin(.88f*X-.94f*Y-3.554f*Seconds)
        +.018f*FMath::Cos(1.96f*X+.71f*Y-4.522f*Seconds));
}

float FHydroPolar::Burst(float Radius, float Age, float Wavelength, float Height, float& Foam)
{
    Foam=0;
    if (Age<=0.f || Radius<0.f || Wavelength<=0.f || Height<=0.f) return 0;
    const float Speed=FMath::Sqrt(9.81f*Wavelength/(2.f*UE_PI))*1.05f;
    const float Phase=(Radius-Speed*Age)/Wavelength;
    if (Phase>1.3f || Phase< -2.6f) return 0;
    const float Onset=FMath::SmoothStep(0.f,.19f,Age);
    const float Loss=Onset*FMath::Exp(-.26f*Age)/FMath::Sqrt(1.f+Radius/Wavelength);
    const float Envelope=FMath::Exp(-(Phase>0.f ? 10.f : 1.75f)*Phase*Phase);
    Foam=FMath::Min(1.f,Loss*(1.55f*FMath::Exp(-52.f*Phase*Phase)+.56f*Envelope));
    return Height*Loss*Envelope*FMath::Cos(2.f*UE_PI*Phase);
}
