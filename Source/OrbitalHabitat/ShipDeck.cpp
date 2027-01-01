#include "ShipDeck.h"
#include "OrbitalWorld.h"
#include "OrbitalCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "ProceduralMeshComponent.h"
#include "Components/BoxComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

namespace
{
enum Finish { Ink, Steel, Pearl, Tile, Rust, Moss, Leaf, Blue, Amber, Mint, Ice, Red, Count };
const FLinearColor Paint[] = {
    {.018,.029,.047}, {.12,.17,.22}, {.68,.74,.76}, {.23,.29,.34},
    {.75,.16,.035}, {.03,.21,.09}, {.23,.56,.12},
    {.04,3,7}, {8,2,.18}, {.1,6,3}, {6,7,8}, {8,.1,.04}
};

struct Geometry
{
    TArray<FVector> Points, Normals;
    TArray<int32> Indices;
    TArray<FVector2D> UV;

    void Face(TConstArrayView<FVector> Ring)
    {
        const int32 Begin = Points.Num();
        const FVector N = FVector::CrossProduct(Ring[1]-Ring[0], Ring[2]-Ring[0]).GetSafeNormal();
        for (int32 I=0; I<Ring.Num(); ++I) {
            Points.Add(Ring[I]);
            Normals.Add(N);
            const auto& V=Ring[I];
            const auto Abs=N.GetAbs();
            const auto Plane=Abs.Z>=Abs.X && Abs.Z>=Abs.Y ? FVector2D(V.X,V.Y):
                Abs.X>Abs.Y?FVector2D(V.Y,V.Z):FVector2D(V.X,V.Z);
            UV.Add(Plane/109.);
            if (I>=2) Indices.Append({Begin, Begin+I, Begin+I-1});
        }
    }

    void Ellipsoid(FVector Center,FVector Radius) {
        auto Point=[&](int L,int J) {
            double A=L*PI/16,B=J*PI/16;
            return Center+FVector(Radius.X*cos(A)*cos(B),Radius.Y*cos(A)*sin(B),Radius.Z*sin(A));
        };
        for (int L=-8; L<8; ++L) for (int J=0; J<32; ++J) {
            FVector Quad[]={Point(L,J),Point(L,J+1),Point(L+1,J+1),Point(L+1,J)};
            if (L==-8) Face(MakeArrayView(Quad+1,3));
            else Face(MakeArrayView(Quad,L==7?3:4));
        }
    }

    // Extrude a chamfered panel or round tank along its local Z axis.
    void Part(FVector P, FVector Size, FRotator R, bool Round)
    {
        const FVector H = Size*.5;
        const double C = FMath::Min(6., .22*FMath::Min(H.X,H.Y));
        TArray<FVector> Rim;
        if (Round) {
            for (int I=0; I<32; ++I)
                Rim.Add(FVector(H.X*cos(I*PI/16), H.Y*sin(I*PI/16), H.Z));
        } else {
            Rim = {{H.X-C,H.Y,H.Z},{-H.X+C,H.Y,H.Z},{-H.X,H.Y-C,H.Z},{-H.X,-H.Y+C,H.Z},
                   {-H.X+C,-H.Y,H.Z},{H.X-C,-H.Y,H.Z},{H.X,-H.Y+C,H.Z},{H.X,H.Y-C,H.Z}};
        }
        // Narrow bevels catch the strip lights along exposed edges.
        const double B=FMath::Min(1.3,H.GetMin()*.16);
        TArray<FVector> Top, Upper, Lower, Base;
        for (const FVector& V : Rim) {
            const double X=V.X*(H.X-B)/H.X, Y=V.Y*(H.Y-B)/H.Y;
            Top.Add(P+R.RotateVector(FVector(X,Y,H.Z)));
            Upper.Add(P+R.RotateVector(FVector(V.X,V.Y,H.Z-B)));
            Lower.Add(P+R.RotateVector(FVector(V.X,V.Y,-H.Z+B)));
            Base.Add(P+R.RotateVector(FVector(X,Y,-H.Z)));
        }
        auto Join=[&](const TArray<FVector>& A,const TArray<FVector>& Z) {
            for (int I=0; I<A.Num(); ++I) {
                const int J=(I+1)%A.Num();
                FVector Side[] = {A[I],A[J],Z[J],Z[I]};
                Face(Side);
            }
        };
        Face(Top);
        if (B>.42) {
            Join(Base,Lower); Join(Lower,Upper); Join(Upper,Top);
        } else Join(Base,Top);
        Algo::Reverse(Base);
        Face(Base);
    }
};

struct Fabricator
{
    AActor* Owner;
    USceneComponent* Parent;
    UMaterialInstanceDynamic* Materials[Count];
    Geometry Parts[Count];
    FVector Origin = FVector::ZeroVector;
    UMaterialInterface* FontMaterial;

    template<typename T> T* Component(FVector P)
    {
        auto* C=NewObject<T>(Owner);
        C->SetupAttachment(Parent);
        C->SetRelativeLocation(P);
        Owner->AddInstanceComponent(C);
        return C;
    }

