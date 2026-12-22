#include "HydroLabPlume.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/AutomationTest.h"

bool FHydroLabPlume::Step(const FHydroLabCurrent& Pool, UTextureRenderTarget2D* Target, FString& Error)
{
    constexpr int32 First = 147, Width = 96, Across = 129;
    constexpr float CellsPerMetre = (FHydroLabCurrent::Rows-1)/FHydroLabCurrent::Length;
    static_assert(Across == FHydroLabCurrent::Cols && First+Width <= FHydroLabCurrent::Rows);
    if (Pool.Impacts.Num()!=Across || !Pool.Field.bOpen)
    {
        Error = TEXT("Invalid plunge pool survey");
        return false;
    }
    if (LastTime.IsSet() && Pool.Clock==LastTime.GetValue()) return true;
    if (!Pipeline.GetPlan())
    {
        const auto Plugin = IPluginManager::Get().FindPlugin(TEXT("DreamHydro"));
        if (!Plugin) { Error=TEXT("Missing DreamHydro"); return false; }
        if (!Pipeline.LoadSharedFile(Plugin->GetBaseDir()/TEXT("DreamSource/Compute/Plunge.dcomp"),Error))
            return false;
    }
    const bool bReset = !LastTime.IsSet() || Pool.Clock < LastTime.GetValue();
    FDreamPipelineInvocation Job;
    Job.Trigger=TEXT("tick");
    if (Target) Job.ExternalTextures.Add(TEXT("Light"),Target);
    Job.Scalars.Add(TEXT("Time"),Pool.Clock);
    Job.Scalars.Add(TEXT("Delta"),bReset ? 1.f/30 : FMath::Min(.08f,Pool.Clock-LastTime.GetValue()));
    Job.Scalars.Add(TEXT("Restart"),bReset ? 1 : 0);
    if (bReset)
    {
        // The bed is stationary. Retain it on the device until the survey changes.
        auto& Bed=Job.Uploads.AddDefaulted_GetRef();
        Bed.Name=TEXT("Channel");
        Bed.Bytes.Reserve(Width*Across*sizeof(FVector4f));
        for (int32 J=0; J<Across; ++J)
        {
            for (int32 I=0; I<Width; ++I)
            {
                const int32 K=(First+I)*Across+J;
                const FVector4f Value(Pool.Field.Along[K], Pool.Field.Across[K], Pool.Field.Depth[K], 0.f);
                Bed.Bytes.Append(reinterpret_cast<const uint8*>(&Value),sizeof(Value));
            }
        }
    }
    auto& Jets=Job.Uploads.AddDefaulted_GetRef();
    Jets.Name=TEXT("Jets");
    Jets.Bytes.Reserve(Across*sizeof(FVector4f));
    for (FVector4f Value : Pool.Impacts)
    {
        Value.X=(13.f-Value.X)*CellsPerMetre-First;
        Jets.Bytes.Append(reinterpret_cast<const uint8*>(&Value),sizeof(Value));
    }
    if (!Pipeline.Execute(Job,Error)) return false;
    LastTime=Pool.Clock;
    return true;
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHydroPlumeTest, "DreamHydro.Lab.PlumeGPU",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHydroPlumeTest::RunTest(const FString&)
{
    FHydroLabCurrent Pool;
    Pool.Setup(2);
    FHydroLabPlume Plume;
    FString Error;
    TArray<uint8> Bytes;
    for (int32 Frame=1; Frame<=36; ++Frame)
    {
        Pool.Advance(Frame/30.f);
        if (!Plume.Step(Pool,nullptr,Error)) { AddError(Error); return false; }
    }
    if (!Plume.Inspect(Bytes,Error)) { AddError(Error); return false; }
    if (!TestEqual(TEXT("Volume size"),Bytes.Num(),198144*4)) return false;
    int32 Wet=0, Deep=0, Invalid=0, Outside=0;
    for (int32 I=0; I<198144; ++I)
    {
        float A;
        FMemory::Memcpy(&A,Bytes.GetData()+4*I,4);
        if (!(A>=0 && A<=1)) ++Invalid;
        if (A>.001f)
        {
            const int32 Layer=I/12384;
            const int32 Cell=(147+I%96)*129+(I/96)%129;
            if ((Layer+.5f)*.05f>Pool.Field.Depth[Cell]) ++Outside;
            if (Layer>=4) ++Deep;
            ++Wet;
        }
    }
    AddInfo(FString::Printf(TEXT("Active cells %d, deeper than 20 cm %d"),Wet,Deep));
    TestTrue(TEXT("Subsurface transport"),Deep>0);
    TestEqual(TEXT("Bounded air fraction"),Invalid,0);
    TestEqual(TEXT("No bubbles in solid bed"),Outside,0);
    TArray<uint8> Paused;
    if (!Plume.Step(Pool,nullptr,Error) || !Plume.Inspect(Paused,Error)) { AddError(Error); return false; }
    TestTrue(TEXT("Pause preserves history"),Bytes==Paused);
    for (FVector4f& Jet : Pool.Impacts) Jet.Y=0.f;
    Plume.Reset();
    if (!Plume.Step(Pool,nullptr,Error) || !Plume.Inspect(Bytes,Error)) { AddError(Error); return false; }
    TestFalse(TEXT("Restart without inflow clears history"),Bytes.ContainsByPredicate([](uint8 V){ return V!=0; }));
    return true;
}
#endif
