#include "HydroAcoustics.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHydroAcousticBatchTest,"DreamHydro.Acoustics.Batch",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHydroAcousticBatchTest::RunTest(const FString&)
{
    // Keep the Core-only build independent of the optional host plugin.
    struct FParticle
    {
        FVector Position,Normal;
        FName Kind,Medium;
        float SpeedCmS,EnergyJ,WindowSeconds,EventsPerSecond,Fill;
    };
    TArray<FParticle> Events;
    FHydroAcousticFrame Frame;
    TestFalse(TEXT("Inactive frame"),Frame.Add(TEXT("Drop"),FVector::ZeroVector,1,1,0));
    Frame.WindowSeconds=.05f;
    TestFalse(TEXT("Invalid energy"),Frame.Add(TEXT("Drop"),FVector::ZeroVector,1,-1,0));
    for (int32 I=0; I<FHydroAcousticFrame::MaxSources; ++I)
        TestTrue(TEXT("In budget"),Frame.Add(TEXT("Drop"),FVector(1,-2,3),2.5f,10.f,1.4f,3));
    TestFalse(TEXT("Bounded"),Frame.Add(TEXT("Drop"),FVector::ZeroVector,1,1,0));
    Frame.ToParticleEvents(Events);
    if (!TestEqual(TEXT("Batch size"),Events.Num(),FHydroAcousticFrame::MaxSources)) return false;
    const auto& E=Events[0];
    TestEqual(TEXT("Position in cm"),E.Position,FVector(100,-200,300));
    TestEqual(TEXT("Velocity in cm/s"),E.SpeedCmS,250.f);
    TestNearlyEqual(TEXT("Event rate in Hz"),E.EventsPerSecond,60.f,.001f);
    TestEqual(TEXT("Power in watts"),E.EnergyJ/E.WindowSeconds,200.f);
    TestEqual(TEXT("Capped fill"),E.Fill,1.f);
    TestEqual(TEXT("Water medium"),E.Medium,FName(TEXT("Water")));
    FHydroAcousticFrame().ToParticleEvents(Events);
    TestTrue(TEXT("Silence clears reused output"),Events.IsEmpty());
    return true;
}
#endif
