#include "HydroLabCoast.h"
#include "HydroLabPolar.h"
#include "HydroLabRiver.h"
#include "HydroLabTropics.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHydroLabGeometry, "DreamHydro.Lab.Geometry",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHydroLabGeometry::RunTest(const FString&)
{
    auto Validate = [this](const FHydroLabMesh& Mesh, int Id, float Time)
    {
        const int Count = Mesh.P.Num();
        const bool Valid = Count > 0 && Mesh.Tex.Num()==Count && Mesh.Colors.Num()==Count &&
            !Mesh.Idx.IsEmpty() && Mesh.Idx.Num()%3==0 &&
            !Mesh.P.ContainsByPredicate([](const FVector& P){return P.ContainsNaN();}) &&
            !Mesh.Tex.ContainsByPredicate([](const FVector2D& UV){return UV.ContainsNaN();}) &&
            !Mesh.Colors.ContainsByPredicate([](const FLinearColor& C){return !FMath::IsFinite(C.R+C.G+C.B+C.A);}) &&
            !Mesh.Idx.ContainsByPredicate([Count](int I){return I<0 || I>=Count;});
        TestTrue(*FString::Printf(TEXT("Scene %d mesh at %.2fs"),Id+1,Time),Valid);
    };
    FHydroLabMesh Mesh;
    LabTropics::FField Field;
    for (int Id=6; Id<12; ++Id)
    {
        Mesh.Reset();
        if (Id<8) LabCoast::Build(Id,Mesh);
        else if (Id<10) LabTropics::Build(Id,Mesh,Field);
        else LabPolar::Build(Id,Mesh);
        Validate(Mesh,Id,-1);
        for (float T : {0.f,1.72f,2.2f,7.1f,11.99f,18.f,35.f,48.f})
        {
            Mesh.Reset();
            if (Id<8) LabCoast::Animate(Id,T,Mesh);
            else if (Id<10) LabTropics::Animate(Id,T,Mesh);
            else LabPolar::Animate(Id,T,Mesh);
            Validate(Mesh,Id,T);
            for (bool Alt : {false,true})
            {
                FVector Eye,Target;
                if (Id<8) LabCoast::View(Id,Alt,T,Eye,Target);
                else if (Id<10) LabTropics::View(Id,Alt,T,Eye,Target);
                else LabPolar::View(Id,Alt,T,Eye,Target);
                TestTrue(TEXT("Finite view with nonzero focus distance"),
                    !Eye.ContainsNaN() && !Target.ContainsNaN() && (Target-Eye).SizeSquared()>.01);
            }
        }
    }
    Mesh.Reset();
    LabRiver::Animate(2,1.75f,Mesh);
    Validate(Mesh,2,1.75f);
    FHydroLabMesh Replay;
    LabRiver::Animate(2,1.75f,Replay);
    TestTrue(TEXT("Independent waterfall rows are deterministic"),
        Replay.P==Mesh.P && Replay.Colors==Mesh.Colors && Replay.Tex==Mesh.Tex && Replay.Idx==Mesh.Idx);
    return true;
}
#endif