    void Solid(FVector P, FVector Size)
    {
        auto* Box=Component<UBoxComponent>(Origin+P);
        Box->InitBoxExtent(Size*.5);
        Box->SetCollisionProfileName(TEXT("BlockAll"));
        Box->SetGenerateOverlapEvents(false);
        Box->RegisterComponent();
    }

    void Add(Finish M, FVector P, FVector Size, bool Block=false, FRotator R=FRotator::ZeroRotator, bool Round=false)
    {
        Parts[M].Part(Origin+P,Size,R,Round);
        if (Block) Solid(P,Size);
    }

    void Drum(Finish M, FVector P, double D, double H, bool Block=false)
    {
        Add(M,P,{D,D,H},Block,FRotator::ZeroRotator,true);
    }

    void Label(FVector P, double Yaw, double Size, FString Text)
    {
        // Backlight the placard so the room name stays legible with cabin lights off.
        const FRotator Facing(0,Yaw,0);
        const double Width = Size*(.65*Text.Len()+1);
        Add(Ice,P-Facing.Vector()*1.25,{1.5,Width,Size*1.32},false,Facing);
        auto* T=Component<UTextRenderComponent>(Origin+P);
        T->SetTextRenderColor(FColor::Black);
        T->SetRelativeRotation(Facing);
        T->SetHorizontalAlignment(EHTA_Center);
        T->SetVerticalAlignment(EVRTA_TextCenter);
        T->SetText(FText::FromString(Text));
        T->SetWorldSize(Size);
        if (FontMaterial) T->SetTextMaterial(FontMaterial);
        T->SetCastShadow(false);
        T->RegisterComponent();
    }

    void Flush()
    {
        auto* Mesh=Component<UProceduralMeshComponent>(FVector::ZeroVector);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetGenerateOverlapEvents(false);
        int Section=0;
        for (int I=0; I<Count; ++I) {
            auto& G=Parts[I];
            if (!G.Points.Num()) continue;
            Mesh->CreateMeshSection_LinearColor(Section,G.Points,G.Indices,G.Normals,G.UV,{},{},false);
            Mesh->SetMaterial(Section++,Materials[I]);
            G=Geometry();
        }
        Mesh->RegisterComponent();
    }

    // Both axes use the same pressure frame, with the clear opening centred on P.
    void Frame(FVector P, bool Across, Finish Trim, FString Front, FString Back)
    {
        auto Beam=[&](Finish M,double U,double Z,double W,double H,double D) {
            Add(M,P+FVector(Across?0:U,Across?U:0,Z),Across?FVector(D,W,H):FVector(W,D,H));
        };
        for (int S : {-1,1}) {
            Beam(Steel,S*110,120,28,240,48);
            Beam(Trim,S*107,142,4,135,50);
            Beam(Ink,S*110,28,32,56,54);
        }
        Beam(Ink,0,268,248,64,48);
        Beam(Trim,0,239,182,4,50);
        FVector Offset=Across?FVector(26,0,266):FVector(0,26,266);
        Label(P+Offset,Across?0:90,23,Front);
        Offset.Z=0;
        Label(P-Offset+FVector(0,0,266),Across?180:-90,23,Back);
    }

    void Console(FVector P, Finish Accent)
    {
        Add(Ink,P+FVector(0,0,48),{64,148,96},true);
        Add(Steel,P+FVector(0,0,96),{78,156,9});
        for (int D : {-1,1}) {
            Add(Tile,P+FVector(-11,D*75,68),{36,7,46});
            for (int J=0; J<6; ++J) Add(Ink,P+FVector(-11,D*79,55+J*5),{24,3,2});
            Drum(D==1?Rust:Mint,P+FVector(2,D*59,105),8,9);
        }
        Add(Ink,P+FVector(26,0,126),{10,148,60},false,FRotator(-12,0,0));
        for (int I=-1; I<=1; ++I) {
            Add(Steel,P+FVector(19,I*47,126),{3,44,51},false,FRotator(-12,0,0));
            for (int J=0; J<8; ++J) {
                double H=6+(J*13+I*I*7)%28;
                Add(Accent,P+FVector(12+.1*H,I*47-17+5*J,110+H*.5),{1,3,H},false,FRotator(-12,0,0));
                Add(J%3?Tile:Ice,P+FVector(-19,I*47-17+5*J,102),{14,3,2});
            }
        }
    }
};
}

