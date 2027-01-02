#include "StarChart.h"
#include "Voyage.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

namespace Atlas
{
const TCHAR* Galaxies[]={TEXT("Milky Way"),TEXT("Andromeda")};
const TCHAR* Systems[]={TEXT("Sol"),TEXT("Eos"),TEXT("Sable")};
constexpr double Distance=1470;
FVector Orbit(double R,double A,double Tilt=0)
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

double Gaussian(FRandomStream& Rand)
{
    return sqrt(-2*log(FMath::Max(1.e-6f,Rand.FRand())))*cos(2*PI*Rand.FRand());
}

void Galaxy(Cloud& Stars,Cloud& Mist,const FChartBody& Body)
{
    FRandomStream Rand(1924+Body.Id);
    auto Disk=Body.Id?FRotator(-15,48,19):FRotator(5,-21,-12);
    auto At=[&](double X,double Y,double Z){return Body.Position+Disk.RotateVector({X,Y,Z})*Body.Radius;};
    const FLinearColor Warm(1,.64,.34),Blue(.18,.45,1),Pink(.92,.27,.54);
    // Logarithmic arms surround a thicker elliptical core. Scatter increases
    // along each arm; the vertical distribution tapers off near the edge.
    for(int I=0;I<14500;++I) {
        double R=pow(Rand.FRand(),.86);
        int Arms=Body.Id?2:4;
        double Arm=2*PI*(I%Arms)/Arms+log(.12+R)*(Body.Id?-3.5:2.8)+Body.Id;
        double A=Arm+Gaussian(Rand)*(.11+.09*R)+(I%7==0?4*Rand.FRand():0);
        double Z=Gaussian(Rand)*(.023+.096*exp(-R*7));
        auto P=At(R*cos(A),R*sin(A),Z);
        auto Tint=FMath::Lerp(Warm,I%11?Blue:Pink,float(FMath::Clamp(1.9*R,0.,1.)));
        float Fade=1-FMath::SmoothStep(.59,1.,R);
        if (I%5==0) Mist.Dot(P,6+Rand.FRand()*19,Tint*(.19f*Fade));
        else Stars.Dot(P,.67+Rand.FRand()*1.85,Tint*(.13f+Rand.FRand()*.85f)*Fade);
    }
    for (int I=0;I<630;++I) {
        auto P=At(.115*Gaussian(Rand),.18*Gaussian(Rand),.058*Gaussian(Rand));
        Mist.Dot(P,23,Warm*.18);
    }
    for (int I=0;I<1100;++I) {
        auto P=At(.56*Gaussian(Rand),.61*Gaussian(Rand),.095*Gaussian(Rand));
        Mist.Dot(P,28,Blue*.026f);
        Stars.Dot(P,1+Rand.FRand()*2.2,(I%8?Blue:Pink)*.23f);
    }
    Stars.Dot(Body.Position,12,FLinearColor(1,.92,.78));
    Stars.Dot(Body.Position,55,Warm*.22);
}
}

AStarChart::AStarChart()
{
    auto* Camera=GetCameraComponent();
    Camera->SetFieldOfView(54);
    Camera->bConstrainAspectRatio=false;
    Map=CreateDefaultSubobject<USceneComponent>(TEXT("ChartRoot"));
    Map->SetupAttachment(RootComponent);
    Particles=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("ChartLight"));
    Particles->SetupAttachment(Map);
    Background=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("DeepField"));
    Background->SetupAttachment(RootComponent);
    for (auto* Mesh : {Particles.Get(),Background.Get()}) {
        Mesh->SetCastShadow(false);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetBoundsScale(2);
    }
}

