#include "HydroLabAcoustics.h"
#include "HydroLabCoast.h"
#include "HydroLabRiver.h"
#include "HydroLabTropics.h"
#include "HydroIceEdge.h"
#include "HydroPolar.h"
#include "HydroLabPolar.h"
#if HYDROLAB_WITH_SFX
#include "DreamSFXField.h"
#endif

bool FHydroLabAcoustics::SupportsZones()
{
    return HYDROLAB_WITH_SFX!=0;
}

void FHydroLabAcoustics::Publish()
{
    Broadcast(Last);
#if HYDROLAB_WITH_SFX
    if (OnZones.IsBound())
    {
        TArray<FDreamSFXParticleEvent> Events;
        TArray<FDreamSFXZone> Zones;
        Last.ToParticleEvents(Events);
        UDreamSFXField::Group(Events,Last.ListenerM*100.,Zones,3200.f,5,90.f);
        OnZones.Broadcast(Last,Zones);
    }
#endif
}

namespace
{
    float SaturateSignal(float V) { return FMath::Clamp(V,0.f,1.f); }

    // A prescribed survey of the visible grid, sampled in world space. The flow
    // charts and crest locations come from this frame, without a GPU fence.
    void SampleSurface(FHydroAcousticFrame& Out, const FHydroLabMesh& Grid,
        TConstArrayView<FVector2D> Flow, TConstArrayView<FVector2D> Foam)
    {
        const int32 Count=Grid.P.Num();
        if (!Count || Flow.Num()!=Count || Foam.Num()!=Count) return;
        FVector Centre=FVector::ZeroVector;
        double Weights=0, Square=0, Speed=0, Cover=0, Entrained=0;
        // 225 x 225 display mesh. A prime stride avoids following one row or column.
        for (int32 I=0;I<Count;I+=67)
        {
            const FVector Point=Grid.P[I]*.01;
            if (Point.ContainsNaN() || Flow[I].ContainsNaN() || Foam[I].ContainsNaN()) continue;
            const double D2=FVector::DistSquared(Point,Out.ListenerM);
            if (D2>400.) continue;
            const double Weight=1./(1.+.12*D2);
            const double V=Flow[I].Size();
            const float Bubble=SaturateSignal(float(Foam[I].Y));
            const float Top=SaturateSignal(float(Foam[I].X));
            const double Activity=Weight*(.03+FMath::Abs(Point.Z)+V*.22+Top+Bubble);
            Centre+=Point*Activity;
            Weights+=Activity;
            Square+=Activity*Point.Z*Point.Z;
            Speed+=V*Activity;
            Cover+=Top*Activity;
            Entrained+=Bubble*Activity;
            Out.CrestM=FMath::Max(Out.CrestM,float(Point.Z));
        }
        if (Weights<=0) return;
        Centre/=Weights;
        Out.FlowMS=float(Speed/Weights);
        Out.HeightRmsM=float(FMath::Sqrt(Square/Weights));
        Out.Foam=float(Cover/Weights);
        Out.AerationProxy=SaturateSignal(float(Entrained/Weights)*.65f+Out.Foam*.35f);
        // Reference patch: 1 m² surface potential plus a 0.01 m² current streamtube.
        // Dimensionally mechanical power, with a one-second energy turnover.
        const float SurfaceWatts=4905.f*FMath::Square(Out.HeightRmsM);
        const float CurrentWatts=5.f*Out.FlowMS*Out.FlowMS*Out.FlowMS;
        Out.Add(TEXT("Surface"),Centre,Out.FlowMS,(SurfaceWatts+CurrentWatts)*Out.WindowSeconds,Out.AerationProxy);
    }

    void SamplePlunge(FHydroAcousticFrame& Out,const FHydroLabCurrent& Current)
    {
        // Per-width source is discharge times specific energy. Integrate the same
        // edge-tapered, capped lanes the plunge solver receives. Keep three emitters.
        const int32 N=Current.Impacts.Num();
        if (!N) return;
        const float CellWidth=FHydroLabCurrent::Width/N;
        for (int32 Band=0; Band<3; ++Band)
        {
            FVector Centre=FVector::ZeroVector;
            double WeightedSpeed=0,Power=0;
            for (int32 J=N*Band/3; J<N*(Band+1)/3; ++J)
            {
                const auto& Jet=Current.Impacts[J];
                if (Jet.Y<=0) continue;
                const double Watts=Jet.Y*CellWidth*1000.;
                Centre+=FVector(Jet.X,(J+.5f)*CellWidth-FHydroLabCurrent::Width*.5f,0)*Watts;
                WeightedSpeed+=Watts*FMath::Sqrt(Jet.Z*Jet.Z+Jet.W*Jet.W);
                Power+=Watts;
            }
            if (Power<=0) continue;
            Out.PlungeWatts+=float(Power);
            Out.Add(TEXT("Plunge"),Centre/Power,float(WeightedSpeed/Power),float(Power)*Out.WindowSeconds,Out.AerationProxy,0,false);
        }
        FVector Centre=FVector::ZeroVector;
        double Total=0,Speed=0;
        for (const auto& Drop : Current.SprayReturns)
        {
            const double Energy=(2.*UE_DOUBLE_PI/3.)*1000.*Drop.W*Drop.W*Drop.W*Drop.Z*Drop.Z;
            Centre+=FVector(Drop.X,Drop.Y,0)*Energy;
            Speed+=Energy*Drop.Z;
            Total+=Energy;
        }
        if (Total>0)
            Out.Add(TEXT("SprayReturn"),Centre/Total,float(Speed/Total),float(Total),1.f,Current.SprayReturns.Num());
    }