void AOrbitalWorld::BuildDeck(UMaterialInterface* Base)
{
    using namespace ShipDeck;
    if (auto* FinishMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/M_Deck.M_Deck")))
        Base=FinishMaterial;
    auto* Deck=NewObject<USceneComponent>(this);
    Deck->SetupAttachment(RootComponent);
    Deck->SetRelativeLocation({0,0,Height});
    AddInstanceComponent(Deck);
    Deck->RegisterComponent();
    Fabricator F{};
    F.Owner=this;
    F.FontMaterial=SignMaterial;
    F.Parent=Deck;
    for (int I=0; I<Count; ++I) {
        auto* M=UMaterialInstanceDynamic::Create(Base,this);
        M->SetVectorParameterValue("BaseColor",I<Blue?Paint[I]:FLinearColor::Black);
        M->SetVectorParameterValue("Emission",I<Blue?FLinearColor::Black:Paint[I]*4.f);
        M->SetScalarParameterValue("Metallic",I==Steel?.65:.16);
        M->SetScalarParameterValue("Roughness",I==Tile?.64:.79);
        F.Materials[I]=M;
    }
    auto Light=[&](FVector P,FLinearColor Color,float Power,float Radius=570) {
        auto* L=F.Component<UPointLightComponent>(F.Origin+P);
        L->SetIntensityUnits(ELightUnits::Lumens);
        L->SetIntensity(Power*3.2f);
        L->SetAttenuationRadius(Radius);
        L->SetLightColor(Color);
        L->SetCastShadows(false);
        L->RegisterComponent();
        Lights.Add(L);
    };
    const FLinearColor Cool(.66,.83,1), Warm(1,.64,.36);
    auto Shell=[&](int Width,int Depth) {
        F.Add(Ink,{0,0,-11},{Width,Depth,20});
        F.Solid({0,0,-10},{Width,Depth,20});
        F.Add(Ink,{0,0,310},{Width,Depth,20},true);
        for (int X=100-Width/2; X<Width/2; X+=200) {
            for (int Y=50-Depth/2; Y<Depth/2; Y+=100) {
                F.Add(Tile,{X,Y,-1},{198,98,2});
                for (int S : {-1,1}) {
                    F.Add(Steel,{X+S*86,Y,.13},{4,71,.22});
                    F.Add(Ink,{X+S*86,Y+S*31,.29},{4,8,.17});
                }
                if ((X+Y)%3==0) {
                    F.Add(Steel,{X,Y,.13},{64,48,.24});
                    F.Add(Tile,{X,Y,.32},{60,45,.13});
                    F.Add(Ink,{X+21,Y,.47},{6,18,.14});
                }
            }
            for (int Y=100-Depth/2; Y<Depth/2; Y+=200) {
                F.Add(Steel,{X,Y,298},{196,196,5});
                F.Add(Ink,{X,Y,292},{156,30,8});
                F.Add(Ice,{X,Y,287},{135,12,3});
            }
        }
    };
    // Three junctions and a continuous central runway.
    Shell(3000,400);
    for (int X=-1400; X<1500; X+=200) {
        for (int S : {-1,1}) {
            // Recessed conduit trays, lid fasteners and amber service tabs.
            F.Add(Steel,{X,S*179,6},{198,28,12});
            F.Add(Ink,{X,S*178,16},{195,17,9});
            for (int J=0; J<5; ++J)
                F.Add(Tile,{X-80+40*J,S*178,16},{4,21,13});
            for (int Z : {260,273})
                F.Add(Steel,{X,S*108,Z},{9,9,200},false,FRotator(90,0,0),true);
            F.Add(Ink,{X,S*107,267},{12,16,27});
            F.Add(Ink,{X,S*144,1},{198,17,1});
            F.Add(Blue,{X,S*144,2},{174,3,1});
            F.Add(Pearl,{X,S*166,266},{196,94,12},false,FRotator(0,0,S*43));
            F.Add(Steel,{X,S*120,292},{197,18,18});
        }
        if (X%400==0) Light({X,0,244},Cool,1150,445);
    }
    const TCHAR* Names[] = {TEXT("FREIGHT"),TEXT("CREW LIFT"),TEXT("MEDICAL"),TEXT("DRONES"),TEXT("MESS"),TEXT("HYDROPONICS")};
    const Finish Bands[] = {Amber,Blue,Red,Amber,Ice,Mint};
    for (int S : {-1,1}) for (int I=0; I<3; ++I) {
        int X=(I-1)*1000, K=I+(S==1?3:0);
        for (int D : {-1,1}) {
            F.Add(Ink,{X+D*300,S*200,150},{400,28,300},true);
            for (int J=0; J<3; ++J) {
                int U=X+D*(188+J*124);
                F.Add(Pearl,{U,S*200,151},{120,36,214});
                for (int A : {-1,1}) {
                    F.Add(Tile,{U+A*49,S*200,167},{2,37,92});
                    for (int Z : {132,203})
                        F.Add(Steel,{U+A*43,S*200,Z},{4,38,4});
                }
                if (J==1) {
                    F.Add(Ink,{U,S*180,157},{66,7,41});
                    F.Add(Steel,{U,S*175,159},{59,5,33});
                    for (int H=0; H<6; ++H)
                        F.Add(H<4?Bands[K]:Ink,{U-21+H*8,S*171,154},{5,4,9+H});
                    F.Add(Rust,{U+28,S*176,134},{19,5,5});
                }
                F.Add(Steel,{U,S*200,96},{120,38,32});
                F.Add(Bands[K],{U,S*200,113},{118,39,3});
                for (int N=0; N<5; ++N) F.Add(Ink,{U+N*10-20,S*200,230},{5,38,17});
            }
            F.Add(Steel,{X+D*483,S*176,149},{30,50,298});
            F.Add(Ice,{X+D*483,S*150,169},{7,4,127});
        }
        F.Frame({X,S*200,0},false,Bands[K],S<0?Names[K]:TEXT("TRANSIT"),S>0?Names[K]:TEXT("TRANSIT"));
    }
    F.Flush();
    // End bulkheads seal the full width of the side bays.
    for (int S : {-1,1}) {
        for (int D : {-1,1})
            F.Add(Steel,{S*1500,D*650,150},{28,1100,300},true);
        F.Frame({S*1500,0,0},true,S>0?Blue:Amber,
            S>0?TEXT("TRANSIT"):TEXT("ENGINEERING"),S>0?TEXT("BRIDGE"):TEXT("TRANSIT"));
    }
    F.Flush();
    for (int S : {-1,1}) {
        FVector P(S*1500,0,Height+118);
        F.Parent=RootComponent;
        auto* Door=F.Component<USceneComponent>(P);
        Door->RegisterComponent();
        Hatches.Add({Door,P});
        F.Parent=Door;
        F.Add(Ink,{0,0,0},{16,198,236},true);
        for (int D : {-1,1}) {
            F.Add(Pearl,{0,D*48,10},{19,88,202});
            F.Add(Steel,{0,D*48,18},{22,89,41});
            F.Add(S>0?Blue:Amber,{0,D*49,18},{24,64,4});
        }
        F.Flush();
    }
    F.Parent=Deck;
    for (int S : {-1,1}) for (int I=0; I<3; ++I) {
        const int K=I+(S>0?3:0);
        F.Origin={(I-1)*1000,S*700,0};
        Shell(1000,1000);
        F.Add(Ink,{0,S*500,150},{1000,24,300},true);
        for (int X=-400; X<=400; X+=200) {
            F.Add(Pearl,{X,S*484,146},{196,12,228});
            F.Add(Steel,{X,S*475,163},{198,9,65});
            F.Add(Bands[K],{X,S*469,127},{192,4,4});
            F.Add(Steel,{X+97,S*460,150},{12,58,300});
        }
        F.Label({0,S*468,164},-S*90,29,Names[K]);
        if (I<2) {
            for (int D : {-1,1}) {
                F.Add(Steel,{500,D*300,150},{30,400,300},true);
                F.Add(Tile,{500,D*300,148},{36,349,212});
                F.Add(Ink,{500,D*300,94},{40,349,22});
            }
            F.Frame({500,0,0},true,Bands[K],Names[K],Names[K+1]);
        }
        for (int D : {-1,1}) {
            Light({D*237,0,235},K==4||K==0?Warm:Cool,1950,620);
            F.Add(Bands[K],{D*115,-S*308,1},{5,368,1});
            F.Add(Bands[K],{D*310,90,1},{370,4,1});
            const int X=D*277;
            switch(K) {
            case 0: // Stacked cargo pallets
                for (int A : {-1,1}) {
                    F.Add(Steel,{D*435,A*235,145},{15,250,290});
                    for (int Z=20; Z<=260; Z+=41)
                        F.Add(Rust,{D*425,A*235,Z},{9,244,7});
                }
                for (int Y : {-260,250}) {
                    F.Add(Ink,{X,Y,11},{290,252,22},true);
                    for (int J=0; J<(Y*D>0?4:2); ++J) {
                        int U=X+(J%2?68:-68), Z=81+119*(J/2);
                        F.Add(J==1?Rust:Tile,{U,Y,Z},{130,204,117},true);
                        for (int T : {-1,1}) {
                            F.Add(Ink,{U+T*44,Y,Z},{16,209,121});
                            F.Add(Pearl,{U,Y+T*103,Z},{46,3,25});
                            for (int Bar=0; Bar<9; ++Bar)
                                F.Add(Ink,{U-17+4*Bar,Y+T*105,Z},{1+Bar%3,2,13});
                        }
                    }
                }
                break;
            case 1: // Berths and lockers around the lift landing
                for (int A : {-1,1}) F.Add(Steel,{X+A*105,-266,127},{9,126,249});
                F.Add(Ink,{X,-266,254},{223,128,16});
                for (int Z : {119,231}) {
                    F.Add(Steel,{X+71,-305,Z},{51,13,11});
                    F.Add(Amber,{X+71,-298,Z},{45,4,5});
                }
                for (int Z=24; Z<163; Z+=34) F.Add(Steel,{X-69,-196,Z},{51,8,6});
                for (int Z : {41,151}) {
                    F.Add(Ink,{X,-266,Z},{212,125,32},true);
                    F.Add(Pearl,{X,-266,Z+22},{208,119,17});
                    F.Add(Tile,{X-36,-266,Z+33},{131,118,9});
                    F.Add(Pearl,{X+71,-266,Z+36},{49,81,15});
                    F.Add(Blue,{X,-202,Z},{161,2,3});
                }
                for (int J=0; J<4; ++J) {
                    int U=D*(167+J*81);
                    F.Add(Steel,{U,403,119},{78,95,238},true);
                    F.Add(Tile,{U,353,125},{71,7,203});
                    F.Add(Ink,{U+20,347,130},{6,9,38});
                    F.Add(Mint,{U,347,209},{23,4,4});
                }
                break;
            case 2: // Diagnostic beds with scanner hoops
                F.Add(Pearl,{D*428,-167,176},{10,81,81});
                F.Add(Red,{D*421,-167,176},{5,60,14});
                F.Add(Red,{D*421,-167,176},{5,14,60});
                F.Add(Steel,{D*446,-167,119},{31,91,238},true);
                for (int Y : {-242,246}) {
                    F.Add(Steel,{X,Y,38},{90,163,76},true);
                    F.Add(Pearl,{X,Y,78},{131,220,21},true);
                    F.Add(Tile,{X,Y,94},{117,208,13});
                    F.Add(Pearl,{X,Y-70,106},{82,49,15});
                    for (int T : {-1,1}) F.Add(Pearl,{X+T*69,Y-53,114},{16,43,117},true);
                    F.Add(Pearl,{X,Y-53,178},{154,43,19});
                    F.Add(Blue,{X,Y-53,167},{112,31,4});
                    F.Add(Steel,{X,Y+94,126},{97,12,51});
                    F.Add(Ink,{X,Y+94,126},{89,15,45});
                    for (int J=0;J<22;++J)
                        F.Add(Mint,{X-39+J*3.7,Y+94,126+12*sin(J*.8)},{3,17,5});
                }
                break;
            case 3: // Survey drones on charging stands
                for (int Y : {-240,235}) {
                    F.Drum(Ink,{X,Y,36},162,72,true);
                    F.Drum(Amber,{X,Y,73},142,4);
                    F.Drum(Steel,{X,Y,94},35,40);
                    F.Drum(Pearl,{X,Y,124},86,38);
                    F.Drum(Ink,{X,Y,132},89,12);
                    F.Drum(Steel,{X,Y,146},41,14);
                    F.Drum(Blue,{X,Y,154},26,5);
                    for (int A : {-1,1}) F.Add(Mint,{X+14*A,Y+44,130},{8,7,5});
                    for (int A : {-1,1}) for (int B : {-1,1}) {
                        F.Add(Steel,{X+32*A,Y+32*B,121},{94,12,12},false,FRotator(0,A*B*45,0));
                        F.Drum(Rust,{X+61*A,Y+61*B,121},56,19);
                        F.Drum(Ink,{X+61*A,Y+61*B,131},46,4);
                        F.Add(Pearl,{X+61*A,Y+61*B,135},{42,6,3});
                    }
                }
                break;
            case 4: // Mess tables with banquettes
                for (int Y : {-245,244}) {
                    F.Drum(Steel,{X,Y,40},46,80,true);
                    F.Drum(Pearl,{X,Y,81},151,8,true);
                    for (int T : {-1,1}) {
                        F.Add(Rust,{X+T*109,Y,27},{56,156,54},true);
                        F.Add(Rust,{X+T*135,Y,66},{15,156,71},true);
                        F.Drum(Steel,{X+T*45,Y-25,94},13,18);
                        F.Drum(Ink,{X+T*45,Y-25,103},10,1);
                        F.Add(Tile,{X+T*39,Y+12,87},{44,45,3});
                        F.Drum(Pearl,{X+T*39,Y+12,90},31,4);
                        F.Drum(Rust,{X+T*39,Y+12,93},21,4);
                    }
                    F.Drum(Ink,{X,Y,263},87,44);
                    F.Drum(Amber,{X,Y,240},81,3);
                }
                break;
            case 5: // Grow racks
                for (int Y : {-241,244}) {
                    F.Add(Pearl,{X,Y,43},{170,225,86},true);
                    F.Add(Ink,{X,Y,88},{156,211,8});
                    F.Add(Steel,{X,Y,215},{164,222,17});
                    for (int A : {-1,1}) {
                        for (int B : {-1,1}) F.Drum(Steel,{X+A*78,Y+B*106,145},7,135);
                        F.Add(Ink,{X+A*84,Y,44},{7,177,34});
                        F.Add(Mint,{X+A*89,Y-20,44},{4,126,4});
                    }
                    for (int A : {-1,1}) F.Add(Mint,{X+A*52,Y,205},{19,201,4});
                    for (int A=-1; A<=1; ++A) for (int B=-2; B<=2; ++B) {
                        for (int J=0; J<6; ++J) {
                            const FRotator R(29+J*9,J*137+A*38+B*15,0);
                            const FVector Stem(X+A*47,Y+B*40,91);
                            F.Add(J<3?Moss:Leaf,Stem+R.Vector()*28,{61,14,5},false,R);
                        }
                    }
                }
                break;
            }
        }
        if (K==1) {
            F.Add(Ink,{0,-441,119},{239,64,238},true);
            for (int D : {-1,1}) {
                F.Add(Steel,{D*55,-406,114},{106,8,224});
                F.Add(Blue,{D*101,-400,115},{3,6,188});
            }
            F.Add(Ink,{0,-398,157},{196,7,41});
            F.Label({0,-393,157},90,19,TEXT("[E]  QUARTERS"));
        }
        F.Flush();
    }
    for (int S : {-1,1}) {
        F.Origin={S*2100,0,0};
        Shell(1200,1400);
        for (int D : {-1,1}) {
            F.Add(Steel,{0,D*700,150},{1200,30,300},true);
            for (int X=-500; X<600; X+=200) {
                F.Add(Tile,{X,D*680,151},{193,18,227});
                F.Add(Ink,{X,D*663,142},{178,21,139});
                for (int J=-3; J<=3; ++J)
                    F.Add(S>0?Blue:Amber,{X+J*21,D*651,120},{6,4,28+11*FMath::Abs(J)});
                F.Add(Pearl,{X+95,D*645,150},{20,85,300});
            }
            for (int X : {-292,292}) Light({X,D*318,243},S>0?Cool:Warm,2300,680);
        }
        if (S>0) {
            // Panoramic bow. A collision plane guards the entire viewport.
            F.Solid({600,0,150},{25,1400,300});
            F.Add(Steel,{600,0,30},{42,1400,60});
            F.Add(Steel,{600,0,284},{42,1400,32});
            for (int Y : {-670,-410,410,670})
                F.Add(Pearl,{593,Y,161},{36,30,247},false,FRotator(0,0,Y>0?16:-16));
            F.Add(Blue,{576,0,58},{5,1350,4});
            for (int Y : {-470,-204,204,470}) {
                F.Console({288,Y,0},Blue);
                F.Drum(Steel,{159,Y,24},42,48,true);
                F.Add(Ink,{159,Y,52},{68,67,15},true);
                F.Add(Steel,{126,Y,94},{15,71,101},true);
                F.Add(Blue,{117,Y,122},{3,43,5});
            }
            F.Drum(Ink,{-102,0,43},201,86,true);
            F.Drum(Blue,{-102,0,87},194,4);
            F.Drum(Steel,{-102,0,92},213,7);
            for (int D : {48,96,160}) {
                F.Drum(Blue,{-102,0,99-D*.015},D,1);
                F.Drum(Ink,{-102,0,99.4-D*.015},D-5,1);
            }
            F.Drum(Ice,{-102,0,106},17,15);
            for (int I=0; I<48; ++I) {
                FRotator R(0,I*7.5,0);
                F.Add(I%4?Steel:Ice,FVector(-102,0,98)+R.Vector()*92,{10,1.6,2},false,R);
            }
            for (int I=0; I<3; ++I) F.Drum(I==1?Amber:Blue,{-102+(25+24*I)*cos(I*2.),(25+24*I)*sin(I*2.),106},9,12);
            Light({0,0,228},Cool,1500);
        } else {
            F.Add(Steel,{-600,0,150},{28,1400,300},true);
            for (int Y : {-480,-240,0,240,480}) {
                F.Drum(Ink,{-487,Y,150},166,300,true);
                for (int Z : {39,81,123,165,207,249}) {
                    F.Drum(Rust,{-487,Y,Z},182,27);
                    for (int J=-2;J<=2;++J) {
                        double A=J*.59;
                        F.Drum(Steel,{-487+93*cos(A),Y+93*sin(A),Z},9,30);
                    }
                    F.Drum(Amber,{-487,Y,Z+16},169,4);
                }
            }
            F.Drum(Ink,{0,0,150},265,300,true);
            for (int Z=30; Z<290; Z+=24) F.Drum(Amber,{0,0,Z},279,11);
            for (int J=0; J<12; ++J) {
                FRotator R(0,30*J,0);
                F.Add(Steel,R.Vector()*149+FVector(0,0,150),{41,33,300},false,R);
            }
            for (int Z : {18,282}) F.Drum(Tile,{0,0,Z},365,36);
            for (int D : {-1,1}) {
                F.Console({-137,D*438,0},Amber);
                Light({D*222,0,134},{1,.24,.04},940,385);
                for (int J=0; J<3; ++J)
                    F.Add(J==1?Rust:Steel,{0,D*(297+J*55),266},{46,46,1190},false,FRotator(90,0,0),true);
            }
        }
        F.Flush();
    }
    // HULL
    // Exterior plating, service spine, radiator fins and four aft thrusters.
    F.Origin=FVector::ZeroVector;
    for (int S : {-1,1}) {
        F.Add(Steel,{0,0,150+S*190},{5500,1440,70},true);
        F.Add(Ink,{0,0,150+S*190},{3080,2450,68},true);
        for (int X=-2500; X<=2500; X+=500) {
            int Discs=FMath::Abs(X)<1500?5:3;
            for (int I=-Discs; I<=Discs; ++I) {
                F.Add(I%3?Tile:Steel,{X,I*218,150+S*237},{491,210,24});
                F.Add(Ink,{X+160,I*218,150+S*251},{97,180,6});
                for (int J=-2; J<=2; ++J)
                    F.Add(Steel,{X+160+J*17,I*218,150+S*256},{7,166,9});
            }
        }
        F.Add(Steel,{0,S*1213,150},{3010,42,322},true);
        for (int X=-1400; X<=1400; X+=200) {
            if (S==1 && X==-1000) continue;
            F.Add(Tile,{X,S*1242,150},{193,24,284});
            F.Add(Rust,{X,S*1257,81},{196,9,27});
            F.Add(Blue,{X,S*1257,236},{95,8,10});
        }
        for (int D : {-1,1}) {
            F.Add(Steel,{D*1520,S*940,150},{62,550,340},true);
            F.Add(Tile,{D*2100,S*714,150},{1220,38,342},true);
            for (int J=0; J<16; ++J)
                F.Add(Ink,{D*(1680+J*54),S*750,150},{24,86,292});
            for (int J=0; J<6; ++J) {
                F.Add(J%2?Ink:Steel,{-2780-J*48,S*467,150+D*126},{224+J*11,224+J*11,48},false,FRotator(90,0,0),true);
            }
            F.Add(Blue,{-3048,S*467,150+D*126},{211,211,22},false,FRotator(90,0,0),true);
            F.Solid({-2880,S*467,150+D*126},{340,248,242});
        }
        F.Add(Ink,{-2710,S*330,150},{50,760,320},true);
        Light({-3120,S*467,150},Cool,2600,650);
        // Folded solar wings mounted on pylons clear of the EVA recovery path.
        F.Add(Steel,{-111,S*2070,453},{86,1810,66},true);
        F.Add(Ink,{-111,S*1114,344},{128,120,266},true);
        F.Add(Steel,{-111,S*2580,452},{1552,1394,22},true);
        for (int A=-3; A<=3; ++A) for (int B=-3; B<=3; ++B) {
            const int XX=-111+A*218, YY=S*2580+B*196;
            F.Add(Ink,{XX,YY,451},{211,189,31});
            for (int L=-2; L<=2; ++L) F.Add(Steel,{XX+L*40,YY,451},{2,187,33});
        }
        for (int D : {-1,1}) F.Add(Red,{-111+D*757,S*3280,452},{35,29,29});
        F.Add(Amber,{-1000+S*99,1241,137},{7,18,255});
    }
    F.Add(Steel,{-1000,1250,137},{188,23,267});
    F.Label({-1000,1265,155},90,23,TEXT("01   AIRLOCK"));
    F.Label({0,1277,163},90,57,TEXT("ASTERWAKE"));
    F.Add(Ink,{-1000,1150,137},{214,45,275},true);
    for (int D : {-1,1}) {
        F.Add(Tile,{-1000+D*49,1124,123},{95,12,238});
        F.Add(Amber,{-1000+D*89,1114,117},{6,9,208});
    }
    F.Label({-1000,1107,188},-90,20,TEXT("EVA   /   01"));
    Light({-1100,1530,294},Cool,1750,720);
    Light({-2110,1420,480},Warm,2100,830);
    F.Flush();
    SupplyPod=F.Component<USceneComponent>({-2240,1620,510});
    SupplyPod->RegisterComponent();
    F.Parent=SupplyPod;
    F.Add(Rust,{0,0,0},{95,128,83});
    for (int D : {-1,1}) {
        F.Add(Ink,{D*32,0,0},{14,133,87});
        F.Add(Amber,{D*32,0,0},{5,135,89});
    }
    F.Flush();
    SupplyPod->SetVisibility(false,true);

    if (FParse::Param(FCommandLine::Get(),TEXT("CheckDeck")))
        GetWorld()->GetTimerManager().SetTimerForNextTick(this,&AOrbitalWorld::CheckDeck);
}

void AOrbitalWorld::CheckDeck()
{
    using namespace ShipDeck;
    int Errors=0, Checks=0;
    auto* Crew=UGameplayStatics::GetPlayerPawn(this,0);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(CheckDeck),false,Crew);
    auto Test=[&](bool OK, FVector P) {
        ++Checks;
        if (!OK) {
            ++Errors;
            UE_LOG(LogTemp,Error,TEXT("Deck check failed near %s"),*P.ToString());
        }
    };
    Test(Crew && FVector::Dist(Crew->GetActorLocation(),Start)<15,Start);
    auto Path=[&](FVector A,FVector B) {
        A.Z=B.Z=Height+90;
        Test(!GetWorld()->SweepTestByChannel(A,B,FQuat::Identity,ECC_Pawn,
              FCollisionShape::MakeCapsule(24,88),Query),B);
        for (int I=0; I<=40; ++I) {
            const FVector P=FMath::Lerp(A,B,I/40.);
            Test(GetWorld()->LineTraceTestByChannel(P,P-FVector(0,0,93),ECC_Pawn,Query),P);
        }
    };
    for (auto& Gate : Hatches) {
        const FVector Step(100,0,0);
        Test(GetWorld()->SweepTestByChannel(Gate.Closed-Step,Gate.Closed+Step,
              FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(24,88),Query),Gate.Closed);
        Gate.Leaf->SetRelativeLocation(Gate.Closed+FVector(0,0,255));
    }
    Path({-1830,0,0},{1810,0,0});
    for (int S : {-1,1}) {
        Path({-1000,S*700,0},{1000,S*700,0});
        Path({S*1800,0,0},{S*1800,330,0});
        Path({S*1800,330,0},{S*2370,330,0});
    }
    for (int X : {-1000,0,1000}) Path({X,-700,0},{X,700,0});
    Path({0,-700,0},Lift);
    for (auto& Gate : Hatches) Gate.Leaf->SetRelativeLocation(Gate.Closed);
    if (Crew) {
        const FTransform Spawn=Crew->GetActorTransform();
        const FRotator View=Crew->GetControlRotation();
        Crew->SetActorLocation(Lift);
        Interact(Crew->GetActorLocation());
        Test(Crew->GetActorLocation().Z<Height/2,Crew->GetActorLocation());
        Interact(Crew->GetActorLocation());
        Test(FVector::Dist(Crew->GetActorLocation(),Lift)<2,Crew->GetActorLocation());
        Crew->SetActorTransform(Spawn);
        if (Crew->GetController()) Crew->GetController()->SetControlRotation(View);
    }
    UE_LOG(LogTemp,Display,TEXT("Deck checks %d, failures %d"),Checks,Errors);
}