void AStarChart::Open(int Orbit)
{
    HomePort=Orbit;
    Atlas::Cloud Stars;
    FRandomStream Rand(301);
    for(int I=0;I<5200;++I) {
        double X=Rand.FRandRange(2400,4800);
        double Y=Rand.FRandRange(-.74,.74),Z=Rand.FRandRange(-.57,.57);
        auto Tint=I%6?FLinearColor(.44,.71,1):FLinearColor(1,.75,.48);
        Stars.Dot({X,X*Y,X*Z},X*(.00053+pow(Rand.FRand(),5)*.0011),Tint*(.12+Rand.FRand()*.64));
    }
    Stars.Upload(Background,0,3.8f);
    Populate(EChartScale::System,Routes::Ports[Orbit].System,Routes::Primary(Orbit));
}

int AStarChart::Find(int Id) const
{
    return Bodies.IndexOfByPredicate([Id](const auto& B){return B.Id==Id;});
}
int AStarChart::Destination() const
{
    return Scale>=EChartScale::System?Bodies[Focus].Id:INDEX_NONE;
}
bool AStarChart::Inside(int Port,int Index) const
{
    auto& P=Routes::Ports[Port];
    int Id=Bodies[Index].Id;
    switch (Scale) {
    case EChartScale::Galaxy: return Id==P.Galaxy;
    case EChartScale::Cluster: return Id==P.System;
    case EChartScale::System: return Id==Routes::Primary(Port);
    default: return Id==Port;
    }
}
FString AStarChart::Title() const
{
    switch (Scale) {
    case EChartScale::Galaxy:return TEXT("Local Group");
    case EChartScale::Cluster:return Atlas::Galaxies[Group];
    case EChartScale::System:return FString(Atlas::Systems[Group])+TEXT(" system");
    default:return Routes::Ports[Group].Name;
    }
}
FString AStarChart::Context() const
{
    switch (Scale) {
    case EChartScale::Galaxy:return TEXT("GALAXIES");
    case EChartScale::Cluster:return TEXT("LOCAL CLUSTER");
    case EChartScale::System:return TEXT("STAR SYSTEM");
    default:return TEXT("PLANET & MOONS");
    }
}

TArray<FString> AStarChart::Children() const
{
    TArray<FString> List;
    const int Id=Bodies[Focus].Id;
    for (const auto& P:Routes::Ports) {
        if (Scale==EChartScale::Galaxy && P.Galaxy==Id) List.AddUnique(Atlas::Systems[P.System]);
        if (Scale==EChartScale::Cluster && P.System==Id && P.Parent<0) List.Add(P.Name);
        if (Scale>=EChartScale::System && P.Parent==Id) List.Add(P.Name);
    }
    return List;
}

void AStarChart::Populate(EChartScale Level,int GroupId,int Select)
{
    ClearScene();
    Scale=Level;
    Group=GroupId;
    Bodies.Reset();
    if (Scale==EChartScale::Galaxy) {
        Bodies.Add({0,Atlas::Galaxies[0],TEXT("Barred spiral"),{-50,-200,-27},196});
        Bodies.Add({1,Atlas::Galaxies[1],TEXT("Spiral galaxy"),{121,229,47},214});
    } else if (Scale==EChartScale::Cluster) {
        if (!Group) {
            Bodies.Add({0,TEXT("Sol"),TEXT("Yellow dwarf"),{-116,-171,8},32});
            Bodies.Add({1,TEXT("Eos"),TEXT("Blue-white star"),{147,212,21},40});
        } else Bodies.Add({2,TEXT("Sable"),TEXT("Orange dwarf"),{0,0,0},46});
    } else if (Scale==EChartScale::System) {
        // Orbit order is physical; the display compresses radii and distances
        // independently. These phases are an authored layout, not an ephemeris.
        auto Planet=[&](int Id,double R,double A,double Size,double Incline) {
            if (Routes::Ports[Id].System==Group)
                Bodies.Add({Id,Routes::Ports[Id].Name,TEXT("Planet"),Atlas::Orbit(R,A,Incline),Size});
        };
        Planet(5,91,17,10,7);
        Planet(6,129,147,16,3.4);
        Planet(0,175,-43,22,0);
        Planet(2,220,212,17,1.85);
        Planet(7,277,69,36,1.3);
        Planet(8,327,-126,32,2.5);
        Planet(9,375,158,25,.8);
        Planet(10,422,7,24,1.8);
        Planet(3,277,-34,68,6);
        Planet(4,295,29,85,5);
    } else {
        bool HasMoons=false;
        for(auto& P : Routes::Ports) HasMoons|=P.Parent==Group;
        Bodies.Add({Group,Routes::Ports[Group].Name,TEXT("Planet"),FVector::ZeroVector,
            HasMoons?129.:Group==8?123.:178.});
        for (int I=0; I<UE_ARRAY_COUNT(Routes::Ports); ++I) {
            if (Routes::Ports[I].Parent==Group)
                Bodies.Add({I,Routes::Ports[I].Name,TEXT("Moon"),
                    Atlas::Orbit(I==11?235:338,I==12?201:19,5),I==1?37.:I==11?21.:15.});
        }
    }
    Focus=FMath::Max(0,Find(Select));
    ResetView();
    BuildScene();
}

