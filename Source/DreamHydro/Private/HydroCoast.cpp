// Adapted from WateryJS src/swash/{beach,waves}.js and src/surf-zone.js (3218d93, MIT).
// Copyright (c) 2026 Max Liebscher and WateryJS contributors. See ThirdParty/WateryJS/LICENSE.
#include "HydroCoast.h"
#include <cmath>

namespace DreamHydro::Coast
{
    namespace
    {
        float Soft(float X) { return X>24.f ? X : std::log1p(std::exp(X)); }
        float Bed(float X)
        {
            return .058f*X-.0147f*Soft(-(X+.3f)/.35f)-.0133f*Soft((X-3.1f)/.35f)
                 + .08f*Soft(-(X+8.f)/2.f)+.15f*Soft((X-9.f)/3.f);
        }
        constexpr float Period=7.1f;
        constexpr float Celerity=1.980909f; // sqrt(g * 0.4 m)
        float Sat(float U) { return FMath::Clamp(U,0.f,1.f); }
        float Bell(float X) { return expf(-X*X); }
        struct FLipPoint { float Y,Z,Weight; };
        constexpr FLipPoint Lip[] = {
            {-3.6f,0,0},{-2.9f,.05f,0},{-2.2f,.23f,0},{-1.45f,.49f,0},{-.82f,.77f,0},{-.18f,.97f,0},
            {.36f,1.055f,.045f},{.79f,.991f,.18f},{1.092f,.84f,.51f},{1.247f,.624f,.86f},
            {1.242f,.532f,1},{1.158f,.512f,.987f},{.949f,.683f,.68f},{.653f,.769f,.28f},
            {.429f,.697f,.05f},{.291f,.51f,0},{.302f,.283f,0},{.465f,.094f,0},
            {.736f,.014f,0},{1.061f,0,0},{1.55f,0,0},{2.12f,0,0},{2.87f,0,0},{3.6f,0,0}
        };
        // Spline knots are equally spaced in material coordinates, including the returning face.
        FVector3f Evaluate(float S)
        {
            const float U=23.f*Sat(S);
            const int32 I=FMath::Min(22,int32(U));
            const float F=U-I;
            auto Knot=[](int32 Index){
                const FLipPoint P=Lip[FMath::Clamp(Index,0,23)];
                return FVector3f(P.Y,P.Z,P.Weight);
            };
            const FVector3f A=Knot(I-1),B=Knot(I),C=Knot(I+1),D=Knot(I+2);
            return B+.5f*F*((C-A)+F*(2.f*A-5.f*B+4.f*C-D+F*(3.f*(B-C)+D-A)));
        }
    }

    float Profile(float Landward)
    {
        static const float Offset=Bed(0);
        return Bed(Landward)-Offset;
    }

    float Bore(float T)
    {
        if(T < -1.2f || T > 9.f) return 0;
        return .59610554f*(1.f+tanhf(T/.17f))*expf(-FMath::Max(0.f,T)*.5f)
               -.85950143f*Bell((T-4.1f)/1.55f);
    }

    FSwash Swash(float X,float Y,float T)
    {
        // The leading edge slows up the beach. Successive pulses overlap at the trough.
        const float Lag=Y/Celerity+.08f*FMath::Square(FMath::Clamp(Y,0.f,4.f));
        const float Clock=T-Lag-.071f*X+.075f*sinf(2.52f*X)+.035f*sinf(7.37f*X+T*.43f);
        const float Age=Clock-Period*floorf(Clock/Period);
        const float A=Age>Period-.95f ? Age-Period : Age;
        const float H=.174f+.024f*sinf(1.14f*X-.53f*T)+.014f*sinf(2.86f*X+.72f*T);
        const float Eta=H*(Bore(Age)+Bore(Age+Period)+Bore(Age-Period));
        const float Front=Bell((A-.17f)*2.4f);
        const float Return=Bell((A-2.87f)*.85f);
        const float Speed=1.48f*Front+.4f*Eta/.18f-.72f*Return;
        const float Foam=.75f*Bell((A-.39f)*1.16f)+.23f*Return+.13f*Bell((A-1.52f)*1.2f);
        return {Eta,FVector2D(.12f*sinf(X*2.f+T)*Speed,Speed),Sat(Foam),Front};
    }

    FVector2D FSection::Point(float S) const
    {
        const FVector3f P=Evaluate(S);
        const float W=Sat(P.Z);
        const float D=(Sat(S)-.5f)*7.2f;
        const float Round=Bell((D+.92f)/1.44f);
        const float U=Sat(Flight);
        const float K=Sat(Fold);
        const float Y=FMath::Lerp(D+.14f*Round,P.X+.318f*W*U,K);
        const float Z=FMath::Lerp(.96f*Round,FMath::Max(0.f,P.Y-.512f*W*U*U),K*K*K*K);
        return FVector2D(Base+Y*Height,Z*Height);
    }
}
