#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Voyage.h"
enum class EShot { Boarding, Departure, Insertion, Airlock };
enum class EPanel { Play, Title, Pause, Controls, Save, Load, Confirm, Shop, Helm, Route, Lift, Suit, Power, Lost };
enum class EStation;
#include "OrbitalCharacter.generated.h"
class UCameraComponent;
class USpringArmComponent;
class UAnimationAsset;
UCLASS()
class ORBITALHABITAT_API AOrbitalCharacter : public ACharacter
{
    GENERATED_BODY()
public:
    AOrbitalCharacter();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void SetupPlayerInputComponent(UInputComponent* Input) override;
    friend class AFlightHUD;
    friend class AOrbitalWorld;
private:
    FVoyage State;
    bool Capturing=false;
    EPanel Page=EPanel::Play, Previous=EPanel::Title;
    // cm/s, paired with the contact travel in Scripts/bake_stride_unreal.py
    static constexpr float WalkSpeed=160.f, RunSpeed=380.f;
    bool bStrideTest=false, Started=false, SprintHeld=false;
    int Choice=0, Slot=0, Destination=-1;
    float NoticeLeft=0, Gait=0, LookDelay=0;
    FString Notice;
    TArray<FString> Slots;
    int LookPercent=35;
    bool Movies=true;
    EShot Shot=EShot::Boarding;
    float ShotTime=0,ShotLength=0,Fade=0;
    UPROPERTY() TObjectPtr<class ACameraActor> Director;
    void Sequence(EShot Scene);
    void AnimateShot(float Dt);
    void SkipShot();
    void Panel(EPanel Next);
    void Click();
    void Up();
    void Down();
    void Accept();
    void Back();
    void Pick(int Index);
    void StartGame(const FVoyage& Data);
    void Notify(FString Message);
    void Use(EStation Action);
    EStation Nearby() const;
    FString Prompt() const;
    TArray<FString> Rows() const;
    void SaveSlot(int Index);
    bool LoadSlot(int Index);
    void UpdateLife(float Dt);
    void SetSuit();
    void BuildSuit();
    void CheckVoyage();
    void CaptureScene(const FString& Preview);
    UPROPERTY() TObjectPtr<class ACameraActor> Pilot;
    UPROPERTY() TArray<TObjectPtr<USceneComponent>> Armor;
    int Route=0;
    UPROPERTY() TObjectPtr<class AStarChart> Chart;
    void ChartIn();
    void ChartOut();
    void ChartReset();
    void ChartPick(int Index);
    void ChartFocus(int Index);
    float StillTime=0;
    float WorkLeft=0;
    EStation Work{};
    void Launch(int To, const UVoyageSave* Resume=nullptr);
    void Spacewalk(bool Outside);
    void UpdateFlight(float Dt);
    void Music();
    void Ascend(float Value);
    float FlightTime=0;
    UPROPERTY() TObjectPtr<class UAudioComponent> Score;
    UPROPERTY() TObjectPtr<UCameraComponent> Camera;
    UPROPERTY() TObjectPtr<USpringArmComponent> Arm;
    UPROPERTY() TObjectPtr<UAnimationAsset> IdleAnimation;
    UPROPERTY() TObjectPtr<UAnimationAsset> WalkAnimation;
    UPROPERTY() TObjectPtr<UAnimationAsset> RunAnimation;
    UPROPERTY() TObjectPtr<UAnimationAsset> ActiveAnimation;
    UPROPERTY() TObjectPtr<UAnimationAsset> LocomotionAnimation;
    void Forward(float V);
    void Right(float V);
    void Interact();
    void Lights();
    void Shutter();
    void Night();
    void CameraMode();
    void SprintStart();
    void SprintEnd();
    void Reset();
    void ReleaseMouse();
    void CaptureMouse();
    void LookYaw(float Value);
    void LookPitch(float Value);
    bool bThirdPerson=true;
    bool bMouseCaptured=true;
    FTransform StartingTransform;
    FRotator StartingView;
};
