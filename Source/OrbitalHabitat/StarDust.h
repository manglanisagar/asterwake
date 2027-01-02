#pragma once
#include "CoreMinimal.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace Atlas
{
inline FVector Orbit(double R,double A,double Tilt=0)
{
    A=FMath::DegreesToRadians(A);
    return FRotator(Tilt,0,0).RotateVector({R*sin(A),R*cos(A),0});
}

// Billboards use camera-plane offsets in UV1, leaving their centers in 3D.
// Orbit ribbons have zero offsets so they foreshorten and pass behind spheres.
struct Cloud
{
    TArray<FVector> Positions;
    TArray<FVector2D> UV,Offset;
    TArray<FLinearColor> Colors;
    TArray<int32> Indices;
    void Quad(FVector A,FVector B,FVector C,FVector D,FLinearColor Color,double Size=0) {
        int N=Positions.Num();
        Positions.Append({A,B,C,D});
        Indices.Append({N,N+1,N+2,N,N+2,N+3});
        if (Size>0) UV.Append({{0,0},{1,0},{1,1},{0,1}});
        else for (int I=0;I<4;++I) UV.Add({.5,.5});
        Offset.Append({{-Size,-Size},{Size,-Size},{Size,Size},{-Size,Size}});
        for(int I=0;I<4;++I) Colors.Add(Color);
    }
    void Dot(FVector P,double Size,FLinearColor Color) {
        Quad(P,P+FVector(0,.01,0),P+FVector(0,.01,.01),P+FVector(0,0,.01),Color,Size);
    }
    void Ring(FVector Center,double R,double Width,FLinearColor Color,double Tilt=0) {
        const int N=176;
        for (int I=0;I<N;++I) {
            auto A=Orbit(1,I*360./N,Tilt),B=Orbit(1,(I+1)*360./N,Tilt);
            Quad(Center+A*R,Center+B*R,Center+B*(R+Width),Center+A*(R+Width),Color);
        }
    }
    UMaterialInstanceDynamic* Upload(UProceduralMeshComponent* Mesh,int Index,float Gain) {
        auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/Atlas/M_Stardust.M_Stardust"));
        auto* Mat=UMaterialInstanceDynamic::Create(Base,Mesh);
        Mat->SetScalarParameterValue("Gain",Gain);
        Mat->SetVectorParameterValue("RightAxis",FLinearColor(0,1,0));
        Mat->SetVectorParameterValue("UpAxis",FLinearColor(0,0,1));
        Mesh->CreateMeshSection_LinearColor(Index,Positions,Indices,{},UV,Offset,{},{},Colors,{},false);
        Mesh->SetMaterial(Index,Mat);
        return Mat;
    }
};

inline double Gaussian(FRandomStream& Rand)
{
    return sqrt(-2*log(FMath::Max(1.e-6f,Rand.FRand())))*cos(2*PI*Rand.FRand());
}

}
