#include "HydroLens.h"

bool FHydroLens::SurfaceAt(TConstArrayView<FVector> V,int32 W,FVector2D P,double& Z,FVector2D* Gradient)
{
    if (W<2 || V.Num()/W<2 || V.Num()%W!=0 || P.ContainsNaN()) return false;
    const int H=V.Num()/W;
    if (P.X<V[0].X || P.Y<V[0].Y || P.X>V.Last().X || P.Y>V.Last().Y) return false;
    auto Locate=[&](int End,int Stride,int Axis,double Coord)
    {
        int Lo=0,Hi=End-1;
        while (Hi-Lo>1)
        {
            const int Mid=(Lo+Hi)/2;
            if (V[Mid*Stride][Axis]<=Coord) Lo=Mid;
            else Hi=Mid;
        }
        return Lo;
    };
    const int K=Locate(W,1,0,P.X)+W*Locate(H,W,1,P.Y);
    const FVector A=V[K],B=V[K+1],C=V[K+W+1],D=V[K+W];
    if (!(B.X>A.X && D.Y>A.Y)) return false;
    const double U=(P.X-A.X)/(B.X-A.X), T=(P.Y-A.Y)/(D.Y-A.Y);
    // Barycentric interpolation matches the visible triangles even in steep swell.
    Z=U>=T ? A.Z*(1.-U)+B.Z*(U-T)+C.Z*T : A.Z*(1.-T)+D.Z*(T-U)+C.Z*U;
    if(Gradient){
        Gradient->X=(U>=T ? B.Z-A.Z : C.Z-D.Z)/(B.X-A.X);
        Gradient->Y=(U>=T ? C.Z-B.Z : D.Z-A.Z)/(D.Y-A.Y);
    }
    return FMath::IsFinite(Z);
}

void FHydroLens::Advance(float Seconds)
{
    Progress=FMath::FInterpConstantTo(Progress,Target,Seconds,.68f);
}

void FHydroLens::Adjust(float Direction,float Seconds)
{
    Target=FMath::Clamp(Progress+Direction*.29f*Seconds,0.f,1.f);
}

float FHydroLens::Clearance(float Above,float Below) const
{
    const float D=1.f-2.f*Progress;
    // A small finite slope through zero gives fine depth control at the interface.
    const float Extent=D>0 ? Above : Below;
    return D*(.065f+(Extent-.065f)*FMath::Abs(D));
}
