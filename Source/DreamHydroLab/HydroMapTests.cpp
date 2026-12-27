#include "HydroMapCurrent.h"

#if HYDROLAB_WITH_MAP && WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "HydroMapAudio.h"
#include "Editor.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RHIGPUReadback.h"
#include "TextureResource.h"
#include "UObject/Package.h"

namespace HydroMap
{
namespace
{
// Synchronous inspection belongs to automation only. The map's normal
// update never reads a texture back or waits on the GPU.
TArray<uint8> ReadCoverage(UTexture2D* Texture)
{
    TArray<uint8> Result;
    const int32 W=Texture->GetSizeX(),H=Texture->GetSizeY();
    ENQUEUE_RENDER_COMMAND(ReadHydroCoverage)(
        [Resource=Texture->GetResource(),W,H,&Result](FRHICommandListImmediate& Cmd)
        {
            auto* RHI=Resource ? Resource->GetTexture2DRHI() : nullptr;
            if (!RHI || RHI->GetFormat()!=PF_G8) return;
            FRHIGPUTextureReadback Download(TEXT("HydroMap.Coverage"));
            FRDGBuilder Graph(Cmd);
            auto* Input=RegisterExternalTexture(Graph,RHI,TEXT("HydroMap.Coverage"));
            AddEnqueueCopyPass(Graph,&Download,Input,FResolveRect(0,0,W,H),0);
            Graph.SetTextureAccessFinal(Input,ERHIAccess::SRVMask);
            Graph.Execute();
            Cmd.SubmitAndBlockUntilGPUIdle();
            int32 Pitch=0,Height=0;
            if (const uint8* Bytes=static_cast<const uint8*>(Download.Lock(Pitch,&Height)))
            {
                if (Pitch>=W && Height>=H)
                {
                    Result.SetNumUninitialized(W*H);
                    for (int32 Row=0; Row<H; ++Row)
                        FMemory::Memcpy(Result.GetData()+Row*W,Bytes+Row*Pitch,W);
                }
                Download.Unlock();
            }
        });
    FlushRenderingCommands();
    return Result;
}

DreamMapRiver::FSurvey TestSurvey()
{
    DreamMapRiver::FSurvey S;
    S.Length=1600.f;
    S.Width=490.f;
    S.Rows=161;
    S.Columns=49;
    S.Speed=135.f;
    S.Stations.SetNum(S.Rows);
    for (int32 I=0; I<S.Rows; ++I)
    {
        S.Stations[I].Centre=FVector(10.*I,0.,0.);
        const int32 Right=I<115 ? 45 : 35;
        for (int32 J=0; J<S.Columns; ++J)
            S.Depth.Add(J<3 || J>Right ? 0.f : 75.f);
    }
    auto& Stone=S.Stones.AddDefaulted_GetRef();
    Stone.S=800.f;
    Stone.T=0.f;
    Stone.Radius=65.f;
    Stone.Height=30.f;
    return S;
}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMapHydraulics,"DreamHydro.Workshop.Hydraulics",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FMapHydraulics::RunTest(const FString&)
{
    auto S=TestSurvey();
    FCurrent C;
    FString Why;
    if (!C.Bake(S,Why,true)) { AddError(Why); return false; }
    const int32 Mid=80*S.Columns+24;
    if (!TestTrue(TEXT("Current passes both sides of the rock"), C.Field.bOpen && C.Moving() &&
        C.Field.Depth[Mid]==0.f && C.Field.Along[Mid]==0.f && C.Field.Along[Mid-10]>0.f &&
        C.Field.Along[Mid+10]>0.f)) return false;
    TestTrue(TEXT("Pressure mound on the upstream face"), C.Head[72*S.Columns+24]>.025f);
    double Peak=0., Lateral=0., Error=0.;
    for (int32 I=0; I<S.Rows; ++I)
    {
        double Q=0.;
        for (int32 J=0; J<S.Columns; ++J)
        {
            const int32 K=I*S.Columns+J;
            Q+=C.Field.Along[K]*C.Field.Depth[K]*C.Width/S.Columns;
            if (I>87 && I<115) Peak=FMath::Max(Peak,double(C.Field.Foam[K]));
            if (I>65 && I<90) Lateral=FMath::Max(Lateral,FMath::Abs(double(C.Field.Across[K])));
        }
        Error=FMath::Max(Error,FMath::Abs(Q-C.Discharge));
    }
    TestTrue(TEXT("Discharge preserved across narrowing"), Error<.0001);
    TestTrue(TEXT("A narrower reach accelerates"), C.Field.Along[138*S.Columns+23]>C.Field.Along[2*S.Columns+23]);
    TestTrue(TEXT("Wake ribbons and lateral deflection"), Peak>.25 && Lateral>.05);
    TArray<uint8> Before,After;
    C.ReadFroth(Before);
    TestTrue(TEXT("Advance historical whitewater"),C.Advance(.2f));
    C.ReadFroth(After);
    TestTrue(TEXT("Coverage reaches the lee and stays off solid rock"),Before!=After && After[Mid]==0 &&
        After[98*S.Columns+24]>0);
    TArray<FEmitter> Sources;
    SurveySound(S,C,Sources);
    FHydroAcousticFrame Frame;
    const float Near=Observe(Sources,FVector(8.,0.,1.),1.f,.05f,Frame);
    const float Away=Observe(Sources,FVector(8.,0.,17.),1.f,.05f,Frame);
    const float Far=Observe(Sources,FVector(8.,0.,40.),1.f,.05f,Frame);
    TestTrue(TEXT("Mechanical sound fades with distance and clears beyond the reach"), Near>Away && Away>Far &&
        Far==0.f && !Frame.IsActive());
    AddInfo(FString::Printf(TEXT("HydroMap Q %.3f m3/s, max flux error %.7f, wake %.3f, lateral %.3f, taps %d"),
        C.Discharge,Error,Peak,Lateral,Sources.Num()));

    const float PlainInjection=C.Injection[50*S.Columns+24];
    const float Base=C.Discharge;
    for (int32 I=0; I<S.Rows; ++I)
        S.Stations[I].Inflow=1.8f*FMath::SmoothStep(40.f,60.f,float(I))+
            .9f*FMath::SmoothStep(103.f,123.f,float(I));
    if (!C.Bake(S,Why,true)) { AddError(Why); return false; }
    double MaxError=0.;
    bool Increasing=true;
    for (int32 I=0; I<S.Rows; ++I)
    {
        double Q=0.;
        for (int32 J=0; J<S.Columns; ++J)
        {
            const int32 K=I*S.Columns+J;
            Q+=C.Field.Along[K]*C.Field.Depth[K]*C.Width/S.Columns;
        }
        MaxError=FMath::Max(MaxError,FMath::Abs(Q-(Base+S.Stations[I].Inflow)));
        if (I>0) Increasing&=C.Field.Travel[I]>C.Field.Travel[I-1];
    }
    AddInfo(FString::Printf(TEXT("HydroMap tributaries %.3f -> %.3f m3/s; max section error %.7f"),
        Base,C.SectionDischarge.Last(),MaxError));
    TestTrue(TEXT("Each row carries cumulative tributaries exactly once, including around stones"),
        MaxError<.0001 && Increasing && FMath::IsNearlyEqual(C.SectionDischarge.Last(),Base+2.7f,.0001f));
    TestTrue(TEXT("Foam increases locally at the confluence"),C.Injection[50*S.Columns+24]>PlainInjection);
    S.Speed=0.f;
    if (!C.Bake(S,Why,true)) {AddError(Why);return false;}
    TestTrue(TEXT("A tributary can start a previously still reach"),C.Moving() &&
        C.Field.Along[20*S.Columns+24]==0.f && C.Field.Along[120*S.Columns+24]>0.f);
    S=TestSurvey();
    S.Stones[0].Height=-20.f;
    if (!C.Bake(S,Why,true)) { AddError(Why); return false; }
    TestTrue(TEXT("Submerged stone preserves water above its crown"),
        FMath::IsNearlyEqual(C.Field.Depth[Mid],.2f,.001f) && C.Field.Along[Mid]>0.f);
    S.Stones[0].Height=40.f;
    S.Stones[0].Contour={FVector2f(750,-30),FVector2f(850,-30),FVector2f(850,15),FVector2f(750,15)};
    if (!C.Bake(S,Why,true)) { AddError(Why); return false; }
    TestTrue(TEXT("An exact waterline takes precedence over the radius"),
        C.Field.Depth[Mid]==0.f && C.Field.Depth[Mid+4]>.70f);
    S.Stones[0].Contour.Reset();
    S.Stones[0].Radius=400.f;
    if (!C.Bake(S,Why,true)) { AddError(Why); return false; }
    SurveySound(S,C,Sources);
    TestTrue(TEXT("Blocked river has no moving foam, water head or sound"),
        !C.Field.bOpen && Sources.IsEmpty() && !C.Head.ContainsByPredicate([](float V){return V!=0.f;}));
    S.Stones.Reset();
    S.Speed=0.f;
    if (!C.Bake(S,Why,true)) { AddError(Why); return false; }
    TestTrue(TEXT("Zero speed remains open and still"), C.Field.bOpen && !C.Moving());
    S.Depth.Pop();
    TestFalse(TEXT("Incomplete survey rejected"),C.Bake(S,Why,true));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMapMaterial,"DreamHydro.Workshop.Material",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter|EAutomationTestFlags::NonNullRHI)
bool FMapMaterial::RunTest(const FString&)
{
    auto* World=GEditor && !GEditor->PlayWorld ? GEditor->GetEditorWorldContext().World() : nullptr;
    if (!TestNotNull(TEXT("Editor world"),World))return false;
    // A fresh untitled world and a loaded map do not necessarily give
    // AWorldSettings the same editor visibility. Use a visible map-style owner.
    FActorSpawnParameters Spawn;
    Spawn.ObjectFlags=RF_Transient;
    auto* Owner=World->SpawnActor<AActor>(AActor::StaticClass(),FTransform::Identity,Spawn);
    struct FFixture
    {
        TWeakObjectPtr<AActor> Actor;
        ~FFixture(){if(auto* Live=Actor.Get())Live->Destroy();}
    };
    const auto Fixture=MakeShared<FFixture>();
    Fixture->Actor=Owner;
    auto* Provider=DreamMapRiver::IProvider::Find(DreamMapRiver::HydroLab);
    if (!TestNotNull(TEXT("Visible owner"),Owner) || !TestNotNull(TEXT("HydroLab is registered"),Provider))
        return false;
    AddInfo(FString::Printf(TEXT("Foam owner in %s: hidden=%d, settings hidden=%d"),*World->GetName(),
        int(Owner->IsHiddenEd()),int(World->GetWorldSettings()->IsHiddenEd())));
    auto S=TestSurvey();
    FString Why;
    auto Surface=Provider->Create(*Owner,S,Why);
    if (!Surface){ AddError(Why); return false; }
    auto* Water=Cast<UMaterialInstanceDynamic>(Surface->Material());
    if (!TestNotNull(TEXT("Private map water material"),Water)) return false;
    auto* Flow=Cast<UTexture2D>(Water->K2_GetTextureParameterValue(TEXT("HydroFlow")));
    auto* Foam=Cast<UTexture2D>(Water->K2_GetTextureParameterValue(TEXT("HydroFroth")));
    TestTrue(TEXT("Chart columns and rows are bound in the same order"),Flow && Foam &&
        Flow->GetSizeX()==S.Columns && Flow->GetSizeY()==S.Rows &&
        Foam->GetSizeX()==S.Columns && Foam->GetSizeY()==S.Rows);
    const auto V=Surface->Vertex(800.f,100.f,65.f,1.f);
    const auto Pinned=Surface->Vertex(800.f,100.f,65.f,0.f);
    TestTrue(TEXT("Both sides of a confluence keep reference height"),
        V.UV[1].X>0.f && Pinned.UV[1].IsNearlyZero() && Pinned.UV[2].X==0.f &&
        FMath::IsNearlyEqual(Pinned.UV[3].X,.65f));
    S.Stones[0].S=500.f;
    auto Moved=Provider->Create(*Owner,S,Why);
    TestTrue(TEXT("Moving a main stone changes the opening without sharing state"),
        Moved && Moved->Material()!=Water && Surface->Vertex(800.f,0.f,75.f,1.f).UV[1].X<.01f &&
        Moved->Vertex(800.f,0.f,75.f,1.f).UV[1].X>.1f);
    auto* Acoustic=DreamMapRiver::IAcousticProvider::Get();
    TestTrue(TEXT("Editor is silent unless audition is explicit"),
        Acoustic && !Acoustic->Create(*Owner,S,Why).IsValid());
#if HYDROLAB_WITH_SFX
    if (FParse::Param(FCommandLine::Get(),TEXT("HydroMapSoundCheck")))
    {
        const bool bDirty=Owner->GetPackage()->IsDirty();
        const int32 Components=Owner->GetComponents().Num();
        if (!CheckAudition(*Owner,S,Why)) { AddError(Why);return false; }
        TestTrue(TEXT("Audition leaves no components or package changes on the terrain"),
            Owner->GetComponents().Num()==Components && Owner->GetPackage()->IsDirty()==bDirty);
    }
#endif
    if (!Foam) return false;
    const auto Initial=ReadCoverage(Foam);
    if (!TestTrue(TEXT("Foam atlas uploaded to the GPU"),
        Initial.Num()==S.Columns*S.Rows && Initial.ContainsByPredicate([](uint8 Value){return Value>0;})))
        return false;
    ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand(
        [this,Fixture,Surface,Foam,Initial,Start=FPlatformTime::Seconds(),Next=.35]() mutable
        {
            const double Age=FPlatformTime::Seconds()-Start;
            if (Age<Next) return false;
            Next=Age+.3;
            if (!Fixture->Actor.IsValid() || !Surface.IsValid() || !IsValid(Foam))
            {
                AddError(TEXT("Foam atlas was released early"));
                return true;
            }
            const auto Actual=ReadCoverage(Foam);
            int32 Changed=0;
            if (Actual.Num()==Initial.Num())
                for (int32 K=0; K<Actual.Num(); ++K) Changed+=Actual[K]!=Initial[K];
            if (Changed>10)
            {
                AddInfo(FString::Printf(TEXT("HydroMap foam: %d / %d GPU cells changed"),Changed,Actual.Num()));
                return true;
            }
            if (Age<4.) return false;
            AddError(TEXT("HydroMap dynamic coverage did not reach the GPU"));
            return true;
        }));
    return true;
}
}
#endif
