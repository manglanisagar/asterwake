#include "OrbitalCharacter.h"
#include "ShipDeck.h"
#include "TimerManager.h"
#include "OrbitalWorld.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/PlayerStart.h"
#include "Animation/AnimationAsset.h"
#include "Animation/AnimSingleNodeInstance.h"

namespace { AOrbitalWorld* FindShip(UWorld* World) { TActorIterator<AOrbitalWorld> I(World); return I ? *I : nullptr; } }
AOrbitalCharacter::AOrbitalCharacter()
{
    PrimaryActorTick.bCanEverTick=true;
    GetCapsuleComponent()->InitCapsuleSize(24,88);
    GetCharacterMovement()->MaxWalkSpeed=150;
    GetCharacterMovement()->MaxStepHeight=18;
    GetCharacterMovement()->BrakingDecelerationWalking=900;
    GetMesh()->SetRelativeLocation(FVector(0,0,-88));
    GetMesh()->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    Arm=CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraArm"));
    Arm->SetupAttachment(GetRootComponent());Arm->bUsePawnControlRotation=true;
    Arm->TargetArmLength=220;Arm->SocketOffset=FVector(0,32,5);
    Arm->SetRelativeLocation(FVector(0,0,10));Arm->ProbeSize=12;
    Camera=CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
    Camera->SetupAttachment(Arm);Camera->FieldOfView=72;
    bUseControllerRotationYaw=false;
    GetCharacterMovement()->bOrientRotationToMovement=true;
    GetCharacterMovement()->RotationRate=FRotator(0,540,0);
}
void AOrbitalCharacter::BeginPlay()
{
    Super::BeginPlay();
    GConfig->GetInt(TEXT("Asterwake"),TEXT("LookPercent"),LookPercent,GGameUserSettingsIni);
    LookPercent=FMath::Clamp(LookPercent,5,100);
    GConfig->GetBool(TEXT("Asterwake"),TEXT("Movies"),Movies,GGameUserSettingsIni);
    TActorIterator<APlayerStart> Start(GetWorld());
    if(!Start) SetActorLocation(FVector(-80,10,92));
    if (auto* Ship = FindShip(GetWorld()); Ship && !Ship->bBuildBlockoutInterior)
        SetActorLocation(ShipDeck::Start);
    SetActorRotation(FRotator(0,GetActorRotation().Yaw,0));
    StartingTransform=GetActorTransform();
    StartingView=Start?Start->GetActorRotation():FRotator::ZeroRotator;
    StartingView.Pitch=-9;
    if (FApp::IsBenchmarking() && FParse::Param(FCommandLine::Get(),TEXT("CheckDeck"))) bMouseCaptured=false;
    if(auto* PC=Cast<APlayerController>(GetController())) {PC->SetControlRotation(StartingView);PC->SetInputMode(FInputModeGameOnly());PC->bShowMouseCursor=false;}
    if (auto* W=FindShip(GetWorld()); W && !W->bBuildBlockoutInterior) {
        GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this,[this] {
            Music();
            FString Preview;
            if (FParse::Param(FCommandLine::Get(),TEXT("DeckCapture")) && FParse::Value(FCommandLine::Get(),TEXT("View="),Preview)) {
                CaptureScene(Preview);
                return;
            }
            if (FParse::Param(FCommandLine::Get(),TEXT("CheckVoyage"))) CheckVoyage();
            else if (FParse::Param(FCommandLine::Get(),TEXT("CheckDeck"))) Started=true;
            else Panel(EPanel::Title);
        }));
    }
    auto* Motion=GetCharacterMovement();
    Motion->MaxAcceleration=830;
    Motion->GroundFriction=5;
    Motion->BrakingDecelerationWalking=780;
    Motion->MaxFlySpeed=365;
    Motion->BrakingDecelerationFlying=180;
    if(auto* Mesh=LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/Characters/SK_Crew_Aligned.SK_Crew_Aligned"))) {
        GetMesh()->SetSkeletalMesh(Mesh);GetMesh()->SetRelativeLocation(FVector(0,0,-88));
        GetMesh()->SetRelativeRotation(FRotator(0,-90,0));GetMesh()->SetOwnerNoSee(!bThirdPerson);
        IdleAnimation=LoadObject<UAnimationAsset>(nullptr,TEXT("/Game/Characters/Animations/A_Crew_RelaxedIdle.A_Crew_RelaxedIdle"));
        WalkAnimation=LoadObject<UAnimationAsset>(nullptr,TEXT("/Game/Characters/Animations/A_Crew_Walk.A_Crew_Walk"));
        RunAnimation=LoadObject<UAnimationAsset>(nullptr,TEXT("/Game/Characters/Animations/A_Crew_Run.A_Crew_Run"));
        LocomotionAnimation=LoadObject<UAnimationAsset>(nullptr,TEXT("/Game/Characters/Animations/BS_DeckStride.BS_DeckStride"));
        if (!LocomotionAnimation) LocomotionAnimation=LoadObject<UAnimationAsset>(nullptr,TEXT("/Game/Characters/Animations/BS_Crew_Locomotion.BS_Crew_Locomotion"));
        if(LocomotionAnimation) {GetMesh()->PlayAnimation(LocomotionAnimation,true);ActiveAnimation=LocomotionAnimation;}
        else if(IdleAnimation) {GetMesh()->PlayAnimation(IdleAnimation,true);ActiveAnimation=IdleAnimation;}
    }
}
void AOrbitalCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (Director) AnimateShot(DeltaSeconds);
    else UpdateLife(DeltaSeconds);
    LookDelay-=DeltaSeconds;
    if (bStrideTest) AddMovementInput(FVector::ForwardVector,1);
    const float Speed=State.Eva?0.f:GetVelocity().Size2D();
    Gait=FMath::FInterpTo(Gait,Speed,DeltaSeconds,15.f);
    if(LocomotionAnimation) {
        if(auto* Instance=GetMesh()->GetSingleNodeInstance()) {
            float Weight=FMath::Clamp((Gait-160.f)/160.f,0.f,1.f);
            float Sample=Gait<160?Gait*150/160:150+120*Weight;
            Instance->SetBlendSpacePosition(FVector(Sample,0,0));
            Instance->SetPlayRate(Gait<20?1.f:FMath::Clamp(Gait/FMath::Lerp(160.f,320.f,Weight),.68f,1.12f));
        }
        return;
    }
    UAnimationAsset* Desired=Speed<5?IdleAnimation.Get():(Speed>210?RunAnimation.Get():WalkAnimation.Get());
    if(Desired && Desired!=ActiveAnimation) {GetMesh()->PlayAnimation(Desired,true);ActiveAnimation=Desired;}
    if(auto* Instance=GetMesh()->GetSingleNodeInstance()) Instance->SetPlayRate(Speed<5?1:FMath::Clamp(Speed/(Speed>210?270:150),0.5f,1.8f));
}
void AOrbitalCharacter::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    Input->BindAxis("Forward",this,&AOrbitalCharacter::Forward);
    Input->BindAxis("Right",this,&AOrbitalCharacter::Right);
    Input->BindAxis("Yaw",this,&AOrbitalCharacter::LookYaw);
    Input->BindAxis("Pitch",this,&AOrbitalCharacter::LookPitch);
    Input->BindAction("Interact",IE_Pressed,this,&AOrbitalCharacter::Interact);
    Input->BindAction("Lights",IE_Pressed,this,&AOrbitalCharacter::Lights);
    Input->BindAction("Shutter",IE_Pressed,this,&AOrbitalCharacter::Shutter);
    Input->BindAction("Night",IE_Pressed,this,&AOrbitalCharacter::Night);
    Input->BindAction("Camera",IE_Pressed,this,&AOrbitalCharacter::CameraMode);
    Input->BindAction("Sprint",IE_Pressed,this,&AOrbitalCharacter::SprintStart);
    Input->BindAction("Sprint",IE_Released,this,&AOrbitalCharacter::SprintEnd);
    Input->BindAction("Reset",IE_Pressed,this,&AOrbitalCharacter::Reset);
    Input->BindKey(EKeys::SpaceBar,IE_Pressed,this,&AOrbitalCharacter::SkipShot).bConsumeInput=false;
    Input->BindAxis("Vertical",this,&AOrbitalCharacter::Ascend);
    Input->BindKey(EKeys::Escape,IE_Pressed,this,&AOrbitalCharacter::Back).bExecuteWhenPaused=true;
    Input->BindKey(EKeys::Enter,IE_Pressed,this,&AOrbitalCharacter::Accept).bExecuteWhenPaused=true;
    Input->BindKey(EKeys::Up,IE_Pressed,this,&AOrbitalCharacter::Up).bExecuteWhenPaused=true;
    Input->BindKey(EKeys::Down,IE_Pressed,this,&AOrbitalCharacter::Down).bExecuteWhenPaused=true;
    Input->BindAction("CaptureMouse",IE_Pressed,this,&AOrbitalCharacter::Click).bExecuteWhenPaused=true;
}
void AOrbitalCharacter::Forward(float V) {if(Director)return; if(Destination>=0) {PitchInput=V;return;} if(State.Eva){AddMovementInput(GetControlRotation().Vector(),V);return;} AddMovementInput(FRotationMatrix(FRotator(0,GetControlRotation().Yaw,0)).GetUnitAxis(EAxis::X),V);}
void AOrbitalCharacter::Right(float V) {if(Director)return; if(Destination>=0) {YawInput=V;return;} AddMovementInput(FRotationMatrix(FRotator(0,GetControlRotation().Yaw,0)).GetUnitAxis(EAxis::Y),V);}
void AOrbitalCharacter::Interact() {if(Director)return; if(Started) Use(Nearby());else if(auto* W=FindShip(GetWorld())) W->Interact(GetActorLocation());}
void AOrbitalCharacter::Lights() {if(Director)return; if(auto* W=FindShip(GetWorld())) W->ToggleLights();}
void AOrbitalCharacter::Shutter() {if(Director)return; if(auto* W=FindShip(GetWorld())) W->ToggleShutter();}
void AOrbitalCharacter::Night() {if(Director)return; if(auto* W=FindShip(GetWorld())) W->ToggleNight();}
void AOrbitalCharacter::CameraMode() {if(Director)return; if(Destination>=0)return; bThirdPerson=!bThirdPerson;Arm->TargetArmLength=bThirdPerson?220:0;Arm->SetRelativeLocation(FVector(0,0,bThirdPerson?10:70));Arm->SocketOffset=bThirdPerson?FVector(0,32,5):FVector::ZeroVector;GetMesh()->SetOwnerNoSee(!bThirdPerson);bUseControllerRotationYaw=!bThirdPerson;GetCharacterMovement()->bOrientRotationToMovement=bThirdPerson;SetSuit();}
void AOrbitalCharacter::SprintStart() {if(Director)return; SprintHeld=true;if(!Started)GetCharacterMovement()->MaxWalkSpeed=270;}
void AOrbitalCharacter::SprintEnd() {SprintHeld=false;GetCharacterMovement()->MaxWalkSpeed=160;}
void AOrbitalCharacter::Reset() {if(Director)return; if(Destination>=0)return; if(State.Eva){Spacewalk(false);return;} GetCharacterMovement()->StopMovementImmediately();SetActorTransform(StartingTransform);if(GetController()) GetController()->SetControlRotation(StartingView);}
void AOrbitalCharacter::ReleaseMouse() {bMouseCaptured=false;if(auto* PC=Cast<APlayerController>(GetController())) {PC->bShowMouseCursor=true;
        FInputModeGameAndUI Mode;
        Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock).SetHideCursorDuringCapture(false);
        PC->SetInputMode(Mode);}}
void AOrbitalCharacter::CaptureMouse() {LookDelay=.15f;bMouseCaptured=true;if(auto* PC=Cast<APlayerController>(GetController())) {PC->SetInputMode(FInputModeGameOnly());PC->bShowMouseCursor=false;}}
void AOrbitalCharacter::LookYaw(float Value) {if(!Director && bMouseCaptured && Destination<0 && LookDelay<=0 && FMath::Abs(Value)<90) AddControllerYawInput(Value*LookPercent*.01f);}
void AOrbitalCharacter::LookPitch(float Value) {if(!Director && bMouseCaptured && Destination<0 && LookDelay<=0 && FMath::Abs(Value)<90) AddControllerPitchInput(Value*LookPercent*.01f);}
