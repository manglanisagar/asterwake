#include "FlightHUD.h"
#include "OrbitalCharacter.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "GameFramework/PlayerController.h"

void AFlightHUD::DrawHUD()
{
    Super::DrawHUD();
    auto* C=Cast<AOrbitalCharacter>(PlayerOwner->GetPawn());
    Hover=-1;
    if (!Canvas || !C) return;
    const FVoyage& D=C->State;
    float S=FMath::Min(Canvas->SizeX/1280.f,Canvas->SizeY/720.f);
    float W=Canvas->SizeX/S,H=Canvas->SizeY/S;
    const FLinearColor White(.92,.97,1),Muted(.47,.66,.74),Glow(.11,.92,.8),Gold(1,.56,.19),Ink(.004,.014,.027,.94),Red(1,.17,.12);
    auto Box=[&](float X,float Y,float A,float B,FLinearColor Color){
        DrawRect(Color,X*S,Y*S,A*S,B*S);
    };
    auto Line=[&](float X,float Y,float U,float V,FLinearColor Color,float Size=1){
        DrawLine(X*S,Y*S,U*S,V*S,Color,Size*S);
    };
    auto Text=[&](FString T,float X,float Y,float Height,FLinearColor Color,bool Center=false){
        auto* Font=GEngine->GetLargeFont();
        float Width,Full;
        GetTextSize(T,Width,Full,Font,1);
        float Scale=Height/FMath::Max(Full,1.f);
        DrawText(T,Color,(X-(Center?Width*Scale*.5f:0))*S,Y*S,Font,S*Scale);
    };
    auto Meter=[&](float X,float Y,FString Name,float Value,FLinearColor Color){
        Text(Name,X,Y,15,White);
        Text(FString::FromInt(FMath::CeilToInt(Value)),X+155,Y,15,White);
        Box(X,Y+19,185,5,{.08,.14,.19});
        Box(X,Y+19,1.85*Value,5,Value<20?Red:Color);
    };
    const auto Page=C->Page;
    const bool Play=Page==EPanel::Play;
    const bool Title=Page==EPanel::Title;
    if (Play && !C->Started) return;
    if (!Play) {
        Box(0,0,W,H,Title?FLinearColor(.002,.006,.016):FLinearColor(.001,.005,.012,.68));
        if (Title) {
            FRandomStream R(402);
            for (int I=0; I<550; ++I) {
                float B=R.FRandRange(.06,.8),A=R.FRandRange(.6,2.2);
                Box(R.FRand()*W,R.FRand()*H,A,A,{B*.7f,B*.9f,B});
            }
            // Orbital chart in the title screen.
            float X=W*.73f,Y=H*.49f;
            for (int I=1; I<=5; ++I) {
                FVector2D Last;
                for (int J=0;J<=220;++J) {
                    float T=2*PI*J/220;
                    FVector2D P(X+I*(96*cos(T)+17*sin(T)),Y+I*(40*sin(T)-37*cos(T)));
                    if (J) Line(Last.X,Last.Y,P.X,P.Y,{.05,.23,.29,.7});
                    if (J==I*34) Box(P.X-4,P.Y-4,8,8,I%2?Glow:Gold);
                    Last=P;
                }
            }
            for (int I=-132; I<=132; ++I) {
                float R1=FMath::Sqrt(132.f*132-I*I),B=(132-I)/264.f;
                Box(X-R1,Y+I,R1*2,1.3,{.006,.015,.027});
                Box(X-R1,Y+I,R1*(.048f+1.53f*B*B),1.3,{.024f*B,.29f*B,.43f*B});
                Box(X-R1,Y+I,3,1.3,{B*.52f,B,B});
            }
            Text(TEXT("01     /     SOL"),X-68,Y+182,18,Glow);
            Text(TEXT("EARTH   •   LOW ORBIT"),X-68,Y+210,15,Muted);
        }
        float X=78,Y=(H-720)*.5f+80;
        FString Heading;
        switch(Page) {
        case EPanel::Title:Heading=TEXT("ASTERWAKE");break;
        case EPanel::Pause:Heading=TEXT("Paused");break;
        case EPanel::Load:Heading=TEXT("Load game");break;
        case EPanel::Save:Heading=TEXT("Save game");break;
        case EPanel::Confirm:Heading=FString::Printf(TEXT("Replace slot %d?"),C->Slot+1);break;
        case EPanel::Controls:Heading=TEXT("Controls");break;
        case EPanel::Lost:Heading=TEXT("Signal lost");break;
        case EPanel::Power:Heading=TEXT("Engineering");break;
        case EPanel::Shop:Heading=TEXT("Exchange");break;
        case EPanel::Suit:Heading=TEXT("Airlock");break;
        case EPanel::Helm:Heading=TEXT("Flight director");break;
        default:break;
        }
        if (!Title) Box(X-28,Y-24,534,556,Ink);
        Text(Title?TEXT("DEEP SPACE   /   EXPLORATION"):TEXT("ASTERWAKE    /    01"),X,Y,17,Glow);
        Text(Heading,X,Y+30,Title?75:49,White);
        if (Page==EPanel::Controls) {
            const TCHAR* Guide[]={
                TEXT("WASD     Walk      /      Shift     Run"),TEXT("Mouse     Look      /      V     Change camera"),
                TEXT("E     Use station      /      Esc     Pause or back"),TEXT("L     Lights      /      N     Day or night"),
                TEXT("R     Return to deck or retrieve EVA tether"),TEXT("EVA     Space to rise, Ctrl to descend"),
                TEXT("Flight     WASD to center the marker"),TEXT("Menus     Arrows and Enter, or click")};
            for (int I=0; I<8; ++I) Text(Guide[I],X,Y+110+I*37,21,White);
        }
        const auto List=C->Rows();
        float MX=0,MY=0;
        bool Cursor=PlayerOwner->GetMousePosition(MX,MY);
        MX/=S; MY/=S;
        float Top=Y+(Title?158:Page==EPanel::Controls?432:118);
        for (int I=0; I<List.Num(); ++I) {
            float TY=Top+I*58;
            bool Hot=Cursor && MX>=X && MX<X+470 && MY>=TY && MY<TY+51;
            if (Hot) Hover=I;
            bool Active=C->Choice==I;
            Box(X,TY,470,51,Hot?FLinearColor(.034,.23,.26):Active?FLinearColor(.02,.12,.16):FLinearColor(.013,.041,.062));
            if (Active||Hot) Box(X,TY,4,51,Glow);
            Text(List[I],X+22,TY+13,23,Hot||Active?Glow:White);
            if (Active||Hot) Text(TEXT(">"),X+437,TY+13,22,Glow);
        }
        if (Page==EPanel::Helm || Page==EPanel::Shop || Page==EPanel::Power || Page==EPanel::Suit || Page==EPanel::Pause) {
            float A=X+576,B=Y+94;
            Box(A-26,B-18,521,374,Ink);
            Text(FString::Printf(TEXT("%s    /    %s"),Routes::Ports[D.Port].Name,Routes::Ports[D.Port].Region),A,B,21,Glow);
            Text(FString::Printf(TEXT("%d cr      %d food      %d fuel      %d cells"),D.Credits,D.Food,D.Fuel,D.Cells),A,B+43,23,White);
            Text(FString::Printf(TEXT("Hull %.0f%%      Oxygen %.0f%%      %d flights"),D.Hull,D.Oxygen,D.Trips),A,B+80,20,White);
            Text(FString::Printf(TEXT("Nutrition %.0f%%     Rest %.0f%%     %s"),D.Nutrition,D.Rest,D.Suit?TEXT("Suited"):TEXT("Cabin wear")),A,B+115,20,White);
            Box(A,B+165,460,1,Muted);
            int To=Hover>=0?Hover:C->Choice;
            if (Page==EPanel::Helm && To<UE_ARRAY_COUNT(Routes::Ports) && To!=D.Port) {
                auto L=Routes::Legs[Routes::Tier(D.Port,To)];
                Text(Routes::Ports[To].Region,A,B+190,20,Glow);
                Text(FString::Printf(TEXT("%d fuel    %d cells    %d hull    +%d cr"),L.Fuel,L.Cells,L.Wear,L.Pay),A,B+228,21,White);
                Text(D.CanLaunch(To)?TEXT("Select to launch   /   WASD to steer"):TEXT("Check fuel, cells, hull, food and rest"),A,B+274,21,Gold);
            } else {
                Text(Page==EPanel::Suit?TEXT("Exit requires suit and 80% oxygen."):TEXT("Storage     30 food   /   60 fuel   /   10 cells"),A,B+194,20,Muted);
                Text(TEXT("Bow     Bridge          Aft     Engineering"),A,B+236,20,White);
                Text(TEXT("Port     Freight    /    Bunks    /    Medical"),A,B+271,19,White);
                Text(TEXT("Right   Drones    /    Mess    /    Grow bay"),A,B+306,19,White);
            }
        }
        Text(TEXT("ARROWS   /   ENTER      •      CLICK TO SELECT"),X,Y+492,15,Muted);
    } else {
        if (C->Destination>=0) {
            const int Tier=Routes::Tier(D.Port,C->Destination);
            auto Leg=Routes::Legs[Tier];
            const float T=C->FlightTime/Leg.Seconds;
            const float Speed=FMath::Sin(PI*T);
            const float X=W*.5f,Y=H*.5f;
            FRandomStream Dust(212);
            for (int I=0; I<130+Tier*50; ++I) {
                double Angle=Dust.FRand()*2*PI;
                float Radius=FMath::Frac(Dust.FRand()+C->FlightTime*(.17f+.23f*Speed));
                float U=cos(Angle),V=sin(Angle);
                float A=32+Radius*Radius*W*.67f,B=A+Radius*Speed*Speed*(12+Tier*38);
                Line(X+U*A,Y+V*A,X+U*B,Y+V*B,{.38f,.76f,1.f,Radius*.85f},1.6);
            }
            const auto Aim=FVector2D(X,Y)+(C->Target-C->Stick)*145;
            bool Lock=(C->Target-C->Stick).Size()<.28;
            for (int I : {-1,1}) {
                Line(X+I*10,Y,X+I*37,Y,White,2);
                Line(X,Y+I*9,X,Y+I*22,White,2);
                Line(Aim.X+I*24,Aim.Y,Aim.X,Aim.Y+24,Lock?Glow:Gold,3);
                Line(Aim.X+I*24,Aim.Y,Aim.X,Aim.Y-24,Lock?Glow:Gold,3);
            }
            Box(X-215,22,430,87,Ink);
            Text(FString::Printf(TEXT("%s    /    %s    %.0f%%"),Leg.Name,Routes::Ports[C->Destination].Name,100*T),X,32,24,White,true);
            Text(T<.22?TEXT("DEPARTURE"):T>.78?TEXT("ORBITAL INSERTION"):Tier>=2?TEXT("FUSION TRANSIT"):TEXT("CRUISE"),X,64,16,Glow,true);
            Box(X-195,94,390,4,Muted);
            Box(X-195,94,390*T,4,Glow);
            Text(Lock?TEXT("COURSE LOCKED"):TEXT("WASD    /    STEER TOWARD THE DIAMOND"),X,H-125,19,Lock?Glow:Gold,true);
            return;
        }
        Box(26,H-130,432,107,Ink);
        Meter(44,H-116,TEXT("HEALTH"),D.Health,Glow);
        Meter(250,H-116,TEXT("STAMINA"),D.Stamina,{.29,.68,1});
        Meter(44,H-72,TEXT("NUTRITION"),D.Nutrition,Gold);
        Meter(250,H-72,D.Eva?TEXT("OXYGEN"):TEXT("REST"),D.Eva?D.Oxygen:D.Rest,White);
        Box(26,24,325,65,Ink);
        Text(FString::Printf(TEXT("%s    /    %s"),Routes::Ports[D.Port].Name,D.Eva?TEXT("EVA"):D.Suit?TEXT("SUITED"):TEXT("ORBIT")),42,32,20,Glow);
        Text(FString::Printf(TEXT("%d cr    %d food    %d fuel    %d cells"),D.Credits,D.Food,D.Fuel,D.Cells),42,59,16,White);
        FString Prompt=C->Prompt();
        if (!Prompt.IsEmpty()) {
            Box(W*.5f-210,H-192,420,46,Ink);
            Text(FString(TEXT("[ E ]    "))+Prompt,W*.5,H-181,21,White,true);
        }
        if (D.Eva) Text(FString::Printf(TEXT("AIRLOCK    %.0f m     /     R   tether return"),FVector::Dist(C->GetActorLocation(),FVector(-1000,1430,1650))/100),W*.5,28,19,Glow,true);
        if (D.Nutrition<20 || D.Rest<20 || D.Exhausted || (D.Eva&&D.Oxygen<25))
            Text(D.Eva&&D.Oxygen<25?TEXT("OXYGEN LOW   /   R TO RETURN"):D.Nutrition<20?TEXT("HUNGRY   /   VISIT MESS"):TEXT("EXHAUSTED   /   REST"),40,H-162,18,Gold);
    }
    if (C->NoticeLeft>0) {
        Box(W*.5-340,H-64,680,43,Ink);
        Text(C->Notice,W*.5,H-54,20,Gold,true);
    }
}
