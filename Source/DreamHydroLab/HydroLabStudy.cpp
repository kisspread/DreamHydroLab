#include "HydroLabStudy.h"
#include "HydroLabFilm.h"
#include "HydroLabSound.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Engine/GameViewportClient.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "ProceduralMeshComponent.h"
#include "UnrealClient.h"
#include "InputKeyEventArgs.h"

#include "HydroLabRiver.h"
#include "HydroLabCoast.h"
#include "HydroLabBarrel.h"
#include "HydroLens.h"
#include "HydroLabTropics.h"
#include "HydroLabPolar.h"
#include "Async/ParallelFor.h"
#include "ProfilingDebugging/CsvProfiler.h"
#include "HydroLabWind.h"
#include "HydroLabPlume.h"
#include "HydroEnvironment.h"
#if HYDROLAB_WITH_DDW
#include "DDWInterfaceSubsystem.h"
#endif

#if HYDROLAB_WITH_SFX
#include "DreamSFXField.h"
#endif
CSV_DEFINE_CATEGORY(HydroLab, true);

struct FHydroLabRuntime
{
    int Id=0,Frame=0;
    TUniquePtr<FHydroLabFilm> Film;
    FHydroLabSound Sound;
    bool SoundCheck=false;
    double SoundStart=0;
    int SoundStep=INDEX_NONE;
    FHydroLens Lens;
    static constexpr float NearCm=8.f;
    LabCoast::FBarrel Barrel;
    bool GpuBarrel=true;
    bool CanDive() const { return Id==0 || Id==3 || Id==4 || Id==8; }
    float Level(FVector P,FVector2D* Gradient=nullptr) const
    {
        double Z=0;
        FHydroLens::SurfaceAt(Grid.P,GridWidth,FVector2D(P.X*100.,P.Y*100.),Z,Gradient);
        return float(Z*.01);
    }
    static constexpr int GridWidth=225;
    bool Paused=false,Hidden=false,Dragging=false,Travel=false,QA=false;
    float Time=0,Scale=1,Yaw=0,Pitch=0,Zoom=1;
    FVector Eye,Look;
    FVector2D Last,Start;
    struct FPointer {FVector2D Position; bool Down;};
    TArray<FPointer> PointerEvents;
    FDelegateHandle PointerHandle;
    TArray<FVector3f> Touches;
    FHydroOcean Ocean;
    FHydroLabCurrent Current;
    LabTropics::FField Tropics;
    float IceMM=16;
    bool Alternate=false;
    TArray<FVector2D> FlowUV,FoamUV;
    FHydroLabWind Wind;
    FHydroLabPlume Plume;
    LabPolar::FPack Pack;
    bool GpuPack=true;
    bool UsePlume=true;
    bool ProfileAll=false;
    bool Transit=false;
    int ReportedStudy=INDEX_NONE;
    float LastDepth=-100;
    FHydroEnvironment Environment;
    bool UseWeather=false;
    FHydroLabMesh Grid,Moving;
    void Displace(UProceduralMeshComponent* Target){
        constexpr int N=GridWidth;
        Current.Advance(Time);
        if(Id==4)Ocean.Update(Time);
        if(Id==8||Id==9)Tropics.Prepare(Id,Time);
        if(Grid.P.IsEmpty()){
            auto Knot=[](float A){return A*9.f+132.f*FMath::Pow(A,9.f);};
            for(int J=0;J<N;J++)for(int I=0;I<N;I++){
                int A=Grid.V(FVector(Knot((I-112)/112.f)-2,Knot((J-112)/112.f),0),FLinearColor::White);
                if(I && J)Grid.Quad(A-N-1,A-N,A,A-1);
            }
            Grid.Apply(Target);
        }
        Touches.RemoveAll([this](FVector3f V){return Time-V.Z>3;});
        const float T=Time;
        FlowUV.SetNumZeroed(Grid.P.Num());
        FoamUV.SetNumZeroed(Grid.P.Num());
        const float RippleScale=Environment.RippleScale();
        // Each task owns a distinct row. All sampling tables are immutable until the join.
        ParallelFor(N,[&](int Row){
          for(int K=Row*N;K<(Row+1)*N;++K){
            auto& Point=Grid.P[K];
            float X=Point.X*.01f,Y=Point.Y*.01f;
            float Z=.009f*sinf(4.3f*X+Y*2.7f+3*T)+.007f*sinf(Y*5.67f+X*2.32f-4.4f*T);
            if(Id==1||Id==2)Z+=Current.Sample(X,Y,T,FlowUV[K],FoamUV[K]);
            if(Id==3)Z+=.027f*sinf(X*1.32f-Y*1.62f+2.3f*T);
            if(Id==4)Z=Scale*Ocean.Height(X,Y);
            else if(Id>=6){
                float SurfaceHeight=0;
                if(Id<=7) SurfaceHeight=LabCoast::Surface(Id,X,Y,T,FlowUV[K],FoamUV[K]);
                else if(Id<=9) SurfaceHeight=Tropics.Surface(Id,X,Y,T,FlowUV[K],FoamUV[K]);
                else SurfaceHeight=LabPolar::Surface(Id,X,Y,T,FlowUV[K],FoamUV[K]);
                Z=SurfaceHeight + .28f*Z*Scale*RippleScale;
            }else Z*=Scale*RippleScale;
            for(FVector3f Touch:Touches){
                float Age=T-Touch.Z;
                float D=FMath::Sqrt(FMath::Square(Touch.X-X)+FMath::Square(Touch.Y-Y));
                float R=D-1.56f*Age;
                Z+=.051f*cosf(19*R)*expf(-R*R*6-1.15f*Age);
            }
            Point.Z=Z*100;
          }
        });
        // Central differences on a stretched grid. Interpolate the continuous
        // gradient through UV0 so glints never reveal triangle diagonals.
        for(int J=0;J<N;J++)for(int I=0;I<N;I++){
            int A=J*N+I;
            auto DX=Grid.P[A+(I<N-1)]-Grid.P[A-(I>0)];
            auto DY=Grid.P[A+(J<N-1)*N]-Grid.P[A-(J>0)*N];
            Grid.Tex[A]=FVector2D(-DX.Z/DX.X,-DY.Z/DY.Y);
        }
        Target->UpdateMeshSection_LinearColor(0,Grid.P,{},Grid.Tex,FlowUV,FoamUV,{},{},{},false);
    }
};

