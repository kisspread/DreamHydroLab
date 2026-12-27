#include "HydroLabSound.h"
#include "HydroLabStudy.h"
#if HYDROLAB_WITH_MAP && WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "HydroMapAudio.h"
#include "Editor.h"
#include "GameFramework/PlayerController.h"
#include "PlayInEditorDataTypes.h"
#include "Tests/AutomationEditorCommon.h"
#endif

#if HYDROLAB_WITH_SFX
#include "Audio.h"
#include "AudioDevice.h"
#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "DreamSFXField.h"
#include "DreamSFXGraphAsset.h"
#include "DreamSFXGraphInstance.h"
#include "DreamSFXLive.h"
#include "Engine/World.h"
#include "HydroCoast.h"
#include "HydroLabPolar.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Sound/SoundBase.h"
#include "UObject/StrongObjectPtr.h"
#include "Misc/AutomationTest.h"

namespace HydroMix
{
    constexpr int Rate=48000;
    constexpr int Frames=Rate/30;
    constexpr int Layers=3;
    const TCHAR* const Graphs[Layers]={TEXT("hydro.coastline"),TEXT("hydro.runnels"),TEXT("hydro.shelf")};

    FString SoundPackage(int Index)
    {
        const FString Generated=DreamSFX::V2::GraphPackageName(FName(Graphs[Index]));
        return FString(TEXT("/DreamHydroLab/Audio/"))+FPaths::GetCleanFilename(Generated);
    }

    float Unit(float X){return FMath::Clamp(X,0.f,1.f);}
    float Pan(FVector ToSource,FVector Right){
        return FMath::Clamp(float(ToSource.Dot(Right)/FMath::Max(1.,ToSource.Size())),-.88f,.88f);
    }

    struct FMix
    {
        float Body=0,Current=0,Foam=0,Wash=0,Hit=0,Brook=0,Motor=0,Bubble=0,Ripple=0;
        float Frost=0,Strain=0,Crack=0,Wind=0,Canopy=0,WaterPan=0,HitPan=0,Depth=0,Level=0;
        float Detach=0,Landing=0;
        bool Pebble=false;
        void Values(int Layer,TArray<FDreamSFXValue>& Out) const
        {
            Out.Reset(8);
            auto Add=[&](const TCHAR* Name,float V){ Out.Add(FDreamSFXValue{FName(Name),V}); };
            Add(TEXT("level"),Level);Add(TEXT("depth"),Depth);
            if(Layer==0){
                Add(TEXT("body"),Body);Add(TEXT("current"),Current);Add(TEXT("foam"),Foam);
                Add(TEXT("wash"),Wash);Add(TEXT("hit"),Hit);Add(TEXT("panWater"),WaterPan);
            }else if(Layer==1){
                Add(TEXT("brook"),Brook);Add(TEXT("motor"),Motor);Add(TEXT("bubble"),Bubble);
                // A stone uses its own envelope, isolated from the generic slap.
                Add(TEXT("ripple"),Pebble ? -Ripple : Ripple);Add(TEXT("panHit"),HitPan);Add(TEXT("panWater"),WaterPan);
            }else{
                // Each signed port carries two mutually exclusive source types.
                Add(TEXT("frost"),Frost-Detach);Add(TEXT("strain"),Strain);Add(TEXT("crack"),Crack-Landing);
                Add(TEXT("wind"),Wind);Add(TEXT("canopy"),Canopy);Add(TEXT("panHit"),HitPan);
            }
        }
    };

