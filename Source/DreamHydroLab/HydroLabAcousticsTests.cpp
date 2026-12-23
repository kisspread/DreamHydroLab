#include "HydroLabAcoustics.h"
#include "HydroLabRiver.h"
#include "HydroLabTropics.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHydroLabAcousticsTest,"DreamHydro.Lab.Acoustics",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHydroLabAcousticsTest::RunTest(const FString&)
{
    FHydroLabAcoustics Stream;
    FHydroLabCurrent Current;
    FHydroLabMesh Grid;
    Grid.V(FVector(.1,.2,.3),FLinearColor::White);
    TArray<FVector2D> Flow={FVector2D(3,4)},Foam={FVector2D(.5,.25)};
    TArray<FVector3f> Touches={FVector3f(1,2,.25f)};
    int Stops=0,Active=0;
    const FDelegateHandle Handle=Stream.AddLambda([&](const FHydroAcousticFrame& Frame)
    {
        if (Frame.IsActive()) ++Active;
        else ++Stops;
    });
    auto Tick=[&](int32 Id,float Time,bool bPaused=false)
    {
        Stream.Update(Id,Time,bPaused,FVector(0,0,-40),.4f,Grid,Flow,Foam,Current,Touches,16.f);
    };
    auto Has=[&](FName Kind){
        return Stream.Latest().Sources.ContainsByPredicate([Kind](const FHydroAcousticSource& S){return S.Kind==Kind;});
    };
    Tick(0,.25f);
    Tick(0,.29f);
    TestTrue(TEXT("Touch delivered"),Has(TEXT("Ripple")));
    TestEqual(TEXT("Local velocity"),Stream.Latest().FlowMS,5.f);
    TestEqual(TEXT("Immersed"),Stream.Latest().Immersion,1.f);
    Tick(0,.32f);
    TestFalse(TEXT("No duplicate impact"),Has(TEXT("Ripple")));
    Tick(0,.32f,true);
    Tick(0,.32f,true);
    TestEqual(TEXT("Silence once per pause"),Stops,1);
    TestTrue(TEXT("Silence"),Stream.Latest().Sources.IsEmpty());
    Current.Impacts.Init(FVector4f(1,2,3,4),129);
    Current.SprayReturns.Emplace(1,2,3,.005f);
    Tick(2,.5f);
    Tick(2,.55f);
    TestNearlyEqual(TEXT("Integrated jet power"),Stream.Latest().PlungeWatts,18400.f,.01f);
    TestTrue(TEXT("Return contact"),Has(TEXT("SprayReturn")));
    Tick(5,1.22f);
    Tick(5,1.25f);
    TestTrue(TEXT("Crack crossing"),Has(TEXT("IceCrack")));
    Tick(7,.25f);
    Tick(7,.28f);
    TestTrue(TEXT("Breaking lip"),Stream.Latest().Breaking>0 && Has(TEXT("Breaker")));
    Tick(8,.5f);
    Tick(8,.56f);
    TestEqual(TEXT("Route velocity"),Stream.Latest().HullSpeedMS,LabTropics::Route(.56f).Velocity.Size());
    Tick(10,1.22f);
    Tick(10,1.30f);
    TestTrue(TEXT("Cliff releases before water contact"),Has(TEXT("GlacierBreak")) && !Has(TEXT("Calving")));
    Tick(10,1.45f);
    TestFalse(TEXT("No repeated cliff rumble"),Has(TEXT("GlacierBreak")));
    Tick(10,1.7f);
    Tick(10,1.76f);
    TestTrue(TEXT("Calving crossing"),Has(TEXT("Calving")));
    Tick(10,1.5f);
    TestFalse(TEXT("Seek clears stale events"),Stream.Latest().IsActive());
    Tick(11,17.99f);
    Tick(11,18.f);
    TestEqual(TEXT("Frozen"),Stream.Latest().Frozen,1.f);
    Stream.Reset();
    TestFalse(TEXT("Reset silences"),Stream.Latest().IsActive());
    TestTrue(TEXT("Subscriber received frames"),Active>=8);
    Stream.Remove(Handle);
    return true;
}
#endif

#if HYDROLAB_WITH_SFX && WITH_DEV_AUTOMATION_TESTS
#include "DreamSFXField.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHydroLabZonesTest,"DreamHydro.Lab.DreamSFX",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHydroLabZonesTest::RunTest(const FString&)
{
    FHydroLabAcoustics Stream;
    FHydroLabMesh Grid;
    Grid.V(FVector(0,0,.05),FLinearColor::White);
    FHydroLabCurrent Current;
    Current.Impacts.Init(FVector4f(1,2,3,4),129);
    TArray<FVector2D> Flow={FVector2D(3,4)},Foam={FVector2D(.5,.25)};
    int Frames=0,Silences=0;
    Stream.OnZones.AddLambda([&](const FHydroAcousticFrame& Frame,const TArray<FDreamSFXZone>& Zones)
    {
        if(!Frame.IsActive()){
            ++Silences;
            TestTrue(TEXT("Pause releases previous zones"),Zones.IsEmpty());
            return;
        }
        ++Frames;
        TestTrue(TEXT("Listener budget"),Zones.Num()>0 && Zones.Num()<=5);
        float Watts=0;
        for(const auto& Zone:Zones){
            if(Zone.Signal.Kind!=TEXT("Plunge"))continue;
            TestNearlyEqual(TEXT("Conversion to cm/s"),Zone.Signal.SpeedCmS,500.f,.01f);
            TestNearlyEqual(TEXT("Conversion to cm"),float(Zone.Signal.Position.X),100.f,.01f);
            Watts+=Zone.Power;
        }
        TestNearlyEqual(TEXT("Power conserved for three near lanes"),Watts,18400.f,.1f);
    });
    for(float T:{0.f,.05f,.10f}) Stream.Update(2,T,T>.06f,FVector::ZeroVector,0,Grid,Flow,Foam,Current,{},16);
    TestEqual(TEXT("One active zone batch"),Frames,1);
    TestEqual(TEXT("One release batch"),Silences,1);
    return true;
}
#endif
