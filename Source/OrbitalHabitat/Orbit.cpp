#include "OrbitalCharacter.h"
#include "OrbitalWorld.h"
#include "ShipDeck.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/Texture2D.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"

namespace
{
AOrbitalWorld* ShipIn(UWorld* World)
{
    TActorIterator<AOrbitalWorld> It(World);
    return It ? *It : nullptr;
}
}

void AOrbitalWorld::OrbitView(int Port,float Size)
{
    if (!Earth || bBuildBlockoutInterior) return;
    if (Port!=CurrentPort) {
        CurrentPort=Port;
        if (!Port) Earth->SetMaterial(0,EarthMaterial);
        else {
            const auto Path=FPaths::ProjectContentDir()/TEXT("RuntimeData")/(FString(Routes::Ports[Port].Name)+TEXT(".png"));
            TArray<uint8> Map;
            if (FFileHelper::LoadFileToArray(Map,*Path)) {
                if (auto* Surface=FImageUtils::ImportBufferAsTexture2D(Map)) {
                    AlienSurface=UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/M_Earth.M_Earth")),this);
                    AlienSurface->SetTextureParameterValue(TEXT("DayTexture"),Surface);
                    AlienSurface->SetScalarParameterValue(TEXT("NightMode"),0);
                    Earth->SetMaterial(0,AlienSurface);
                }
            }
        }
    }
    const bool Show=Size>.005f;
    Earth->SetVisibility(Show);
    if (CloudsLayer) CloudsLayer->SetVisibility(Show && (Port==0||Port==3));
    if (AirLayer) AirLayer->SetVisibility(Show && Port!=1);
    const double BaseScale=Earth->GetStaticMesh()->GetBounds().SphereRadius;
    const double Radius=Port==1?245000:Port==4?385000:320000;
    const FVector Center(610000,0,-Radius*.79*Size);
    for (auto* Layer : {Earth.Get(),CloudsLayer.Get(),AirLayer.Get()}) {
        if (!Layer) continue;
        double Ratio=Layer==Earth?1.:Layer==CloudsLayer?1.003:1.012;
        Layer->SetRelativeScale3D(FVector(Radius*Ratio*FMath::Max(Size,.001f)/BaseScale));
        Layer->SetRelativeLocation(Center);
    }
    Warp=1-Size;
}

void AOrbitalCharacter::SetSuit()
{
    if (State.Suit && !Armor.Num()) BuildSuit();
    Arm->TargetArmLength=bThirdPerson?(State.Eva?330:254):0;
    for (auto Part : Armor) Part->SetVisibility(bThirdPerson && State.Suit,true);
    if (auto* W=ShipIn(GetWorld()); W && W->SupplyPod) W->SupplyPod->SetVisibility(State.Eva&&!State.Salvaged,true);
}

void AOrbitalCharacter::Spacewalk(bool Outside)
{
    if (Outside && (!State.Suit || State.Oxygen<80 || Destination>=0)) return;
    State.Eva=Outside;
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->SetMovementMode(Outside?MOVE_Flying:MOVE_Walking);
    FRotator R(0,Outside?8:-90,0);
    SetActorLocationAndRotation(Outside?FVector(-1000,1460,1650):FVector(-1000,976,1596),R,false,nullptr,ETeleportType::TeleportPhysics);
    GetController()->SetControlRotation(R);
    SetSuit();
    if (Outside) Sequence(EShot::Airlock);
    Notify(Outside?TEXT("Space / Ctrl   rise / descend     •     Find the amber pod aft"):TEXT("Pressure equalized    /    Oxygen refilling"));
}

void AOrbitalCharacter::Ascend(float Value)
{
    if (!Director && State.Eva) AddMovementInput(FVector::UpVector,Value);
}

void AOrbitalCharacter::Launch(int To,const UVoyageSave* Resume)
{
    if (State.Port==To) { Notify(TEXT("Already in this orbit")); return; }
    if (!Resume && !State.CanLaunch(To)) {
        Notify(State.Nutrition<15 || State.Rest<10 ? TEXT("Eat and rest before departure"):
               TEXT("Check fuel, fusion cells and hull at freight or engineering"));
        return;
    }
    Pilot=GetWorld()->SpawnActor<ACameraActor>(FVector(2570,0,1660),FRotator::ZeroRotator);
    if (!Pilot) return;
    Pilot->GetCameraComponent()->SetFieldOfView(86);
    Destination=To;
    Stick=Target=FVector2D::ZeroVector;
    FlightTime=Tracking=YawInput=PitchInput=0;
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->DisableMovement();
    if (Resume) {
        Stick=Resume->Stick;
        FlightTime=Resume->FlightTime;
        Tracking=Resume->Tracking;
    }
    Panel(EPanel::Play);
    CastChecked<APlayerController>(GetController())->SetViewTarget(Pilot);
    if (!Resume) Sequence(EShot::Departure);
}

void AOrbitalCharacter::UpdateFlight(float Dt)
{
    if (State.Eva) {
        FVector P=GetActorLocation();
        if (FVector::Dist(P,FVector(-1000,1430,1650))>7000) Spacewalk(false);
    }
    if (Destination<0) return;
    auto* W=ShipIn(GetWorld());
    if (!W || !Pilot) return;
    int Tier=Routes::Tier(State.Port,Destination);
    auto L=Routes::Legs[Tier];
    Stick.X=FMath::Clamp(Stick.X+YawInput*Dt*1.35,-1.,1.);
    Stick.Y=FMath::Clamp(Stick.Y-PitchInput*Dt*1.35,-1.,1.);
    Target=FVector2D(.71*sin(FlightTime*.57),.58*sin(FlightTime*.82));
    bool Aligned=(Stick-Target).Size()<.28;
    float Progress=Dt*(Aligned?1.0f:.68f);
    FlightTime+=Progress;
    if (Aligned) Tracking+=Progress;
    float T=FMath::Min(1.f,FlightTime/L.Seconds);
    float Size=1-FMath::SmoothStep(0.f,.32f,FMath::Min(T,1-T));
    W->OrbitView(T<.5?State.Port:Destination,Size);
    Pilot->SetActorRotation(FRotator(-Stick.Y*19-7*Size,Stick.X*24,-Stick.X*11));
    Pilot->GetCameraComponent()->SetFieldOfView(86+(1-Size)*(6+Tier*7));
    if (T<1) return;
    int Bonus=FMath::RoundToInt(Tracking/L.Seconds*(10+Tier*10));
    const bool NewOrbit=(State.Charted & (1<<Destination))==0;
    State.Arrive(Destination);
    if (NewOrbit && State.Charted==31) Bonus+=250;
    State.Credits+=Bonus;
    Destination=-1;
    SetSuit();
    GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    auto* PC=CastChecked<APlayerController>(GetController());
    PC->SetViewTarget(this);
    Pilot->Destroy();
    Pilot=nullptr;
    if (NewOrbit && State.Charted==31) Notify(TEXT("All five orbits charted    /    250 cr exploration bonus"));
    else Notify(FString::Printf(TEXT("%s orbit   /   +%d cr freight   +%d cr precision"),Routes::Ports[State.Port].Name,L.Pay,Bonus));
    SaveSlot(3);
    Sequence(EShot::Insertion);
}