    // Keep sparse events alive long enough for the audio thread to observe them.
    // Integrate energy over the observation window, independent of the render rate.
    struct FResponse
    {
        float Detach=0,Landing=0,Fracture=0,Tap=0,EventPan=0,Surge=0,Previous=0,Gate=0;
        int Scene=INDEX_NONE;
        FMix Sample(const FHydroAcousticFrame& F,TConstArrayView<FDreamSFXZone> Zones,FVector Right)
        {
            FMix M;
            if(!F.IsActive() || F.Study<0 || F.Study>=12){*this=FResponse();return M;}
            if(Scene!=F.Study){*this=FResponse();Scene=F.Study;}
            const float T=F.Time,Dt=F.WindowSeconds;
            Gate=Unit(Gate+Dt*6.f);
            Detach*=expf(-Dt*24.f);
            Landing*=expf(-Dt*24.f);
            Fracture*=expf(-Dt*32.f);
            Tap*=expf(-Dt*19.f);
            float Weight=0,Side=0,Proximity=0;
            for(const auto& Zone:Zones){
                const auto& E=Zone.Signal;
                const float W=sqrtf(FMath::Max(0.f,Zone.AudiblePower));
                const float Azimuth=Pan(E.Position*.01-F.ListenerM,Right);
                Side+=Azimuth*W; Weight+=W;
                if(E.Kind==TEXT("Propeller") || E.Kind==TEXT("Breaker") || E.Kind==TEXT("Plunge"))
                    Proximity=FMath::Max(Proximity,float(1./(1.+.011*(E.Position*.01-F.ListenerM).SizeSquared())));
            }
            M.WaterPan=Weight>0?Side/Weight:0;
            // Contact sounds should not disappear when a loud emitter wins the zone budget.
            float Returns=0;
            for(const auto& S:F.Sources){
                const auto Delta=S.PositionM-F.ListenerM;
                const float Near=float(1./(1.+.015*Delta.SizeSquared()));
                if(S.Kind==TEXT("Ripple")){
                    Tap=.41f+.52f*Near;
                    EventPan=Pan(Delta,Right);
                }else if(S.Kind==TEXT("IceCrack")){
                    Fracture=.99f*sqrtf(Near);
                    EventPan=Pan(Delta,Right);
                }else if(S.Kind==TEXT("GlacierBreak")){
                    Detach=.85f*sqrtf(.5f+.5f*Near);
                    EventPan=Pan(Delta,Right);
                }else if(S.Kind==TEXT("Calving")){
                    Landing=.97f*sqrtf(.5f+.5f*Near);
                    EventPan=Pan(Delta,Right);
                }else if(S.Kind==TEXT("SprayReturn")){
                    Returns=Unit(sqrtf(S.EnergyJ/(Dt*46.f)));
                }
            }

            const float V=Unit(F.FlowMS*.53f),A=Unit(F.AerationProxy*2.7f);
            const float Tall=Unit(F.CrestM*1.2f),Swell=Unit(F.HeightRmsM*2.6f);
            const float NearSurface=1.f/(1.f+.23f*FMath::Abs(F.DepthM));
            const float Wave=.5f+.5f*sinf(2.16f*T+.42f*sinf(T*.77f));
            const float Lapping=.5f+.5f*sinf(3.34f*T+.72f*cosf(1.25f*T));
            float Front=0;
            M.Level=.76f*Gate;
            M.Depth=F.Immersion;
            switch(Scene){
            case 0: // Still water, short, isolated laps under the lilies.
                M.Pebble=true;
                M.Body=.085f+.13f*Wave; M.Brook=.04f+.13f*Lapping*Lapping;
                M.Foam=.018f+.023f*Lapping; M.Wind=.15f; M.Canopy=.22f;
                M.Bubble=.028f+.07f*Wave*Wave; M.Wash=.11f*Lapping*NearSurface;
                break;
            case 1: // Shallow, bright channels wrapping around the stones.
                M.Body=.18f+.27f*V; M.Current=.28f+.37f*V;
                M.Brook=.28f+.51f*A; M.Foam=.16f+.38f*A; M.Bubble=.28f+.54f*A;
                M.Wash=.09f+.15f*Lapping; M.Wind=.11f; M.Canopy=.12f;
                break;
            case 2:{
                const float Power=Unit(sqrtf(F.PlungeWatts/105000.f))*(.57f+.43f*Proximity);
                M.Body=.18f+.69f*Power; M.Current=.16f+.77f*Power;
                M.Foam=.29f+.54f*Power+.13f*Returns; M.Wash=.22f*Power;
                M.Bubble=.17f+.46f*Returns; M.Brook=.21f+.19f*V;
                M.Hit=.085f*Returns; M.Wind=.08f;
                break;
            }
            case 3: // Sheltered reef. No surf, white water or stream at rest.
                M.Body=.026f+.055f*Swell;
                M.Wind=.078f; M.Canopy=.046f;
                M.Bubble=.012f+.025f*F.Immersion;
                break;
            case 4:
                M.Body=.32f+.46f*Swell; M.Current=.14f+.16f*Tall;
                M.Wind=.54f; M.Foam=.08f+.17f*Swell;
                Front=Unit((.58f*Tall+.42f*Wave-.39f)*1.35f);
                M.Wash=.33f*Front; M.Bubble=.05f+.15f*Front;
                break;
            case 5:
                // The release is part of the same step. No second thump, sustained
                // pitched flex or bubble tail after the sheet has opened.
                M.Body=.048f; M.Wind=.21f;
                M.Strain=.045f*Unit(F.IceLoad);
                break;
            case 6:{
                // Use the same phase and profile as the rendered front, at three shore stations.
                float Curl=0,Drain=0;
                for(float X : {-1.5f,0.f,1.5f}){
                    const auto Reach=DreamHydro::Coast::Swash(X,.028f*X*X,T+.83f);
                    Curl+=Reach.Roller/3.f;
                    Drain+=Unit(float(-Reach.Velocity.Y))/3.f;
                }
                Front=Unit(Curl+.48f*V);
                M.Body=.15f+.41f*Front; M.Wash=.07f+.55f*V+.26f*Drain;
                M.Foam=.07f+.45f*Front+.27f*Drain; M.Brook=.105f*Drain;
                M.Bubble=.084f+.33f*Front; M.Wind=.165f;
                break;
            }
            case 7:
                Front=Unit(F.Breaking*(.66f+.34f*Proximity));
                M.Body=.32f+.6f*Front; M.Current=.24f+.51f*Front;
                M.Foam=.23f+.67f*Front; M.Wash=.13f+.43f*Front;
                M.Bubble=.13f+.31f*Front; M.Wind=.18f;
                break;
            case 8:
                M.Motor=Unit(F.HullSpeedMS/4.4f)*(.51f+.49f*Proximity);
                M.Body=.14f+.24f*M.Motor; M.Current=.2f*M.Motor;
                M.Wash=.063f+.28f*M.Motor; M.Foam=.29f*M.Motor;
                M.Bubble=.09f+.54f*M.Motor; M.Wind=.2f;
                break;
            case 9:
                M.Wind=.13f; M.Canopy=.74f; M.Body=.071f+.14f*Wave;
                M.Brook=.12f+.31f*V+.08f*Lapping; M.Bubble=.19f+.34f*A;
                M.Wash=.05f+.075f*Wave; M.Foam=.04f+.08f*V;
                break;
            case 10:{
                const float Age=FMath::Fmod(T,LabPolar::Period)-LabPolar::Contact;
                // The lip breaks first. Only the later water contact starts the
                // expanding plume, which reaches full width after the impact.
                const float Spread=FMath::SmoothStep(.085f,.37f,Age);
                const float Spray=Spread*expf(-FMath::Max(0.f,Age-.37f)*1.03f);
                const float Backwash=FMath::SmoothStep(.19f,.66f,Age)*expf(-FMath::Max(0.f,Age-.66f)*.94f);
                M.Body=.16f+.33f*Spray; M.Wind=.26f;
                M.Wash=.035f+.73f*Backwash; M.Foam=.013f+.82f*Spray;
                M.Current=.39f*Spray; M.Bubble=.018f+.61f*Spray;
                M.Brook=.22f*Backwash;
                break;
            }
            case 11:
                M.Wind=.39f; M.Frost=.94f; M.Strain=.31f*Wave*Wave+.17f*F.Frozen;
                M.Body=.18f+.15f*Wave; M.Wash=.17f*Lapping*(1-.79f*F.Frozen);
                M.Bubble=.05f*(1-F.Frozen); M.Foam=.05f;
                break;
            }
            // Separate the quick leading edge from the slower trailing foam.
            Surge=FMath::Max(Front,Surge*expf(-Dt*1.65f));
            M.Hit=Unit(M.Hit+.135f*Front+.20f*Unit((Front-Previous)/Dt*.42f)*Front+(M.Pebble?0.f:.17f*Tap));
            Previous=Front;
            M.Foam=Unit(M.Foam+.116f*Surge);
            M.Bubble=Unit(M.Bubble+.17f*F.Immersion);
            M.Ripple=Tap;
            M.Crack=Fracture;
            M.Detach=Detach;
            M.Landing=Landing;
            M.HitPan=(Tap+Detach+Landing+Fracture>.025f)?EventPan:M.WaterPan;
            if(Tap+Landing>.08f)M.WaterPan=EventPan;
            M.Level*=.72f+.24f*NearSurface;
            return M;
        }
    };
}


