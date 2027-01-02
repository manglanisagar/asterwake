#include "OrbitalCharacter.h"
#include "FlightHUD.h"
#include "StarChart.h"
#include "Trajectory.h"
#include "Camera/CameraActor.h"
#include "Components/StaticMeshComponent.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "OrbitalWorld.h"
#include "ShipDeck.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "EngineUtils.h"

namespace
{
FString SaveName(int Index)
{
    if (FParse::Param(FCommandLine::Get(),TEXT("CheckVoyage"))) {
        static const FString Prefix=TEXT("Test-")+FGuid::NewGuid().ToString();
        return Prefix+FString::FromInt(Index);
    }
    return FString::Printf(TEXT("Asterwake-%d"),Index+1);
}
AOrbitalWorld* Vessel(UWorld* World)
{
    TActorIterator<AOrbitalWorld> I(World);
    return I ? *I : nullptr;
}
UVoyageSave* ReadSlot(int Index)
{
    if (!UGameplayStatics::DoesSaveGameExist(SaveName(Index),0)) return nullptr;
    auto* File=Cast<UVoyageSave>(UGameplayStatics::LoadGameFromSlot(SaveName(Index),0));
    if (!File || File->Version!=1) return nullptr;
    const auto& D=File->Data;
    if (D.Port<0 || D.Port>=UE_ARRAY_COUNT(Routes::Ports) || D.Position.ContainsNaN()
        || D.View.ContainsNaN() || D.Facing.ContainsNaN() || D.Health<=0 || (D.Eva&&!D.Suit)) return nullptr;
    const int To=File->Destination;
    if (To!=-1) {
        if (To<0 || To>=UE_ARRAY_COUNT(Routes::Ports) || To==D.Port || D.Eva) return nullptr;
        const auto L=Routes::Legs[Routes::Tier(D.Port,To)];
        if (File->FlightTime<0 || File->FlightTime>=L.Seconds || D.Fuel<L.Fuel || D.Cells<L.Cells || D.Hull<=L.Wear) return nullptr;
    }
    return File;
}
}

void AOrbitalCharacter::Notify(FString Message)
{
    Notice=MoveTemp(Message);
    NoticeLeft=4.f;
}

void AOrbitalCharacter::Panel(EPanel Next)
{
    auto* PC=Cast<APlayerController>(GetController());
    if (!PC) return;
    if (Next==EPanel::Title && !Pilot) {
        Pilot=GetWorld()->SpawnActor<ACameraActor>(FVector(3200,0,1600),FRotator(-17,-29,0));
        if (Pilot) {
            Pilot->GetCameraComponent()->SetFieldOfView(83);
            PC->SetViewTarget(Pilot);
            if (PC->PlayerCameraManager) PC->PlayerCameraManager->UpdateCamera(0);
        }
    }
    const bool AtTable=Next==EPanel::Helm || Next==EPanel::Route;
    if (AtTable && !Chart) {
        Chart=GetWorld()->SpawnActor<AStarChart>(FVector(0,3000000,0),FRotator::ZeroRotator);
        if (!Chart) { Notify(TEXT("Navigation offline")); return; }
        Chart->Open(State.Port);
        PC->SetViewTarget(Chart);
        if (PC->PlayerCameraManager) PC->PlayerCameraManager->UpdateCamera(0);
        Chart->Advance(.01f);
    } else if (!AtTable && Chart) {
        PC->SetViewTarget(this);
        Chart->Destroy();
        Chart=nullptr;
    }
    Page=Next;
    Choice=0;
    if (auto* H=Cast<AFlightHUD>(PC->GetHUD())) H->ShowPointer(Next!=EPanel::Play);
    SprintHeld=false;
    if (Next==EPanel::Save || Next==EPanel::Load) {
        Slots.Reset();
        for (int I=0; I<(Next==EPanel::Load?4:3); ++I) {
            auto* File=ReadSlot(I);
            FString Info=File?FString::Printf(TEXT("%s    %s"),Routes::Ports[File->Data.Port].Name,*File->Data.Stamp):TEXT("Empty");
            if (File && File->Destination!=-1) Info=FString::Printf(TEXT("To %s   %s"),Routes::Ports[File->Destination].Name,*File->Data.Stamp);
            Slots.Add(I==3?FString(TEXT("Auto     "))+Info:FString::Printf(TEXT("0%d     %s"),I+1,*Info));
        }
    }
    if (Next==EPanel::Helm) Choice=Chart->Focus;
    if (Next==EPanel::Play) {
        PC->SetPause(false);
        CaptureMouse();
    } else {
        ReleaseMouse();
        PC->SetPause(true);
    }
}

