#pragma once
#include "CoreMinimal.h"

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