namespace HydroMix
{
    static FString AudioDir()
    {
        return FPaths::ProjectSavedDir()/TEXT("Experiments/DreamHydroLab/Sound");
    }

    static void Save(const TCHAR* Name,TConstArrayView<float> Samples,int Channels,int Hz)
    {
        if(Samples.IsEmpty() || Channels<=0 || Hz<=0){
            UE_LOG(LogTemp,Error,TEXT("DreamHydroLab invalid recording %s"),Name);
            return;
        }
        TArray<int16> PCM;
        PCM.Reserve(Samples.Num());
        float Peak=0;
        double Energy=0;
        int Clips=0;
        for(float V:Samples){
            if(!FMath::IsFinite(V)){++Clips;V=0;}
            Peak=FMath::Max(Peak,FMath::Abs(V));
            Energy+=double(V)*V;
            Clips+=FMath::Abs(V)>=1;
            PCM.Add(int16(FMath::Clamp(V,-1.f,1.f)*32767.f));
        }
        TArray<uint8> Wav;
        SerializeWaveFile(Wav,reinterpret_cast<const uint8*>(PCM.GetData()),PCM.Num()*sizeof(int16),Channels,Hz);
        IFileManager::Get().MakeDirectory(*AudioDir(),true);
        if(!FFileHelper::SaveArrayToFile(Wav,*(AudioDir()/Name)) || Clips || Peak<.0001f)
            UE_LOG(LogTemp,Error,TEXT("DreamHydroLab invalid mix %s peak=%f clipped=%d"),Name,Peak,Clips);
        UE_LOG(LogTemp,Display,TEXT("HydroMix file=%s frames=%d channels=%d rate=%d peak=%.5f rms=%.6f clipped=%d"),
            Name,PCM.Num()/Channels,Channels,Hz,Peak,FMath::Sqrt(Energy/PCM.Num()),Clips);
    }
}

struct FHydroLabSound::FImpl
{
    TWeakObjectPtr<AHydroLabStudy> Owner;
    TWeakObjectPtr<UCameraComponent> Camera;
    FDelegateHandle Binding;
    HydroMix::FResponse Response;
    HydroMix::FMix Mix;
    TStrongObjectPtr<UAudioComponent> Voices[HydroMix::Layers];
    DreamSFX::V2::FGraphInstance Print[HydroMix::Layers];
    TArray<FDreamSFXValue> Controls;
    TArray<float> Track;
    TArray<float> Scratch;
    bool Film=false,Muted=false,Recording=false,Failed=false;
    float PreviousDepth=0;
    int LastScene=INDEX_NONE;

    ~FImpl()
    {
        if(Owner.IsValid()){
            Owner->OnAcoustics.OnZones.Remove(Binding);
            if(Recording && Owner->GetWorld() && Owner->GetWorld()->GetAudioDevice().IsValid()){
                float Channels=0,Hz=0;
                Owner->GetWorld()->GetAudioDevice()->StopRecording(nullptr,Channels,Hz);
            }
        }
        for(auto& Voice:Voices){
            if(IsValid(Voice.Get())){
                Voice->Stop();
                Voice->DestroyComponent();
            }
        }
    }

    void Fault(const FString& Error)
    {
        if(Failed)return;
        Failed=true;
        UE_LOG(LogTemp,Error,TEXT("DreamHydroLab sound: %s"),*Error);
        for(auto& Voice:Voices) if(IsValid(Voice.Get())) Voice->FadeOut(.035f,0);
    }

    void Apply()
    {
        if(Failed) return;
        auto State=Mix;
        if(Muted) State.Level=0;
        for(int I=0;I<HydroMix::Layers;++I){
            State.Values(I,Controls);
            if(Film){
                for(const auto& Value:Controls){
                    if(!Print[I].SetInput(Value.Name,Value.Value)){
                        Fault(TEXT("Unknown print control ")+Value.Name.ToString());
                        return;
                    }
                }
            }else{
                FString Error;
                auto* Voice=Voices[I].Get();
                if(!IsValid(Voice))return;
                const bool Start=!Voice->IsPlaying() && State.Level>0;
                if(!UDreamSFXLive::Drive(Voice,Controls,Error,Start?FName(TEXT("idle")):NAME_None,Start)){
                    Fault(Error);
                    return;
                }
            }
        }
    }

