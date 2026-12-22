#pragma once
#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "HydroOcean.h"
#include "HydroWhitewater.h"

struct FHydroLabMesh
{
    TArray<FVector> P;
    TArray<FVector2D> Tex;
    TArray<FVector2D> PlateUV;
    TArray<FLinearColor> Colors;
    TArray<int32> Idx;
    int V(FVector Point,FLinearColor Color,FVector2D UV=FVector2D::ZeroVector){
        Colors.Add(Color);Tex.Add(UV);return P.Add(Point*100.);
    }
    void Tri(int A,int B,int C){Idx.Add(A);Idx.Add(B);Idx.Add(C);}
    void Quad(int A,int B,int C,int D){Tri(A,B,C);Tri(A,C,D);}
    void Reset(){P.Reset();Tex.Reset();PlateUV.Reset();Idx.Reset();Colors.Reset();}
    void Apply(UProceduralMeshComponent* Target) const {
        if(P.IsEmpty()) Target->ClearAllMeshSections();
        else Target->CreateMeshSection_LinearColor(0,P,Idx,{},Tex,PlateUV,{},{},Colors,{},false,false);
    }
};

namespace LabRiver
{
    void Build(int S,FHydroLabMesh& M);
    void Animate(int S,float T,FHydroLabMesh& M);
}

namespace LabMarine
{
    void Build(int S,FHydroLabMesh& M);
    void Animate(int S,float T,FHydroLabMesh& M,float IceThicknessMm,const FHydroOcean& Ocean,float Amplitude);
}