void AStarChart::ClearScene()
{
    for (auto S : Spheres) S->DestroyComponent();
    Spheres.Reset();
    Dust.Reset();
    Surfaces.Reset();
    Particles->ClearAllMeshSections();
}

void AStarChart::Globe(const FVector& P,double Size,int Port)
{
    auto* Shape=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/ThirdParty/Earth16K/SM_EarthSurface.SM_EarthSurface"));
    auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/Atlas/M_Globe.M_Globe"));
    auto* Mat=UMaterialInstanceDynamic::Create(Base,this);
    const bool Star=Port<0;
    if (!Star) Surfaces.Add(Mat);
    const auto Path=Star?FString(TEXT("/Game/Materials/Atlas/T_Sun.T_Sun")):Routes::SurfacePath(Port);
    Mat->SetTextureParameterValue("Day",LoadObject<UTexture2D>(nullptr,*Path));
    const bool Moon=Port==11 || Port==12;
    bool Air=!Star && !Routes::Airless(Port);
    auto Tint=Star?(Port==-2?FLinearColor(.36,.89,3.5):Port==-3?FLinearColor(1,.56,.22):FLinearColor(1,.95,.69)):
        Moon?FLinearColor(.63,.49,.41):FLinearColor::White;
    Mat->SetVectorParameterValue("Tone",Tint);
    Mat->SetVectorParameterValue("Air",Air?(Port==2?FLinearColor(.57,.17,.06):FLinearColor(.065,.32,.85)):FLinearColor(.022,.028,.04));
    Mat->SetVectorParameterValue("Modes",FLinearColor(Port==0?.68:Port==3?.47:0,Star?1:0,0));
    Mat->SetVectorParameterValue("Key",FLinearColor(-.43,-.71,.62));
    auto* Mesh=NewObject<UStaticMeshComponent>(this);
    Mesh->SetupAttachment(Map);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetCastShadow(false);
    Mesh->SetStaticMesh(Shape);
    Mesh->SetMaterial(0,Mat);
    Mesh->SetRelativeLocation(P);
    Mesh->SetRelativeRotation(FRotator(0,100+Port*17,Port==8?24:0));
    Mesh->SetRelativeScale3D((Moon?FVector(.82,1.23,.73):FVector::OneVector)*(Size/Shape->GetBounds().SphereRadius));
    Mesh->RegisterComponent();
    Spheres.Add(Mesh);
}