    bool Crosses(float Now,float Dt,float Period,double At)
    {
        if (!(At>=0 && At<Period)) return false;
        const double Local=FMath::Fmod(Now,Period);
        return Local>=At && Local-Dt<At;
    }
}

void FHydroLabAcoustics::Reset()
{
    PreviousStudy=INDEX_NONE;
    PreviousTime.Reset();
    Last=FHydroAcousticFrame();
    Publish();
}

void FHydroLabAcoustics::Update(int32 Id,float Time,bool bPaused,FVector ListenerCm,float DepthM,
    const FHydroLabMesh& Grid,TConstArrayView<FVector2D> Flow,TConstArrayView<FVector2D> Foam,
    const FHydroLabCurrent& Current,TConstArrayView<FVector3f> Touches,float IceMM)
{
    if (ListenerCm.ContainsNaN() || !FMath::IsFinite(Time) || !FMath::IsFinite(DepthM) || Time<0)
    {
        Reset();
        return;
    }
    if (PreviousTime.IsSet() && (PreviousStudy!=Id || PreviousTime.GetValue()>Time)) Reset();
    const float Before=PreviousTime.Get(Time);
    PreviousTime=Time;
    PreviousStudy=Id;
    if (bPaused)
    {
        if (Last.IsActive()) { Last=FHydroAcousticFrame(); Publish(); }
        return;
    }
    const float Dt=Time-Before;
    if (Dt<=0) return;
    if (Dt>.25f) { Last=FHydroAcousticFrame(); Publish(); return; }

    Last=FHydroAcousticFrame();
    Last.Study=Id;
    Last.Time=Time;
    Last.WindowSeconds=Dt;
    Last.ListenerM=ListenerCm*.01;
    Last.DepthM=DepthM;
    Last.Immersion=FMath::SmoothStep(-.035f,.035f,DepthM);
    SampleSurface(Last,Grid,Flow,Foam);
    if (Id==2) SamplePlunge(Last,Current);
    if (Id==5)
    {
        FHydroIceEdge Edge;
        Edge.ThicknessMm=FMath::Clamp(double(IceMM),8.,75.);
        const auto State=Edge.Evaluate(FMath::Fmod(Time,10.f));
        Last.IceLoad=float(State.Stress);
        if (Crosses(Time,Dt,10.f,State.SplitSeconds))
            Last.Add(TEXT("IceCrack"),FVector::ZeroVector,0,Last.IceLoad,State.Pressure,1,true,TEXT("Ice"));
        if (Crosses(Time,Dt,10.f,State.ReleaseSeconds))
            Last.Add(TEXT("IceRelease"),FVector::ZeroVector,1.15f,.66f,1.f,1,true,TEXT("Ice"));
    }
    if (Id==7)
    {
        FVector Position=FVector::ZeroVector;
        float Speed=0;
        Last.Breaking=LabCoast::Breaking(Time,Position,Speed);
        Last.Add(TEXT("Breaker"),Position,Speed,5.f*Speed*Speed*Speed*Last.Breaking*Dt,Last.Breaking);
    }
    if (Id==8)
    {
        const auto Hull=LabTropics::Route(Time);
        const auto Stern=Hull.Centre-Hull.Velocity.GetSafeNormal()*2.33f;
        const float V=Hull.Velocity.Size();
        Last.HullSpeedMS=V;
        Last.Add(TEXT("Propeller"),FVector(Stern.X,Stern.Y,0),V,5.f*V*V*V*Dt,Last.AerationProxy);
    }
    if (Id==10 && Crosses(Time,Dt,LabPolar::Period,LabPolar::Detachment))
    {
        Last.Add(TEXT("GlacierBreak"),FVector(4.1,-.65,2.2),0,1.f,1.f,1,true,TEXT("Ice"));
    }
    if (Id==10 && Crosses(Time,Dt,LabPolar::Period,LabPolar::Contact))
    {
        // Reference one-kilogram impact at the first contact in LabPolar::Calve.
        const float Speed=FMath::Sqrt(2.f*9.81f*.43f);
        Last.Add(TEXT("Calving"),FVector(2.38,-.65,0),Speed,.5f*Speed*Speed,1.f,1,true,TEXT("Ice"));
    }
    if (Id==11) Last.Frozen=FHydroPolar::Freeze(Time);
    for (const FVector3f& Touch:Touches)
    {
        // Touch.Z records the time before the render tick advances, hence [before,now).
        if (Touch.Z>=Before && Touch.Z<Time)
            Last.Add(TEXT("Ripple"),FVector(Touch.X,Touch.Y,0),1.56f,.12f,.18f,1);
    }
    Publish();
}