    void Receive(const FHydroAcousticFrame& Frame,const TArray<FDreamSFXZone>& Zones)
    {
        if(!Camera.IsValid() || Failed)return;
        Mix=Response.Sample(Frame,Zones,Camera->GetRightVector());
        Apply();
        if(Recording && (Mix.Ripple>.3f || Mix.Crack+Mix.Landing+Mix.Detach>.1f || FMath::Abs(PreviousDepth-Mix.Depth)>.15f)){
            UE_LOG(LogTemp,Display,TEXT("HydroProbe contact scene=%d drop=%.4f ice=%.4f depth=%.4f detach=%.4f landing=%.4f"),Frame.Study+1,Mix.Ripple,Mix.Crack,Mix.Depth,Mix.Detach,Mix.Landing);
            PreviousDepth=Mix.Depth;
        }
        if(Frame.Study!=LastScene){
            LastScene=Frame.Study;
            if(Frame.IsActive()){
                int Active=0;
                for(auto& V:Voices) if(IsValid(V.Get()) && V->IsPlaying())++Active;
                UE_LOG(LogTemp,Display,TEXT("HydroMix scene=%d stream=%s playing=%d zones=%d"),
                    Frame.Study+1,Film?TEXT("film"):TEXT("device"),Active,Zones.Num());
            }
        }
    }

    void Write(int Frame,int Length)
    {
        if(!Film || Failed || Frame>=Length)return;
        if(Frame<0){
            for(auto& Graph:Print){
                if(Graph.Render(Scratch.GetData(),HydroMix::Frames)!=HydroMix::Frames || Graph.HasRenderError()){
                    Fault(TEXT("Failed to pre-roll audio"));return;
                }
            }
            return;
        }
        // The viewport may render slower than real time. Clock the same three
        // graphs with the exact controls of this image and 1/30 s of stereo PCM.
        constexpr int N=HydroMix::Frames;
        const int Start=Track.AddZeroed(2*N);
        for(int I=0;I<HydroMix::Layers;++I){
            if(Print[I].Render(Scratch.GetData(),N)!=N || Print[I].HasRenderError()){
                Fault(TEXT("Failed to render stereo frames"));
                return;
            }
            for(int J=0;J<2*N;++J)Track[Start+J]+=Scratch[J];
        }
        for(int J=0;J<N;++J){
            const int Distance=FMath::Min(Frame*N+J,(Length-Frame)*N-J-1);
            const float Envelope=FMath::SmoothStep(0.f,.025f*HydroMix::Rate,float(Distance));
            Track[Start+2*J]*=Envelope;
            Track[Start+2*J+1]*=Envelope;
        }
    }
};

void FHydroLabSound::Open(AHydroLabStudy& Study,UCameraComponent& View,bool Film,bool Record)
{
    auto* World=Study.GetWorld();
    if(!World || !World->IsGameWorld() || World->GetNetMode()==NM_DedicatedServer ||
        FParse::Param(FCommandLine::Get(),TEXT("HydroNoAudio")))return;
    if(!Film && (!FApp::CanEverRenderAudio() || !World->AllowAudioPlayback() || !World->GetAudioDevice().IsValid())){
        if(Record) UE_LOG(LogTemp,Error,TEXT("DreamHydroLab sound test requires an audio device"));
        return;
    }
    Impl=MakeUnique<FImpl>();
    auto& S=*Impl;
    S.Owner=&Study;
    S.Camera=&View;
    S.Film=Film;
    S.Muted=FParse::Param(FCommandLine::Get(),TEXT("HydroMute"));
    for(int I=0;I<HydroMix::Layers;++I){
        const FString Path=HydroMix::SoundPackage(I);
        auto* Sound=LoadObject<USoundBase>(nullptr,*(Path+TEXT(".")+FPaths::GetCleanFilename(Path)));
        const auto* Asset=Sound?FindObjectFast<UDreamSFXGraphAsset>(Sound,TEXT("DreamSFXGraph")):nullptr;
        if(!Asset || !Asset->GetGraph()){S.Fault(TEXT("Missing graph ")+Path);return;}
        if(Film){
            FString Error;
            if(!S.Print[I].Prepare(Asset->GetGraph(),HydroMix::Rate,Error) || !S.Print[I].SetState(TEXT("idle"))){
                S.Fault(TEXT("Print setup: ")+Error);
                return;
            }
        }else{
            Sound->InitResources();
            auto* Voice=NewObject<UAudioComponent>(&Study,NAME_None,RF_Transient);
            S.Voices[I].Reset(Voice);
            Voice->bAutoActivate=false;
            Voice->bAllowSpatialization=false;
            Voice->bStopWhenOwnerDestroyed=true;
            Voice->SetSound(Sound);
            Voice->RegisterComponent();
        }
    }
    if(Film) S.Scratch.SetNumUninitialized(2*HydroMix::Frames);
    S.Binding=Study.OnAcoustics.OnZones.AddRaw(&S,&FImpl::Receive);
}
void FHydroLabSound::StartCapture()
{
    if(!Impl || Impl->Film || Impl->Failed || Impl->Recording || !Impl->Owner.IsValid())return;
    auto Device=Impl->Owner->GetWorld()->GetAudioDevice();
    if(Device.IsValid()){
        Device->StartRecording(nullptr,48.f);
        Impl->Recording=true;
    }
}
void FHydroLabSound::Finish(bool Dive)
{
    if(!Impl)return;
    if(Impl->Film && !Impl->Failed)
        HydroMix::Save(Dive?TEXT("Transit.wav"):TEXT("DreamHydroLab.wav"),Impl->Track,2,HydroMix::Rate);
    if(Impl->Recording && Impl->Owner.IsValid()){
        float Channels=0,Hz=0;
        auto Device=Impl->Owner->GetWorld()->GetAudioDevice();
        if(Device.IsValid()){
            const auto& PCM=Device->StopRecording(nullptr,Channels,Hz);
            Impl->Recording=false;
            HydroMix::Save(TEXT("Device.wav"),MakeArrayView(PCM.GetData(),PCM.Num()),int(Channels),int(Hz));
        }
    }
}
void FHydroLabSound::RenderFrame(int Frame,int Length){if(Impl) Impl->Write(Frame,Length);}
void FHydroLabSound::Toggle(){if(Impl){Impl->Muted=!Impl->Muted;Impl->Apply();}}
bool FHydroLabSound::Muted() const{return !Impl||Impl->Muted||Impl->Failed;}