AHydroLabMode::AHydroLabMode(){DefaultPawnClass=nullptr; HUDClass=nullptr;}
AHydroLabStudy::AHydroLabStudy(){
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickGroup=TG_PrePhysics;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Study")));
    Camera=CreateDefaultSubobject<UCameraComponent>(TEXT("View"));
    Camera->SetupAttachment(RootComponent);
    Camera->bConstrainAspectRatio=false;
    Camera->FieldOfView=80.f;
    auto& PP=Camera->PostProcessSettings;
    PP.bOverride_AutoExposureMethod=true;
    PP.AutoExposureMethod=AEM_Manual;
    PP.bOverride_AutoExposureApplyPhysicalCameraExposure=true;
    PP.AutoExposureApplyPhysicalCameraExposure=false;
    PP.bOverride_AutoExposureBias=true;
    PP.AutoExposureBias=0;
    PP.bOverride_MotionBlurAmount=true; PP.MotionBlurAmount=0.f;
    PP.bOverride_BloomIntensity=true; PP.BloomIntensity=.21f;
    PP.bOverride_VignetteIntensity=true; PP.VignetteIntensity=.22f;
    auto Mesh=[this](const TCHAR* Name){
        auto* M=CreateDefaultSubobject<UProceduralMeshComponent>(Name);
        M->SetupAttachment(RootComponent);
        M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        M->SetCastShadow(false);
        return M;
    };
    Surface=Mesh(TEXT("Surface")); Shore=Mesh(TEXT("Shore"));
    Motion=Mesh(TEXT("Motion")); Sky=Mesh(TEXT("Atmosphere"));
    auto Capture=[this](const TCHAR* Name){
        auto* C=CreateDefaultSubobject<USceneCaptureComponent2D>(Name);
        C->SetupAttachment(RootComponent); C->CaptureSource=SCS_SceneColorHDR;
        C->bOverride_CustomNearClippingPlane=true;
        C->CustomNearClippingPlane=FHydroLabRuntime::NearCm;
        C->bCaptureEveryFrame=false; C->bCaptureOnMovement=false;
        C->FOVAngle=80;
        C->ShowFlags.SetFog(false);C->ShowFlags.SetAtmosphere(false);
        C->ShowFlags.SetDynamicShadows(false);
        return C;
    };
    Mirror=Capture(TEXT("Reflection"));Through=Capture(TEXT("Transmission"));
    Air=Capture(TEXT("AboveSurface"));
    Air->FOVAngle=162.f;
}
void AHydroLabStudy::CalcCamera(float DeltaTime,FMinimalViewInfo& OutResult){
    Super::CalcCamera(DeltaTime,OutResult);
    OutResult.PerspectiveNearClipPlane=FHydroLabRuntime::NearCm;
}
void AHydroLabStudy::BeginPlay(){
    Super::BeginPlay();
    Player=GetWorld()->GetFirstPlayerController();
    if(!Player)return;
    auto Material=[this](const TCHAR* Name){
        auto* Base=LoadObject<UMaterialInterface>(nullptr,*FString::Printf(TEXT("/DreamHydroLab/Demo/M_HydroLab%s.M_HydroLab%s"),Name,Name));
#if WITH_EDITOR
        // A cold host can still be compiling the WPO shaders when the camera
        // enters the wave. The fallback material cannot displace the rest mesh.
        if(Base) Base->EnsureIsComplete();
#endif
        return Base?UMaterialInstanceDynamic::Create(Base,this):nullptr;
    };
    WaterMat=Material(TEXT("Water"));BankMat=Material(TEXT("Bank"));SkyMat=Material(TEXT("Sky"));
    CurtainMat=Material(TEXT("Curtain"));BarrelMat=Material(TEXT("Barrel"));
    if(!WaterMat||!BankMat||!SkyMat||!CurtainMat){UE_LOG(LogTemp,Error,TEXT("DreamHydroLab missing material"));return;}
    Run=MakeShared<FHydroLabRuntime>();
    auto& R=*Run;
    auto RT=[this](int W,int H,bool UAV){
        auto* A=NewObject<UTextureRenderTarget2D>(this,NAME_None,RF_Transient);
        A->bSupportsUAV=UAV; A->AddressX=A->AddressY=TA_Clamp;
        A->Filter=TF_Bilinear;A->ClearColor=FLinearColor::Transparent;
        A->InitCustomFormat(W,H,PF_FloatRGBA,true);A->UpdateResourceImmediate(true);
        return A;
    };
    Atlas=RT(128,384,true);
    PlumeMap=RT(96,129,true);
    IceMotion=RT(1024,2,true);
    BankMat->SetTextureParameterValue(TEXT("IceMotion"),IceMotion);
    R.GpuBarrel=BarrelMat && !FParse::Param(FCommandLine::Get(),TEXT("HydroCpuBarrel"));
    if(R.GpuBarrel){
        WaveMotion=RT(LabCoast::BarrelData::Width,LabCoast::BarrelData::Height,true);
        BarrelMat->SetTextureParameterValue(TEXT("WaveMotion"),WaveMotion);
    }
    UE_LOG(LogTemp,Display,TEXT("DreamHydroLab barrel=%s"),R.GpuBarrel?TEXT("GPU"):TEXT("CPU"));
    R.GpuPack=!FParse::Param(FCommandLine::Get(),TEXT("HydroCpuIce"));
    WaterMat->SetTextureParameterValue(TEXT("Plume"),PlumeMap);
    R.UsePlume=!FParse::Param(FCommandLine::Get(),TEXT("HydroNoPlume"));
    for(auto* C:{Mirror.Get(),Through.Get()}){
        C->TextureTarget=RT(1024,576,false);C->HideComponent(Surface);
    }
    Air->TextureTarget=RT(768,768,false);
    Air->HideComponent(Surface);
    WaterMat->SetTextureParameterValue(TEXT("AirMap"),Air->TextureTarget);
    Mirror->CaptureSource=Through->CaptureSource=SCS_SceneColorSceneDepth;
    BankMat->SetTextureParameterValue(TEXT("WindField"),Atlas);
    WaterMat->SetTextureParameterValue(TEXT("WindField"),Atlas);
    WaterMat->SetTextureParameterValue(TEXT("ReflectionMap"),Mirror->TextureTarget);
    WaterMat->SetTextureParameterValue(TEXT("BedMap"),Through->TextureTarget);
    Shore->SetMaterial(0,BankMat);Motion->SetMaterial(0,BankMat);
    Surface->SetMaterial(0,WaterMat);Sky->SetMaterial(0,SkyMat);
    FHydroLabMesh Dome;
    for(int I=0;I<8;I++)Dome.V(FVector(I&1?400:-400,I&2?400:-400,I&4?400:-400),FLinearColor::White);
    Dome.Quad(0,1,3,2);Dome.Quad(4,5,7,6);Dome.Quad(0,1,5,4);
    Dome.Quad(2,3,7,6);Dome.Quad(0,2,6,4);Dome.Quad(1,3,7,5);
    Dome.Apply(Sky);
    FString Error;
    const bool Stream=bLowMemory || FParse::Param(FCommandLine::Get(),TEXT("HydroStream"));
    if(!R.Wind.Open(Stream,Error)){
        UE_LOG(LogTemp,Error,TEXT("DreamHydroLab wave field: %s"),*Error);
        OnAcoustics.Reset();
        Run.Reset();
        return;
    }
    R.UseWeather=bUseWorldWeather && !FParse::Param(FCommandLine::Get(),TEXT("HydroStill"));
#if HYDROLAB_WITH_DDW
    R.UseWeather=R.UseWeather && UDDWInterfaceSubsystem::Get(this)!=nullptr;
#else
    R.UseWeather=false;
#endif
    UE_LOG(LogTemp,Display,TEXT("DreamHydroLab wind=%s DDW=%d"),Stream?TEXT("stream"):TEXT("resident"),int(R.UseWeather));
    IFileManager::Get().MakeDirectory(*(FPaths::ProjectSavedDir()/TEXT("Experiments/DreamHydroLab")),true);
    R.ProfileAll=FParse::Param(FCommandLine::Get(),TEXT("HydroProfileAll"));
    R.QA=FParse::Param(FCommandLine::Get(),TEXT("HydroLabQA"));
    R.Hidden=FParse::Param(FCommandLine::Get(),TEXT("HydroLabClean"));
    R.Transit=FParse::Param(FCommandLine::Get(),TEXT("HydroDiveFilm"));
#if HYDROLAB_WITH_SFX
    if(R.QA || R.Transit){
        OnAcoustics.OnZones.AddWeakLambda(this,[this](const FHydroAcousticFrame& Frame,const TArray<FDreamSFXZone>& Zones){
            if(!Run || !Frame.IsActive() || Zones.IsEmpty())return;
            auto& State=*Run;
            if(State.ReportedStudy!=Frame.Study || (State.Transit && FMath::Abs(Frame.DepthM-State.LastDepth)>.08f)){
                State.ReportedStudy=Frame.Study;
                State.LastDepth=Frame.DepthM;
                UE_LOG(LogTemp,Display,TEXT("HydroSound scene=%d zones=%d sources=%d depth=%.4f immersion=%.3f flow=%.3f plunge=%.1f break=%.3f hull=%.3f"),
                    Frame.Study+1,Zones.Num(),Frame.Sources.Num(),Frame.DepthM,Frame.Immersion,Frame.FlowMS,Frame.PlungeWatts,Frame.Breaking,Frame.HullSpeedMS);
            }
        });
    }
#endif
    if(R.Transit || FParse::Param(FCommandLine::Get(),TEXT("HydroLabFilm"))){
        R.Hidden=true;R.Film=MakeUnique<FHydroLabFilm>();R.Film->Start(R.Transit);
    }
    R.SoundCheck=!GIsEditor && !R.Film && FParse::Param(FCommandLine::Get(),TEXT("HydroSoundCheck"));
    R.Sound.Open(*this,*Camera,R.Film.IsValid(),R.SoundCheck);
    int32 Initial=FirstStudy;
    FParse::Value(FCommandLine::Get(),TEXT("HydroLabScene="),Initial);
    Select(FMath::Clamp(Initial,1,HydroControls::Count)-1);
    Player->bAutoManageActiveCameraTarget=false;
    Player->SetViewTarget(this);
    Player->SetShowMouseCursor(true);
    Player->SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false).SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock));
    Dock.Create(Player);
    if(!R.QA&&!R.Film&&!R.SoundCheck&&GetWorld()->GetGameViewport()){
        R.PointerHandle=GetWorld()->GetGameViewport()->OnInputKey().AddWeakLambda(this,[this](const FInputKeyEventArgs& Event){
            if(!Run||!Event.Viewport||Event.Key!=EKeys::LeftMouseButton)return;
            if(Event.Event!=IE_Pressed&&Event.Event!=IE_Released&&Event.Event!=IE_DoubleClick)return;
            FIntPoint Pixel;
            Event.Viewport->GetMousePos(Pixel,true);
            Run->PointerEvents.Add({FVector2D(Pixel.X,Pixel.Y),Event.Event!=IE_Released});
        });
    }
}
void AHydroLabStudy::EndPlay(const EEndPlayReason::Type Reason){
    if(Run&&Run->PointerHandle.IsValid()&&GetWorld()->GetGameViewport()){
        GetWorld()->GetGameViewport()->OnInputKey().Remove(Run->PointerHandle);
    }
    Dock.Destroy();
    OnAcoustics.Reset();
    Run.Reset();
    Super::EndPlay(Reason);
}

