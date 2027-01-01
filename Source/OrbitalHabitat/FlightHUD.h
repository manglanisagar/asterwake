#pragma once
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "FlightHUD.generated.h"

UCLASS()
class AFlightHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
    int Hover=-1;
    int ReviewFrame=0;
};
