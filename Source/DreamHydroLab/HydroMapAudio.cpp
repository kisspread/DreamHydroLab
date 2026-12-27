#include "HydroMapAudio.h"

#if HYDROLAB_WITH_MAP
#include "HydroLabSound.h"
#include "AudioDevice.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "Tickable.h"
#if WITH_EDITOR
#include "Editor.h"
#include "LevelEditorViewport.h"
#endif

namespace HydroMap
{
void SurveySound(const DreamMapRiver::FSurvey& Data, const FCurrent& Current, TArray<FEmitter>& Out)
{
    Out.Reset();
    const auto& Field = Current.Field;
    if (!Current.Moving() || Field.Rows != Data.Stations.Num() || Data.Volume<=0.f) return;
    // Estimate mechanical energy over small patches. A ten metre rapid
    // remains a spatial source even when the reach spans several kilometres.
    const int32 Stride=FMath::Max(1,FMath::RoundToInt(3.5f*(Field.Rows-1)/Current.Length));
    const int32 Lateral=FMath::Max(1,FMath::RoundToInt(4.f*Field.Columns/Current.Width));
    for (int32 I=0; I<Field.Rows; I+=Stride)
    {
        const auto& Cross=Data.Stations[I];
        const FVector Right(-Cross.Direction.Y,Cross.Direction.X,0.);
        for (int32 J=0; J<Field.Columns; J+=Lateral)
        {
            float Weight=0.f, Offset=0.f, Speed=0.f, Foam=0.f, Contact=0.f;
            for (int32 K=J; K<FMath::Min(J+Lateral,Field.Columns); ++K)
            {
                const int32 At=I*Field.Columns+K;
                if (Field.Depth[At]<=.001f) continue;
                const float V=FMath::Min(8.f,FMath::Sqrt(FMath::Square(Field.Along[At])+FMath::Square(Field.Across[At])));
                const float Air=FMath::Clamp(Field.Foam[At]+Current.Injection[At]*.35f,0.f,1.f);
                const float W=.04f+V*.22f+Air+Current.Contact[At];
                Offset+=W*((K+.5f)/Field.Columns-.5f)*Current.Width;
                Speed+=W*V;
                Foam+=W*Air;
                Contact+=W*Current.Contact[At];
                Weight+=W;
            }
            if (Weight<=0 || Speed<=0) continue;
            FEmitter& E=Out.AddDefaulted_GetRef();
            E.LocationM=Cross.Centre*.01+Right*(Offset/Weight);
            E.Direction=Cross.Direction;
            E.Speed=Speed/Weight;
            E.Foam=Foam/Weight;
            E.Contact=Contact/Weight;
            E.Volume=FMath::Clamp(Data.Volume,0.f,2.f);
        }
    }
}

float Observe(TConstArrayView<FEmitter> Sources,const FVector& EarM,float T,float Dt,FHydroAcousticFrame& Out)
{
    Out=FHydroAcousticFrame();
    if (Sources.IsEmpty() || Dt<=0.f) return 0;
    struct FChoice
    {
        const FEmitter* Source;
        float Rank;
    };
    TArray<FChoice,TInlineAllocator<32>> Nearby;
    float Level=0;
    for (const FEmitter& E:Sources)
    {
        const double D2=FVector::DistSquared(E.LocationM,EarM);
        if (D2>=1024. || E.Volume<=0 || E.Speed<=0) continue;
        const float Near=(1.f-FMath::SmoothStep(12.f,32.f,float(FMath::Sqrt(D2))))/
            FMath::Sqrt(1.f+.035f*float(D2));
        const float Gain=Near*E.Volume*FMath::Min(1.f,.73f*E.Speed+.38f*E.Foam+.23f*E.Contact);
        if (Gain<=.0001f) continue;
        Level=FMath::Max(Level,Gain);
        Nearby.Add({&E,Gain*Near});
    }
    if (Nearby.IsEmpty()) return 0;
    Nearby.Sort([](const FChoice& A,const FChoice& B){return A.Rank>B.Rank;});
    Out.Study=1;
    Out.Time=T;
    Out.WindowSeconds=Dt;
    Out.ListenerM=EarM;
    float Sum=0,Air=0,Speed=0,Foam=0;
    for (int32 I=0; I<FMath::Min(FHydroAcousticFrame::MaxSources,Nearby.Num()); ++I)
    {
        const FEmitter& E=*Nearby[I].Source;
        const float W=Nearby[I].Rank;
        Sum+=W;
        Air+=W*(.65f*E.Contact+.35f*E.Foam);
        Speed+=W*E.Speed;
        Foam+=W*E.Foam;
        const float Watts=5.f*E.Speed*E.Speed*E.Speed*FMath::Square(E.Volume);
        Out.Add(TEXT("Surface"),E.LocationM,E.Speed,Watts*Dt,E.Foam);
    }
    Out.AerationProxy=Air/Sum;
    Out.FlowMS=Speed/Sum;
    Out.Foam=Foam/Sum;
    return FMath::Min(1.f,Level);
}

#if HYDROLAB_WITH_SFX
namespace
{
class FBasin;
struct FReachSound final : public DreamMapRiver::IAcoustics
{
    TWeakObjectPtr<AActor> Terrain;
    TSharedPtr<FBasin> Basin;
    TArray<FEmitter> Emitters;
    bool Audible() const
    {
        const auto* Actor=Terrain.Get();
        if (!Actor || Actor->IsActorBeingDestroyed() || !Actor->GetWorld()) return false;
#if WITH_EDITOR
        if (!Actor->GetWorld()->IsGameWorld()) return !Actor->IsHiddenEd();
#endif
        return !Actor->IsHidden();
    }
    ~FReachSound() override;
};

// One mix per world. Add/remove only transient source records when a
// river is re-shaped; do not allocate one AudioComponent per placement.
class FBasin final : public FTickableGameObject
{
    TWeakObjectPtr<UWorld> World;
    FHydroMapVoices Voices;
    float Clock=0.f, Elapsed=0.f;
    TArray<FEmitter> Nearby;
public:
    TArray<FReachSound*> Reaches;
#if WITH_DEV_AUTOMATION_TESTS
    int32 VoiceCount() const { return Voices.ActiveCount(); }
#endif
    explicit FBasin(UWorld* W) : World(W)
    {
        FWorldDelegates::OnWorldCleanup.AddRaw(this,&FBasin::OnCleanup);
    }
    ~FBasin() override
    {
        FWorldDelegates::OnWorldCleanup.RemoveAll(this);
    }
    void OnCleanup(UWorld* W,bool,bool)
    {
        if (World.Get()==W)
        {
            Voices.Close();
            World.Reset();
        }
    }
    virtual UWorld* GetTickableGameObjectWorld() const override { return World.Get(); }
    virtual bool IsTickableInEditor() const override { return true; }
    virtual bool IsTickableWhenPaused() const override { return true; }
    virtual bool IsTickable() const override { return World.IsValid() && !IsEngineExitRequested(); }
    virtual TStatId GetStatId() const override
    {
        RETURN_QUICK_DECLARE_CYCLE_STAT(FHydroMapBasin, STATGROUP_Tickables);
    }
    virtual void Tick(float Dt) override
    {
        UWorld* W=World.Get();
        if (!W || W->bIsTearingDown || !W->AllowAudioPlayback() || !W->GetAudioDevice().IsValid() ||
            (W->IsGameWorld() && W->IsPaused()))
        {
            Voices.Close();
            return;
        }
        Elapsed+=FMath::Max(Dt,0.f);
        if (Elapsed<.05f) return;
        const float Window=FMath::Min(Elapsed,.2f);
        Clock+=Window;
        Elapsed=0.f;
        FVector Ear,Right;
        if (W->IsGameWorld())
        {
            APlayerController* Player=W->GetFirstPlayerController();
            if (!Player) { Voices.Close(); return; }
            FVector Front;
            Player->GetAudioListenerPosition(Ear,Front,Right);
        }
        else
        {
#if WITH_EDITOR
            auto* View=GCurrentLevelEditingViewportClient;
            if (!GEditor || GEditor->PlayWorld || !View || View->GetWorld()!=W) { Voices.Close(); return; }
            Ear=View->GetViewLocation();
            Right=View->GetViewRotation().RotateVector(FVector::RightVector);
#else
            return;
#endif
        }
        Ear*=.01;
        Nearby.Reset();
        double Nearest=UE_DOUBLE_BIG_NUMBER;
        FVector Closest=FVector::ZeroVector;
        for (auto* Reach:Reaches)
        {
            if (!Reach->Audible()) continue;
            for (const auto& E:Reach->Emitters)
            {
                const double D2=FVector::DistSquared(E.LocationM,Ear);
                if (D2<Nearest){Nearest=D2;Closest=E.LocationM;}
                if (D2<1024.) Nearby.Add(E);
            }
        }
        // Explicit audition should work from a bird's-eye map camera too.
        // Place a virtual listener along the view-to-water ray in editor only.
        if (!W->IsGameWorld() && Nearest>64. && Nearest<UE_DOUBLE_BIG_NUMBER)
        {
            Ear=Closest+(Ear-Closest).GetSafeNormal()*8.;
            Nearby.Reset();
            for (auto* Reach:Reaches)
                if (Reach->Audible())
                    for (const auto& E:Reach->Emitters)
                        if (FVector::DistSquared(E.LocationM,Ear)<1024.) Nearby.Add(E);
        }
        FHydroAcousticFrame Frame;
        const float Level=Observe(Nearby,Ear,Clock,Window,Frame);
        Voices.Update(*W,Frame,Right,Level);
    }
};

FReachSound::~FReachSound()
{
    if (Basin) Basin->Reaches.RemoveSingleSwap(this);
}

TSharedPtr<FBasin> ForWorld(UWorld* World, bool bCreate=true)
{
    static TArray<TWeakPtr<FBasin>> Basins;
    Basins.RemoveAllSwap([](const auto& W){return !W.IsValid();});
    for (auto& B:Basins)
        if (auto P=B.Pin(); P && P->GetTickableGameObjectWorld()==World)
            return P;
    if (!bCreate) return nullptr;
    auto Scene=MakeShared<FBasin>(World);
    Basins.Add(Scene);
    return Scene;
}
}
#endif

TSharedPtr<DreamMapRiver::IAcoustics> AttachSound(AActor& Terrain,const DreamMapRiver::FSurvey& Data,
                                                const FCurrent* Existing,FString& Problem)
{
#if HYDROLAB_WITH_SFX
    UWorld* W=Terrain.GetWorld();
    if (!W || !Data.bSound || Data.Volume<=0 || W->bIsTearingDown ||
        W->GetNetMode()==NM_DedicatedServer || !FApp::CanEverRenderAudio() ||
        FParse::Param(FCommandLine::Get(),TEXT("HydroNoAudio")) ||
        FParse::Param(FCommandLine::Get(),TEXT("HydroMute"))) return nullptr;
    if (W->IsGameWorld() ? Data.bPreview : (W->WorldType!=EWorldType::Editor || !Data.bAudition))
        return nullptr;
    if (Data.Speed<=0 && !Data.Stations.ContainsByPredicate([](const auto& S){return S.Inflow>0.f;}))
        return nullptr;
    FCurrent Proxy;
    if (!Existing)
    {
        if (!Proxy.Bake(Data,Problem,false)) return nullptr;
        Existing=&Proxy;
    }
    auto Sound=MakeShared<FReachSound>();
    SurveySound(Data,*Existing,Sound->Emitters);
    if (Sound->Emitters.IsEmpty()) return nullptr;
    Sound->Terrain=&Terrain;
    Sound->Basin=ForWorld(W);
    Sound->Basin->Reaches.Add(&Sound.Get());
    return Sound;
#else
    return nullptr;
#endif
}

#if HYDROLAB_WITH_SFX && WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
bool InspectPlayback(UWorld& World,FVector Location,FEmitter& Nearest,int32& Voices)
{
    auto Scene=ForWorld(&World,false);
    if (!Scene) return false;
    Voices=Scene->VoiceCount();
    double Best=UE_DOUBLE_BIG_NUMBER;
    for (auto* Reach:Scene->Reaches)
        if (Reach->Audible())
            for (const auto& E:Reach->Emitters)
            {
                const double D2=FVector::DistSquared(E.LocationM*100.,Location);
                if (D2<Best) {Best=D2;Nearest=E;}
            }
    return Best<UE_DOUBLE_BIG_NUMBER;
}

bool CheckAudition(AActor& Terrain,DreamMapRiver::FSurvey Survey,FString& Problem)
{
    Survey.bPreview=true;
    Survey.bAudition=true;
    auto Live=AttachSound(Terrain,Survey,nullptr,Problem);
    if (!Live) { Problem=TEXT("No editor audition source"); return false; }
    auto* W=Terrain.GetWorld();
    auto Basin=ForWorld(W);
    const int32 Count=Basin->Reaches.Num();
    TWeakPtr<FBasin> Weak=Basin;
    const bool HasViewport=GCurrentLevelEditingViewportClient &&
        GCurrentLevelEditingViewportClient->GetWorld()==W && !Terrain.IsHiddenEd();
    for (int32 I=0; I<5; ++I)
    {
        // New surface is constructed before the old surface is dropped.
        // Its emitter record must join the same two voices.
        Survey.Speed+=3.f;
        Live=AttachSound(Terrain,Survey,nullptr,Problem);
        if (!Live || Basin->Reaches.Num()!=Count)
        {
            Problem=TEXT("Rebinding a stroke leaked or lost an emitter");
            return false;
        }
        if (HasViewport)
        {
            Basin->Tick(.06f);
            if (Basin->VoiceCount()!=2)
            {
                Problem=TEXT("The editor audition did not share its two live voices");
                return false;
            }
        }
    }
    Survey.bAudition=false;
    Live=AttachSound(Terrain,Survey,nullptr,Problem);
    if (Live || Basin->Reaches.Num()!=Count-1)
    {
        Problem=TEXT("Cancelling audition did not release its sources");
        return false;
    }
    Basin.Reset();
    if (Count==1 && Weak.IsValid())
    {
        Problem=TEXT("An editor audio bus survived its last source");
        return false;
    }
    return true;
}
#endif
}
#endif
