#include "HydroMapCurrent.h"

#if HYDROLAB_WITH_MAP
namespace HydroMap
{
namespace
{
// Normalised distance from the surveyed outline. Use the same polygon as the
// hydraulics when a rock is moved or turned. A negative value is inside.
double Boundary(const FHydroRiverStone& Stone, const FVector2D P)
{
    if (Stone.Contour.IsEmpty())
        return (P - FVector2D(Stone.S, Stone.Y)).Size() / Stone.Radius - 1.;
    bool bInside = false;
    double Best = UE_DOUBLE_BIG_NUMBER;
    FVector2D A = Stone.Contour.Last();
    for (const FVector2D& B : Stone.Contour)
    {
        const FVector2D AB = B - A;
        const double T = FMath::Clamp(((P - A) | AB) / FMath::Max(1.e-12, AB.SizeSquared()), 0., 1.);
        Best = FMath::Min(Best, (P - (A + T * AB)).SizeSquared());
        if ((A.Y > P.Y) != (B.Y > P.Y) && P.X < A.X + (P.Y - A.Y) * AB.X / AB.Y)
            bInside = !bInside;
        A = B;
    }
    return (bInside ? -1. : 1.) * FMath::Sqrt(Best) / Stone.Radius;
}

// The maps use a regular, fixed-width chart enclosing the widest section.
// Dry margins encode variable and asymmetric banks. Do not scale Y independently
// at every section: that would break both discharge and obstacle coordinates.
void Stamp(FCurrent& Result, TArray<float>& Depth, const FHydroRiverStone& Stone,
           float Top, int32 Rows, int32 Cols)
{
    const float DX = Result.Length / (Rows - 1);
    const float DY = Result.Width / Cols;
    float Extent = Stone.Radius;
    for (const FVector2D& Corner : Stone.Contour)
        Extent = FMath::Max(Extent, float((Corner - FVector2D(Stone.S,Stone.Y)).Size()));
    const float Limit = Extent + 1.6f * Stone.Radius;
    const int32 First = FMath::FloorToInt(FMath::Clamp((Stone.S - Limit) / DX, 0.f, float(Rows-1)));
    const int32 Last = FMath::CeilToInt(FMath::Clamp((Stone.S + Limit) / DX, 0.f, float(Rows-1)));
    const int32 Left = FMath::FloorToInt(FMath::Clamp((Stone.Y - Limit) / DY + .5f * (Cols-1), 0.f, float(Cols-1)));
    const int32 Right = FMath::CeilToInt(FMath::Clamp((Stone.Y + Limit) / DY + .5f * (Cols-1), 0.f, float(Cols-1)));
    for (int32 I=First; I<=Last; ++I)
    {
        const float S = I*DX;
        for (int32 J=Left; J<=Right; ++J)
        {
            const int32 K = I*Cols + J;
            if (Depth[K] <= 0) continue;
            const float Y = (J - .5f * (Cols-1)) * DY;
            const float D = float(Boundary(Stone, FVector2D(S, Y)));
            if (D > 1.6f) continue;
            if (Top < 0.f)
            {
                // A submerged crown is a shoal: it leaves water over the stone.
                const float Rise = FMath::Max(.0f, Depth[K] + Top);
                const float Crown = 1.f - FMath::SmoothStep(0.f, 1.f, FMath::Max(0.f, D+1.f));
                Depth[K] -= Rise * Crown;
                if (Rise > .001f)
                    Result.Contact[K] = FMath::Max(Result.Contact[K], Crown*.39f*FMath::Exp(4.f*Top));
                continue;
            }
            const float Rim=FMath::Exp(-4.8f*FMath::Abs(D-.04f));
            const float Bow=FMath::Exp(-FMath::Square((D-.16f)*3.8f))*
                FMath::Clamp((Stone.S-S)/Stone.Radius,0.f,1.f);
            Result.Head[K]+= .124f*Bow-.022f*Rim;
            Result.Contact[K]=FMath::Max(Result.Contact[K],Rim);
        }
    }
}
}

bool FCurrent::Bake(const DreamMapRiver::FSurvey& Data, FString& Problem, bool bVisual)
{
    *this = FCurrent();
    const int32 Rows = Data.Rows, Cols = Data.Columns;
    if (Rows < 2 || Rows > 4096 || Cols < 3 || Cols > 512 ||
        Rows * Cols != Data.Depth.Num() || Rows != Data.Stations.Num() ||
        !FMath::IsFinite(Data.Length) || !FMath::IsFinite(Data.Width) ||
        !FMath::IsFinite(Data.Speed) || Data.Length < 1.f || Data.Width < 1.f || Data.Speed < 0.f)
    {
        Problem = TEXT("HydroLab 河道断面不完整");
        return false;
    }
    Length = .01f * Data.Length;
    Width = .01f * Data.Width;
    TArray<float> Depth;
    Depth.Reserve(Rows * Cols);
    TArray<float> Areas;
    Areas.Reserve(Rows);
    for (int32 I = 0; I < Rows; ++I)
    {
        float Area = 0;
        for (int32 J = 0; J < Cols; ++J)
        {
            const float M = Data.Depth[I*Cols+J] * .01f;
            if (!FMath::IsFinite(M))
            {
                Problem = TEXT("HydroLab 河段深度无效");
                return false;
            }
            Depth.Add(FMath::Max(0.f, M));
            Area += Depth.Last() * Width / Cols;
        }
        Areas.Add(Area);
    }
    Areas.Sort();
    Discharge = Areas[Rows/2] * Data.Speed * .01f;
    if (Data.Stations.ContainsByPredicate([](const auto& S){ return S.Inflow>0.f; }))
    {
        // Each station already contains the cumulative, smoothed contribution
        // from upstream tributaries. Never accumulate it a second time.
        SectionDischarge.Reserve(Rows);
        for (const auto& S:Data.Stations)
            SectionDischarge.Add(Discharge+FMath::Max(0.f,S.Inflow));
    }
    Contact.Init(0, Rows*Cols);
    Head.Init(0, Rows*Cols);
    TArray<FHydroRiverStone> Obstacles;
    for (const auto& Input : Data.Stones)
    {
        if (!FMath::IsFinite(Input.S) || !FMath::IsFinite(Input.T) ||
            !FMath::IsFinite(Input.Height) || !FMath::IsFinite(Input.Radius) || Input.Radius <= 0.f)
            continue;
        FHydroRiverStone Stone;
        Stone.S = .01f*Input.S;
        Stone.Y = .01f*Input.T;
        Stone.Radius = .01f*Input.Radius;
        if (Input.Contour.Num() >= 3 && !Input.Contour.ContainsByPredicate(
            [](const FVector2f& P) { return P.ContainsNaN(); }))
            for (const FVector2f& P : Input.Contour) Stone.Contour.Add(FVector2D(P)*.01);
        Stamp(*this, Depth, Stone, Input.Height*.01f, Rows, Cols);
        if (Input.Height >= 0.f) Obstacles.Add(MoveTemp(Stone));
    }
    if (SectionDischarge.IsEmpty())
        Field.Bake(Rows, Cols, Length, Width, Discharge, Depth, Obstacles);
    else
        Field.BakeProfile(Rows, Cols, Length, Width, SectionDischarge, Depth, Obstacles);
    if (!Field.Rows)
    {
        Problem = TEXT("HydroLab 河段或主石数据无效");
        return false;
    }
    // Match HydroLab's rapids study, including the pressure mound upstream,
    // wet collar and advected shedding in the lee. No foam on a blocked reach.
    Injection.Init(0, Rows*Cols);
    for (int32 I = 0; I < Rows; ++I)
    {
        const float Grade = I == 0 ? 0.f : FMath::Clamp((Data.Stations[I-1].Level -
            Data.Stations[I].Level)*(Rows-1)/Data.Length, 0.f, .55f);
        const float Area=FMath::Max(Areas[Rows/2],.001f);
        const float Incident = FMath::SmoothStep(0.f,95.f,Data.Speed +
            100.f*FMath::Max(0.f,Data.Stations[I].Inflow)/Area);
        float Mixing=0.f;
        if (!SectionDischarge.IsEmpty())
        {
            // A local convergence band creates additional entrainment where the
            // two reaches mix, without whitening the entire downstream river.
            const int32 A=FMath::Max(I-1,0), B=FMath::Min(I+1,Rows-1);
            const float Increase=FMath::Max(0.f,SectionDischarge[B]-SectionDischarge[A]);
            Mixing=FMath::Clamp(Increase*Width*(Rows-1)/((B-A)*Length*FMath::Max(.01f,SectionDischarge[B])),0.f,1.f);
        }
        for (int32 J=0; J<Cols; ++J)
        {
            const int32 K = I*Cols + J;
            if (!Moving() || Field.Depth[K] <= .001f)
            {
                Head[K]=Contact[K]=0.f;
                continue;
            }
            const float Speed = FMath::Min(Field.Along[K], 12.f);
            const float Energy = FMath::SmoothStep(.005f,.65f,Speed);
            const float Edge = 1.f-FMath::SmoothStep(.01f,.35f,Field.Depth[K]);
            const float Bend = FMath::Min(1.f,FMath::Abs(Data.Stations[I].Curvature));
            Contact[K] = FMath::Clamp(Contact[K] + Energy *
                (.23f*Edge + .14f*Bend + .1f*FMath::Abs(Field.Across[K]) + Grade),0.f,1.f);
            // Local velocity is close to zero at a stagnation point. Scale
            // the upstream bow and contact foam by the incident current there.
            Head[K] = FMath::Clamp(Head[K]*Incident +
                FMath::Clamp(.015f*(1-Speed*Speed),-.057f,.028f)*Energy,-.08f,.16f);
            Injection[K] = Incident*(1.04f*Field.Foam[K] + 1.67f*Contact[K]) +
                Energy*(.2f*FMath::Max(0.f,Speed-1.46f) + Grade*2.1f + .65f*Mixing);
        }
    }
    return !bVisual || Advance(Moving() ? .08f : 0.f);
}

bool FCurrent::Advance(float Dt)
{
    return Whitewater.Advance(Field, Length, Width, Injection, Dt, .71f);
}

void FCurrent::ReadFroth(TArray<uint8>& Pixels) const
{
    const auto Foam = Whitewater.Coverage();
    Pixels.SetNumUninitialized(Foam.Num());
    for (int32 I = 0; I < Foam.Num(); ++I)
        Pixels[I] = uint8(FMath::RoundToInt(255.f * FMath::Clamp(Foam[I]+.42f*Field.Foam[I],0.f,1.f)));
}
}
#endif