void AOrbitalCharacter::StartGame(const FVoyage& Data)
{
    if (Director) SkipShot();
    State=Data;
    WorkLeft=StillTime=0;
    CastChecked<APlayerController>(GetController())->SetViewTarget(this);
    if (Pilot) { Pilot->Destroy(); Pilot=nullptr; }
    if (auto* W=Vessel(GetWorld())) {
        W->SetTransit(0,0,0);
        W->OrbitView(State.Port);
    }
    FlightTime=0;
    Started=true;
    Destination=-1;
    NoticeLeft=0;
    GetCharacterMovement()->StopMovementImmediately();
    GetCharacterMovement()->SetMovementMode(State.Eva?MOVE_Flying:MOVE_Walking);
    SetActorLocationAndRotation(State.Position,State.Facing,false,nullptr,ETeleportType::TeleportPhysics);
    GetController()->SetControlRotation(State.View);
    if (State.Third!=bThirdPerson) CameraMode();
    if (auto* W=Vessel(GetWorld())) {
        if (State.Lights!=W->bLightsOn) W->ToggleLights();
        if (State.Night!=W->bNight) W->ToggleNight();
    }
    SetSuit();
    Music();
    Panel(EPanel::Play);
}

void AOrbitalCharacter::SaveSlot(int Index)
{
    // An arrival reached while capturing a view must not replace the player's autosave.
    if (FParse::Param(FCommandLine::Get(),TEXT("DeckCapture"))) return;
    auto* File=CastChecked<UVoyageSave>(UGameplayStatics::CreateSaveGameObject(UVoyageSave::StaticClass()));
    State.Position=GetActorLocation();
    State.Facing=GetActorRotation();
    State.View=GetControlRotation();
    State.Third=bThirdPerson;
    State.Stamp=FDateTime::Now().ToString(TEXT("%d %b  %H:%M"));
    if (auto* W=Vessel(GetWorld())) {
        State.Lights=W->bLightsOn;
        State.Night=W->bNight;
    }
    File->Data=State;
    File->Destination=Destination;
    File->FlightTime=FlightTime;
    bool Saved=UGameplayStatics::SaveGameToSlot(File,SaveName(Index),0);
    if (Index==3) {
        if (!Saved) Notify(TEXT("Autosave failed. Check disk space."));
        return;
    }
    Panel(EPanel::Pause);
    Notify(Saved?TEXT("Voyage saved"):TEXT("Save failed. Check available disk space."));
}

bool AOrbitalCharacter::LoadSlot(int Index)
{
    if (auto* File=ReadSlot(Index)) {
        StartGame(File->Data);
        if (File->Destination!=-1) Launch(File->Destination,File);
        else Sequence(EShot::Boarding);
        Notify(TEXT("Voyage restored"));
        return true;
    }
    Notify(TEXT("No readable voyage in this slot"));
    return false;
}

TArray<FString> AOrbitalCharacter::Rows() const
{
    const FString Sound=State.Music?TEXT("Music     /     On"):TEXT("Music     /     Off");
    switch (Page) {
    case EPanel::Title: return {TEXT("New voyage"),TEXT("Load game"),TEXT("Controls"),Sound,TEXT("Quit")};
    case EPanel::Pause: return {TEXT("Resume"),TEXT("Save game"),TEXT("Load game"),TEXT("Controls"),Sound,TEXT("Quit")};
    case EPanel::Lost: return {TEXT("Load game"),TEXT("New voyage"),TEXT("Quit")};
    case EPanel::Controls: return {TEXT("Slower look     -"),TEXT("Faster look     +"),
        Movies?TEXT("Cinematics     /     On"):TEXT("Cinematics     /     Off"),TEXT("Back")};
    case EPanel::Load:
    case EPanel::Save: { auto List=Slots; List.Add(TEXT("Back")); return List; }
    case EPanel::Confirm: return {TEXT("Cancel"),TEXT("Overwrite slot")};
    case EPanel::Shop: return {TEXT("3 rations                       6 cr"),TEXT("6 fuel                           24 cr"),
        TEXT("1 fusion cell               60 cr"),TEXT("Sell 2 rations               +3 cr"),TEXT("Leave")};
    case EPanel::Power: return {TEXT("Repair hull  +30        18 cr"),TEXT("Refine fuel  +4         2 rations"),TEXT("Cycle deck lights"),TEXT("Leave")};
    case EPanel::Suit: return {State.Suit?TEXT("Remove suit"):TEXT("Equip pressure suit"),TEXT("Cycle airlock   /   EVA"),TEXT("Leave")};
    case EPanel::Lift: return {TEXT("01     Command deck"),TEXT("02     Operations deck"),TEXT("03     Private quarters"),TEXT("Back")};
    case EPanel::Route: return {TEXT("Engage autopilot"),TEXT("Back")};
    case EPanel::Helm: {
        TArray<FString> List;
        for (const auto& Body : Chart->Bodies) List.Add(Body.Name);
        List.Add(Chart->CanEnter()?TEXT("Zoom in"):TEXT("Review route"));
        List.Add(Chart->Scale==EChartScale::Galaxy?TEXT("Reset view"):TEXT("Zoom out"));
        List.Add(TEXT("Leave table"));
        return List;
    }
    default: return {};
    }
}

void AOrbitalCharacter::ChartFocus(int Index)
{
    Choice=Index;
    if (Page==EPanel::Helm && Chart && Chart->Bodies.IsValidIndex(Index)) Chart->Focus=Index;
}