void AStarChart::BuildScene()
{
    Atlas::Cloud Stars,Mist;
    FRandomStream Rand(326+Group);
    const FLinearColor Ice(.26,.61,1),Amber(1,.58,.23);
    auto Sun=[&](const FVector& P,double R,int Id) {
        Globe(P,R,-1-Id);
        auto Color=Id==1?Ice:Amber;
        Stars.Dot(P,1.8*R,Color);
        Mist.Dot(P,3.8*R,Color*.45f);
        Mist.Dot(P,7*R,Color*.1f);
    };
    if (Scale==EChartScale::Galaxy) {
        for (const auto& B:Bodies) Atlas::Galaxy(Stars,Mist,B);
    } else if (Scale==EChartScale::Cluster) {
        for (int I=0;I<2800;++I) {
            double Y=Rand.FRandRange(-660,660);
            FVector P(140*Atlas::Gaussian(Rand),Y,Y*.21+50*Atlas::Gaussian(Rand));
            auto Tint=I%5?Ice:Amber;
            Stars.Dot(P,1+Rand.FRand()*2.3,Tint*Rand.FRandRange(.05,.42));
            if (!(I%7)) Mist.Dot(P,40+Rand.FRand()*80,Tint*.019f);
        }
        for (auto& B:Bodies) {
            Sun(B.Position,B.Radius,B.Id);
            for (int I=1;I<=4;++I) Mist.Ring(B.Position,46*I+26,1.6,Ice*.26f);
        }
    } else {
        if (Scale==EChartScale::System) {
            Sun(FVector::ZeroVector,StarRadius(),Group);
            if (!Group) for (int I=0;I<1340;++I) {
                auto P=Atlas::Orbit(247+4*Atlas::Gaussian(Rand),Rand.FRand()*360,1.4);
                P.Z+=2*Atlas::Gaussian(Rand);
                Stars.Dot(P,Rand.FRandRange(.7,2.1),FLinearColor(.35,.28,.26)*Rand.FRand());
            }
        }
        for (auto& B:Bodies) {
            Globe(B.Position,B.Radius,B.Id);
            if (!B.Position.IsZero()) {
                // Recover the plane from the node since all orbits share the Y axis.
                double Tilt=FMath::RadiansToDegrees(atan(B.Position.Z/B.Position.X));
                Mist.Ring({},B.Position.Size(),1.65,FLinearColor(.135,.33,.51),Tilt);
            }
            if (B.Id==8) {
                for (int I=0;I<92;++I) {
                    if ((I>=58 && I<=63) || I==85) continue;
                    auto C=FLinearColor(.88,.73,.52)*Rand.FRandRange(.27,.72)*(I<19?.29:1.);
                    Mist.Ring(B.Position,B.Radius*(1.22+I*.011),B.Radius*.011,C,-14);
                }
            }
        }
    }
    if (!Stars.Positions.IsEmpty()) Dust.Add(Stars.Upload(Particles,0,6));
    if (!Mist.Positions.IsEmpty()) Dust.Add(Mist.Upload(Particles,Dust.Num(),Scale==EChartScale::Galaxy?.64f:2.1f));
}

void AStarChart::ResetView()
{
    Pitch=Scale==EChartScale::System?34:Scale==EChartScale::Planet?24:32;
    Yaw=0;
    Magnification=ZoomNow=InitialScale=Ease=1;
    Pan=Anchor=FVector::ZeroVector;
}

