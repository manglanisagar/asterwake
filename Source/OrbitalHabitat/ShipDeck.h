#pragma once
#include "CoreMinimal.h"

enum class EStation { None, Quarters, Sleep, Mess, Grow, Medical, Trade, Drone, Reactor, Helm, Suit,
    Lock, Salvage, Fabricate, Research, Oxygen, Train, Comms, Shuttle, Observe };

namespace ShipDeck
{
    constexpr double Height = 1500;
    constexpr double Lower=990;
    inline const FVector Table(1998,0,Height+100);
    inline FVector Globe(int I) {
        return Table+FVector(24-12*FMath::Square(I-2),(I-2)*44,47);
    }
    inline const FVector Lift(0,-940,Height+96);
    inline const FVector Start(-610,0,Height+96);
}

// Mounted equipment has one interaction origin on the operator side. The
// same definition places the terminal, its placard and the proximity test.
namespace ShipDeck
{
    struct Fixture {
        EStation Action;
        FVector Floor;
        int Facing;
        const TCHAR* Label;
        bool Terminal=true;
        FVector Forward() const { return FRotator(0,Facing,0).Vector(); }
        FVector Approach() const { return Floor+Forward()*103+FVector(0,0,90); }
    };
    inline const Fixture Stations[]={
        {EStation::Trade,{-1000,-1104,Height},90,TEXT("EXCHANGE")},
        {EStation::Quarters,{0,-1100,Height},90,TEXT("DECK LIFT"),false},
        {EStation::Sleep,{-250,-893,Height},90,TEXT("REST"),false},
        {EStation::Sleep,{250,-893,Height},90,TEXT("REST"),false},
        {EStation::Medical,{1000,-1104,Height},90,TEXT("TRIAGE")},
        {EStation::Drone,{-811,460,Height},180,TEXT("SURVEY"),false},
        {EStation::Suit,{-1000,1114,Height},-90,TEXT("AIRLOCK"),false},
        {EStation::Mess,{0,1104,Height},-90,TEXT("GALLEY")},
        {EStation::Grow,{1000,1104,Height},-90,TEXT("HARVEST")},
        {EStation::Reactor,{-2237,438,Height},180,TEXT("REACTOR"),false},
        {EStation::Reactor,{-2237,-438,Height},180,TEXT("REACTOR"),false},
        {EStation::Helm,Table-FVector(100,0,100),180,TEXT("STAR CHART"),false},
        {EStation::Fabricate,{-1000,-1104,Lower},90,TEXT("FABRICATOR")},
        {EStation::Quarters,{0,-1100,Lower},90,TEXT("DECK LIFT"),false},
        {EStation::Research,{1000,-1104,Lower},90,TEXT("ANALYSIS")},
        {EStation::Oxygen,{-1000,1104,Lower},-90,TEXT("LIFE SUPPORT")},
        {EStation::Train,{0,1104,Lower},-90,TEXT("TRAINING")},
        {EStation::Comms,{1000,1104,Lower},-90,TEXT("UPLINK")},
        {EStation::Shuttle,{-2040,555,Lower},-90,TEXT("SHUTTLE")},
        {EStation::Observe,{2120,-547,Lower},90,TEXT("TELESCOPE")}
    };
}