void AOrbitalCharacter::ChartIn()
{
    if (Page!=EPanel::Helm || !Chart) return;
    if (Chart->CanEnter()) Chart->Enter();
    else Chart->Zoom(1);
    Panel(EPanel::Helm);
}
void AOrbitalCharacter::ChartOut()
{
    if (Page!=EPanel::Helm || !Chart) return;
    if (Chart->Scale==EChartScale::Galaxy) Chart->ResetView();
    else Chart->Ascend();
    Panel(EPanel::Helm);
}
void AOrbitalCharacter::ChartReset()
{
    if (Page==EPanel::Helm && Chart) Chart->ResetView();
}

void AOrbitalCharacter::ChartPick(int Index)
{
    const int Count=Chart->Bodies.Num();
    if (Index==Count+2) { Panel(EPanel::Play); return; }
    if (Index==Count+1) { ChartOut(); return; }
    ChartFocus(Index);
    if (Chart->CanEnter()) { ChartIn(); return; }
    Route=Chart->Destination();
    if (Route!=State.Port) Panel(EPanel::Route);
}

void AOrbitalCharacter::Up() { int N=Rows().Num(); if (N) ChartFocus((Choice+N-1)%N); }
void AOrbitalCharacter::Down() { int N=Rows().Num(); if (N) ChartFocus((Choice+1)%N); }
void AOrbitalCharacter::Accept() {if (Director) { SkipShot(); return; }  Pick(Choice); }
void AOrbitalCharacter::Click()
{
    if (Director) { SkipShot(); return; }
    if (Page==EPanel::Play) { CaptureMouse(); return; }
    if (auto* PC=Cast<APlayerController>(GetController()))
        if (auto* H=Cast<AFlightHUD>(PC->GetHUD())) Pick(H->Hover);
}
void AOrbitalCharacter::Back()
{
    if (Director) { SkipShot(); return; }
    NoticeLeft=0;
    switch (Page) {
    case EPanel::Play: Panel(EPanel::Pause); break;
    case EPanel::Title: case EPanel::Lost: break;
    case EPanel::Load: case EPanel::Controls: Panel(Previous); break;
    case EPanel::Save: Panel(EPanel::Pause); break;
    case EPanel::Route: Panel(EPanel::Helm); break;
    case EPanel::Helm:
        if (Chart->Scale==EChartScale::Galaxy) Panel(EPanel::Play);
        else ChartOut();
        break;
    case EPanel::Confirm: Panel(EPanel::Save); break;
    default: Panel(EPanel::Play); break;
    }
}

void AOrbitalCharacter::Pick(int I)
{
    const auto List=Rows();
    if (!List.IsValidIndex(I)) return;
    if (Page==EPanel::Helm) { ChartPick(I); return; }
    NoticeLeft=0;
    if (Page==EPanel::Title || Page==EPanel::Pause || Page==EPanel::Lost) {
        Previous=Page;
        if (I==List.Num()-1) {
            UKismetSystemLibrary::QuitGame(this,Cast<APlayerController>(GetController()),EQuitPreference::Quit,false);
        } else if ((Page==EPanel::Title && I==0)||(Page==EPanel::Lost && I==1)) {
            FVoyage Fresh;
            Fresh.Position=StartingTransform.GetLocation();
            Fresh.View=StartingView;
            Fresh.Music=State.Music;
            StartGame(Fresh);
            Sequence(EShot::Boarding);
            Notify(TEXT("Bridge ahead    /    Engineering aft    /    E to interact"));
        } else if (I==0 && Page==EPanel::Pause) Back();
        else if (I==1 && Page==EPanel::Pause) {
            Panel(EPanel::Save);
        }
        else if (Page==EPanel::Lost || I==(Page==EPanel::Title?1:2)) Panel(EPanel::Load);
        else if (I==List.Num()-3) Panel(EPanel::Controls);
        else { State.Music=!State.Music; Music(); }
        return;
    }
    if (Page==EPanel::Confirm) { if (I) SaveSlot(Slot); else Back(); return; }
    if (I==List.Num()-1) { Back(); return; }
    if (Page==EPanel::Controls) {
        if (I==2) Movies=!Movies;
        else LookPercent=FMath::Clamp(LookPercent+(I?5:-5),5,100);
        GConfig->SetInt(TEXT("Asterwake"),TEXT("LookPercent"),LookPercent,GGameUserSettingsIni);
        GConfig->SetBool(TEXT("Asterwake"),TEXT("Movies"),Movies,GGameUserSettingsIni);
        GConfig->Flush(false,GGameUserSettingsIni);
        return;
    }
    if (Page==EPanel::Load) { LoadSlot(I); return; }
    if (Page==EPanel::Save) {
        Slot=I;
        if (UGameplayStatics::DoesSaveGameExist(SaveName(I),0)) Panel(EPanel::Confirm);
        else SaveSlot(I);
        return;
    }
    if (Page==EPanel::Lift) {
        FVector Target=I==2?FVector(-30,0,96):FVector(0,-935,(I==0?ShipDeck::Height:ShipDeck::Lower)+94);
        FRotator Facing(-8,I==2?0:90,0);
        GetCharacterMovement()->StopMovementImmediately();
        SetActorLocationAndRotation(Target,FRotator(0,Facing.Yaw,0),false,nullptr,ETeleportType::TeleportPhysics);
        GetController()->SetControlRotation(Facing);
        StillTime=0;
        Panel(EPanel::Play);
        Notify(I==0?TEXT("01    /    Command"):I==1?TEXT("02    /    Operations"):TEXT("03    /    Private quarters"));
        return;
    }
    if (Page==EPanel::Shop) {
        bool OK=false;
        if (I==0) OK=State.Buy(State.Food,3,6,30);
        if (I==1) OK=State.Buy(State.Fuel,6,24,60);
        if (I==2) OK=State.Buy(State.Cells,1,60,10);
        if (I==3 && State.Food>=2) { State.Food-=2; State.Credits+=3; OK=true; }
        Notify(OK?TEXT("Trade complete"):TEXT("Check credits, supplies and hold capacity"));
    } else if (Page==EPanel::Power) {
        if (I==0 && State.Credits>=18 && State.Hull<100) {
            State.Credits-=18; State.Hull=FMath::Min(100.f,State.Hull+30); Notify(TEXT("Hull patched"));
        } else if (I==1 && State.Food>=2 && State.Fuel<=56) {
            State.Food-=2; State.Fuel+=4; Notify(TEXT("Biofuel transferred"));
        } else if (I==2) { Lights(); Notify(TEXT("Lighting changed")); }
        else Notify(TEXT("Check supplies and available capacity"));
    } else if (Page==EPanel::Suit) {
        if (!I) { State.Suit=!State.Suit; SetSuit(); }
        else if (!State.Suit || State.Oxygen<80) Notify(TEXT("Suit and at least 80% oxygen required"));
        else { Back(); Spacewalk(true); }
    } else if (Page==EPanel::Route) Launch(Route);
}

