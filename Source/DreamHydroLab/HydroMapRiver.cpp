#include "HydroMapCurrent.h"

#if HYDROLAB_WITH_MAP
#include "HydroMapAudio.h"
#include "Async/Async.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/Float16Color.h"
#include "Misc/App.h"
#include "RHI.h"
#include "Tickable.h"
#include "UObject/StrongObjectPtr.h"
#if WITH_EDITOR
#include "Editor.h"
#endif

namespace HydroMap
{
using DreamMapRiver::FSurvey;
using DreamMapRiver::ISurface;

namespace
{
struct FUpload
{
    TArray<uint8> Coverage;
    FUpdateTextureRegion2D Region;
    FUpload(int32 Columns, int32 Rows) : Region(0,0,0,0,Columns,Rows) {}
};

template<typename T>
UTexture2D* Texture(int32 Width, int32 Height, EPixelFormat Format, const TArray<T>& Samples)
{
    TConstArrayView64<uint8> Bytes(reinterpret_cast<const uint8*>(Samples.GetData()),int64(Samples.Num())*sizeof(T));
    auto* Tex=UTexture2D::CreateTransient(Width,Height,Format,NAME_None,Bytes);
    if (!Tex) return nullptr;
    Tex->NeverStream = true;
    Tex->SRGB = false;
    Tex->Filter = TF_Bilinear;
    Tex->AddressX = TA_Clamp;
    Tex->AddressY = TA_Clamp;
    Tex->UpdateResource();
    return Tex;
}

class FSurface final : public ISurface, public FTickableGameObject
{
    TWeakObjectPtr<AActor> Owner;
    TStrongObjectPtr<UMaterialInstanceDynamic> Water;
    TStrongObjectPtr<UTexture2D> Hydraulics;
    TStrongObjectPtr<UTexture2D> Froth;
    TSharedRef<FCurrent, ESPMode::ThreadSafe> Current = MakeShared<FCurrent, ESPMode::ThreadSafe>();
    TSharedPtr<DreamMapRiver::IAcoustics> Sound;
    TFuture<TSharedPtr<FUpload, ESPMode::ThreadSafe>> Pending;
    float Elapsed = 0.f;

public:
    bool Start(AActor& Terrain, const FSurvey& Survey, FString& Problem)
    {
        auto* Master = LoadObject<UMaterialInterface>(nullptr,
            TEXT("/DreamHydroLab/Water/M_HydroMapRiver.M_HydroMapRiver"), nullptr, LOAD_NoWarn | LOAD_Quiet);
        if (!Master || !FApp::CanEverRender())
        {
            Problem = TEXT("缺少 HydroLab 地图水面或渲染设备");
            return false;
        }
        if (!Current->Bake(Survey,Problem,true)) return false;
        Owner = &Terrain;
        const auto& Field=Current->Field;
        TArray<FFloat16Color> Flow;
        Flow.Reserve(Field.Depth.Num());
        for (int32 I=0; I<Field.Depth.Num(); ++I)
            Flow.Emplace(FLinearColor(FMath::Clamp(Field.Along[I],0.f,16.f),
                FMath::Clamp(Field.Across[I],-16.f,16.f),Current->Contact[I],Current->Head[I]));
        Hydraulics.Reset(Texture(Field.Columns,Field.Rows,PF_FloatRGBA,Flow));
        TArray<uint8> Pixels;
        Current->ReadFroth(Pixels);
        Froth.Reset(Texture(Field.Columns,Field.Rows,PF_G8,Pixels));
        Water.Reset(UMaterialInstanceDynamic::Create(Master,GetTransientPackage()));
        if (!Hydraulics.IsValid() || !Froth.IsValid() || !Water.IsValid())
        {
            Problem = TEXT("HydroLab 水流图创建失败");
            return false;
        }
        Water->SetFlags(RF_Transient);
        Water->SetTextureParameterValue(TEXT("HydroFlow"), Hydraulics.Get());
        Water->SetTextureParameterValue(TEXT("HydroFroth"), Froth.Get());
        Water->SetVectorParameterValue(TEXT("HydroGrid"),
            FLinearColor((Field.Rows-1.f) / (Field.Rows*Current->Length),1.f/Current->Width,.5f/Field.Rows,0.f));
        Sound = AttachSound(Terrain,Survey,&Current.Get(),Problem);
        return true;
    }

    virtual UMaterialInterface* Material() const override { return Water.Get(); }

