#include "FlightHUD.h"
#include "OrbitalCharacter.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "Widgets/SLeafWidget.h"

// Slate receives pointer events even while the simulation is paused. Use viewport
// fractions so Retina backing pixels and window coordinates share one hit test.
class SDeckPointer final : public SLeafWidget
{
public:
    SLATE_BEGIN_ARGS(SDeckPointer) {}
        SLATE_ARGUMENT(AFlightHUD*, HUD)
    SLATE_END_ARGS()
    void Construct(const FArguments& Args) { HUD=Args._HUD; }
    FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }
    int32 OnPaint(const FPaintArgs&,const FGeometry&,const FSlateRect&,FSlateWindowElementList&,
                  int32 Layer,const FWidgetStyle&,bool) const override { return Layer; }
    static FVector2D Point(const FGeometry& Geo,const FPointerEvent& Event) {
        return FVector2D(Geo.AbsoluteToLocal(Event.GetScreenSpacePosition())) / FVector2D(Geo.GetLocalSize());
    }
    FReply OnMouseMove(const FGeometry& Geo,const FPointerEvent& Event) override {
        if (HUD.IsValid() && !Event.GetCursorDelta().IsNearlyZero()) HUD->SelectAt(Point(Geo,Event),false);
        return FReply::Handled();
    }
    FReply OnMouseButtonDown(const FGeometry& Geo,const FPointerEvent& Event) override {
        if (HUD.IsValid()) {
            if (Event.GetEffectingButton()==EKeys::LeftMouseButton) HUD->SelectAt(Point(Geo,Event),true);
            if (Event.GetEffectingButton()==EKeys::RightMouseButton) HUD->Cancel();
        }
        return FReply::Handled();
    }
    FReply OnMouseWheel(const FGeometry&,const FPointerEvent& Event) override {
        if (HUD.IsValid()) HUD->Navigate(Event.GetWheelDelta()>0?-1:1);
        return FReply::Handled();
    }
    FCursorReply OnCursorQuery(const FGeometry& Geo,const FPointerEvent& Event) const override {
        return FCursorReply::Cursor(HUD.IsValid() && HUD->Hit(Point(Geo,Event))>=0 ? EMouseCursor::Hand : EMouseCursor::Default);
    }
private:
    TWeakObjectPtr<AFlightHUD> HUD;
};

void AFlightHUD::ShowPointer(bool Visible)
{
    Hover=-1;
    Buttons.Reset();
    if (!Pointer && Visible && GetWorld()->GetGameViewport()) {
        Pointer=SNew(SDeckPointer).HUD(this);
        GetWorld()->GetGameViewport()->AddViewportWidgetContent(Pointer.ToSharedRef(),100);
    }
    if (Pointer) Pointer->SetVisibility(Visible?EVisibility::Visible:EVisibility::Collapsed);
}
void AFlightHUD::EndPlay(const EEndPlayReason::Type Reason)
{
    if (Pointer && GetWorld()->GetGameViewport())
        GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(Pointer.ToSharedRef());
    Pointer.Reset();
    Super::EndPlay(Reason);
}
int AFlightHUD::Hit(FVector2D Point) const
{
    return Buttons.IndexOfByPredicate([&](const FBox2D& B){ return B.IsInside(Point); });
}
void AFlightHUD::SelectAt(FVector2D Point,bool Pressed)
{
    Hover=Hit(Point);
    if (auto* Crew=Cast<AOrbitalCharacter>(PlayerOwner->GetPawn()); Crew && Hover>=0) {
        Crew->Choice=Hover;
        if (Pressed) Crew->Pick(Hover);
    }
}
void AFlightHUD::Navigate(int Direction)
{
    if (auto* Crew=Cast<AOrbitalCharacter>(PlayerOwner->GetPawn()))
        Direction<0 ? Crew->Up() : Crew->Down();
}
void AFlightHUD::Cancel()
{
    if (auto* Crew=Cast<AOrbitalCharacter>(PlayerOwner->GetPawn())) Crew->Back();
}
