#include "HydroWake.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHydroWakeHistoryTest,"DreamHydro.Wake.History",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHydroWakeHistoryTest::RunTest(const FString&)
{
    FHydroWake Wake;
    auto Motion=[](float T) {
        return FHydroWakeSource{FVector2f(4*FMath::Min(T,0.f),0),FVector2f(T<0?4.f:0.f,0)};
    };
    FVector2D Flow,Foam;
    Wake.Rebuild(1,Motion);
    const float Z=Wake.Sample(-4,0,Flow,Foam);
    const double Trail=Foam.Y;
    TestTrue(TEXT("Stopped boat leaves an aerated trail"),Trail>.05 && Trail<=1 && Flow.X<0);
    Wake.Rebuild(9,Motion);
    TestEqual(TEXT("Waves expire"),Wake.Sample(-4,0,Flow,Foam),0.f);
    TestTrue(TEXT("Foam expires"),Foam.IsZero());
    Wake.Rebuild(1,Motion);
    TestEqual(TEXT("Wave rewind"),Wake.Sample(-4,0,Flow,Foam),Z);
    TestEqual(TEXT("Foam rewind"),Foam.Y,Trail);
    // One emitted packet sampled at the lateral crest. Values from
    // WateryJS src/skiff/wake.js ringShape(4, .16, .16), revision 3218d93.
    Wake.Rebuild(0,[](float T) {
        return FHydroWakeSource{FVector2f(-2.15f*.76f,0),FVector2f(T<-.1f && T>-.2f?4.f:0.f,0)};
    });
    TestNearlyEqual(TEXT("Reference crest"),Wake.Sample(0,.812f,Flow,Foam),.03315752f,1.e-5f);
    return true;
}
#endif