#if HYDROLAB_WITH_MAP
namespace HydroMix
{
    static FMix RiverMix(FResponse& Response, const FHydroAcousticFrame& Frame, FVector Right, float Level)
    {
        TArray<FDreamSFXParticleEvent> Events;
        TArray<FDreamSFXZone> Zones;
        Frame.ToParticleEvents(Events);
        UDreamSFXField::Group(Events,Frame.ListenerM*100.,Zones,3200.f,5,90.f);
        FMix Result=Response.Sample(Frame,Zones,Right);
        Result.Level *= FMath::Clamp(Level,0.f,1.f);
        return Result;
    }
}

struct FHydroMapVoices::FImpl
{
    static constexpr int32 Count=2; // Coastline and Runnels. No lab bird calls or ice effects.
    HydroMix::FResponse Response;
    TStrongObjectPtr<UAudioComponent> Voices[Count];
    TArray<FDreamSFXValue> Controls;
    bool bFailed=false;

    ~FImpl()
    {
        if (IsGarbageCollecting()) return;
        for (auto& Voice:Voices)
            if (IsValid(Voice.Get()))
            {
                Voice->Stop();
                Voice->DestroyComponent();
            }
    }

    void Error(const FString& Why)
    {
        bFailed=true;
        UE_LOG(LogTemp,Warning,TEXT("HydroLab river voice: %s"),*Why);
        for (auto& Voice:Voices) if (IsValid(Voice.Get())) Voice->Stop();
    }

    void Open(UWorld& World)
    {
        for (int32 I=0; I<Count; ++I)
        {
            const FString Path=HydroMix::SoundPackage(I);
            auto* Sound=LoadObject<USoundBase>(nullptr,*(Path+TEXT(".")+FPaths::GetCleanFilename(Path)));
            if (!Sound) { Error(Path); return; }
            Sound->InitResources();
            auto* Voice=NewObject<UAudioComponent>(GetTransientPackage(),NAME_None,RF_Transient);
            Voices[I].Reset(Voice);
            Voice->bAutoActivate=false;
            Voice->bAutoDestroy=false;
            Voice->bAllowSpatialization=false; // Stereo panning already lives inside the graphs.
            Voice->bIsUISound=!World.IsGameWorld();
#if WITH_EDITOR
            Voice->bIsPreviewSound=!World.IsGameWorld();
#endif
            Voice->SetSound(Sound);
            Voice->RegisterComponentWithWorld(&World);
        }
    }
};

FHydroMapVoices::FHydroMapVoices()=default;
FHydroMapVoices::~FHydroMapVoices()=default;
void FHydroMapVoices::Close(){Impl.Reset();}

void FHydroMapVoices::Update(UWorld& World,const FHydroAcousticFrame& Frame,FVector Right,float Level)
{
    if (!Frame.IsActive() || Level<=0.f) { Close(); return; }
    if (!Impl)
    {
        Impl=MakeUnique<FImpl>();
        Impl->Open(World);
    }
    if (Impl->bFailed) return;
    const auto Mix=HydroMix::RiverMix(Impl->Response,Frame,Right,Level);
    int32 Started=0;
    for (int32 I=0; I<FImpl::Count; ++I)
    {
        auto* Voice=Impl->Voices[I].Get();
        if (!IsValid(Voice)) { Close(); return; }
        Mix.Values(I,Impl->Controls);
        const bool Start=!Voice->IsPlaying();
        FString Why;
        if (!UDreamSFXLive::Drive(Voice,Impl->Controls,Why,Start?FName(TEXT("idle")):NAME_None,Start))
        {
            Impl->Error(Why);
            return;
        }
        Started+=Start && Voice->IsPlaying();
    }
    if (Started && FParse::Param(FCommandLine::Get(),TEXT("HydroMapSoundCheck")))
        UE_LOG(LogTemp,Display,TEXT("HydroMapSound %s playing=%d taps=%d flow=%.2f aeration=%.2f pan=%.2f level=%.2f"),
            World.IsGameWorld()?TEXT("play"):TEXT("editor"),Started,Frame.Sources.Num(),Frame.FlowMS,
            Frame.AerationProxy,Mix.WaterPan,Mix.Level);
}

#if WITH_DEV_AUTOMATION_TESTS
int32 FHydroMapVoices::ActiveCount() const
{
    int32 Active=0;
    if (Impl)
        for (const auto& Voice : Impl->Voices)
            Active+=IsValid(Voice.Get()) && Voice->IsPlaying();
    return Active;
}
#endif
#endif