void AStarChart::Advance(float Delta)
{
    auto* PC=UGameplayStatics::GetPlayerController(this,0);
    int X=0,Y=0;
    if (!PC) return;
    PC->GetViewportSize(X,Y);
    FVector2D A,B;
    auto Origin=GetActorLocation()+FVector(Atlas::Distance,0,0);
    if (!X || !Y || !PC->ProjectWorldLocationToScreen(Origin,A) ||
        !PC->ProjectWorldLocationToScreen(Origin+FVector(0,100,0),B) || (B-A).Size()<1) return;
    const double Unit=100*FMath::Min(X/1280.,Y/720.)/(B-A).Size();
    Delta=FMath::Clamp(Delta,0.f,.05f);
    Ease=FMath::Min(1.f,Ease+Delta*2.4f);
    float T=FMath::SmoothStep(0.f,1.f,Ease);
    ZoomNow=FMath::FInterpTo(ZoomNow,Magnification,Delta,10);
    auto Target=Bodies[Focus].Position*FMath::SmoothStep(1.f,1.65f,Magnification);
    Pan=FMath::VInterpTo(Pan,Target,Delta,8);
    const FQuat Rotation=FRotator(Pitch,0,0).Quaternion()*FRotator(0,Yaw,0).Quaternion();
    const double Size=.925*Unit*ZoomNow*FMath::Lerp(InitialScale,1.f,T);
    FVector Offset=FVector(Atlas::Distance,-166*Unit,0)+Anchor*(1-T)-Rotation.RotateVector(Pan)*Size;
    Map->SetRelativeTransform(FTransform(Rotation,Offset,FVector(Size)));
    Background->SetRelativeLocation(FVector(0,22*sin(FMath::DegreesToRadians(Yaw)),(Pitch-32)*.65));
    for (auto M : Dust) {
        M->SetVectorParameterValue("RightAxis",FLinearColor(0,Size,0));
        M->SetVectorParameterValue("UpAxis",FLinearColor(0,0,Size));
    }
    // The direction to the central star follows the orbital plane. Keep a
    // soft fill on the near side so crescent phases remain identifiable.
    if (Scale==EChartScale::System) {
        for (int I=0;I<Bodies.Num();++I) {
            auto Key=Rotation.RotateVector(-Bodies[I].Position.GetSafeNormal())+FVector(-.58,0,.33);
            Surfaces[I]->SetVectorParameterValue("Key",FLinearColor(Key.X,Key.Y,Key.Z));
        }
    }
    for (auto Mesh:Spheres) Mesh->AddLocalRotation(FRotator(0,Delta*3,0));
}

FVector AStarChart::Center(int Index) const
{
    return Map->GetComponentTransform().TransformPosition(Bodies[Index].Position);
}
double AStarChart::Radius(int Index) const
{
    return Map->GetComponentScale().X*Bodies[Index].Radius;
}

void AStarChart::RotateBy(FVector2D Fraction)
{
    Yaw=FMath::UnwindDegrees(Yaw-Fraction.X*230);
    Pitch=FMath::Clamp(Pitch+Fraction.Y*136,7.,83.);
}

void AStarChart::Enter()
{
    if (!CanEnter()) return;
    int Next=Bodies[Focus].Id;
    bool Home=Inside(HomePort,Focus);
    int Select=Home?(Scale==EChartScale::Galaxy?Routes::Ports[HomePort].System:
        Scale==EChartScale::Cluster?Routes::Primary(HomePort):HomePort):INDEX_NONE;
    auto From=Center(Focus)-GetActorLocation()-FVector(Atlas::Distance,0,0);
    Populate(EChartScale(int(Scale)+1),Next,Select);
    Anchor=FVector(0,From.Y,From.Z)*.65;
    InitialScale=.35f;
    Ease=0;
    LastJump=FPlatformTime::Seconds();
}

void AStarChart::Ascend()
{
    if (Scale==EChartScale::Galaxy) return;
    int Parent=0;
    if (Scale==EChartScale::Planet) Parent=Routes::Ports[Group].System;
    if (Scale==EChartScale::System) Parent=Routes::Ports[Bodies[0].Id].Galaxy;
    Populate(EChartScale(int(Scale)-1),Parent,Group);
    InitialScale=1.42f;
    Ease=0;
    LastJump=FPlatformTime::Seconds();
}

void AStarChart::Zoom(float Steps)
{
    if (FPlatformTime::Seconds()-LastJump<.32) return;
    Magnification*=FMath::Pow(1.27f,FMath::Clamp(Steps,-2.f,2.f));
    if (Magnification>1.58f && CanEnter()) Enter();
    else if (Magnification<.91f && Scale!=EChartScale::Galaxy) Ascend();
    else Magnification=FMath::Clamp(Magnification,.91f,1.66f);
}
