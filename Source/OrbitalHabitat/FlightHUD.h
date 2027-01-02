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
    void ShowPointer(bool Visible);
    void EndPlay(const EEndPlayReason::Type Reason) override;
    int Hit(FVector2D UnitPoint) const;
    void SelectAt(FVector2D Point,bool Pressed);
    void Navigate(int Direction);
    bool IsAtlas() const;
    void RotateChart(FVector2D Delta);
    void ZoomChart(FVector2D Position,float Steps);
    void Cancel();
    TArray<FBox2D> Labels;
    TArray<FBox2D> Buttons;
    TSharedPtr<class SWidget> Pointer;
    int Hover=-1;
    int ReviewFrame=0,PointerChecks=0;
};
