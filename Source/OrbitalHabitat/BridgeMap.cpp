#include "OrbitalWorld.h"
#include "ShipDeck.h"
#include "StarDust.h"
#include "Voyage.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"

namespace
{
FVector SystemPosition(int System)
{
    // Each marker is anchored in the rotating point field, above the same
    // spiral arm as the corresponding navigation beacon.
    const double R=System==0?.54:System==1?.66:.42;
    const double A=log(.12+R)*2.8+System*PI*.5;
    return {87*R*cos(A),87*R*sin(A),1};
}
}

void AOrbitalWorld::BuildHologram()
{
    auto Display=[this](USceneComponent* Parent) {
        auto* Mesh=NewObject<UProceduralMeshComponent>(this);
        Mesh->SetupAttachment(Parent);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCastShadow(false);
        Mesh->SetBoundsScale(1.6f);
        Mesh->RegisterComponent();
        return Mesh;
    };
    Hologram=Display(RootComponent);
    Hologram->SetRelativeLocation(ShipDeck::Table+FVector(0,0,43));
    Locator=Display(Hologram);
    // The projected disk attenuates the bright exterior behind its stars.
    // Draw this pass first even when the player circles around the table.
    auto* Filter=Display(Hologram);
    Filter->SetTranslucentSortPriority(-1);
    Filter->CreateMeshSection_LinearColor(0,{{-94,-94,-3},{94,-94,-3},{94,94,-3},{-94,94,-3}},
        {0,1,2,0,2,3},{},{{0,0},{1,0},{1,1},{0,1}},{},{},{},false);
    Filter->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/Materials/Transit/M_Projection.M_Projection")));
    Locator->SetTranslucentSortPriority(1);
    Atlas::Cloud Stars,Nebula,Mark;
    const FLinearColor Ice(.21,.79,1),Blue(.055,.26,1),White(.81,.94,1),Amber(1,.43,.08);
    FRandomStream Seed(1079);
    for (int I=0;I<6700;++I) {
        const double R=pow(Seed.FRand(),.78);
        double A=log(.12+R)*2.8+(I%4)*PI*.5+Atlas::Gaussian(Seed)*.143;
        if (I%7==0) A+=3*Seed.FRand();
        const FVector P(87*R*cos(A),87*R*sin(A),Atlas::Gaussian(Seed)*(1.7+5*exp(-R*10)));
        const float Light=1-FMath::SmoothStep(.65,1.,R);
        auto Tint=FMath::Lerp(White,I%3?Ice:Blue,float(FMath::SmoothStep(.06,.42,R)));
        Stars.Dot(P,.34+.66*Seed.FRand(),Tint*(Light*Seed.FRandRange(.12,.84)));
        if (I%5==0) Nebula.Dot(P,Seed.FRandRange(3,10),Tint*(Light*.18f));
    }
    for (int I=0;I<230;++I) {
        auto P=Atlas::Orbit(Seed.FRandRange(11,83),Seed.FRandRange(0,360));
        P.Z=5*Atlas::Gaussian(Seed);
        Stars.Dot(P,Seed.FRandRange(.6,1.35),I%9?Ice:White);
    }
    // Fine reference circles and short azimuth graduations.
    for (double R:{28.,55.,84.}) Nebula.Ring({},R,.32,Ice*.55f);
    for (int I=0;I<72;I++) {
        const FVector D=Atlas::Orbit(1,5*I),N=Atlas::Orbit(.23,5*I+90);
        const double R=I%6?82:79;
        Stars.Quad(D*R+N,D*R-N,D*84-N,D*84+N,Ice*.47f);
    }
    for (int I=0;I<3;++I) {
        auto P=SystemPosition(I);
        Stars.Dot(P,2.6,White);
        Nebula.Dot(P,8,Ice*.5f);
    }
    auto* Projector=Display(RootComponent);
    Projector->SetRelativeLocation(ShipDeck::Table);
    Atlas::Cloud Rays;
    for (int I=0;I<36;++I) {
        auto Start=Atlas::Orbit(5,I*10.)+FVector(0,0,2);
        auto End=Atlas::Orbit(I%3?30:58,I*10.,21)+FVector(0,0,43);
        auto Width=Atlas::Orbit(.28,I*10.+90);
        Rays.Quad(Start-Width,Start+Width,End+Width,End-Width,Ice*.16f);
    }
    Rays.Upload(Projector,0,1.5f);
    Stars.Upload(Hologram,0,10);
    Nebula.Upload(Hologram,1,1.45f);
    Mark.Dot({},3.2,Amber);
    Mark.Dot({},9,Amber*.2f);
    Mark.Ring({},5,.55,Amber);
    // Small lifted caret and stem identify the current system across the room.
    for (int I=0;I<45;++I) Mark.Dot({0,0,2+I*.32},.42,Amber*.45f);
    for (int I=0;I<4;++I) {
        auto A=Atlas::Orbit(5,90*I),B=Atlas::Orbit(5,90*I+90);
        for (int J=0;J<16;++J) {
            auto V=FMath::Lerp(A,B,J/16.);
            Mark.Dot({0,V.Y,21+V.X},.75,Amber);
        }
    }
    Mark.Upload(Locator,0,18);
    UpdateHologram();
}

void AOrbitalWorld::UpdateHologram()
{
    const FVector P=SystemPosition(Routes::Ports[CurrentPort].System);
    Locator->SetRelativeLocation(P);
    // Rotate in the tilted plane; keep the point sprites facing the observer.
    const double Time=GetWorld()->GetTimeSeconds();
    Hologram->SetRelativeRotation(FRotator(21,0,0).Quaternion()*FRotator(0,Time*2.7+116,0).Quaternion());
    auto* Controller=GetWorld()->GetFirstPlayerController();
    if (!Controller || !Controller->PlayerCameraManager) return;
    const auto View=Controller->PlayerCameraManager->GetCameraRotation().Quaternion();
    auto Right=View.GetRightVector(),Up=View.GetUpVector();
    Locator->SetWorldRotation(FRotator(0,View.Rotator().Yaw,0));
    for (auto* Mesh:{Hologram.Get(),Locator.Get()}) {
        for (int I=0;I<Mesh->GetNumSections();++I) {
            auto* Mat=CastChecked<UMaterialInstanceDynamic>(Mesh->GetMaterial(I));
            Mat->SetVectorParameterValue("RightAxis",FLinearColor(Right.X,Right.Y,Right.Z));
            Mat->SetVectorParameterValue("UpAxis",FLinearColor(Up.X,Up.Y,Up.Z));
        }
    }
}
