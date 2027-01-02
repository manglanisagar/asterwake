#pragma once
#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Voyage.generated.h"

namespace Routes
{
    struct Port { const TCHAR* Name; const TCHAR* Region; int System, Galaxy; int Parent=-1; };
    inline constexpr Port Ports[] = {
        {TEXT("Earth"),TEXT("Sol   /   Milky Way"),0,0},
        {TEXT("Luna"),TEXT("Sol   /   Milky Way"),0,0,0},
        {TEXT("Mars"),TEXT("Sol   /   Milky Way"),0,0},
        {TEXT("Vesper"),TEXT("Eos   /   Milky Way"),1,0},
        {TEXT("Orison"),TEXT("Sable   /   Andromeda"),2,1},
        // Port indices are persistent save IDs. Append new destinations here.
        {TEXT("Mercury"),TEXT("Sol   /   Milky Way"),0,0},
        {TEXT("Venus"),TEXT("Sol   /   Milky Way"),0,0},
        {TEXT("Jupiter"),TEXT("Sol   /   Milky Way"),0,0},
        {TEXT("Saturn"),TEXT("Sol   /   Milky Way"),0,0},
        {TEXT("Uranus"),TEXT("Sol   /   Milky Way"),0,0},
        {TEXT("Neptune"),TEXT("Sol   /   Milky Way"),0,0},
        {TEXT("Phobos"),TEXT("Sol   /   Milky Way"),0,0,2},
        {TEXT("Deimos"),TEXT("Sol   /   Milky Way"),0,0,2}
    };
    inline constexpr int CoreMask=(1<<5)-1;
    static_assert(UE_ARRAY_COUNT(Ports)<32);
    inline int Primary(int Id) { return Ports[Id].Parent<0?Id:Ports[Id].Parent; }
    inline bool Airless(int Id) { return Ports[Id].Parent>=0 || Id==5; }
    inline FString SurfacePath(int Id) {
        if (Id==0) return TEXT("/Game/ThirdParty/Earth16K/earth16_day.earth16_day");
        if (Id==11 || Id==12) Id=1;
        return FString::Printf(TEXT("/Game/Materials/%s/T_%s.T_%s"),Id<5?TEXT("Orbits"):TEXT("Atlas"),Ports[Id].Name,Ports[Id].Name);
    }
    struct Leg { const TCHAR* Name; int Fuel, Cells, Seconds, Wear, Pay; };
    inline constexpr Leg Legs[] = {
        {TEXT("LOCAL"),2,0,12,2,12}, {TEXT("PLANETARY"),6,0,22,5,36},
        {TEXT("STELLAR"),8,1,32,9,112}, {TEXT("GALACTIC"),12,3,46,15,280}
    };
    inline int Tier(int A,int B)
    {
        if (Ports[A].Galaxy!=Ports[B].Galaxy) return 3;
        if (Ports[A].System!=Ports[B].System) return 2;
        return Primary(A)==Primary(B) ? 0 : 1;
    }
}

USTRUCT()
struct FVoyage
{
    GENERATED_BODY()
    UPROPERTY() float Health=100;
    UPROPERTY() float Stamina=100;
    UPROPERTY() float Nutrition=82;
    UPROPERTY() float Oxygen=100;
    UPROPERTY() float Rest=90;
    UPROPERTY() float Hull=100;
    UPROPERTY() float Crop=0;
    UPROPERTY() float Survey=0;
    UPROPERTY() float Repair=0;
    UPROPERTY() float Elapsed=0;
    UPROPERTY() float Conditioning=0;
    UPROPERTY() int32 ResearchStage=0;
    UPROPERTY() int32 Ore=0;
    UPROPERTY() bool ShuttleUsed=false;
    UPROPERTY() int32 Food=5;
    UPROPERTY() int32 Credits=185;
    UPROPERTY() int32 Fuel=26;
    UPROPERTY() int32 Cells=3;
    UPROPERTY() int32 Port=0;
    UPROPERTY() int32 Trips=0;
    UPROPERTY() int32 Charted=1;
    UPROPERTY() bool Suit=false;
    UPROPERTY() bool Eva=false;
    UPROPERTY() bool Exhausted=false;
    UPROPERTY() bool Salvaged=false;
    UPROPERTY() bool Third=true;
    UPROPERTY() bool Lights=true;
    UPROPERTY() bool Night=false;
    UPROPERTY() bool Music=true;
    UPROPERTY() FVector Position=FVector::ZeroVector;
    UPROPERTY() FRotator View=FRotator::ZeroRotator;
    UPROPERTY() FRotator Facing=FRotator::ZeroRotator;
    UPROPERTY() FString Stamp;

    void Advance(float Seconds,bool Running)
    {
        Elapsed+=Seconds;
        Conditioning=FMath::Max(0.f,Conditioning-Seconds);
        Crop=FMath::Max(0.f,Crop-Seconds);
        Survey=FMath::Max(0.f,Survey-Seconds);
        Repair=FMath::Max(0.f,Repair-Seconds);
        Nutrition=FMath::Max(0.f,Nutrition-Seconds*(Running?.28f:.085f));
        Rest=FMath::Max(0.f,Rest-Seconds*.052f);
        Oxygen=FMath::Clamp(Oxygen+Seconds*(Eva?-1.15f:7.f),0.f,100.f);
        float Recovery=(Nutrition<20?.2f:1.f)*(Rest<20?.45f:1.f);
        Stamina=FMath::Clamp(Stamina+Seconds*(Running?(Conditioning>0?-7.f:-13.f):8.f*Recovery),0.f,100.f);
        if (Stamina<=0) Exhausted=true;
        if (Stamina>=30) Exhausted=false;
        float Delta=Nutrition<=0?-1.3f:(Running||Eva?0.f:.6f*Recovery);
        if (Eva && Oxygen<=0) Delta-=10;
        Health=FMath::Clamp(Health+Seconds*Delta,0.f,100.f);
    }
    bool Buy(int& Stock,int Amount,int Cost,int Limit)
    {
        if (Credits<Cost || Stock+Amount>Limit) return false;
        Credits-=Cost;
        Stock+=Amount;
        return true;
    }
    bool CanLaunch(int To) const
    {
        if (To<0 || To>=UE_ARRAY_COUNT(Routes::Ports) || Port==To || Eva) return false;
        auto L=Routes::Legs[Routes::Tier(Port,To)];
        return Hull>L.Wear && Fuel>=L.Fuel && Cells>=L.Cells && Nutrition>=15 && Rest>=10;
    }
    void Arrive(int To)
    {
        auto L=Routes::Legs[Routes::Tier(Port,To)];
        Fuel-=L.Fuel;
        Cells-=L.Cells;
        Hull-=L.Wear;
        Credits+=L.Pay;
        Charted|=1<<To;
        ++Trips;
        Port=To;
        Salvaged=false;
        ShuttleUsed=false;
        ResearchStage=0;
    }
};

UCLASS()
class UVoyageSave : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY() int32 Version=1;
    UPROPERTY() FVoyage Data;
    UPROPERTY() int32 Destination=-1;
    UPROPERTY() float FlightTime=0;

};
