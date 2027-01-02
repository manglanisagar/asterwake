#include "OrbitalWorld.h"
#include "Trajectory.h"
#include "StarDust.h"
#include "ShipDeck.h"
#include "Materials/MaterialInstanceDynamic.h"

void AOrbitalWorld::BuildTransit()
{
    auto* Dust=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/Transit/M_TransitDust.M_TransitDust"));
    auto* Haze=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/Transit/M_Slipstream.M_Slipstream"));
    if (!ensure(Dust && Haze)) return;
    Stream=NewObject<UProceduralMeshComponent>(this);
    Stream->SetupAttachment(RootComponent);
    Stream->SetRelativeLocation(Transit::Eye);
    Stream->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Stream->SetCastShadow(false);
    Stream->SetVisibility(false);
    Stream->SetBoundsScale(2.f);
    Stream->RegisterComponent();

    // A volume of particles travels past the bow. Each quad stretches along
    // the flight axis. Perspective produces the radial motion and parallax.
    FRandomStream Random(716);
    TArray<FVector> Vertices;
    TArray<int32> Indices;
    TArray<FVector2D> UV,Seed,Axis;
    TArray<FLinearColor> Colors;
    for (int I=0;I<1500;++I) {
        const double A=Random.FRand()*2*PI;
        const double R=Random.FRandRange(.018,.42);
        const FVector2D Info(Random.FRand(),FMath::Square(Random.FRand()));
        const FVector2D Tangent(-sin(A),cos(A));
        const FVector P=FVector(Info.X,R*cos(A),R*sin(A))*100000.;
        auto Tint=I%9==0?FLinearColor(1,.68,.37):I%5==0?FLinearColor(.71,.9,1):FLinearColor(.19,.52,1);
        Tint*=.14+Info.Y*.86;
        const int First=Vertices.Num();
        for (FVector2D Corner : {FVector2D(0,0),FVector2D(1,0),FVector2D(1,1),FVector2D(0,1)}) {
            Vertices.Add(P+FVector(Corner.X,Tangent.X*Corner.Y,Tangent.Y*Corner.Y));
            UV.Add(Corner);
            Seed.Add(Info);
            Axis.Add(Tangent);
            Colors.Add(Tint);
        }
        Indices.Append({First,First+1,First+2,First,First+2,First+3});
    }
    StreamMaterial=UMaterialInstanceDynamic::Create(Dust,this);
    Stream->CreateMeshSection_LinearColor(0,Vertices,Indices,{},UV,Seed,Axis,{},Colors,{},false);
    Stream->SetMaterial(0,StreamMaterial);
    VeilMaterial=UMaterialInstanceDynamic::Create(Haze,this);
    Slipstream=AddMesh(TEXT("Slipstream"),Transit::Eye,FVector(3600),TEXT("/Engine/BasicShapes/Sphere.Sphere"),VeilMaterial,false);
    Slipstream->SetCastShadow(false);
    Slipstream->SetVisibility(false);

    // Layered emission at the six actual nozzle positions for the stern shot.
    Exhaust=NewObject<UProceduralMeshComponent>(this);
    Exhaust->SetupAttachment(RootComponent);
    Exhaust->SetRelativeLocation({0,0,ShipDeck::Height});
    Exhaust->SetCastShadow(false);
    Exhaust->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Exhaust->SetVisibility(false);
    Exhaust->SetBoundsScale(3);
    Exhaust->RegisterComponent();
    Atlas::Cloud Plasma;
    auto Jet=[&](FVector Nozzle,double Size) {
        Plasma.Dot(Nozzle,Size*4,FLinearColor(.025,.26,1)*.28f);
        Plasma.Dot(Nozzle,Size*1.65,FLinearColor(.15,.87,1));
        for (int I=0;I<24;++I) {
            float U=I/24.f;
            Plasma.Dot(Nozzle-FVector(U*Size*4,0,0),Size*(1-U*.6),
                FLinearColor(.16,.6,1)*(.33f*(1-U)));
        }
    };
    for (int Side : {-1,1}) {
        Jet({-3240,Side*954,186},150);
        for (int D : {-1,1}) Jet({-3085,Side*467,150+D*126},87);
    }
    Ignition=Plasma.Upload(Exhaust,0,0);
}

void AOrbitalWorld::SetTransit(int Tier,float Speed,float Distance)
{
    if (!Stream || !Slipstream) return;
    constexpr float Rate[]={.19f,.29f,.43f,.56f};
    constexpr float Trail[]={.03f,.14f,.46f,.85f};
    constexpr float Radiance[]={0,.055f,1.4f,2.6f};
    Warp=Speed;
    const float Travel=Distance*Rate[Tier];
    Stream->SetVisibility(Speed>0);
    Slipstream->SetVisibility(Speed>0 && Tier>0);
    StreamMaterial->SetVectorParameterValue("Drive",FLinearColor(Travel,Speed,Trail[Tier]));
    VeilMaterial->SetVectorParameterValue("Drive",FLinearColor(Travel,Speed*Speed,Radiance[Tier]));
}
