// The template comes from the same section spline as the CPU fallback.
// WateryJS (MIT), copyright 2026 Max Liebscher and contributors.
#include "HydroLabBarrel.h"
#include "HydroLabCoast.h"
#include "HydroCoast.h"
#include "Interfaces/IPluginManager.h"
#include "Math/Float16Color.h"
#include "Misc/AutomationTest.h"

namespace LabCoast
{
namespace
{
    FVector4f ProfileCoefficients(float S)
    {
        // The spline is independent of scene time. Recover its linear launch
        // coefficient once rather than uploading or duplicating the knot table.
        const DreamHydro::Coast::FSection Open{0,1,0,1},Closed{0,1,1,1};
        const auto Rest=Open.Point(S);
        const auto Landed=Closed.Point(S);
        return FVector4f(float(Rest.X),float(Rest.Y),float((Landed.X-Rest.X)/.318),0.f);
    }

    void FillSeeds(TArray<uint8>& Bytes)
    {
        using namespace BarrelData;
        constexpr int Entries=Columns+3*Droplets;
        static_assert(Entries==7489);
        Bytes.Reserve(Entries*sizeof(FVector4f));
        auto Append=[&](const FVector4f& V)
        {
            Bytes.Append(reinterpret_cast<const uint8*>(&V),sizeof(V));
        };
        for(int J=0;J<Columns;++J)
            Append(ProfileCoefficients(float(J)/(Columns-1)));
        FRandomStream RNG(965);
        for(int K=0;K<Droplets;++K)
        {
            const FDrop Drop(K,RNG);
            Append(FVector4f(Drop.Phase,Drop.Along,Drop.Station,Drop.Radius));
            Append(ProfileCoefficients(Drop.Station));
            Append(FVector4f(Drop.Velocity,0.f));
        }
    }
}

void BuildBarrel(FHydroLabMesh& M)
{
    using namespace BarrelData;
    M.Reset();
    M.P.Reserve(VertexCount);
    M.Colors.Reserve(VertexCount);
    M.Tex.Reserve(VertexCount);
    M.PlateUV.Reserve(VertexCount);
    M.Idx.Reserve(6*((Rows-1)*(Columns-1)+Droplets));
    auto Point=[&](const FVector& P,float Station)
    {
        const int Index=M.P.Num();
        const FVector2D UV(((Index%Width)+.5)/Width,((Index/Width)+.5)/Height);
        M.V(P,FLinearColor::White,UV);
        M.PlateUV.Emplace(P.X,Station);
        return Index;
    };

    for(int I=0;I<Rows;++I)
    {
        const float U=2.f*I/(Rows-1)-1.f;
        const float X=-3.f+U*(8.f+10.f*U*U);
        for(int J=0;J<Columns;++J)
        {
            const float S=float(J)/(Columns-1);
            const float D=(S-.5f)*7.2f;
            const float Rise=.96f*expf(-FMath::Square((D+.92f)/1.44f));
            const int K=Point(FVector(X,D*1.63f,Rise*1.63f),S);
            if(I&&J) M.Quad(K-Columns-1,K-Columns,K,K-1);
        }
    }
    FRandomStream RNG(965);
    for(int I=0;I<Droplets;++I)
    {
        const FDrop Drop(I,RNG);
        const FVector Origin(-3.f+Drop.Along,0,0);
        const int Start=Point(Origin,-1);
        for(int J=1;J<4;++J) Point(Origin,-1);
        M.Quad(Start,Start+1,Start+2,Start+3);
    }
}

bool FBarrel::Update(float Time,UTextureRenderTarget2D* Output,FString& Error)
{
    if(LastTime.IsSet() && LastTime.GetValue()==Time) return true;
    FDreamPipelineInvocation Job;
    Job.Trigger=TEXT("tick");
    Job.Scalars.Add(TEXT("Time"),Time);
    if(Output) Job.ExternalTextures.Add(TEXT("Motion"),Output);
    if(!LastTime.IsSet())
    {
        const auto Plugin=IPluginManager::Get().FindPlugin(TEXT("DreamHydroLab"));
        if(!Plugin){Error=TEXT("Missing DreamHydroLab");return false;}
        if(!Pipeline.LoadSharedFile(Plugin->GetBaseDir()/TEXT("DreamSource/Compute/Barrel.dcomp"),Error))return false;
        auto& Table=Job.Uploads.AddDefaulted_GetRef();
        Table.Name=TEXT("Geometry");
        FillSeeds(Table.Bytes);
    }
    if(!Pipeline.Execute(Job,Error)) return false;
    LastTime=Time;
    return true;
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHydroBarrelParity,"DreamHydro.Lab.BarrelGPU",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FHydroBarrelParity::RunTest(const FString&)
{
    using namespace BarrelData;
    FHydroLabMesh Rest,CPU;
    BuildBarrel(Rest);
    if(!TestEqual(TEXT("Wave geometry size"),Rest.P.Num(),VertexCount)) return false;
    if(!TestEqual(TEXT("Vertex lookup count"),Rest.PlateUV.Num(),VertexCount)) return false;
    FBarrel Solver;
    FString Error;
    TArray<uint8> Bytes,Initial;
    for(float Time : {0.f,.57f,1.72f,3.4f,7.11f,0.f})
    {
        CPU.Reset();
        Animate(7,Time,CPU);
        if(!Solver.Update(Time,nullptr,Error)||!Solver.Readback(Bytes,Error)){AddError(Error);return false;}
        if(!TestEqual(TEXT("RGBA16F offsets"),Bytes.Num(),Width*Height*8)) return false;
        int32 Visible=0;
        double MaxError=0;
        for(int I=0;I<VertexCount;++I)
        {
            FFloat16Color Offset;
            FMemory::Memcpy(&Offset,Bytes.GetData()+I*sizeof(Offset),sizeof(Offset));
            if(I>=SheetCount && float(Offset.A)<.5f) continue;
            if(!CPU.P.IsValidIndex(Visible)){AddError(TEXT("Extra spray vertex"));return false;}
            const FVector Moved=Rest.P[I]+100.*FVector(float(Offset.R),float(Offset.G),float(Offset.B));
            const double Distance=(Moved-CPU.P[Visible++]).Size();
            if(!FMath::IsFinite(Distance)){AddError(TEXT("Non-finite displacement"));return false;}
            MaxError=FMath::Max(MaxError,Distance);
        }
        TestEqual(TEXT("CPU and GPU agree on active droplets"),Visible,CPU.P.Num());
        TestTrue(TEXT("Ballistic spray exists"),Visible>SheetCount);
        TestTrue(TEXT("Sheet and spray within five millimetres"),MaxError<.5);
        AddInfo(FString::Printf(TEXT("%.3f s, %d active droplets, max deviation %.5f cm"),Time,(Visible-SheetCount)/4,MaxError));
        FVector At;
        float Speed;
        const float Active=Breaking(Time,At,Speed);
        TestTrue(TEXT("Finite breaking signal"),!At.ContainsNaN()&&Speed>0&&Active>0&&Active<=1);
        if(Initial.IsEmpty())Initial=Bytes;
        else if(Time==0.f)TestTrue(TEXT("GPU replay"),Initial==Bytes);
        else TestTrue(TEXT("Wave travels"),Initial!=Bytes);
    }
    return true;
}
#endif
}
