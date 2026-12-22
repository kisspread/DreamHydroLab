#include "HydroLens.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHydroLensGrid,"DreamHydro.Optics.Transit",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FHydroLensGrid::RunTest(const FString&)
{
    const TArray<FVector> Grid={{0,0,0},{2,0,1},{8,0,3},{0,3,2},{2,3,6},{8,3,7}};
    double Z=0;
    FVector2D Tangent;
    TestTrue(TEXT("First triangle"), FHydroLens::SurfaceAt(Grid,3,{1.5,.75},Z,&Tangent));
    TestTrue(TEXT("Crest plane"),Tangent.Equals(FVector2D(.5,5./3.)));
    TestEqual(TEXT("First plane"),Z,2.);
    TestTrue(TEXT("Other triangle"), FHydroLens::SurfaceAt(Grid,3,{.5,2.25},Z,&Tangent));
    TestTrue(TEXT("Trough plane"),Tangent.Equals(FVector2D(2.,2./3.)));
    TestEqual(TEXT("Second plane"),Z,2.5);
    TestTrue(TEXT("Last knot"), FHydroLens::SurfaceAt(Grid,3,{8,3},Z));
    TestEqual(TEXT("Boundary"),Z,7.);
    TestFalse(TEXT("Outside"), FHydroLens::SurfaceAt(Grid,3,{8.01,2},Z));
    FHydroLens Lens;
    Lens.Target=1;
    float Previous=1.f;
    for(int I=0; I<100; ++I){
        Lens.Advance(1.f/60);
        const float Height=Lens.Clearance(1.f,.6f);
        TestTrue(TEXT("Monotone transit"),Height<=Previous && Previous-Height<.05f);
        Previous=Height;
    }
    TestNearlyEqual(TEXT("Dive"),Previous,-.6f,1.e-5f);
    Lens.Target=.5f;
    Lens.Advance(1.f);
    TestEqual(TEXT("Waterline"),Lens.Clearance(2,.7f),0.f);
    Lens.Adjust(-1.f,1.f/30);
    Lens.Advance(1.f/30);
    TestTrue(TEXT("Manual rise"),Lens.Clearance(2,.7f)>0.f);
    return true;
}
#endif