EStation AOrbitalCharacter::Nearby() const
{
    FVector P=GetActorLocation();
    if (Destination>=0) return EStation::None;
    if (State.Eva) {
        if (FVector::Dist(P,FVector(-1000,1430,1650))<240) return EStation::Lock;
        if (!State.Salvaged && FVector::Dist(P,FVector(-2240,1620,2010))<225) return EStation::Salvage;
        return EStation::None;
    }
    if (P.Z<750) return EStation::Quarters;
    double Best=146;
    EStation Match=EStation::None;
    for (auto& Station : ShipDeck::Stations) {
        FVector Delta=P-Station.Floor;
        if (FMath::Abs(Delta.Z-90)>60 || (Delta|Station.Forward())<0) continue;
        double Distance=Delta.Size2D();
        if (Distance<Best) {
            Best=Distance;
            Match=Station.Action;
        }
    }
    return Match;
}

FString AOrbitalCharacter::Prompt() const
{
    switch (Nearby()) {
    case EStation::Quarters:return TEXT("Deck lift");
    case EStation::Sleep:return TEXT("Sleep  /  8 hours   -15 nutrition");
    case EStation::Mess:return TEXT("Eat a ration   +42 nutrition");
    case EStation::Grow:return State.Crop>0?FString::Printf(TEXT("Growing   %.0f s"),State.Crop):TEXT("Harvest two rations");
    case EStation::Medical:return State.Repair>0?FString::Printf(TEXT("Sterilizing   %.0f s"),State.Repair):TEXT("Treat injuries");
    case EStation::Trade:return TEXT("Freight exchange");
    case EStation::Drone:return State.Survey>0?FString::Printf(TEXT("Survey underway   %.0f s"),State.Survey):TEXT("Dispatch survey drone  /  +18 cr");
    case EStation::Reactor:return TEXT("Engineering console");
    case EStation::Helm:return TEXT("Open star chart");
    case EStation::Shuttle:return State.ShuttleUsed?TEXT("Shuttle away until next orbit"):TEXT("Unload shuttle   +1 ore");
    case EStation::Fabricate:return State.Ore?TEXT("Fabricate fusion cell   -1 ore"):TEXT("Collect ore in the hangar");
    case EStation::Oxygen:return TEXT("Service suit   /   Refill oxygen");
    case EStation::Train:return TEXT("Conditioning   /   -8 nutrition");
    case EStation::Observe:return State.ResearchStage?TEXT("Orbit scanned"):TEXT("Record orbital spectrum");
    case EStation::Research:return State.ResearchStage==1?TEXT("Analyze telescope data"):TEXT("Spectroscopy lab");
    case EStation::Comms:return TEXT("Transmit findings   /   +42 cr");
    case EStation::Suit:return TEXT("Suit locker and airlock");
    case EStation::Lock:return TEXT("Board Asterwake");
    case EStation::Salvage:return TEXT("Recover supply pod");
    default:return {};
    }
}

