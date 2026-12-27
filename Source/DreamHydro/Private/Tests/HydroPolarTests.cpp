#include "HydroPolar.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHydroPolarSeasonTest,"DreamHydro.Polar.Season",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHydroPolarSeasonTest::RunTest(const FString&)
{
    TestEqual(TEXT("Freeze at 18s"),FHydroPolar::Freeze(18),1.f);
    TestEqual(TEXT("Thawed plates"),FHydroPolar::Melt(35),1.f);
    TestEqual(TEXT("Season wraps"),FHydroPolar::Freeze(58),FHydroPolar::Freeze(10));
    TestEqual(TEXT("Open water"),FHydroPolar::Attenuation(-1,1),1.f);
    TestTrue(TEXT("Sheet suppresses swell"),FHydroPolar::Attenuation(30,1)<FHydroPolar::Attenuation(30,0));
    TestNearlyEqual(TEXT("Deep pack"),FHydroPolar::Attenuation(1000,1),.1008f,1.e-5f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHydroPolarBurstTest,"DreamHydro.Polar.Burst",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FHydroPolarBurstTest::RunTest(const FString&)
{
    float Foam=1;
    TestEqual(TEXT("Before contact"),FHydroPolar::Burst(1,-1,4,1,Foam),0.f);
    TestEqual(TEXT("Clean water"),Foam,0.f);
    const float First=FHydroPolar::Burst(2.624f,1,4,1,Foam);
    TestTrue(TEXT("Travelling white crest"),First>.5f && Foam>.65f && Foam<=1.f);
    const float Second=FHydroPolar::Burst(5.248f,2,4,1,Foam);
    TestTrue(TEXT("Spreading loss"),Second>0.f && Second<First);
    TestEqual(TEXT("Reverse seek"),FHydroPolar::Burst(2.624f,1,4,1,Foam),First);
    return true;
}
#endif
