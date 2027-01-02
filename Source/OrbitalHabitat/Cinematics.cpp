#include "OrbitalCharacter.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"

void AOrbitalCharacter::Sequence(EShot Scene)
{
    const auto* Cmd=FCommandLine::Get();
    FString View;
    const bool Capture=FParse::Param(Cmd,TEXT("DeckCapture"));
    if (Capture && FParse::Value(Cmd,TEXT("View="),View)) {
        if (View!=TEXT("Insertion") && View!=TEXT("Exit") && View!=TEXT("Intro") && View!=TEXT("Reveal") && View!=TEXT("Crew") && View!=TEXT("Departure")) return;
    }
    if (Capturing || (!Movies && !Capture) || Director || FParse::Param(Cmd,TEXT("CheckVoyage")) || FParse::Param(Cmd,TEXT("CheckDeck"))) return;
    Director=GetWorld()->SpawnActor<ACameraActor>();
    if (!Director) return;
    Shot=Scene;
    ShotLength=Scene==EShot::Boarding?10.f:Scene==EShot::Airlock?3.8f:5.f;
    ShotTime=0;
    SprintHeld=false;
    GetCharacterMovement()->StopMovementImmediately();
    Director->GetCameraComponent()->bConstrainAspectRatio=false;
    AnimateShot(0);
    CastChecked<APlayerController>(GetController())->SetViewTarget(Director);
}

void AOrbitalCharacter::SkipShot()
{
    if (!Director) return;
    auto* PC=CastChecked<APlayerController>(GetController());
    if (Pilot) PC->SetViewTarget(Pilot);
    else PC->SetViewTarget(this);
    Director->Destroy();
    Director=nullptr;
    LookDelay=.16f;
    Fade=0;
}

void AOrbitalCharacter::AnimateShot(float Dt)
{
    ShotTime+=Dt;
    if (ShotTime>=ShotLength) { SkipShot(); return; }
    const float T=ShotTime/ShotLength;
    const float Cut=Shot==EShot::Boarding?.72f:.68f;
    const float U=FMath::Clamp(T/Cut,0.f,1.f);
    const float Ease=FMath::SmoothStep(0.f,1.f,U);
    Fade=1-FMath::SmoothStep(.0f,.29f,FMath::Abs(T-Cut)*ShotLength);
    FVector Eye;
    FRotator R;
    float Lens=64;
    if (T<Cut) {
        switch (Shot) {
        case EShot::Boarding: {
            // Look along the orbital horizon, then bank toward the starboard side.
            Eye=FMath::Lerp(FVector(-9000,8700,5700),FVector(-4300,5300,3540),U);
            float Pan=FMath::SmoothStep(.08f,.70f,U);
            FRotator Planet(-13,10,0);
            FRotator Hull=(FVector(-430,0,1650)-Eye).Rotation();
            R=FMath::Lerp(Planet,Hull,Pan);
            R.Roll=-5*sin(PI*U);
            Lens=55+12*Ease;
            break;
        }
        case EShot::Departure:
            // Dive along the centreline as the engines spool. Cut to a
            // forward view beyond the bow, with no sideways camera sweep.
            Eye=FMath::Lerp(FVector(-9650,0,3670),FVector(-5400,0,1860),U*(.5f+.5f*U));
            R=(FVector(-2350,0,1800)-Eye).Rotation();
            Lens=58+14*Ease;
            break;
        case EShot::Insertion:
            Eye=FMath::Lerp(FVector(-6600,0,3050),FVector(-8040,0,4450),1-FMath::Square(1-U));
            R=(FVector(1200,0,2000)-Eye).Rotation();
            Lens=62;
            break;
        case EShot::Airlock:
            Eye=FMath::Lerp(FVector(-2080,2360,2140),FVector(-1350,1830,1720),Ease);
            R=(GetActorLocation()-Eye).Rotation();
            Lens=52;
            break;
        }
    } else {
        const float Blend=FMath::SmoothStep(Cut,1.f,T);
        UCameraComponent* End=Pilot?Pilot->GetCameraComponent():Camera.Get();
        const FVector Final=End->GetComponentLocation();
        R=End->GetComponentRotation();
        Eye=Final;
        Lens=End->FieldOfView;
        if (bThirdPerson && !Pilot) {
            const FVector Offset=R.RotateVector(FVector(-156,55,62));
            FHitResult Hit;
            FCollisionQueryParams Params(SCENE_QUERY_STAT(RevealCamera),false,this);
            GetWorld()->SweepSingleByChannel(Hit,Final,Final+Offset,FQuat::Identity,ECC_Camera,
                FCollisionShape::MakeSphere(14),Params);
            Eye+=Offset*(1-Blend)*FMath::Max(0.f,Hit.Time-.03f);
            R=FMath::Lerp((GetActorLocation()+FVector(0,0,43)-Eye).Rotation(),R,Blend);
        } else if (!Pilot) Lens-=16*(1-Blend);
    }
    Director->SetActorLocationAndRotation(Eye,R);
    Director->GetCameraComponent()->SetFieldOfView(Lens);
}
