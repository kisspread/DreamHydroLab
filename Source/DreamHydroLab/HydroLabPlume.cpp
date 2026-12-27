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
        const auto Plugin = IPluginManager::Get().FindPlugin(TEXT("DreamHydroLab"));
        if (!Plugin) { Error=TEXT("Missing DreamHydroLab"); return false; }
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
    // The same deterministic flight that draws the droplet supplies its arrival
    // velocity and radius. Deposit only into wet cells. Radius is a visual size,
    // so the dose is an empirical opacity measure rather than liquid volume.
    auto& Returns=Job.Uploads.AddDefaulted_GetRef();
    Returns.Name=TEXT("Returns");
    Returns.Bytes.SetNumZeroed(Width*Across*sizeof(float));
    for(const FVector4f& Drop : Pool.SprayReturns)
    {
        const float X=(13.f-Drop.X)*CellsPerMetre-First;
        const float Y=(Drop.Y/FHydroLabCurrent::Width+.5f)*Across-.5f;
        if(!(X>=0 && Y>=0 && X<Width-1 && Y<Across-1))continue;
        const int32 I=int32(X),J=int32(Y);
        const float Dose=FMath::Clamp(1080.f*Drop.W*Drop.W*Drop.Z,0.f,.82f);
        for(int32 V=0;V<=1;++V) for(int32 U=0;U<=1;++U)
        {
            const int32 Index=I+U+(J+V)*Width;
            if(Pool.Field.Depth[(I+U+First)*Across+J+V]<.025f)continue;
            const float Weight=(U ? X-I : 1.f-(X-I))*(V ? Y-J : 1.f-(Y-J));
            float Value;
            uint8* Dest=Returns.Bytes.GetData()+Index*sizeof(float);
            FMemory::Memcpy(&Value,Dest,sizeof(float));
            Value+=Dose*Weight;
            FMemory::Memcpy(Dest,&Value,sizeof(float));
        }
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
    TestTrue(TEXT("Analytic spray contacts"),!Pool.SprayReturns.IsEmpty());
    Pool.SprayReturns.Reset();
    for (FVector4f& Jet : Pool.Impacts) Jet.Y=0.f;
    Plume.Reset();
    if (!Plume.Step(Pool,nullptr,Error) || !Plume.Inspect(Bytes,Error)) { AddError(Error); return false; }
    TestFalse(TEXT("Restart without inflow clears history"),Bytes.ContainsByPredicate([](uint8 V){ return V!=0; }));
    if (!Plume.InspectFoam(Bytes,Error)) { AddError(Error); return false; }
    TestFalse(TEXT("Restart clears surface"),Bytes.ContainsByPredicate([](uint8 V){ return V!=0; }));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHydroSprayTest, "DreamHydro.Lab.SprayGPU",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHydroSprayTest::RunTest(const FString&)
{
    FHydroLabCurrent Pool;
    Pool.Setup(2);
    // Uniform bed with a small prescribed current. No incoming jets. Deposit
    // one synthetic contact precisely at station 182 / lane 64 at t=0.
    const int Count=Pool.Field.Depth.Num();
    Pool.Field.Depth.Init(.65f,Count);
    Pool.Field.Along.Init(.47f,Count);
    Pool.Field.Across.Init(0.f,Count);
    const float X=13.f-182.f*(23.f/340.f);
    const FVector4f Drop(X,0.f,2.f,.012f);
    Pool.SprayReturns.Add(Drop);
    FHydroLabPlume Plume;
    FString Error;
    TArray<uint8> Air,Film;
    auto Sample=[](const TArray<uint8>& Data,int I){
        float Value;
        FMemory::Memcpy(&Value,Data.GetData()+I*sizeof(float),sizeof(float));
        return Value;
    };
    auto Tick=[&](float Time) {
        Pool.Clock=Time;
        if(!Plume.Step(Pool,nullptr,Error) || !Plume.InspectFoam(Film,Error))
        {
            AddError(Error);return false;
        }
        return TestEqual(TEXT("Surface extent"),Film.Num(),12384*4);
    };
    if(!Tick(0) || !Plume.Inspect(Air,Error)) { AddError(Error); return false; }
    if(!TestEqual(TEXT("Volume extent"),Air.Num(),198144*4))return false;
    constexpr int K=35+64*96;
    const float Dose=1080.f*Drop.W*Drop.W*Drop.Z;
    const float First=Sample(Film,K);
    // Contact dose falls off at 15/m, unlike the 8/m jet feed. The first
    // two reference depths are the centres of layers 0 and 4, not their boundaries.
    TestNearlyEqual(TEXT("Contact dose at 2.5 cm"),Sample(Air,K),.19247f,.0001f);
    TestNearlyEqual(TEXT("Contact dose at 22.5 cm"),Sample(Air,K+4*12384),.01059f,.0001f);
    for(int Layer=0;Layer<13;++Layer){
        const float DepthM=(Layer+.5f)*.05f;
        const float Expected=1.f-FMath::Exp(-Dose*FMath::Exp(-15.f*DepthM));
        TestNearlyEqual(TEXT("Contact depth profile"),Sample(Air,K+Layer*12384),Expected,.0001f);
    }
    TestTrue(TEXT("Upward bubble flux supplements spray contact"),First>1.f-FMath::Exp(-.39f*Dose));
    Pool.SprayReturns.Reset();
    TArray<uint8> Paused=Film;
    if(!Tick(0))return false;
    TestTrue(TEXT("Pause preserves foam"),Paused==Film);
    auto AdvanceTo=[&](int Start,int End) {
        for(int Step=Start;Step<End;++Step)
        {
            Pool.Clock=Step/30.f;
            if(!Plume.Step(Pool,nullptr,Error)){AddError(Error);return false;}
        }
        return Tick(End/30.f);
    };
    if(!AdvanceTo(1,12))return false;
    TestTrue(TEXT("Foam travels downstream"),Sample(Film,K+2)>.003f);
    float Peak=0;
    for(int N=0;N<12384;++N)Peak=FMath::Max(Peak,Sample(Film,N));
    if(!AdvanceTo(13,75))return false;
    float Faded=0;
    for(int N=0;N<12384;++N)Faded=FMath::Max(Faded,Sample(Film,N));
    TestTrue(TEXT("Foam dissipates after the drop"),Faded<.35f*Peak);

    // A dry cell cannot receive airborne spray or retain aeration.
    Pool.Field.Depth.Init(0.f,Count);
    Pool.SprayReturns.Add(Drop);
    Plume.Reset();
    if(!Tick(0) || !Plume.Inspect(Air,Error)){AddError(Error);return false;}
    TestFalse(TEXT("No dry spray foam"),Film.ContainsByPredicate([](uint8 V){return V!=0;}));
    TestFalse(TEXT("No dry spray bubbles"),Air.ContainsByPredicate([](uint8 V){return V!=0;}));
    return true;
}
#endif
