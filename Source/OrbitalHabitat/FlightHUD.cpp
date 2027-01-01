#include "FlightHUD.h"
#include "ShipDeck.h"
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
        if (Review==TEXT("Pointer") || Review==TEXT("ChartInput")) {
            const bool TableTest=Review==TEXT("ChartInput");
            if (Pointer && (ReviewFrame==8 || ReviewFrame==16 || ReviewFrame==24)) {
                const int Row=ReviewFrame==8 || (TableTest && ReviewFrame==24)?2:0;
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
                if (TableTest) {
                    if (C->Page==(ReviewFrame==16?EPanel::Helm:EPanel::Route) && C->Route==2) ++PointerChecks;
                } else if (C->Page==(ReviewFrame==8?EPanel::Controls:ReviewFrame==16?EPanel::Title:EPanel::Play)) ++PointerChecks;
            }
            if (TableTest && ReviewFrame==32 && C->Page==EPanel::Route) C->Accept();
            if (ReviewFrame==42) {
                bool Passed=PointerChecks==3 && C->Started && (!TableTest || (C->Destination==2 && C->FlightTime>0));
                UE_LOG(LogTemp,Display,TEXT("Menu pointer test %s"),Passed?TEXT("passed"):TEXT("failed"));
            }
        }
        if (Review==TEXT("Directory") && ReviewFrame==10) {
            PlayerOwner->InputKey(FInputKeyEventArgs(nullptr,FInputDeviceId::CreateFromInternalId(0),EKeys::M,
                IE_Pressed,FPlatformTime::Cycles64()));
        }
        if (ReviewFrame==42) FScreenshotRequest::RequestScreenshot(true);
        if (ReviewFrame==68) FPlatformMisc::RequestExit(false);
    }
    Buttons.Reset();
    const FVoyage& D=C->State;
    float S=FMath::Min(Canvas->SizeX/1280.f,Canvas->SizeY/720.f);
    float W=Canvas->SizeX/S,H=Canvas->SizeY/S;
    const FLinearColor White(.92,.97,1),Muted(.47,.66,.74),Glow(.11,.92,.8),Gold(1,.56,.19),Ink(.004,.014,.027,.94),Red(1,.17,.12);
    float Alpha=1;
    auto Box=[&](float X,float Y,float A,float B,FLinearColor Color){
        Color.A*=Alpha;
        DrawRect(Color,X*S,Y*S,A*S,B*S);
    };
    auto Line=[&](float X,float Y,float U,float V,FLinearColor Color,float Size=1){
        Color.A*=Alpha;
        DrawLine(X*S,Y*S,U*S,V*S,Color,Size*S);
    };
    auto Text=[&](FString T,float X,float Y,float Height,FLinearColor Color,bool Center=false){
        Color.A*=Alpha;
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
    if (Page==EPanel::Helm || Page==EPanel::Route) {
        const bool Confirm=Page==EPanel::Route;
        const int To=Confirm?C->Route:C->Choice;
        auto Button=[&](float X,float Y,float Width,float Height){
            Buttons.Emplace(FVector2D(X/W,Y/H),FVector2D((X+Width)/W,(Y+Height)/H));
        };
        Box(0,0,W,116,Ink);
        Box(0,114,W,2,{.08,.43,.48});
        Text(TEXT("NAVIGATION    /    BRIDGE  01"),53,25,16,Glow);
        Text(Confirm?TEXT("Confirm transfer"):TEXT("Select destination"),50,48,42,White);
        Text(FString::Printf(TEXT("ORBIT    %s     /     %d FUEL     %d CELLS     %.0f%% HULL"),Routes::Ports[D.Port].Name,D.Fuel,D.Cells,D.Hull),W-501,56,18,Muted);
        for (int I=0; I<UE_ARRAY_COUNT(Routes::Ports); ++I) {
            FVector2D Screen;
            PlayerOwner->ProjectWorldLocationToScreen(ShipDeck::Globe(I),Screen);
            float X=Screen.X/S,Y=Screen.Y/S;
            bool Selected=I==To;
            float R=I==1?57:I==2?68:I==0?106:I==3?91:114;
            const float LabelY=Y+FMath::Min(102.f,R+8);
            if (!Confirm) Button(X-84,Y-R,168,LabelY+31-Y+R);
            FLinearColor Tint=Selected?Glow:White;
            if (Selected) {
                for (int J=0;J<64;J++) {
                    if ((J+2)%16<4 || (J>9 && J<23)) continue;
                    float A=J*PI/32,B=A+PI/32;
                    Line(X+cos(A)*R,Y+sin(A)*R,X+cos(B)*R,Y+sin(B)*R,Glow,2);
                }
            }
            Box(X-65,LabelY,130,31,Selected?FLinearColor(.01,.2,.21,.98):Ink);
            Text(FString(Routes::Ports[I].Name).ToUpper(),X,LabelY+5,19,Tint,true);
            if (D.Port==I) Text(TEXT("IN ORBIT"),X,Y-R-21,16,Gold,true);
        }
        const float Bottom=H-169;
        Box(0,Bottom,W,169,Ink);
        Box(45,Bottom+24,3,115,Glow);
        if (To>=0 && To<UE_ARRAY_COUNT(Routes::Ports) && To!=D.Port) {
            auto Leg=Routes::Legs[Routes::Tier(D.Port,To)];
            Text(FString(Routes::Ports[To].Name)+TEXT("     /     ")+Routes::Ports[To].Region,67,Bottom+22,29,White);
            Text(FString::Printf(TEXT("%s    /    %d s      •      %d fuel      %d cells      %d hull      +%d cr"),Leg.Name,Leg.Seconds,Leg.Fuel,Leg.Cells,Leg.Wear,Leg.Pay),68,Bottom+66,21,Glow);
            Text(!D.CanLaunch(To)?TEXT("Check food, rest, fuel, cells and hull before departing."):
                Confirm?TEXT("The autopilot will fly this route."):TEXT("Select a planet to review the route."),68,Bottom+109,19,Gold);
        } else Text(TEXT("Choose another orbit"),70,Bottom+60,24,Muted);
        auto Option=[&](int Index,float Y,FString T) {
            Button(W-335,Y,280,48);
            Box(W-335,Y,280,48,Index==C->Choice?FLinearColor(.02,.25,.24):FLinearColor(.025,.06,.09));
            Text(T,W-195,Y+11,21,Index==C->Choice?Glow:White,true);
        };
        if (Confirm) Option(0,Bottom+28,TEXT("Engage autopilot"));
        Option(Confirm?1:5,Bottom+88,Confirm?TEXT("Back to planets"):TEXT("Leave table"));
        return;
    }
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
        case EPanel::Lift:Heading=TEXT("Deck lift");break;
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
                TEXT("M     Hold for deck map     /     Bridge autopilot"),TEXT("Menus     Arrows and Enter, or click")};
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
        if (Page==EPanel::Shop || Page==EPanel::Power || Page==EPanel::Suit || Page==EPanel::Pause) {
            float A=X+576,B=Y+94;
            Box(A-26,B-18,521,374,Ink);
            Text(FString::Printf(TEXT("%s    /    %s"),Routes::Ports[D.Port].Name,Routes::Ports[D.Port].Region),A,B,21,Glow);
            Text(FString::Printf(TEXT("%d cr      %d food      %d fuel      %d cells"),D.Credits,D.Food,D.Fuel,D.Cells),A,B+43,23,White);
            Text(FString::Printf(TEXT("Hull %.0f%%      Oxygen %.0f%%      %d flights"),D.Hull,D.Oxygen,D.Trips),A,B+80,20,White);
            Text(FString::Printf(TEXT("Nutrition %.0f%%     Rest %.0f%%     %s"),D.Nutrition,D.Rest,D.Suit?TEXT("Suited"):TEXT("Cabin wear")),A,B+115,20,White);
            Box(A,B+165,460,1,Muted);
            {
                Text(Page==EPanel::Suit?TEXT("Exit requires suit and 80% oxygen."):TEXT("Storage     30 food   /   60 fuel   /   10 cells"),A,B+194,20,Muted);
                Text(FString::Printf(TEXT("Ore    %d / 4      Conditioning    %.0f s"),D.Ore,D.Conditioning),A,B+236,20,White);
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
            Box(X-215,22,430,87,Ink);
            Text(FString::Printf(TEXT("%s    /    %s    %.0f%%"),Leg.Name,Routes::Ports[C->Destination].Name,100*T),X,32,24,White,true);
            Text(T<.22?TEXT("DEPARTURE"):T>.78?TEXT("ORBITAL INSERTION"):Tier>=2?TEXT("FUSION TRANSIT"):TEXT("CRUISE"),X,64,16,Glow,true);
            Box(X-195,94,390,4,Muted);
            Box(X-195,94,390*T,4,Glow);
            Box(X-228,H-133,456,39,Ink);
            Text(FString::Printf(TEXT("FUEL   %02d     /     CELLS   %02d"),D.Fuel,D.Cells),44,H-67,18,White);
            Text(FString::Printf(TEXT("ETA    %.0f s"),FMath::CeilToFloat(Leg.Seconds-C->FlightTime)),W-165,H-67,18,Glow);
            Text(TEXT("AUTOPILOT     /     TRANSFER IN PROGRESS"),X,H-125,19,Glow,true);
            return;
        }
        // Persistent vitals, independent of the navigation display.
        const FLinearColor Green(.15,.95,.56),Energy(1,.71,.18),Back(.002,.009,.018,.85);
        Box(29,26,292,104,Back);
        Box(29,26,3,104,Glow);
        for (int I=0;I<2;++I) {
            float Y=48+I*30,Value=I?D.Stamina:D.Health;
            auto Color=Value<20?Red:I?Energy:Green;
            if (!I) {
                Line(41,Y,47,Y,Color,2); Line(47,Y,51,Y-7,Color,2);
                Line(51,Y-7,55,Y+7,Color,2); Line(55,Y+7,59,Y,Color,2); Line(59,Y,64,Y,Color,2);
            } else {
                Line(57,Y-9,47,Y+1,Color,3); Line(47,Y+1,57,Y-1,Color,3); Line(57,Y-1,49,Y+9,Color,3);
            }
            for (int J=0;J<10;++J) {
                float U=74+J*19;
                Box(U,Y-5,17,10,{.06,.11,.14});
                float Length=17*FMath::Clamp((Value-J*10)/10.f,0.f,1.f);
                if (Length>0) {
                    Box(U,Y-5,Length,10,Color);
                    Box(U,Y-5,Length,2,{1,1,1,.36});
                }
            }
            Text(FString::Printf(TEXT("%.0f"),Value),289,Y-11,20,White,true);
        }
        Text(FString::Printf(TEXT("FOOD   %.0f%%     REST   %.0f%%      %d cr"),D.Nutrition,D.Rest,D.Credits),46,101,16,Muted);
        const FVector P=C->GetActorLocation();
        const bool Map=PlayerOwner->IsInputKeyDown(EKeys::M);
        Alpha=Map?1.f:1-FMath::SmoothStep(2.f,2.55f,C->StillTime);
        if (Alpha>0) {
            bool Cabin=P.Z<750 && !D.Eva, Lower=P.Z<1390 && !D.Eva && !Cabin;
            float X=198,Y=H-114;
            float Scale=D.Eva?.022f:.057f;
            Box(X-170,Y-106,340,187,Back);
            Text(FString(Routes::Ports[D.Port].Name).ToUpper()+TEXT("     /     ")+(D.Eva?TEXT("EVA"):Cabin?TEXT("QUARTERS"):Lower?TEXT("02   OPERATIONS"):TEXT("01   COMMAND")),X-153,Y-101,16,White);
            Text(TEXT("BOW   >"),X+98,Y-101,15,Glow);
            auto Plan=[&](float A,float B,float U,float V,FLinearColor Color) {
                Box(X+(A-U/2)*Scale,Y+(B-V/2)*Scale,U*Scale,V*Scale,Color);
            };
            auto Bay=[&](int U,int V,int Width,int Depth) {
                Plan(U,V,Width,Depth,{.16,.26,.32,.84});
                Plan(U,V,Width-54,Depth-54,{.013,.034,.056,.99});
                for (int J=-Depth/2+60;J<Depth/2-20;J+=104)
                    Plan(U,V+J,Width-64,10,{.24,.5,.63,.16});
            };
            Bay(0,0,3000,400);
            for (int Side : {-1,1}) {
                Bay(2100*Side,0,1190,1400);
                Plan(1500*Side,0,68,177,Gold);
                for (int I=-1;I<=1;++I) {
                    Bay(1000*I,700*Side,994,990);
                    Plan(1000*I,200*Side,186,56,Glow);
                    if (I<1) Plan(1000*I+500,700*Side,58,186,Glow);
                }
            }
            if (D.Eva) {
                Plan(-1000,1430,340,340,Glow);
                if (!D.Salvaged) Plan(-2240,1620,360,360,Gold);
            } else {
                // Each glyph is drawn at screen resolution over a recessed plate.
                for (int I=0;I<8;++I) {
                    float A=X+(I<6?(I%3-1)*57:I==6?-120:120);
                    float B=Y+(I<3?-40:I<6?40:0);
                    FLinearColor T=I==2&&!Lower?Red:I==1?Gold:Glow;
                    auto Stroke=[&](int a,int b,int c,int d){ Line(A+a,B+b,A+c,B+d,T,2); };
                    auto Ring=[&](float R) {
                        for(int J=0;J<12;J++) {
                            double Q=PI*J/6;
                            Line(A+R*cos(Q),B+R*sin(Q),A+R*cos(Q+PI/6),B+R*sin(Q+PI/6),T,1.7);
                        }
                    };
                    Box(A-14,B-14,28,28,{.002,.01,.024,.96});
                    Box(A-13,B-14,7,1,T); Box(A+6,B+13,7,1,T);
                    switch (Lower && I!=1?I+8:I) {
                    case 0: Stroke(-8,-5,0,-9);Stroke(0,-9,8,-5);Stroke(-8,-5,0,-1);Stroke(0,-1,8,-5);
                        Stroke(-8,-5,-8,5);Stroke(8,-5,8,5);Stroke(-8,5,0,9);Stroke(0,9,8,5);Stroke(0,-1,0,9);break;
                    case 1: for (int J : {-1,1}) {Stroke(-6,3*J,0,9*J);Stroke(0,9*J,6,3*J);} break;
                    case 2: Box(A-3,B-9,6,18,T);Box(A-9,B-3,18,6,T);break;
                    case 3: Ring(5);Stroke(-8,-8,8,8);Stroke(-8,8,8,-8);break;
                    case 4: Stroke(-5,9,-5,-9);Stroke(-8,-9,-8,-3);Stroke(-2,-9,-2,-3);Stroke(-8,-3,-2,-3);
                        Stroke(6,9,6,-9);Stroke(6,-9,3,1);Stroke(3,1,6,1);break;
                    case 5: Stroke(0,9,0,-1);for (int J : {-1,1}) {Stroke(0,1,8*J,-7);Stroke(8*J,-7,2*J,-6);Stroke(2*J,-6,0,1);}break;
                    case 6: Ring(8);Ring(3);for(int J : {-1,1}) {Stroke(0,5*J,0,11*J);Stroke(5*J,0,11*J,0);}break;
                    case 7: Stroke(0,-9,8,8);Stroke(0,-9,-8,8);Stroke(-8,8,0,4);Stroke(0,4,8,8);break;
                    case 8: Stroke(-8,8,5,-5);Stroke(1,-8,5,-5);Stroke(5,-5,9,-4);Stroke(1,-8,0,-3);break;
                    case 10: Stroke(-3,-9,-3,-2);Stroke(3,-9,3,-2);Stroke(-3,-2,-8,8);Stroke(3,-2,8,8);Stroke(-8,8,8,8);Stroke(-5,3,5,3);break;
                    case 11: Ring(8);Stroke(-8,0,8,0);Stroke(0,-8,0,8);break;
                    case 12: Stroke(-9,0,9,0);for(int J : {-1,1}) {Stroke(6*J,-6,6*J,6);Stroke(9*J,-3,9*J,3);}break;
                    case 13: Ring(4);Ring(9);Stroke(0,0,7,-8);break;
                    case 14: Stroke(-9,8,-9,-7);Stroke(9,8,9,-7);Stroke(-9,-7,9,-7);Stroke(-6,0,6,0);break;
                    case 15: Ring(7);Stroke(-10,5,10,-5);break;
                    }
                }
            }
            if (Map && !D.Eva) {
                // Keep the legend beside the same symbols the crew sees in motion.
                const TCHAR* Main[]={TEXT("Freight"),TEXT("Crew lift"),TEXT("Medical"),TEXT("Drones & airlock"),
                    TEXT("Mess"),TEXT("Hydroponics"),TEXT("Engineering"),TEXT("Bridge")};
                const TCHAR* Ops[]={TEXT("Fabrication"),TEXT("Lift lobby"),TEXT("Laboratory"),TEXT("Life support"),
                    TEXT("Gym"),TEXT("Communications"),TEXT("Hangar"),TEXT("Observatory")};
                Box(X-170,Y-294,340,185,Back);
                Text(TEXT("PORT"),X-153,Y-285,15,Muted);
                Text(TEXT("STARBOARD"),X+7,Y-285,15,Muted);
                for (int J=0; J<2; ++J) for (int I=0; I<4; ++I) {
                    int K=I<3?I+J*3:6+J;
                    if (I==3) Text(J?TEXT("BOW"):TEXT("AFT"),X-153+J*160,Y-168,15,Muted);
                    Text(Lower?Ops[K]:Main[K],X-153+J*160,Y+(I==3?-146:-260+28*I),18,I==3?Glow:White);
                }
            }
            float MX=X+FMath::Clamp(float((Cabin?0:P.X)*Scale),-159.f,159.f);
            float MY=Y+FMath::Clamp(float((Cabin?-960:P.Y)*Scale),-70.f,70.f);
            FVector Dir=FRotator(0,C->GetControlRotation().Yaw,0).Vector();
            for (int Pass : {0,1}) for (int Side : {-1,1})
                Line(MX+Dir.X*8,MY+Dir.Y*8,MX-Dir.X*5+Side*Dir.Y*6,MY-Dir.Y*5-Side*Dir.X*6,Pass?White:Back,Pass?3:6);
        }
        Alpha=1;
        if (D.Eva) {
            Box(W*.5-150,53,300,6,Back);
            Box(W*.5-150,53,3*D.Oxygen,6,D.Oxygen<25?Red:Glow);
            Text(FString::Printf(TEXT("OXYGEN    %.0f%%"),D.Oxygen),W*.5,65,17,White,true);
        }
        FString Prompt=C->Prompt();
        if (!Prompt.IsEmpty()) {
            Box(W*.5f-210,H-192,420,46,Ink);
            if (C->WorkLeft>0) {
                Box(W*.5-210,H-150,420*(1-C->WorkLeft/1.4f),4,Glow);
                Text(Prompt,W*.5,H-181,21,Glow,true);
            } else Text(FString(TEXT("[ E ]    "))+Prompt,W*.5,H-181,21,White,true);
        }
        if (D.Eva) Text(FString::Printf(TEXT("AIRLOCK    %.0f m     /     R   tether return"),FVector::Dist(C->GetActorLocation(),FVector(-1000,1430,1650))/100),W*.5,28,19,Glow,true);
        if (D.Nutrition<20 || D.Rest<20 || D.Exhausted || (D.Eva&&D.Oxygen<25))
            Text(D.Eva&&D.Oxygen<25?TEXT("OXYGEN LOW   /   R TO RETURN"):D.Nutrition<20?TEXT("HUNGRY   /   VISIT MESS"):TEXT("EXHAUSTED   /   REST"),34,143,18,Gold);
    }
    if (C->NoticeLeft>0) {
        float Y=Play?H-244:H-64;
        Box(W*.5-340,Y,680,43,Ink);
        Text(C->Notice,W*.5,Y+10,20,Gold,true);
    }
}
