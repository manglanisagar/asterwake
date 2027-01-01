#include "FlightHUD.h"
#include "Framework/Application/SlateApplication.h"
#include "OrbitalCharacter.h"
#include "Engine/Canvas.h"
#include "UnrealClient.h"
#include "InputKeyEventArgs.h"
#include "Engine/Engine.h"
#include "CanvasItem.h"
#include "Styling/CoreStyle.h"
#include "GameFramework/PlayerController.h"

void AFlightHUD::DrawHUD()
{
    Super::DrawHUD();
    auto* C=Cast<AOrbitalCharacter>(PlayerOwner->GetPawn());
    if (!Canvas || !C) return;
    if (FParse::Param(FCommandLine::Get(),TEXT("DeckCapture"))) {
        ++ReviewFrame;
        FString Review;
        if (FParse::Value(FCommandLine::Get(),TEXT("View="),Review) && Review==TEXT("Input")) {
            const FKey Keys[]={EKeys::Down,EKeys::Down,EKeys::Enter,EKeys::Escape,EKeys::Enter,EKeys::Escape};
            int I=ReviewFrame/6-1;
            if (I>=0 && I<6 && ReviewFrame%6<2) {
                PlayerOwner->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),Keys[I],
                    ReviewFrame%6?IE_Released:IE_Pressed,FPlatformTime::Cycles64()));
            }
            if (ReviewFrame==42) UE_LOG(LogTemp,Display,TEXT("Menu input test %s"),C->Page==EPanel::Pause && C->Started?TEXT("passed"):TEXT("failed"));
        }
        // Exercise the Slate hit grid over the paused game, using the preceding
        // frame's layout. Never select a save slot or change player preferences.
        if (Review==TEXT("Pointer")) {
            if (Pointer && (ReviewFrame==8 || ReviewFrame==16 || ReviewFrame==24)) {
                const int Row=ReviewFrame==8?2:0;
                if (Buttons.IsValidIndex(Row)) {
                    const FGeometry Geo=Pointer->GetCachedGeometry();
                    auto P=Geo.LocalToAbsolute(Buttons[Row].GetCenter()*FVector2D(Geo.GetLocalSize()));
                    auto& App=FSlateApplication::Get();
                    auto Path=App.LocateWindowUnderMouse(P,App.GetInteractiveTopLevelWindows());
                    const auto Key=ReviewFrame==16?EKeys::RightMouseButton:EKeys::LeftMouseButton;
                    const TSet<FKey> Held{Key},Empty;
                    if (Path.IsValid() && Path.ContainsWidget(Pointer.Get())) {
                        App.RoutePointerMoveEvent(Path,FPointerEvent(0,P,FVector2D(P)-FVector2D(4,2),Empty,EKeys::Invalid,0,{}),false);
                        App.RoutePointerDownEvent(Path,FPointerEvent(0,P,P,Held,Key,0,{}));
                        App.RoutePointerUpEvent(Path,FPointerEvent(0,P,P,Empty,Key,0,{}));
                    }
                }
                if (C->Page==(ReviewFrame==8?EPanel::Controls:ReviewFrame==16?EPanel::Title:EPanel::Play)) ++PointerChecks;
            }
            if (ReviewFrame==42) UE_LOG(LogTemp,Display,TEXT("Menu pointer test %s"),PointerChecks==3 && C->Started?TEXT("passed"):TEXT("failed"));
        }
        if (ReviewFrame==42) FScreenshotRequest::RequestScreenshot(true);
        if (ReviewFrame==68) FPlatformMisc::RequestExit(false);
    }
    Buttons.Reset();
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
        auto Font=FCoreStyle::GetDefaultFontStyle(Height>36?"Bold":"Regular",FMath::Max(8,FMath::RoundToInt(Height*S*.595f)));
        FCanvasTextItem Item(FVector2D(X*S,Y*S),FText::FromString(T),Font,Color);
        // UE 5.8 checks UFont even when glyphs come from the runtime Slate cache.
        Item.Font=GEngine->GetLargeFont();
        Item.bCentreX=Center;
        Canvas->DrawItem(Item);
    };
    if (C->Director) {
        float In=FMath::SmoothStep(0.f,.55f,C->ShotTime);
        float Out=FMath::SmoothStep(0.f,.65f,C->ShotLength-C->ShotTime);
        float Border=H*.078f*In*Out;
        Box(0,0,W,Border,FLinearColor::Black);
        Box(0,H-Border,W,Border,FLinearColor::Black);
        if (In*Out>.9f) {
            Text(FString(Routes::Ports[D.Port].Name).ToUpper()+TEXT("    /    ")+Routes::Ports[D.Port].Region,42,H-38,18,White);
            Text(TEXT("SPACE    /    SKIP"),W-172,H-38,16,Muted);
        }
        if (C->Fade>0) Box(0,0,W,H,{0,0,0,C->Fade});
        return;
    }
    const auto Page=C->Page;
    const bool Play=Page==EPanel::Play;
    const bool Title=Page==EPanel::Title;
    if (Play && !C->Started) return;
    if (!Play) {
        if (!Title) Box(0,0,W,H,FLinearColor(.001,.005,.012,.68));
        if (Title) {
            for (int I=0; I<128; ++I) {
                float Opacity=1-FMath::SmoothStep(.27f,.78f,I/128.f);
                Box(I*W/128,0,W/128+.3,H,{.002,.007,.017,Opacity*.94f});
            }
            FRandomStream R(402);
            for (int I=0; I<140; ++I) {
                float B=R.FRandRange(.06,.55),A=R.FRandRange(.6,1.75);
                Box(R.FRand()*W*.45,R.FRand()*H,A,A,{B*.7f,B*.9f,B});
            }
            float X=W-322,Y=H-103;
            Box(X-19,Y-11,279,70,Ink);
            Box(X-19,Y-11,3,70,Glow);
            Text(TEXT("01     /     SOL"),X,Y,17,Glow);
            Text(TEXT("EARTH     /     LOW ORBIT"),X,Y+25,19,White);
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
            Text(FString::Printf(TEXT("Mouse sensitivity    %d%%"),C->LookPercent),X,Y+119,23,White);
            Box(X,Y+159,470,5,Muted);
            Box(X,Y+159,4.7*C->LookPercent,5,Glow);
            Box(X+551,Y+50,538,420,Ink);
            Text(TEXT("BINDINGS"),X+579,Y+86,17,Glow);
            const TCHAR* Guide[]={
                TEXT("WASD     Walk      /      Shift     Run"),TEXT("Mouse     Look      /      V     Change camera"),
                TEXT("E     Use station      /      Esc     Pause or back"),TEXT("L     Lights      /      N     Day or night"),
                TEXT("R     Return to deck or retrieve EVA tether"),TEXT("EVA     Space to rise, Ctrl to descend"),
                TEXT("Flight     WASD to center the marker"),TEXT("Menus     Arrows and Enter, or click")};
            for (int I=0; I<8; ++I) Text(Guide[I],X+579,Y+131+I*39,20,White);
        }
        const auto List=C->Rows();
        float Top=Y+(Title?158:Page==EPanel::Controls?202:118);
        for (int I=0; I<List.Num(); ++I) {
            float TY=Top+I*58;
            Buttons.Emplace(FVector2D(X/W,TY/H),FVector2D((X+470)/W,(TY+51)/H));
            bool Active=C->Choice==I;
            bool Hot=Active && Hover==I;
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
            int To=C->Choice;
            if (Page==EPanel::Helm && To<UE_ARRAY_COUNT(Routes::Ports) && To!=D.Port) {
                auto L=Routes::Legs[Routes::Tier(D.Port,To)];
                Text(FString(Routes::Ports[To].Region)+((D.Charted&(1<<To))?TEXT("    /    Charted"):TEXT("    /    New")),A,B+190,20,Glow);
                Text(FString::Printf(TEXT("%d fuel    %d cells    %d hull    +%d cr"),L.Fuel,L.Cells,L.Wear,L.Pay),A,B+228,21,White);
                Text(D.CanLaunch(To)?TEXT("Select to launch   /   WASD to steer"):TEXT("Check fuel, cells, hull, food and rest"),A,B+274,21,Gold);
            } else {
                Text(Page==EPanel::Suit?TEXT("Exit requires suit and 80% oxygen."):TEXT("Storage     30 food   /   60 fuel   /   10 cells"),A,B+194,20,Muted);
                Text(TEXT("Bow     Bridge          Aft     Engineering"),A,B+236,20,White);
                Text(TEXT("Port     Freight    /    Bunks    /    Medical"),A,B+271,19,White);
                Text(TEXT("Right   Drones    /    Mess    /    Grow bay"),A,B+306,19,White);
            }
        }
        Text(TEXT("ARROWS   /   ENTER      •      CLICK TO SELECT"),X,Y+495,15,Muted);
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
            Box(X-228,H-133,456,39,Ink);
            Text(FString::Printf(TEXT("FUEL   %02d     /     CELLS   %02d"),D.Fuel,D.Cells),44,H-67,18,White);
            Text(FString::Printf(TEXT("PRECISION   %.0f%%"),100*C->Tracking/FMath::Max(.01f,C->FlightTime)),W-218,H-67,18,Glow);
            Text(Lock?TEXT("COURSE LOCKED"):TEXT("WASD    /    STEER TOWARD THE DIAMOND"),X,H-125,19,Lock?Glow:Gold,true);
            return;
        }
        // Orthographic deck plan with bow to the right. The chevron follows the camera.
        const float X=166,Y=H-129;
        const FLinearColor Back(.002,.006,.012,.78),Steel(.155,.205,.23,.85);
        const auto P=C->GetActorLocation();
        float Scale=D.Eva?.016:.046;
        Box(X-139,Y-69,278,138,Back);
        for (int I=-5;I<=5;++I) Box(X+I*24,Y-69,1,138,{.3,.5,.58,.10});
        for (int I=-2;I<=2;++I) Box(X-139,Y+I*24,278,1,{.3,.5,.58,.10});
        auto Plan=[&](float A,float B,float U,float V,FLinearColor Color) {
            Box(X+(A-U/2)*Scale,Y+(B-V/2)*Scale,U*Scale,V*Scale,Color);
        };
        for (int Side : {-1,1}) {
            Plan(Side*2100,0,1140,1320,Steel);
            Plan(Side*2100,0,940,1100,Back);
            for (int I=-1; I<=1; ++I) {
                Plan(I*1000,Side*700,935,930,Steel);
                Plan(I*1000,Side*700,760,755,Back);
                Plan(I*1000,Side*350,174,710,Muted);
            }
            Plan(0,Side*700,2180,113,Muted);
        }
        Plan(0,0,4210,199,Muted);
        Box(X-99*Scale/.046-4,Y-4,8,8,Gold);
        Box(X+97*Scale/.046-4,Y-4,8,8,Glow);
        if (D.Eva) {
            Plan(-1000,1430,400,400,Glow);
            if (!D.Salvaged) Plan(-2240,1620,360,360,Gold);
        } else {
            Text(TEXT("+"),X+40,Y-44,22,Red);
            Text(TEXT("E"),X-102,Y+9,14,White);
            Text(TEXT("B"),X+92,Y+9,14,White);
        }
        float MX=X+FMath::Clamp(float((P.Z<750 && !D.Eva?0:P.X)*Scale),-130.f,130.f);
        float MY=Y+FMath::Clamp(float((P.Z<750 && !D.Eva?-960:P.Y)*Scale),-62.f,62.f);
        FVector Dir=FRotator(0,C->GetControlRotation().Yaw,0).Vector();
        for (int Side : {-1,1}) for (int Pass : {0,1})
            Line(MX+Dir.X*8,MY+Dir.Y*8,MX-Dir.X*5+Side*Dir.Y*6,MY-Dir.Y*5-Side*Dir.X*6,Pass?White:Back,Pass?3:6);

        // Split fast-changing vitals from the slower food and rest indicators.
        Box(X-139,Y+71,278,25,Back);
        auto Bar=[&](float Left,float Amount,FLinearColor Tone) {
            Box(Left,Y+80,106,7,{.055,.075,.092});
            Box(Left,Y+80,1.06*Amount,7,Amount<20?Red:Tone);
        };
        const FLinearColor Green(.2,.96,.39),Energy(1,.71,.14);
        Box(X-130,Y+82,12,3,Green); Box(X-126,Y+78,4,11,Green);
        Bar(X-110,D.Health,Green);
        Line(X+17,Y+77,X+10,Y+84,Energy,3);
        Line(X+10,Y+84,X+18,Y+83,Energy,3);
        Line(X+18,Y+83,X+11,Y+90,Energy,3);
        Bar(X+25,D.Stamina,Energy);
        Box(X-139,Y-99,278,28,Back);
        Text(FString::Printf(TEXT("%s    /    %s"),Routes::Ports[D.Port].Name,D.Eva?TEXT("EVA"):D.Suit?TEXT("SUITED"):TEXT("ORBIT")),X-131,Y-93,16,White);
        Text(FString::Printf(TEXT("%d cr"),D.Credits),X+77,Y-93,16,Glow);
        Text(FString::Printf(TEXT("Food %.0f%%    Rest %.0f%%    %d rations"),D.Nutrition,D.Rest,D.Food),X-134,Y+98,15,White);
        if (D.Eva) {
            Box(W*.5-150,53,300,6,Back);
            Box(W*.5-150,53,3*D.Oxygen,6,D.Oxygen<25?Red:Glow);
            Text(FString::Printf(TEXT("OXYGEN    %.0f%%"),D.Oxygen),W*.5,65,17,White,true);
        }
        FString Prompt=C->Prompt();
        if (!Prompt.IsEmpty()) {
            Box(W*.5f-210,H-192,420,46,Ink);
            Text(FString(TEXT("[ E ]    "))+Prompt,W*.5,H-181,21,White,true);
        }
        if (D.Eva) Text(FString::Printf(TEXT("AIRLOCK    %.0f m     /     R   tether return"),FVector::Dist(C->GetActorLocation(),FVector(-1000,1430,1650))/100),W*.5,28,19,Glow,true);
        if (D.Nutrition<20 || D.Rest<20 || D.Exhausted || (D.Eva&&D.Oxygen<25))
            Text(D.Eva&&D.Oxygen<25?TEXT("OXYGEN LOW   /   R TO RETURN"):D.Nutrition<20?TEXT("HUNGRY   /   VISIT MESS"):TEXT("EXHAUSTED   /   REST"),34,H-257,18,Gold);
    }
    if (C->NoticeLeft>0) {
        float Y=Play?H-244:H-64;
        Box(W*.5-340,Y,680,43,Ink);
        Text(C->Notice,W*.5,Y+10,20,Gold,true);
    }
}
