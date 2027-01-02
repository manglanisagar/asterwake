#pragma once
#include "CoreMinimal.h"
#include "Camera/CameraActor.h"
#include "StarChart.generated.h"

enum class EChartScale : uint8 { Galaxy, Cluster, System, Planet };

struct FChartBody
{
    int Id;
    FString Name;
    FString Kind;
    FVector Position;
    double Radius;
};

// The view transform belongs to the chart, not the player camera. The paused
// bridge stays in place as a separate group of physical meshes moves in front
// of the atlas camera. World-space projection also drives picking and labels.
UCLASS()
class AStarChart : public ACameraActor
{
    GENERATED_BODY()
public:
    AStarChart();
    void Open(int Orbit);
    void Advance(float Delta);
    void RotateBy(FVector2D Fraction);
    void ResetView();
    void Enter();
    void Ascend();
    void Zoom(float Steps);
    int Find(int Id) const;
    int Destination() const;
    bool Inside(int Port,int Index) const;
    FVector Origin() const { return Map->GetComponentLocation(); }
    double StarRadius() const { return Group?56.:38.; }
    TArray<FString> Children() const;
    FVector Center(int Index) const;
    double Radius(int Index) const;
    FString Title() const;
    FString Context() const;
    TArray<FChartBody> Bodies;
    EChartScale Scale=EChartScale::System;
    int Group=0, Focus=0;
    float Magnification=1;
    double Yaw=0,Pitch=0;
    bool CanEnter() const { return Scale!=EChartScale::Planet; }
private:
    void Populate(EChartScale Level,int GroupId,int Select);
    void BuildScene();
    void ClearScene();
    void Globe(const FVector& Position,double Size,int Port);
    UPROPERTY() TObjectPtr<USceneComponent> Map;
    UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> Spheres;
    UPROPERTY() TArray<TObjectPtr<class UMaterialInstanceDynamic>> Dust;
    UPROPERTY() TArray<TObjectPtr<class UMaterialInstanceDynamic>> Surfaces;
    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> Particles;
    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> Background;
    int HomePort=0;
    float ZoomNow=1, Ease=1, InitialScale=1;
    FVector Anchor=FVector::ZeroVector,Pan=FVector::ZeroVector;
    double LastJump=-1;
};