#else
struct FHydroLabSound::FImpl {};
void FHydroLabSound::StartCapture(){}
void FHydroLabSound::Open(AHydroLabStudy&,UCameraComponent&,bool,bool){}
void FHydroLabSound::Finish(bool){}
void FHydroLabSound::RenderFrame(int,int){}
void FHydroLabSound::Toggle(){}
bool FHydroLabSound::Muted() const{return true;}
#endif

FHydroLabSound::FHydroLabSound()=default;
FHydroLabSound::~FHydroLabSound()=default;

#if HYDROLAB_WITH_SFX && WITH_DEV_AUTOMATION_TESTS
#if HYDROLAB_WITH_MAP && WITH_EDITOR
namespace HydroMix
{
// Explicit, isolated acceptance test. Record the PIE device's main submix
// before -MuteAudio zeroes the hardware output. No microphone, OS gain,
// camera actor, map edit, music or synthetic replacement is involved.
struct FMapPIECheck
{
    double Start=FPlatformTime::Seconds();
    double Since=Start;
    int32 Stage=0;
    FVector Point=FVector::ZeroVector;
    FVector Forward=FVector::ForwardVector;
    FVector Right=FVector::RightVector;
    TWeakObjectPtr<APlayerController> Listener;
    TWeakObjectPtr<UWorld> Session;
    bool bRecording=false;

    void End()
    {
        if (Listener.IsValid()) Listener->ClearAudioListenerOverride();
        Listener.Reset();
        if (bRecording && Session.IsValid() && Session->GetAudioDevice().IsValid())
        {
            float Channels=0,Hz=0;
            Session->GetAudioDevice()->StopRecording(nullptr,Channels,Hz);
        }
        bRecording=false;
    }