    virtual DreamMapRiver::FVertex Vertex(float S, float T, float Depth, float Motion) const override
    {
        const auto& Field=Current->Field;
        const float Row=FMath::Clamp(S*.01f/Current->Length,0.f,1.f)*(Field.Rows-1);
        const float Col=FMath::Clamp((T*.01f/Current->Width+.5f)*Field.Columns-.5f,0.f,float(Field.Columns-1));
        const int32 I=FMath::Min(int32(Row),Field.Rows-2), J=FMath::Min(int32(Col),Field.Columns-2);
        const int32 A=I*Field.Columns+J, B=A+Field.Columns;
        auto Sample=[&](const TArray<float>& V){
            return FMath::Lerp(FMath::Lerp(V[A],V[A+1],Col-J),FMath::Lerp(V[B],V[B+1],Col-J),Row-I);
        };
        DreamMapRiver::FVertex V;
        V.UV[0]=FVector2f(S*.01f,T*.01f);
        V.UV[1]=FVector2f(Sample(Field.Along),Sample(Field.Across))*Motion;
        V.UV[2]=FVector2f(Motion,FMath::Lerp(Field.Travel[I],Field.Travel[I+1],Row-I));
        V.UV[3]=FVector2f(Depth*.01f,Sample(Current->Contact));
        return V;
    }

    virtual UWorld* GetTickableGameObjectWorld() const override
    {
        const auto* Actor=Owner.Get();
        return Actor ? Actor->GetWorld() : nullptr;
    }
    virtual bool IsTickableInEditor() const override { return true; }
    virtual TStatId GetStatId() const override
    {
        RETURN_QUICK_DECLARE_CYCLE_STAT(FHydroMapSurface, STATGROUP_Tickables);
    }
    virtual bool IsTickable() const override
    {
        const auto* Actor=Owner.Get();
        const auto* World=GetTickableGameObjectWorld();
        if (!Actor || !World || IsEngineExitRequested() || World->bIsTearingDown ||
            Actor->IsActorBeingDestroyed() || !Froth.IsValid() || !Current->Moving())
            return false;
#if WITH_EDITOR
        if (World->WorldType == EWorldType::Editor)
            return !Actor->IsHiddenEd() && !(GEditor && GEditor->PlayWorld);
#endif
        return World->IsGameWorld() && !Actor->IsHidden();
    }

    virtual void Tick(float Dt) override
    {
        // At most one in-flight job per surface. The job touches no UObjects.
        // A re-draw drops this future and cannot publish over a newer survey.
        Elapsed=FMath::Min(.2f,Elapsed+FMath::Max(0.f,Dt));
        if (Pending.IsValid())
        {
            if (!Pending.IsReady()) return;
            auto Packet=Pending.Get();
            Pending = {};
            if (Packet && Froth.IsValid() && Froth->GetResource())
                Froth->UpdateTextureRegions(0,1,&Packet->Region,Current->Field.Columns,1,
                    Packet->Coverage.GetData(),[Packet](uint8*,const FUpdateTextureRegion2D*) {});
        }
        if (Elapsed < 1.f/12.f) return;
        const float Step=Elapsed;
        Elapsed=0.f;
        Pending=Async(EAsyncExecution::ThreadPool,[Sim=Current,Step]()->TSharedPtr<FUpload,ESPMode::ThreadSafe>{
            if (!Sim->Advance(Step)) return nullptr;
            auto Packet=MakeShared<FUpload,ESPMode::ThreadSafe>(Sim->Field.Columns,Sim->Field.Rows);
            Sim->ReadFroth(Packet->Coverage);
            return Packet;
        });
    }
};

class FProvider final : public DreamMapRiver::IProvider
{
public:
    virtual FName Id() const override { return DreamMapRiver::HydroLab; }
    virtual FIntPoint Resolution(float Length, float Width) const override
    {
        return {FMath::Clamp(FMath::CeilToInt(Length/20.f)+1,3,2048),
                FMath::Clamp(FMath::CeilToInt(Width/13.f)|1,17,129)};
    }
    virtual TSharedPtr<ISurface> Create(AActor& Terrain,const FSurvey& Data,FString& Problem) const override
    {
        auto Reach=MakeShared<FSurface>();
        if (Reach->Start(Terrain,Data,Problem)) return Reach;
        return nullptr;
    }
};

class FAcousticProvider final : public DreamMapRiver::IAcousticProvider
{
public:
    virtual TSharedPtr<DreamMapRiver::IAcoustics> Create(AActor& Terrain,const FSurvey& Data,FString& Problem) const override
    {
        return AttachSound(Terrain,Data,nullptr,Problem);
    }
};

FProvider Provider;
FAcousticProvider AcousticProvider;
}

void Register()
{
    IModularFeatures::Get().RegisterModularFeature(FProvider::Feature(),&Provider);
    IModularFeatures::Get().RegisterModularFeature(FAcousticProvider::Feature(),&AcousticProvider);
}
void Unregister()
{
    IModularFeatures::Get().UnregisterModularFeature(FAcousticProvider::Feature(),&AcousticProvider);
    IModularFeatures::Get().UnregisterModularFeature(FProvider::Feature(),&Provider);
}
}
#endif
