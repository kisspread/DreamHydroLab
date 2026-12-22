#include "HydroCoast.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHydroCoastSwash, "DreamHydro.Coast.Swash",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHydroCoastSwash::RunTest(const FString&)
{
    using namespace DreamHydro::Coast;
    // Independent samples from src/swash/beach.js and src/swash/waves.js at 3218d93.
    TestNearlyEqual(TEXT("Offshore profile"),Profile(-2.f),-.18337914f,1.e-5f);
    TestNearlyEqual(TEXT("Berm"),Profile(2.f),.12629938f,1.e-5f);
    TestNearlyEqual(TEXT("Incoming"),Bore(.5f),.92200940f,1.e-5f);
    TestNearlyEqual(TEXT("Return trough"),Bore(4.f),-.69458311f,1.e-5f);
    TestTrue(TEXT("Rush"),Swash(0,0,.18f).Velocity.Y>1.);
    TestTrue(TEXT("Drain"),Swash(0,0,3.f).Velocity.Y<0.);
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHydroCoastFold, "DreamHydro.Coast.Fold",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHydroCoastFold::RunTest(const FString&)
{
    using namespace DreamHydro::Coast;
    const FSection Open{0,1,0,1}, Contact{0,1,1,1}, Flat{0,1,0,0};
    TestNearlyEqual(TEXT("Lip launch"),Open.Point(10.f/23.f).Y,.532,1.e-5);
    TestTrue(TEXT("Gravity brings lip down"),Contact.Point(10.f/23.f).Y<.03);
    double Back=0;
    for(int32 I=1;I<=184;++I){
        const float S=I/184.f,P=(I-1)/184.f;
        Back+=FMath::Max(0.,Open.Point(P).X-Open.Point(S).X);
        TestTrue(TEXT("Swell monotone"),Flat.Point(S).X>Flat.Point(P).X);
    }
    TestTrue(TEXT("Overturning interface"),Back>.9);
    return true;
}
#endif