void AOrbitalCharacter::BuildSuit()
{
    Fabricator F{};
    F.Owner=this;
    auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Materials/M_Base.M_Base"));
    for (int I=0; I<Count; ++I) {
        auto* M=UMaterialInstanceDynamic::Create(Base,this);
        M->SetVectorParameterValue("BaseColor",I<Blue?Paint[I]:FLinearColor::Black);
        M->SetVectorParameterValue("Emission",I<Blue?FLinearColor::Black:Paint[I]*3);
        M->SetScalarParameterValue("Roughness",I==Ink?.12:.44);
        F.Materials[I]=M;
    }
    // Attach rigid parts to the animated joints. The base layer follows the existing skin.
    auto Mount=[&](FName Bone) {
        auto* Anchor=NewObject<USceneComponent>(this);
        Anchor->SetupAttachment(GetMesh(),Bone);
        AddInstanceComponent(Anchor);
        Anchor->RegisterComponent();
        Armor.Add(Anchor);
        F.Parent=Anchor;
        int Index=GetMesh()->GetBoneIndex(Bone);
        if (Index!=INDEX_NONE) {
            FQuat Ref=GetMesh()->GetBoneQuaternion(Bone,EBoneSpaces::WorldSpace);
            Anchor->SetRelativeRotation(Ref.Inverse()*GetActorQuat());
        }
    };
    Mount(TEXT("Head"));
    F.Parts[Pearl].Ellipsoid({0,0,6},{20,20,22});
    F.Parts[Steel].Ellipsoid({7,0,7},{17,20,16});
    F.Parts[Ink].Ellipsoid({9,0,7},{17,19.8,15});
    F.Drum(Steel,{0,0,-11},43,7);
    F.Drum(Blue,{0,0,-9},44,1.6);
    for (int S : {-1,1}) {
        F.Add(Steel,{-2,19*S,9},{14,5,18});
        F.Add(Ice,{4,22*S,11},{4,2,10});
    }
    F.Flush();
    Mount(TEXT("Spine2"));
    F.Add(Pearl,{-2,0,-4},{33,40,41});
    F.Add(Ink,{-20,0,-4},{18,42,54});
    F.Add(Pearl,{-30,0,-3},{8,33,46});
    F.Add(Steel,{-35,0,1},{4,30,22});
    for (int I=0; I<4; ++I) F.Add(Mint,{-38,I*6-9,0},{1,3,11});
    for (int S : {-1,1}) {
        F.Drum(Steel,{-23,S*19,-6},12,41);
        F.Drum(Rust,{-23,S*19,1},13,9);
    }
    F.Flush();
    for (FString Side : {FString("Left"),FString("Right")}) {
        Mount(FName(*(Side+TEXT("Hand"))));
        const FVector Elbow=GetMesh()->GetSocketLocation(FName(*(Side+TEXT("ForeArm"))));
        const FVector Axis=-F.Parent->GetComponentTransform().InverseTransformPosition(Elbow).GetSafeNormal();
        F.Parts[Ink].Ellipsoid(Axis*10,{11,11,12});
        F.Add(Steel,Axis*2,{18,18,8},false,FRotationMatrix::MakeFromZ(Axis).Rotator(),true);
        F.Add(Amber,Axis*3,{18.3,18.3,1},false,FRotationMatrix::MakeFromZ(Axis).Rotator(),true);
        F.Flush();
        Mount(FName(*(Side+TEXT("Foot"))));
        F.Add(Ink,{6,0,-3},{34,18,16});
        F.Add(Steel,{7,0,-8},{36,20,5});
        F.Add(Pearl,{12,0,1},{22,19,9});
        F.Flush();
        for (auto Joint : {TEXT("Arm"),TEXT("ForeArm"),TEXT("UpLeg"),TEXT("Leg")}) {
            FString Name=Side+Joint;
            Mount(FName(*Name));
            bool Leg=Name.EndsWith(TEXT("Leg"));
            auto Child=Name.EndsWith(TEXT("UpLeg"))?TEXT("Leg"):Leg?TEXT("Foot"):
                Name.EndsWith(TEXT("ForeArm"))?TEXT("Hand"):TEXT("ForeArm");
            FVector Offset=F.Parent->GetComponentTransform().InverseTransformPosition(GetMesh()->GetSocketLocation(FName(*(Side+Child))));
            auto Rotation=FRotationMatrix::MakeFromZ(Offset).Rotator();
            float Radius=Leg?19:15;
            F.Add(Pearl,Offset*.46,{Radius,Radius,Offset.Size()*.76},false,Rotation,true);
            F.Add(Rust,Offset*.69,{Radius+1,Radius+1,4},false,Rotation,true);
            F.Add(Ink,Offset*.83,{Radius,Radius,5},false,Rotation,true);
            F.Flush();
        }
    }
}
