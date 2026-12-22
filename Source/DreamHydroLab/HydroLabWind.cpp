#include "HydroLabWind.h"

#include "Interfaces/IPluginManager.h"
#include "Misc/FileHelper.h"
#include "Misc/AutomationTest.h"
#include "HydroEnvironment.h"

namespace
{
    constexpr int32 FrameBytes = 128*128*4;
    constexpr int32 AtlasBytes = 256*FrameBytes;
}

bool FHydroLabWind::Open(bool bStream, FString& Error)
{
    const auto Plugin = IPluginManager::Get().FindPlugin(TEXT("DreamHydro"));
    if (!Plugin) { Error = TEXT("Missing DreamHydro"); return false; }
    const FString Path = FPaths::ProjectDir()/TEXT("DreamSource/Compute/Shared/Wind.bin");
    if (!FFileHelper::LoadFileToArray(Samples, *Path) || Samples.Num()!=AtlasBytes)
    {
        Error = FString::Printf(TEXT("Missing or invalid atlas %s (%d bytes)"), *Path, Samples.Num());
        return false;
    }
    bStreaming = bStream;
    LastTime.Reset();
    const FString Source = Plugin->GetBaseDir()/TEXT("DreamSource/Compute")/
        (bStream ? TEXT("HydroStream.dcomp") : TEXT("HydroWind.dcomp"));
    return Pipeline.LoadSharedFile(Source, Error);
}

bool FHydroLabWind::Update(float Seconds, UTextureRenderTarget2D* Target, FString& Error)
{
    if (LastTime.IsSet() && LastTime.GetValue()==Seconds) return true;
    FDreamPipelineInvocation Job;
    Job.Trigger = TEXT("tick");
    if (Target) Job.ExternalTextures.Add(TEXT("Atlas"), Target);
    if (!Samples.IsEmpty())
    {
        auto& Data = Job.Uploads.AddDefaulted_GetRef();
        Data.Name = TEXT("Packed");
        if (bStreaming) Data.Bytes.Reserve(6*FrameBytes);
        else Data.Bytes = MoveTemp(Samples);
    }
    auto Band = [&](const TCHAR* Name, int32 Base, int32 Frames, float Period)
    {
        const float Phase = FMath::Fmod(Seconds/Period, 1.f)*Frames;
        const int32 Frame = FMath::FloorToInt(Phase);
        Job.Scalars.Add(Name, bStreaming ? Phase-Frame : Phase);
        if (bStreaming)
        {
            for (int32 Offset=0; Offset<2; ++Offset)
            {
                const int32 Index = Base + (Frame+Offset)%Frames;
                Job.Uploads[0].Bytes.Append(Samples.GetData()+Index*FrameBytes, FrameBytes);
            }
        }
    };
    Band(TEXT("Slow"), 0, 96, 6.4f);
    Band(TEXT("ShortWave"), 96, 96, 5.6f);
    Band(TEXT("Fine"), 192, 64, 2.4f);
    if (!Pipeline.Execute(Job, Error)) return false;
    LastTime = Seconds;
    return true;
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHydroWindParity, "DreamHydro.Lab.WindGPU",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHydroWindParity::RunTest(const FString&)
{
    FHydroLabWind Resident, Stream;
    FString Error;
    if (!Resident.Open(false, Error) || !Stream.Open(true, Error)) { AddError(Error); return false; }
    TArray<uint8> A, B, Initial;
    for (float Time : {0.f, .75f, 2.399f, 5.599f, 6.399f, 6.4f, 0.f})
    {
        if (!Resident.Update(Time, nullptr, Error) || !Stream.Update(Time, nullptr, Error) ||
            !Resident.Readback(A, Error) || !Stream.Readback(B, Error))
        {
            AddError(Error);
            return false;
        }
        TestEqual(TEXT("128 x 384 RGBA16F"), A.Num(), 128*384*8);
        TestTrue(*FString::Printf(TEXT("All texels match at %.4f"),Time), A==B);
        if (Initial.IsEmpty()) Initial = A;
        else if (Time==0.f) TestTrue(TEXT("Rewind"), Initial==A);
        else TestTrue(TEXT("Animated"), Initial!=A);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHydroWeatherResponse, "DreamHydro.Lab.WeatherResponse",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHydroWeatherResponse::RunTest(const FString&)
{
    FHydroEnvironment Env;
    TestEqual(TEXT("Baseline"),Env.RippleScale(),1.f);
    Env.Wind = FVector2D(3.,4.);
    TestNearlyEqual(TEXT("5 m/s"),Env.RippleScale(),1.225f,1.e-5f);
    Env.Rain = 1.f;
    TestNearlyEqual(TEXT("Rain"),Env.RippleScale(),1.385f,1.e-5f);
    Env.Wind *= 20.;
    TestEqual(TEXT("Storm limit"),Env.RippleScale(),1.8f);
    return true;
}
#endif