void AOrbitalCharacter::Use(EStation Action)
{
    switch (Action) {
    case EStation::Quarters: Panel(EPanel::Lift); break;
    case EStation::Shuttle:
        if (State.ShuttleUsed) Notify(TEXT("Shuttle returns at the next orbit"));
        else if (State.Ore>=4) Notify(TEXT("Ore bin full. Visit fabrication."));
        else { State.ShuttleUsed=true; ++State.Ore; Notify(TEXT("Ore unloaded    /    Take it to fabrication")); }
        break;
    case EStation::Fabricate:
        if (!State.Ore || State.Cells>=10) Notify(TEXT("Requires one ore and space for a cell"));
        else { --State.Ore; ++State.Cells; Notify(TEXT("Fusion cell installed")); }
        break;
    case EStation::Oxygen:
        State.Oxygen=100;
        State.Suit=true;
        SetSuit();
        Notify(TEXT("Suit sealed    /    Oxygen full"));
        break;
    case EStation::Train:
        if (State.Nutrition<=8) Notify(TEXT("Eat before training"));
        else if (State.Conditioning>0) Notify(TEXT("Conditioning already active"));
        else { State.Nutrition-=8; State.Conditioning=180; Notify(TEXT("Reduced sprint cost for three minutes")); }
        break;
    case EStation::Observe:
        if (!State.ResearchStage) { State.ResearchStage=1; Notify(TEXT("Spectrum recorded    /    Analyze in the laboratory")); }
        else Notify(TEXT("Spectrum already recorded"));
        break;
    case EStation::Research:
        if (State.ResearchStage==1) { State.ResearchStage=2; Notify(TEXT("Analysis complete    /    Visit communications")); }
        else Notify(State.ResearchStage?TEXT("Analysis already complete"):TEXT("Scan this orbit at the observatory first"));
        break;
    case EStation::Comms:
        if (State.ResearchStage==2) { State.ResearchStage=3; State.Credits+=42; Notify(TEXT("Research transmitted    /    +42 cr")); }
        else Notify(State.ResearchStage==3?TEXT("Report sent. Travel to a new orbit."):TEXT("Requires an analyzed spectrum from the laboratory"));
        break;
    case EStation::Sleep:
        if (State.Nutrition<=15) { Notify(TEXT("Eat before resting")); break; }
        State.Nutrition-=15;
        State.Stamina=State.Rest=100;
        State.Exhausted=false;
        State.Health=FMath::Min(100.f,State.Health+25);
        State.Crop=State.Survey=State.Repair=0;
        State.Elapsed+=28800;
        Notify(TEXT("Eight hours later    /    Rested"));
        break;
    case EStation::Mess:
        if (!State.Food) Notify(TEXT("Out of food. Harvest in hydroponics."));
        else if (State.Nutrition>=99) Notify(TEXT("Already full"));
        else { --State.Food; State.Nutrition=FMath::Min(100.f,State.Nutrition+42); Notify(TEXT("Meal served")); }
        break;
    case EStation::Grow:
        if (State.Crop<=0 && State.Food<=28) { State.Food+=2; State.Crop=95; Notify(TEXT("Two rations stored")); }
        else if (State.Food>28) Notify(TEXT("Food storage full"));
        break;
    case EStation::Medical:
        if (State.Health>=100) Notify(TEXT("No injuries detected"));
        else if (State.Repair<=0) { State.Health=100; State.Repair=120; Notify(TEXT("Treatment complete")); }
        break;
    case EStation::Drone:
        if (State.Survey<=0) { State.Credits+=18; State.Survey=75; Notify(TEXT("Survey contract accepted   +18 cr")); }
        break;
    case EStation::Trade: Panel(EPanel::Shop); break;
    case EStation::Helm: Panel(EPanel::Helm); break;
    case EStation::Reactor: Panel(EPanel::Power); break;
    case EStation::Suit: Panel(EPanel::Suit); break;
    case EStation::Lock: Spacewalk(false); break;
    case EStation::Salvage:
        if (!State.Salvaged) {
            State.Salvaged=true;
            State.Credits+=32;
            State.Hull=FMath::Min(100.f,State.Hull+12);
            SetSuit();
            Notify(TEXT("Recovered spares   +32 cr   /   Hull patched"));
        }
        break;
    default: Notify(TEXT("Move closer to a station")); break;
    }
}

void AOrbitalCharacter::UpdateLife(float Dt)
{
    if (!Started || Page!=EPanel::Play) return;
    NoticeLeft-=Dt;
    if (WorkLeft>0) {
        if (Nearby()!=Work) { WorkLeft=0; Notify(TEXT("Station disconnected")); }
        else {
            WorkLeft-=Dt;
            if (WorkLeft<=0) Use(Work);
        }
    }
    bool Fast=SprintHeld && !State.Exhausted && !State.Eva && Destination<0;
    GetCharacterMovement()->MaxWalkSpeed=Fast?RunSpeed:WalkSpeed;
    StillTime=GetVelocity().SizeSquared()>4?0.f:StillTime+Dt;
    State.Advance(Dt,Fast && GetVelocity().Size2D()>170);
    if (State.Health<=0) { Panel(EPanel::Lost); return; }
    UpdateFlight(Dt);
}

