#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "OrbitalWorld.generated.h"
class UStaticMeshComponent;
class UPointLightComponent;
class UDirectionalLightComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
UCLASS()
class ORBITALHABITAT_API AOrbitalWorld : public AActor
{
    GENERATED_BODY()
public:
    AOrbitalWorld();
    virtual void BeginPlay() override;
    virtual void Tick(float Delta) override;
    void Interact(FVector Position);
    void ToggleLights();
    void ToggleShutter();
    void ToggleNight();
    friend class AOrbitalCharacter;
    void OrbitView(int Port,const FVector& Offset=FVector::ZeroVector,bool Visible=true);
    void SetTransit(int Tier,float Speed,float Distance);
    int CurrentPort=0;
    float Warp=0;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Sky;
    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> Stream;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Slipstream;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> StreamMaterial;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> VeilMaterial;
    void BuildTransit();
    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> Exhaust;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Ignition;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> CloudsLayer;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> AirLayer;
    UPROPERTY() TObjectPtr<USceneComponent> SupplyPod;
    UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Surfaces;
    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> Hologram;
    UPROPERTY() TObjectPtr<class UProceduralMeshComponent> Locator;
    void BuildHologram();
    void UpdateHologram();
    void BuildAtlas();
    UPROPERTY(EditAnywhere, Category="Orbital") bool bBuildBlockoutInterior=true;
private:
    void BuildDeck(UMaterialInterface* Base);
    void CheckDeck();
    UPROPERTY() TArray<TObjectPtr<AActor>> Quarters;
    UPROPERTY() TObjectPtr<UMaterialInterface> SignMaterial;
    struct Hatch { USceneComponent* Leaf; FVector Closed; };
    TArray<Hatch> Hatches;
    UStaticMeshComponent* AddMesh(FString Name,FVector Position,FVector Scale,FString MeshPath,UMaterialInterface* Material,bool Collision);
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Doors;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Shutters;
    UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lights;
    TArray<float> LightIntensities;
    UPROPERTY() TObjectPtr<UDirectionalLightComponent> Sun;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> EarthMaterial;
    UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> SkyMaterial;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Earth;
    bool bDoorOpen=false,bShutterClosed=false,bLightsOn=true,bNight=false;
    float DoorAlpha=0,ShutterAlpha=0;
};