    bool Tick(FAutomationTestBase& Test)
    {
        auto Fail=[&](const FString& Error){End();Test.AddError(Error);return true;};
        const double Now=FPlatformTime::Seconds(),Age=Now-Since;
        if (Now-Start>85. || (Stage>0 && Age>13.))
            return Fail(FString::Printf(TEXT("HydroMap PIE audio stalled at stage %d"),Stage));
        UWorld* World=GEditor?GEditor->PlayWorld:nullptr;
        APlayerController* PC=World?World->GetFirstPlayerController():nullptr;
        if (!PC || !World->GetAudioDevice().IsValid()) return false;
        FVector View,Front,Side;
        PC->GetAudioListenerPosition(View,Front,Side);
        HydroMap::FEmitter Nearest;
        int32 Voices=0;
        if (!HydroMap::InspectPlayback(*World,View,Nearest,Voices)) return false;
        if (Stage==0)
        {
            Session=World;
            Listener=PC;
            Point=Nearest.LocationM*100.;
            Forward=FVector(Nearest.Direction.X,Nearest.Direction.Y,0).GetSafeNormal();
            Right=FVector(-Forward.Y,Forward.X,0.);
            PC->SetAudioListenerOverride(nullptr,Point-Right*310.+FVector(0,0,155.),Forward.Rotation());
            Stage=1;
            Since=Now;
            return false;
        }
        if (Listener.Get()!=PC || Session.Get()!=World) return Fail(TEXT("PIE listener changed during capture"));
        if (Stage==1)
        {
            if (Voices!=2 || Age<.8) return false;
            World->GetAudioDevice()->StartRecording(nullptr,9.f);
            bRecording=true;
            Stage=2;
            Since=Now;
            return false;
        }
        if (Stage==2)
        {
            // Walk along the bank and turn towards the opposite direction.
            const double T=FMath::Clamp(Age/7.2,0.,1.);
            const double Yaw=Forward.Rotation().Yaw+180.*FMath::SmoothStep(.24,.76,T);
            const FVector Ear=Point+Forward*(T*500.-250.)-Right*(310.+150.*FMath::Sin(T*UE_DOUBLE_PI));
            PC->SetAudioListenerOverride(nullptr,Ear+FVector(0,0,155.),FRotator(0.,Yaw,0.));
            if (Age<7.2) return false;
            float Channels=0,Hz=0;
            const auto& Samples=World->GetAudioDevice()->StopRecording(nullptr,Channels,Hz);
            bRecording=false;
            if (Channels<2 || Hz<22050 || Samples.IsEmpty())
                return Fail(TEXT("PIE audio output was empty or not stereo"));
            const double Seconds=Samples.Num()/(Channels*Hz);
            if (Seconds<5. || Seconds>10.)
                return Fail(FString::Printf(TEXT("PIE mixer recorded %.3f s"),Seconds));
            double Power=0.;
            float Peak=0.f;
            for (float X:Samples)
            {
                if (!FMath::IsFinite(X)) return Fail(TEXT("PIE mix contains a non-finite sample"));
                Peak=FMath::Max(Peak,FMath::Abs(X));
                Power+=double(X)*X;
            }
            const double RMS=FMath::Sqrt(Power/Samples.Num());
            Test.AddInfo(FString::Printf(TEXT("HydroMap PIE device: %.3f s, %.0f Hz, %.0f channels, RMS %.6f, peak %.6f"),
                Seconds,Hz,Channels,RMS,Peak));
            if (RMS<.0001 || Peak>=1.f)
                return Fail(TEXT("PIE mixer silent or clipped; check EnableGameSound and the process's background gain"));
            Save(TEXT("WorkshopRiverPIE.wav"),MakeArrayView(Samples.GetData(),Samples.Num()),int32(Channels),int32(Hz));
            PC->SetAudioListenerOverride(nullptr,Point+FVector(0.,0.,25000.),Forward.Rotation());
            Stage=3;
            Since=Now;
            return false;
        }
        if (Stage==3)
        {
            if (Voices!=0 || Age<.25) return false;
            PC->SetAudioListenerOverride(nullptr,Point+FVector(0.,0.,160.),Forward.Rotation());
            Stage=4;
            Since=Now;
            return false;
        }
        if (Voices!=2 || Age<.3) return false;
        End();
        Test.AddInfo(TEXT("HydroMap PIE river voices, near / out of range / back at bank: 2 / 0 / 2"));
        return true;
    }
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHydroMapAudioTest,"DreamHydro.Workshop.Audio",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FHydroMapAudioTest::RunTest(const FString&)
{
    using namespace HydroMix;
    TArray<HydroMap::FEmitter> Sources;
    for (int32 I=-12; I<=12; ++I)
        Sources.Add({FVector(I*.2,4.,0.),1.8f,.58f,.7f,1.f});
    FHydroAcousticFrame Frame;
    const float Level=HydroMap::Observe(Sources,FVector(0.,0.,1.),1.f,.05f,Frame);
    FResponse RightResponse,LeftResponse;
    FMix R,L;
    for (int32 I=0; I<6; ++I)
    {
        R=RiverMix(RightResponse,Frame,FVector::RightVector,Level);
        L=RiverMix(LeftResponse,Frame,-FVector::RightVector,Level);
    }
    TestTrue(TEXT("Large river capped at a bounded source budget"),
        Frame.Sources.Num()==FHydroAcousticFrame::MaxSources);
    TestTrue(TEXT("River rotates across the listener"),R.WaterPan>.5f && L.WaterPan<-.5f);
    TestTrue(TEXT("Mix follows rapids and aeration"),R.Brook>.4f && R.Current>.4f && R.Foam>.30f);

    // Render both real MetaSound programs from the same controls used in PIE.
    // Exercise a direction reversal, not just an isolated channel trigger.
    constexpr int32 Half=Rate;
    TArray<float> Track,Scratch;
    Track.Init(0.f,4*Half);
    Scratch.SetNumUninitialized(2*Half);
    for (int32 I=0; I<2; ++I)
    {
        const FString Path=SoundPackage(I);
        auto* Source=LoadObject<USoundBase>(nullptr,*(Path+TEXT(".")+FPaths::GetCleanFilename(Path)));
        auto* Asset=Source ? FindObjectFast<UDreamSFXGraphAsset>(Source,TEXT("DreamSFXGraph")) : nullptr;
        if (!Asset || !Asset->GetGraph()) { AddError(Path); return false; }
        DreamSFX::V2::FGraphInstance Player;
        FString Error;
        if (!Player.Prepare(Asset->GetGraph(),Rate,Error) || !Player.SetState(TEXT("idle")))
        { AddError(Error);return false; }
        for (int32 Side=0; Side<2; ++Side)
        {
            TArray<FDreamSFXValue> Parameters;
            (Side==0 ? R : L).Values(I,Parameters);
            for (const auto& Item:Parameters)
                if (!Player.SetInput(Item.Name,Item.Value)) { AddError(Item.Name.ToString());return false; }
            if (Player.Render(Scratch.GetData(),Half)!=Half || Player.HasRenderError())
            { AddError(Path);return false; }
            for (int32 K=0; K<2*Half; ++K)
                Track[Side*2*Half+K]+=Scratch[K];
        }
    }
    double LR[2][2]={};
    float Peak=0.f;
    for (int32 K=0; K<Track.Num(); ++K)
    {
        if (!FMath::IsFinite(Track[K])) {AddError(TEXT("Non-finite HydroLab mix"));return false;}
        Peak=FMath::Max(Peak,FMath::Abs(Track[K]));
        if ((K/2)%Half>Rate/5) LR[K/(2*Half)][K%2]+=FMath::Square(double(Track[K]));
    }
    AddInfo(FString::Printf(TEXT("HydroMap audio peak %.4f; stereo energy %.3f/%.3f then %.3f/%.3f"),
        Peak,LR[0][0],LR[0][1],LR[1][0],LR[1][1]));
    TestTrue(TEXT("A moving listener hears the opposite channel dominate"),
        LR[0][1]>LR[0][0] && LR[1][0]>LR[1][1]);
    TestTrue(TEXT("Real river mix is audible and unclipped"),Peak>.001f && Peak<1.f);
    if (FParse::Param(FCommandLine::Get(),TEXT("HydroMapSoundCheck")))
    {
        Save(TEXT("WorkshopRiver.wav"),Track,2,Rate);
        UWorld* World=GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
        if (!World || !World->GetAudioDevice().IsValid() || !FApp::CanEverRenderAudio())
        {AddError(TEXT("-HydroMapSoundCheck requires an enabled audio device"));return false;}
        FHydroMapVoices Voices;
        Voices.Update(*World,Frame,FVector::RightVector,Level);
        TestEqual(TEXT("Two editor voices started"),Voices.ActiveCount(),2);
        Voices.Update(*World,{},FVector::RightVector,0.f);
        TestEqual(TEXT("Cancelling preview releases the voices"),Voices.ActiveCount(),0);
    }
    if (FParse::Param(FCommandLine::Get(),TEXT("HydroMapPIE")))
    {
        if (!GEditor || GEditor->IsPlaySessionInProgress() || !FApp::IsUnattended() ||
            !FParse::Param(FCommandLine::Get(),TEXT("HydroMapSoundCheck")) || !FApp::CanEverRenderAudio())
        {
            AddError(TEXT("Use an isolated unattended editor with -HydroMapSoundCheck -EnableSound -MuteAudio"));
            return false;
        }
        FRequestPlaySessionParams Request;
        Request.GlobalMapOverride=TEXT("/DreamWorkshop/Demo/L_DreamTown");
        GEditor->RequestPlaySession(Request);
        auto Check=MakeShared<FMapPIECheck>();
        ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this,Check](){return Check->Tick(*this);}));
        ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
    }
    return true;
}
#endif

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHydroSoundTest,"DreamHydro.Lab.Sound",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FHydroSoundTest::RunTest(const FString&)
{
    using namespace HydroMix;
    FHydroAcousticFrame F;
    F.Study=0; F.WindowSeconds=.04f;
    F.Add(TEXT("Ripple"),FVector(2,3,0),1,.6f,1,1);
    FResponse L,R;
    const auto A=L.Sample(F,{},FVector::RightVector);
    const auto B=R.Sample(F,{},-FVector::RightVector);
    TestTrue(TEXT("Orbit flips the sound of a contact"),A.HitPan>.5f && B.HitPan<-.5f);
    TestTrue(TEXT("Contact is audible"),A.Ripple>.4f);
    TestTrue(TEXT("Lake stone stays out of surf impact"),A.Pebble && A.Hit==0);
    TestEqual(TEXT("A reset closes the gate"),L.Sample({}, {}, FVector::RightVector).Level,0.f);
    F.Sources.Reset();
    F.Study=8; F.HullSpeedMS=3; F.Immersion=1;
    const auto Engine=L.Sample(F,{},FVector::RightVector);
    TestTrue(TEXT("Submerged propeller"),Engine.Depth==1 && Engine.Motor>0 && Engine.Ripple==0);
    F.Study=2; F.PlungeWatts=78000;
    const auto Falls=L.Sample(F,{},FVector::RightVector);
    TestTrue(TEXT("Leaving boat clears motor"),Falls.Motor==0 && Falls.Current>.4f);
    F.Study=3; F.Immersion=0;
    const auto Lagoon=L.Sample(F,{},FVector::RightVector);
    TestTrue(TEXT("Sheltered water has no current, shoaling or foam"),
        Lagoon.Brook==0 && Lagoon.Current==0 && Lagoon.Foam==0 && Lagoon.Wash==0);
    F.Study=5; F.IceLoad=1;
    F.Add(TEXT("IceCrack"),FVector::ZeroVector,0,1,1,1);
    const auto Step=L.Sample(F,{},FVector::RightVector);
    TestTrue(TEXT("Brittle ice only"),Step.Crack>.5f && Step.Hit==0 && Step.Frost==0);
    F.Sources.Reset();
    F.Add(TEXT("IceRelease"),FVector::ZeroVector,0,1,1,1);
    TestEqual(TEXT("No second impact at release"),L.Sample(F,{},FVector::RightVector).Hit,0.f);
    F.Study=10; F.Time=LabPolar::Detachment;
    F.Sources.Reset();
    F.Add(TEXT("GlacierBreak"),FVector::ZeroVector,0,1,1,1);
    const auto Cliff=L.Sample(F,{},FVector::RightVector);
    TestTrue(TEXT("Rumble only"),Cliff.Detach>.5f && Cliff.Landing==0 && Cliff.Hit==0);
    F.Time=LabPolar::Contact;
    F.Sources.Reset();
    F.Add(TEXT("Calving"),FVector::ZeroVector,0,1,1,1);
    const auto Impact=L.Sample(F,{},FVector::RightVector);
    F.Time+=.4f;
    F.Sources.Reset();
    const auto Plume=L.Sample(F,{},FVector::RightVector);
    TestTrue(TEXT("Mass lands first, then spray"),Impact.Landing>.5f && Impact.Foam<.03f && Plume.Foam>.6f);
    TArray<FDreamSFXValue> Values;
    for(int I=0;I<Layers;++I){
        const FString Path=SoundPackage(I);
        auto* Source=LoadObject<USoundBase>(nullptr,*(Path+TEXT(".")+FPaths::GetCleanFilename(Path)));
        const auto* Asset=Source?FindObjectFast<UDreamSFXGraphAsset>(Source,TEXT("DreamSFXGraph")):nullptr;
        if(!TestTrue(TEXT("Cookable graph"),Asset && Asset->GetGraph())) return false;
        DreamSFX::V2::FGraphInstance Player;
        FString Error;
        if(!Player.Prepare(Asset->GetGraph(),Rate,Error) || !Player.SetState(TEXT("idle"))){AddError(Error);return false;}
        FMix Probe=Falls;
        Probe.Level=.72f;Probe.Wind=.5f;Probe.Brook=.4f;Probe.Bubble=.5f;
        Probe.Values(I,Values);
        for(auto V:Values)TestTrue(*V.Name.ToString(),Player.SetInput(V.Name,V.Value));
        TArray<float> Samples;
        Samples.SetNumUninitialized(Rate);
        TestEqual(TEXT("Stereo half-second"),Player.Render(Samples.GetData(),Rate/2),Rate/2);
        TestTrue(TEXT("Signal"),Samples.ContainsByPredicate([](float V){return FMath::Abs(V)>.001f;}));
        TestFalse(TEXT("Finite, no clipping"),Samples.ContainsByPredicate([](float V){return !FMath::IsFinite(V)||FMath::Abs(V)>=1.f;}));
        Player.SetInput(TEXT("level"),0);
        Player.Render(Samples.GetData(),Rate/2);
        TestFalse(TEXT("Muted tail"),FMath::Abs(Samples.Last())>.0001f || FMath::Abs(Samples[Rate-2])>.0001f);
        TestFalse(TEXT("Valid sound program"),Player.HasRenderError());
    }
    return true;
}
#endif