void AHydroLabStudy::Select(int Id){
    static const FVector Eyes[]={{-6,0,.82},{-5,0,2.1},{-6,0,1.65},{-5,0,2.0},{-6,0,1.8},{-4,.5,2.9}};
    static const FVector Looks[]={{4,0,-.25},{2,0,0},{3,0,1.1},{3,0,.6},{6,0,.4},{0,-.1,0}};
    auto& R=*Run;
    OnAcoustics.Reset();
    R.Plume.Reset();
    R.Id=Id; R.Lens={}; R.Alternate=false; R.IceMM=16; R.Current.Setup(Id); R.FoamUV.Reset(); R.FlowUV.Reset();
    Motion->SetMaterial(0,Id==2?CurtainMat.Get():BankMat.Get()); R.Time=0; R.Yaw=R.Pitch=0; R.Zoom=1; R.Scale=1; R.Touches.Reset();
    if(Id<6){R.Eye=Eyes[Id];R.Look=Looks[Id];}
    for(auto* M:{BankMat.Get(),SkyMat.Get(),WaterMat.Get()})M->SetScalarParameterValue(TEXT("Study"),Id);
    FHydroLabMesh Land;
    if(Id<3)LabRiver::Build(Id,Land);
    else if(Id<6)LabMarine::Build(Id,Land);
    else if(Id<8)LabCoast::Build(Id,Land);
    else if(Id<10)LabTropics::Build(Id,Land,R.Tropics);
    else LabPolar::Build(Id,Land,R.GpuPack);
    Land.Apply(Shore);
    if(Id==7 && R.GpuBarrel){
        LabCoast::BuildBarrel(R.Moving);
        Motion->SetMaterial(0,BarrelMat);
        R.Moving.Apply(Motion);
    }
    for(auto& J:Jets)if(IsValid(J))J->DestroyComponent();
    Jets.Reset();
    if(Id==1||Id==2){
        auto* FX=LoadObject<UNiagaraSystem>(nullptr,TEXT("/DreamHydroLab/Demo/NS_HydroLabMist.NS_HydroLabMist"));
        for(int I=0;I<(Id==2?12:3);I++){
            static const FVector Splash[]={{-2.12,.68,.05},{-.48,-.79,.04},{2.54,.59,.07}};
            FVector At=Id==2?FVector(1.86,-3.65+I*.66,.03):Splash[I];
            if(FX)if(auto* J=UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(),FX,At*100,FRotator::ZeroRotator,FVector::OneVector,false,true,ENCPoolMethod::None,false)){
                Jets.Add(J);J->SetPaused(R.Paused);
            }
        }
    }
    UE_LOG(LogTemp,Display,TEXT("DreamHydroLab scene %d: %d vertices, %d jets"),Id+1,Land.P.Num(),Jets.Num());
}
void AHydroLabStudy::Refresh(){
    auto& R=*Run;
    CurtainMat->SetScalarParameterValue(TEXT("Phase"),R.Time);
#if HYDROLAB_WITH_DDW
    if(R.UseWeather && !R.Paused){
        if(const auto* Env=UDDWInterfaceSubsystem::Get(this)){
            const FVector Location=GetActorLocation();
            const FVector V=Env->SampleWind(Location).Velocity;
            R.Environment.Wind=FVector2D(V.X,V.Y)*.01;
            R.Environment.Rain=Env->SampleWeather(Location).RainHere;
        }
    }
#endif
    FString Error;
    if(!R.Wind.Update(R.Time,Atlas,Error)){
        UE_LOG(LogTemp,Error,TEXT("DreamHydroLab wind update: %s"),*Error);
        OnAcoustics.Reset();
        Run.Reset();
        return;
    }
    R.Displace(Surface);
    if(R.Id==2 && R.UsePlume && !R.Plume.Step(R.Current,PlumeMap,Error)){
        UE_LOG(LogTemp,Error,TEXT("DreamHydroLab plume: %s"),*Error);
        R.UsePlume=false;
    }
    if(R.Id==11 && R.GpuPack && !R.Pack.Update(R.Time,IceMotion,Error)){
        UE_LOG(LogTemp,Error,TEXT("DreamHydroLab ice motion: %s"),*Error);
        R.GpuPack=false;
        FHydroLabMesh Background;
        LabPolar::Build(11,Background,false);
        Background.Apply(Shore);
    }
    if(R.Id==7 && R.GpuBarrel){
        BarrelMat->SetScalarParameterValue(TEXT("Phase"),R.Time);
        if(!R.Barrel.Update(R.Time,WaveMotion,Error)){
            R.GpuBarrel=false;
            Motion->SetMaterial(0,BankMat);
            UE_LOG(LogTemp,Error,TEXT("DreamHydroLab barrel: %s"),*Error);
        }
    }
    if(R.Id!=7 || !R.GpuBarrel){
        R.Moving.Reset();
        if(R.Id<3) LabRiver::Animate(R.Id,R.Time,R.Moving);
        else if(R.Id<6) LabMarine::Animate(R.Id,R.Time,R.Moving,R.IceMM,R.Ocean,R.Scale);
        else if(R.Id<8) LabCoast::Animate(R.Id,R.Time,R.Moving);
        else if(R.Id<10) LabTropics::Animate(R.Id,R.Time,R.Moving);
        else LabPolar::Animate(R.Id,R.Time,R.Moving,R.GpuPack);
        R.Moving.Apply(Motion);
    }
    for(auto* M:{BankMat.Get(),SkyMat.Get(),WaterMat.Get()})M->SetScalarParameterValue(TEXT("Phase"),R.Time);
    WaterMat->SetScalarParameterValue(TEXT("Amplitude"),R.Scale*R.Environment.RippleScale());
    static const FVector AltEye[]={{-2.7,-2.1,.56},{-4.18,.21,1.28},{-4.7,-2.8,1.04},{-.74,-.15,5.4},{-6,0,1.22},{-3.35,-1.25,2.45}};
    static const FVector AltLook[]={{1,-3.65,-.33},{.1,-.3,.15},{2,.26,.84},{3.78,1.34,0},{5,0,.15},{.31,.08,.03}};
    FVector Origin,Target;
    if(R.Id<6){
        Origin=R.Alternate?AltEye[R.Id]:R.Eye;
        Target=R.Alternate?AltLook[R.Id]:R.Look;
    }else if(R.Id<8) LabCoast::View(R.Id,R.Alternate,R.Time,Origin,Target);
    else if(R.Id<10) LabTropics::View(R.Id,R.Alternate,R.Time,Origin,Target);
    else LabPolar::View(R.Id,R.Alternate,R.Time,Origin,Target);
    auto Rot=(Target-Origin).Rotation();
    Rot.Yaw+=R.Yaw;
    Rot.Pitch=FMath::Clamp(Rot.Pitch+R.Pitch,-77.,-2.);
    FVector Eye=Target-Rot.Vector()*(FVector::Distance(Target,Origin)*R.Zoom);
    Eye.Z=FMath::Max(Eye.Z,R.Id==4?1.16:.22);
    Rot=(Target-Eye).Rotation();
    const float Travel=R.Lens.Progress;
    const float Submerge=FMath::SmoothStep(.5f,1.f,Travel);
    if(Travel>0 && R.CanDive()){
        // Keep horizontal motion continuous through the waterline. Follow the
        // stern in the skiff study and the centre of a clear channel in the reef.
        const float Approach=FMath::SmoothStep(0.f,.5f,Travel);
        FVector Anchor=Eye;
        float DiveDepth=.55f;
        float DivePitch=87.f;
        if(R.Id==0){
            Anchor=FVector(-1.+R.Pitch*.012,-2.68+R.Yaw*.009,0);
            DiveDepth=FMath::Clamp(R.Zoom*.5f,.23f,.57f);
        }else if(R.Id==3){
            Anchor=FVector(-2.62,.54,0);
            DiveDepth=.49f;
            DivePitch=16.f;
        }else if(R.Id==4){
            DiveDepth=1.52f;
            DivePitch=48.f;
        }else{
            const auto Hull=LabTropics::Route(R.Time);
            const FVector2f Dir=Hull.Velocity.GetSafeNormal();
            Anchor=FVector(Hull.Centre.X-3.86*Dir.X,Hull.Centre.Y-3.86*Dir.Y,0);
            DiveDepth=.46f;
            DivePitch=17.f;
        }
        const float Above=FMath::Max(.16f,float(Eye.Z)-R.Level(Eye));
        Eye=FMath::Lerp(Eye,Anchor,double(Approach));
        Eye.Z=R.Level(Eye)+R.Lens.Clearance(Above,DiveDepth);
        Rot.Pitch=FMath::Lerp(Rot.Pitch,-3.,double(Approach));
        Rot.Pitch=FMath::Lerp(Rot.Pitch,double(DivePitch),double(Submerge));
    }
    const bool bRide=R.Id==7 && !R.Alternate;
    if(bRide){
        Eye=Origin;
        Rot=(Target-Origin).Rotation();
        Rot.Yaw+=R.Yaw;
        Rot.Pitch+=R.Pitch;
    }
    Camera->FieldOfView=bRide?FMath::Clamp(80.f/R.Zoom,62.f,108.f):FMath::Lerp(80.f,R.Id==0?141.f:102.f,Submerge);
    Mirror->FOVAngle=Camera->FieldOfView;
    Through->FOVAngle=Camera->FieldOfView;
    const bool bCrossing=R.CanDive() && Travel>0;
    FVector2D Gradient=FVector2D::ZeroVector;
    const float SignedDepth=R.Level(Eye,&Gradient)-float(Eye.Z);
    for(auto* M:{WaterMat.Get(),BankMat.Get(),SkyMat.Get()}){
        M->SetScalarParameterValue(TEXT("LensDx"),bCrossing ? Gradient.X : 0.f);
        M->SetScalarParameterValue(TEXT("LensDy"),bCrossing ? Gradient.Y : 0.f);
        M->SetScalarParameterValue(TEXT("LensDepth"),bCrossing?SignedDepth:-1.f);
        M->SetScalarParameterValue(TEXT("LensHeight"),Eye.Z*100.);
        M->SetScalarParameterValue(TEXT("NearM"),R.NearCm*.01f);
    }
    Camera->SetWorldLocationAndRotation(Eye*100,Rot);
    OnAcoustics.Update(R.Id,R.Time,R.Paused,Camera->GetComponentLocation(),SignedDepth,
        R.Grid,R.FlowUV,R.FoamUV,R.Current,R.Touches,R.IceMM);
    Through->SetWorldLocationAndRotation(Eye*100,Rot);
    if(bCrossing && SignedDepth>-.20f){
        // Upward capture is independent of the forward colour/depth pair.
        Air->SetWorldLocationAndRotation(FVector(Eye.X,Eye.Y,Eye.Z+.007)*100,FRotator(90,0,0));
        Air->CaptureSceneDeferred();
    }
    Rot.Pitch*=-1;
    if(bCrossing) Eye.Z+=(SignedDepth>=0.f?1.f:-1.f)*FMath::Max(.004f,2.f*FMath::Abs(SignedDepth));
    else Eye.Z*=-1;
    Mirror->SetWorldLocationAndRotation(Eye*100,Rot);
    int W=0,H=0;Player->GetViewportSize(W,H);
    for(auto* C:{Mirror.Get(),Through.Get()}){
        if(C==Through&&R.Id==4)continue;
        int Desired=H>0&&W>0?FMath::Clamp(FMath::RoundToInt(1024.f*H/W),256,2048):576;
        if(C->TextureTarget->SizeY!=Desired)C->TextureTarget->ResizeTarget(1024,Desired);
        C->CaptureSceneDeferred();
    }
    Dock.Update(R.Id,R.Paused,R.Hidden,R.Scale,R.IceMM,R.Sound.Muted());
}
void AHydroLabStudy::Act(int Button){
    auto& R=*Run;
    if(Button>=0&&Button<HydroControls::Count)Select(Button);
    if(Button==HydroControls::Pause){R.Paused=!R.Paused;for(auto& J:Jets)if(IsValid(J))J->SetPaused(R.Paused);}
    if(Button==HydroControls::Reset)Select(R.Id);
    if(Button==HydroControls::Smaller||Button==HydroControls::Larger)R.Scale=FMath::Clamp(R.Scale+(Button==HydroControls::Smaller?-.25f:.25f),.25f,2.f);
    if(Button==HydroControls::Alternate){R.Lens.Target=0;R.Alternate=!R.Alternate;R.Yaw=R.Pitch=0;R.Zoom=1;}
    if(Button==HydroControls::Thickness&&R.Id==5){R.IceMM=R.IceMM==16?22:(R.IceMM==22?28:16);R.Time=0;R.Touches.Reset();}
    if(Button==HydroControls::Hide)R.Hidden=!R.Hidden;
    if(Button==HydroControls::Mute)R.Sound.Toggle();
    if(Button==HydroControls::Dive && R.CanDive()) R.Lens.Target=R.Lens.Target>.5f?0.f:1.f;
    if(Button==HydroControls::Waterline && R.CanDive()) R.Lens.Target=R.Lens.Target==.5f?0.f:.5f;
}
void AHydroLabStudy::Controls(){
    auto& R=*Run;
    static const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine,EKeys::Zero,EKeys::Hyphen,EKeys::Equals,EKeys::SpaceBar,EKeys::R,EKeys::LeftBracket,EKeys::RightBracket,EKeys::H,EKeys::M,EKeys::D,EKeys::X,EKeys::V,EKeys::I};
    static_assert(UE_ARRAY_COUNT(Keys)==HydroControls::ActionCount);
    for(int I=0;I<HydroControls::ActionCount;I++)if(Player->WasInputKeyJustPressed(Keys[I]))Act(I);
    if(Player->WasInputKeyJustPressed(EKeys::Left))Select((R.Id+HydroControls::Count-1)%HydroControls::Count);
    if(Player->WasInputKeyJustPressed(EKeys::Right))Select((R.Id+1)%HydroControls::Count);
    if(Player->WasInputKeyJustPressed(EKeys::MouseScrollUp))R.Zoom=FMath::Max(.43f,R.Zoom*.9f);
    if(Player->WasInputKeyJustPressed(EKeys::MouseScrollDown))R.Zoom=FMath::Min(1.4f,R.Zoom/.9f);
    // Consume both edges, including short drags completed between two game ticks.
    auto Move=[&](FVector2D Cursor){
        if((Cursor-R.Start).SizeSquared()>16)R.Travel=true;
        if(R.Travel){
            const float Limit=R.Id==1?21.f:(R.Id==2?25.f:(R.Id==0?35.f:72.f));
            R.Yaw=FMath::Clamp(float(R.Yaw-(Cursor.X-R.Last.X)*.15),-Limit,Limit);
            R.Pitch=FMath::Clamp(float(R.Pitch-(Cursor.Y-R.Last.Y)*.12),-48.f,28.f);
        }
        R.Last=Cursor;
    };
    for(const auto& Event:R.PointerEvents){
        const auto Cursor=Event.Position;
        if(Event.Down){
            int W,H;Player->GetViewportSize(W,H);
            const int Hit=Dock.Hit(Cursor.X,Cursor.Y,W,H);
            R.Dragging=Hit<0;
            if(R.Dragging){R.Travel=false;R.Last=R.Start=Cursor;}
            else if(Hit<HydroControls::ButtonCount)Act(Hit);
        }else if(R.Dragging){
            R.Dragging=false;
            Move(Cursor);
            FVector A,B;
            if(R.Travel){
                UE_LOG(LogTemp,Verbose,TEXT("DreamHydroLab orbit %.2f %.2f"),R.Yaw,R.Pitch);
            }else if(Player->DeprojectScreenPositionToWorld(Cursor.X,Cursor.Y,A,B)&&B.Z<-.01){
                auto Point=(A-B*(A.Z/B.Z))*.01;
                if(R.Touches.Num()>7)R.Touches.RemoveAt(0);
                R.Touches.Emplace(Point.X,Point.Y,R.Time);
            }
        }
    }
    R.PointerEvents.Reset();
    float X,Y;
    if(R.Dragging&&Player->GetMousePosition(X,Y))Move(FVector2D(X,Y));
}
void AHydroLabStudy::Tick(float Dt){
    Super::Tick(Dt);
    if(!Run||!IsValid(Player))return;
    auto& R=*Run;
    int AudioFrame=-1;
    if(R.Film){
        int F=R.Frame++-80;
        Dt=1.f/30.f;
        if(F>=0 && R.Transit){
            constexpr int Sites[]={0,3,4,8};
            const int Shot=F/186, I=F%186;
            if(Shot==UE_ARRAY_COUNT(Sites)){R.Film->Finish();R.Sound.Finish(R.Transit);FPlatformMisc::RequestExit(false);return;}
            if(I==0)Select(Sites[Shot]);
            if(I==21)Act(HydroControls::Waterline);
            if(I==62 || I==123)Act(HydroControls::Dive);
            AudioFrame=I-6;
            if(I>=6)FScreenshotRequest::RequestScreenshot(false);
        }else if(F>=0){
            const int Shot=F/126, I=F%126;
            if(Shot==HydroControls::Count){ R.Film->Finish();R.Sound.Finish(R.Transit);FPlatformMisc::RequestExit(false);return; }
            if(I==0)Select(Shot);
            float U=FMath::Clamp((I-6.f)/119.f,0.f,1.f);
            R.Zoom=1.025f-.11f*U;
            R.Yaw=(U-.5f)*(Shot==3?12.f:5.f);
            if(Shot==3&&I==58)Act(HydroControls::Alternate);
            if(Shot==0&&I==55)Act(HydroControls::Dive);
            if((Shot==6||Shot==9||Shot==11)&&I==66)Act(HydroControls::Alternate);
            if((Shot==7||Shot==8||Shot==10)&&I==84)Act(HydroControls::Alternate);
            if(Shot==2&&I==72)Act(HydroControls::Alternate);
            if(Shot==0&&I==33)R.Touches.Emplace(-3.5f,-.45f,R.Time);
            AudioFrame=I-6;
            if(I>=6)FScreenshotRequest::RequestScreenshot(false);
        }
    }else if(R.SoundCheck){
        // Exercise the live UE mixer without a fixed time step. The last six
        // seconds check pause, resume, mute and unmute on the moving boat.
        if(R.SoundStep==INDEX_NONE){
            R.Sound.StartCapture();
            R.SoundStart=FPlatformTime::Seconds();
        }
        const double Elapsed=FPlatformTime::Seconds()-R.SoundStart;
        const int Step=Elapsed<36 ? int(Elapsed/3.) : 12+int(Elapsed-36.);
        if(Step!=R.SoundStep){
            R.SoundStep=Step;
            UE_LOG(LogTemp,Display,TEXT("HydroProbe step=%d time=%.4f"),Step,Elapsed);
            if(Step<12)Select(Step);
            if(Step==12)Select(8);
            if(Step==13||Step==14)Act(HydroControls::Pause);
            if(Step==15||Step==16)Act(HydroControls::Mute);
            if(Step>=18){R.Sound.Finish(false);FPlatformMisc::RequestExit(false);return;}
        }
        if(Step==0 && Elapsed>=.75 && R.Touches.IsEmpty()) R.Touches.Emplace(-3,1.65f,R.Time);
        if(Step==3 && Elapsed>=9.55 && R.Lens.Target==0)Act(HydroControls::Dive);
    }else if(R.QA){
        int F=R.Frame++;
        if(F==12&&!R.Hidden){
            int W,H;Player->GetViewportSize(W,H);
            if(W==1280&&H==720){
                constexpr int X[]={422,535,648,761,874,989,422,535,648,761,874,989,1012,808,630,733,875,936};
                static_assert(UE_ARRAY_COUNT(X)==HydroControls::ButtonCount);
                for(int I=0;I<HydroControls::ButtonCount;I++){
                    const int Hit=Dock.Hit(X[I],I<6?576:(I<12?619:675),W,H);
                    if(Hit!=I){UE_LOG(LogTemp,Error,TEXT("DreamHydroLab hit mismatch %d vs %d"),Hit,I);}
                }
            }
        }
        if(F==15)Act(HydroControls::Larger);
        if(F==16)Act(HydroControls::Smaller);
        if(F==17||F==22)Act(HydroControls::Pause);
        if(F==18){ensure(R.Paused&&R.Scale==1);}
        if(F==24||F==40)Act(HydroControls::Hide);
        if(F==41)Act(HydroControls::Reset);
        if(F==43)Act(HydroControls::Dive);
        if(F==97)Act(HydroControls::Waterline);
        if(F==66||F==92||F==125){
            FString Shot=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Experiments/DreamHydroLab/Lake%d.png"),F));
            UE_LOG(LogTemp,Display,TEXT("HydroLens frame=%d path=%.4f"),F,R.Lens.Progress);
            FScreenshotRequest::RequestScreenshot(Shot,false,false);
        }
        if(F==23)R.Touches.Emplace(-3,0,R.Time);
        if(F>=138){
            int Step=(F-138)/42,Local=(F-138)%42;
            if(Step>=HydroControls::Count){
                if(Step>=HydroControls::Count+3){UE_LOG(LogTemp,Display,TEXT("DreamHydroLab QA finished")); FPlatformMisc::RequestExit(false);return;}
                if(Local==0){
                    if(Step==HydroControls::Count)Act(5);else Act(HydroControls::Thickness);
                    R.Time=1.74f;
                }
                if(Local==18){
                    const FString Shot=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/FString::Printf(
                        TEXT("Experiments/DreamHydroLab/Ice%d.png"),int(R.IceMM)));
                    FScreenshotRequest::RequestScreenshot(Shot,false,false);
                }
            }else{
            if(Local==0){Act(Step);R.Time=Step==5?1.04f:(Step==10?1.55f:1.f);}
            if(Local==27)Act(HydroControls::Alternate);
            if(Local==19||Local==37){
                const FString Name=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/FString::Printf(TEXT("Experiments/DreamHydroLab/Study%d_%d.png"),Step+1,Local));
                FScreenshotRequest::RequestScreenshot(Name,Local==19,false);
            }
            }
        }
        Dt=1.f/30;
    }else if(R.ProfileAll){
        // A single CSV capture covers the entire gallery. The first 120 frames
        // per scene absorb setup, streaming and delayed GPU counters.
        constexpr int FramesPerScene=420;
        const int Index=R.Frame/FramesPerScene;
        if(Index<HydroControls::Count && R.Frame%FramesPerScene==0 && Index!=R.Id)
            Select(Index);
        CSV_CUSTOM_STAT(HydroLab,Study,Index<HydroControls::Count ? Index+1 : 0,ECsvCustomStatOp::Set);
        ++R.Frame;
    }else Controls();
    if(R.CanDive() && !R.QA && !R.Film && !R.ProfileAll){
        const int Manual=int(Player->IsInputKeyDown(EKeys::PageDown))-int(Player->IsInputKeyDown(EKeys::PageUp));
        if(Manual) R.Lens.Adjust(float(Manual),Dt);
    }
    R.Lens.Advance(FMath::Min(Dt,.08f));
    if(!R.Paused)R.Time+=FMath::Min(Dt,.08f);
    Refresh();
    if(Run && R.Film && R.Frame>80)R.Sound.RenderFrame(AudioFrame,R.Transit?180:120);
}
