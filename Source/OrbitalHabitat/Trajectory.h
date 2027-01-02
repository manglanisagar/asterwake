#pragma once
#include "CoreMinimal.h"
#include "Voyage.h"

namespace Transit
{
// The furthest bow fairing ends at X=3301. Keep the entire flight frustum
// ahead of it, including at maximum field of view on a wide display.
inline const FVector Eye(4200,0,1660);
inline const FVector Orbit(610000,0,0);

struct Sample
{
    float Speed=0;
    float Distance=0;
    float Progress=0;
    float FieldOfView=78;
    FRotator Attitude=FRotator(-7,0,0);
    FVector Offset=FVector::ZeroVector;
    enum Phase { Departure, Cruise, Braking } Stage=Departure;
};

// Normalized velocity is a cubic with zero acceleration at both ends.
// Its integral drives the particles, route progress and relative motion.
// Seeking to a saved time produces the same view as flying there.
inline Sample At(float Seconds,int Tier)
{
    constexpr float Burns[]={3.6f,4.8f,5.6f,6.4f};
    constexpr float Brakes[]={4.5f,6.2f,7.8f,9.4f};
    const float Duration=Routes::Legs[Tier].Seconds;
    const float T=FMath::Clamp(Seconds,0.f,Duration);
    const float Burn=Burns[Tier],Brake=Brakes[Tier];
    const float Length=Duration-(Burn+Brake)*.5f;
    const float Out=FMath::Min(1.f,T/Burn),In=FMath::Min(1.f,(Duration-T)/Brake);
    auto Integral=[](float U){ return U*U*U*(1.f-.5f*U); };
    Sample Frame;
    Frame.Speed=FMath::SmoothStep(0.f,1.f,FMath::Min(Out,In));
    if (Out<1) {
        Frame.Distance=Burn*Integral(Out);
        // Relative displacement along a flyby tangent. The departure body
        // sweeps past the port bow, then crosses behind the camera in full.
        const double Travel=2*Integral(Out)*1090000.;
        Frame.Offset=FVector(-Travel,-.69*Travel,-.27*Travel);
    } else if (In<1) {
        Frame.Stage=Sample::Braking;
        Frame.Distance=Length-Brake*Integral(In);
        // Distances beyond the destination's near orbit are compressed.
        // Range falls continuously from a distant point to the orbital limb.
        const double U=2*Integral(In);
        const double Range=5100000*U+109000000*U*U*U;
        Frame.Offset=FVector(Range,Range*.12,Range*.033);
    } else {
        Frame.Stage=Sample::Cruise;
        Frame.Distance=T-.5f*Burn;
    }
    Frame.Progress=Frame.Distance/Length;
    const float Bank=FMath::Square(FMath::Sin(PI*Out));
    const float Approach=FMath::Square(FMath::Sin(PI*In));
    const float Stretch=FMath::SmoothStep(.56f,1.f,Out)*FMath::SmoothStep(.08f,.91f,In);
    Frame.Attitude=FRotator(-7*(1-Frame.Speed),0,2.3*Bank-1.4*Approach);
    Frame.FieldOfView=78+Stretch*(9+3*Tier);
    return Frame;
}
}