void AOrbitalCharacter::CheckVoyage()
{
    int Count=0, Errors=0;
    auto Verify=[&](bool OK,const TCHAR* Name) {
        ++Count;
        if (!OK) {
            ++Errors;
            UE_LOG(LogTemp,Error,TEXT("Voyage failed   %s"),Name);
        }
    };
    Panel(EPanel::Title);
    Pick(2);
    Verify(Page==EPanel::Controls && UGameplayStatics::IsGamePaused(this),TEXT("controls pause"));
    Back(); Accept();
    Verify(Started && Page==EPanel::Play && !UGameplayStatics::IsGamePaused(this),TEXT("start"));
    FVoyage Fresh=State;
    SprintStart();
    UpdateLife(.01f);
    Verify(GetCharacterMovement()->MaxWalkSpeed==RunSpeed,TEXT("sprint"));
    State.Exhausted=true;
    State.Stamina=0;
    UpdateLife(.01f);
    Verify(GetCharacterMovement()->MaxWalkSpeed==WalkSpeed,TEXT("exhaustion limits sprint"));
    SprintEnd();
    State=Fresh;
    for (auto& Station : ShipDeck::Stations) {
        SetActorLocation(Station.Approach());
        Verify(Nearby()==Station.Action,Station.Label);
    }
    SetActorLocation({1000,-700,1590});
    Verify(Nearby()==EStation::None,TEXT("no room-wide treatment"));
    SetActorLocation({0,700,1590});
    Verify(Nearby()==EStation::None,TEXT("no room-wide meals"));
    SetActorLocation({0,1000,1590});
    Interact();
    SetActorLocation({0,700,1590});
    UpdateLife(2);
    Verify(State.Food==Fresh.Food && WorkLeft<=0,TEXT("walking away cancels station"));
    SetActorLocation({0,1000,1590});
    Interact(); UpdateLife(2);
    Verify(State.Food==Fresh.Food-1,TEXT("galley station"));
    SetActorLocation({0,-1000,1590});
    Interact(); Pick(1);
    Verify(FMath::Abs(GetActorLocation().Z-ShipDeck::Lower-94)<1,TEXT("operations lift"));
    Use(EStation::Shuttle); Use(EStation::Shuttle); Use(EStation::Fabricate);
    Verify(State.Ore==0 && State.Cells==Fresh.Cells+1,TEXT("ore conversion"));
    Use(EStation::Observe); Use(EStation::Research); Use(EStation::Comms); Use(EStation::Comms);
    Verify(State.Credits==Fresh.Credits+42,TEXT("single research reward"));
    SaveSlot(2); Back();
    Verify(LoadSlot(2) && State.ResearchStage==3 && GetActorLocation().Z<1200,TEXT("lower deck save"));
    UGameplayStatics::DeleteGameInSlot(SaveName(2),0);
    StartGame(Fresh);
    State.Health=48; State.Stamina=10; State.Nutrition=10;
    State.Advance(1,false);
    Verify(State.Health<48.2 && State.Stamina<12,TEXT("hunger penalty"));
    Use(EStation::Mess);
    State.Advance(1,false);
    Verify(State.Nutrition>50 && State.Stamina>18 && State.Food==4,TEXT("fed recovery"));
    Use(EStation::Grow); Use(EStation::Grow);
    Verify(State.Food==6,TEXT("crop cooldown"));
    Use(EStation::Sleep);
    Verify(State.Rest==100 && State.Stamina==100 && State.Crop==0,TEXT("rest"));
    Use(EStation::Medical);
    Verify(State.Health==100,TEXT("treatment"));
    Use(EStation::Trade); Pick(1);
    Verify(State.Fuel==32 && State.Credits==161,TEXT("trade"));
    Back(); Back(); Pick(1); Pick(0);
    Verify(UGameplayStatics::DoesSaveGameExist(SaveName(0),0),TEXT("manual save"));
    State.Fuel=0; Pick(2); Pick(0);
    Verify(State.Fuel==32 && Page==EPanel::Play,TEXT("manual load"));
    UGameplayStatics::DeleteGameInSlot(SaveName(0),0);
    Use(EStation::Suit); Pick(1);
    Verify(!State.Eva,TEXT("airlock safety"));
    Pick(0); Pick(1);
    Verify(State.Eva && Armor.Num()>0 && GetCharacterMovement()->IsFlying(),TEXT("EVA"));
    SaveSlot(2); Back();
    Spacewalk(false);
    Verify(LoadSlot(2) && State.Eva && GetCharacterMovement()->IsFlying(),TEXT("EVA restore"));
    UGameplayStatics::DeleteGameInSlot(SaveName(2),0);
    State.Advance(10,false);
    Verify(State.Oxygen<90,TEXT("oxygen"));
    SetActorLocation({-2240,1620,2010});
    Interact();
    Verify(State.Salvaged,TEXT("salvage"));
    Reset();
    Verify(!State.Eva && GetActorLocation().Y<1200,TEXT("tether"));
    for (int Tier=0;Tier<UE_ARRAY_COUNT(Routes::Legs);++Tier) {
        const int Duration=Routes::Legs[Tier].Seconds;
        auto PreviousFrame=Transit::At(0,Tier);
        bool Steady=true,Clear=true;
        for (int I=1;I<=Duration*60;++I) {
            auto Frame=Transit::At(I/60.f,Tier);
            Steady &= Frame.Distance>=PreviousFrame.Distance && Frame.Speed>=0 && Frame.Speed<=1 &&
                FMath::Abs(Frame.Speed-PreviousFrame.Speed)<.008f;
            for (double Radius : {245000.,320000.,385000.}) {
                auto P=Transit::Orbit-Transit::Eye-FVector(0,0,.79*Radius);
                Clear &= (P+Frame.Offset).Size()>1.1*Radius;
                if (PreviousFrame.Stage==Transit::Sample::Departure && Frame.Stage==Transit::Sample::Cruise)
                    Clear &= P.X+PreviousFrame.Offset.X < -Radius;
            }
            PreviousFrame=Frame;
        }
        Verify(Steady && PreviousFrame.Speed==0 && PreviousFrame.Progress==1,TEXT("monotonic flight profile"));
        Verify(Clear && PreviousFrame.Offset.IsNearlyZero(),TEXT("clear flyby and orbital insertion"));
    }
    Use(EStation::Helm);
    Chart->Zoom(-1);
    Verify(Chart->Scale==EChartScale::Cluster && Chart->Inside(0,Chart->Focus),TEXT("wheel out to cluster"));
    ChartOut();
    Verify(Chart->Scale==EChartScale::Galaxy && Chart->Inside(0,Chart->Focus),TEXT("Local Group"));
    ChartIn(); ChartIn(); ChartIn();
    Verify(Chart->Scale==EChartScale::Planet && Chart->Destination()==0,TEXT("return to Earth"));
    Pick(Chart->Find(1)); Back();
    Verify(Page==EPanel::Helm && Chart->Destination()==1 && Destination<0,TEXT("cancel moon route"));
    Pick(Chart->Bodies.Num()+2);
    Verify(Page==EPanel::Play && !Chart,TEXT("leave table"));
    Verify(Routes::Tier(2,11)==0 && Routes::Tier(11,12)==0 && Routes::Tier(1,11)==1 &&
        Routes::Tier(3,12)==2 && Routes::Tier(4,3)==3,TEXT("moon and return costs"));
    for (int I=1; I<UE_ARRAY_COUNT(Routes::Ports); ++I) {
        StartGame(Fresh);
        State.Fuel=0;
        Launch(I);
        Verify(Destination==-1,TEXT("fuel gate"));
        State.Fuel=Fresh.Fuel;
        Use(EStation::Helm);
        const auto& Port=Routes::Ports[I];
        if (Port.System!=0) {
            ChartOut();
            if (Port.Galaxy!=0) { ChartOut(); Pick(Chart->Find(Port.Galaxy)); }
            Pick(Chart->Find(Port.System));
        }
        Pick(Chart->Find(Routes::Primary(I)));
        Verify(Chart && Chart->Scale==EChartScale::Planet && Chart->Find(I)>=0,TEXT("planet view"));
        Pick(Chart->Find(I));
        Verify(Page==EPanel::Route && Destination==-1 && Chart,TEXT("chart preview"));
        Pick(0);
        Verify(Destination==I && Pilot,TEXT("launch"));
        if (I==2) {
            UpdateFlight(2.4f);
            auto* W=Vessel(GetWorld());
            auto Position=W->Earth->GetRelativeLocation();
            auto Attitude=Pilot->GetActorRotation();
            Verify(Position.Y<0 && Position.X<610000 && Pilot->GetActorLocation().X>3301,TEXT("flyby off port bow"));
            SaveSlot(1);
            Pick(2); Pick(1);
            Verify(Destination==I && Pilot && FlightTime>0 && State.Port==0,TEXT("in-flight save"));
            Verify(W->Earth->GetRelativeLocation().Equals(Position,.01) && Pilot &&
                Pilot->GetActorRotation().Equals(Attitude,.001),TEXT("flight seek restores framing"));
            UGameplayStatics::DeleteGameInSlot(SaveName(1),0);
        }
        for (int TickIndex=0; TickIndex<800 && Destination>=0; ++TickIndex) UpdateFlight(.1f);
        auto L=Routes::Legs[Routes::Tier(0,I)];
        Verify(FlightTime>=L.Seconds && FlightTime<L.Seconds+.2f,TEXT("automatic flight duration"));
        Verify(State.Port==I && State.Fuel==Fresh.Fuel-L.Fuel && State.Cells==Fresh.Cells-L.Cells &&
            State.Hull==100-L.Wear && !Pilot && State.Trips==1,TEXT("insertion"));
    }
    Verify(LoadSlot(3) && State.Port==UE_ARRAY_COUNT(Routes::Ports)-1 && Destination==-1,TEXT("arrival checkpoint"));
    UGameplayStatics::DeleteGameInSlot(SaveName(3),0);
    State.Health=1; State.Nutrition=0;
    UpdateLife(1);
    Verify(Page==EPanel::Lost,TEXT("death"));
    StartGame(Fresh);
    bMouseCaptured=false;
    UE_LOG(LogTemp,Display,TEXT("Voyage checks %d, failures %d"),Count,Errors);
}

// Reproducible visual checks in the standalone development build.
void AOrbitalCharacter::CaptureScene(const FString& Preview)
{
    Panel(EPanel::Title);
    if (Preview==TEXT("Title") || Preview==TEXT("Input") || Preview==TEXT("Pointer")) return;
    Capturing=true;
    Pick(0);
    Capturing=false;
    NoticeLeft=0;
    if (Preview==TEXT("Helm") || Preview==TEXT("Route") || Preview==TEXT("ChartInput") ||
        Preview==TEXT("Galaxy") || Preview==TEXT("Cluster") || Preview==TEXT("Planet") || Preview==TEXT("Saturn")) {
        SetActorLocation(FVector(1800,0,1593));
        Panel(EPanel::Helm);
        if (Preview==TEXT("Galaxy") || Preview==TEXT("Cluster")) ChartOut();
        if (Preview==TEXT("Galaxy")) ChartOut();
        if (Preview==TEXT("Planet")) Pick(Chart->Find(0));
        if (Preview==TEXT("Saturn")) Pick(Chart->Find(8));
        if (Preview==TEXT("Route")) { Pick(Chart->Find(2)); Pick(Chart->Find(2)); }
    }
    if (Preview==TEXT("Save")) { Back(); Pick(1); }
    if (Preview==TEXT("Controls")) { Back(); Pick(3); }
    if (Preview==TEXT("Flight")) { Launch(4); UpdateFlight(19); }
    if (Preview.StartsWith(TEXT("Transit"))) {
        // -View=Transit2.4 -Target=2 starts 2.4 seconds into a Mars transfer.
        int32 Target=4;
        FParse::Value(FCommandLine::Get(),TEXT("Target="),Target);
        if (Target>0 && Target<UE_ARRAY_COUNT(Routes::Ports)) {
            Launch(Target);
            FlightTime=FMath::Max(0.f,FCString::Atof(*Preview.Mid(7)));
            UpdateFlight(0);
        }
    }
    if (Preview==TEXT("EVA")) {
        State.Suit=true;
        Spacewalk(true);
        SetActorLocation(FVector(-970,3800,2870));
        GetController()->SetControlRotation(FRotator(-26,-99,0));
    }
    if (Preview==TEXT("Mars") || Preview==TEXT("Luna")) {
        State.Port=Preview==TEXT("Mars")?2:1;
        State.Position=FVector(1840,0,1596);
        StartGame(State);
    }
    if (Preview==TEXT("Intro") || Preview==TEXT("Reveal") || Preview==TEXT("Crew")) {
        Sequence(EShot::Boarding);
        if (Director) ShotTime=Preview==TEXT("Intro")?0:Preview==TEXT("Reveal")?4.1f:7.7f;
    }
    if (Preview==TEXT("Departure")) Launch(1);
    if (Preview==TEXT("Exit")) { State.Suit=true; Spacewalk(true); }
    if (Preview==TEXT("Insertion")) Sequence(EShot::Insertion);
    if (Preview==TEXT("Room")) { SetActorLocation(ShipDeck::Lift); Use(EStation::Quarters); Pick(2); }
    if (Preview==TEXT("Garden")) { SetActorLocation({830,700,1596}); GetController()->SetControlRotation({-8,18,0}); }
    if (Preview==TEXT("Mess")) { SetActorLocation({0,700,1596}); GetController()->SetControlRotation({-12,39,0}); }
    auto Inspect=[&](FVector P,double Yaw,float Pitch=-10) {
        SetActorLocationAndRotation(P,FRotator(0,Yaw,0));
        GetController()->SetControlRotation(FRotator(Pitch,Yaw,0));
    };
    if (Preview==TEXT("Bridge")) Inspect({1813,-144,1596},26,-12);
    if (Preview==TEXT("Hologram")) { Inspect({1887,-80,1596},35,-17); CameraMode(); }
    if (Preview==TEXT("Table")) { Inspect({1835,0,1596},0,-16); CameraMode(); }
    if (Preview==TEXT("Aid")) Inspect({975,-977,1596},-85);
    if (Preview==TEXT("Galley")) Inspect({30,981,1596},94);
    if (Preview==TEXT("Lift")) Inspect({0,-997,1596},-90);
    if (Preview==TEXT("Operations")) Inspect({-847,0,1086},0);
    if (Preview==TEXT("Hangar")) Inspect({-1770,-388,1086},139,-9);
    if (Preview==TEXT("Drive")) Inspect({-2030,-394,1596},76,-7);
    if (Preview==TEXT("Lab")) Inspect({1000,-615,1086},-66);
    if (Preview==TEXT("Gym")) Inspect({0,700,1086},54);
    if (Preview==TEXT("Engineering")) Inspect({-1790,280,1596},-143,-6);
    if (Preview==TEXT("Observe")) Inspect({1950,0,1086},0);
    if (Preview==TEXT("Fade") || Preview==TEXT("Directory")) StillTime=3;
    if (Preview.StartsWith(TEXT("Surface"))) {
        State.Port=FMath::Clamp(FCString::Atoi(*Preview.Right(1)),1,4);
        State.Position={2555,0,1596};
        State.View={-14,0,0};
        State.Third=false;
        StartGame(State);
        StillTime=3;
    }
    if (Preview==TEXT("Walk") || Preview.StartsWith(TEXT("Run"))) {
        bStrideTest=true;
        SprintHeld=Preview!=TEXT("Walk");
        if (SprintHeld) GetController()->SetControlRotation(FRotator(-10,Preview==TEXT("RunSide")?90:24,0));
    }
    bMouseCaptured=false;
}
