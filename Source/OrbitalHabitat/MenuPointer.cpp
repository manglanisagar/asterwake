#include "FlightHUD.h"
#include "StarChart.h"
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
        if (HUD.IsValid() && !Event.GetCursorDelta().IsNearlyZero()) {
            const auto P=Point(Geo,Event);
            if (Held) {
                Drag|=((P-Start)*FVector2D(Geo.GetLocalSize())).SizeSquared()>16;
                if (Drag) HUD->RotateChart(P-Last);
                Last=P;
            } else HUD->SelectAt(P,false);
        }
        return FReply::Handled();
    }
    FReply OnMouseButtonDown(const FGeometry& Geo,const FPointerEvent& Event) override {
        if (HUD.IsValid()) {
            if (Event.GetEffectingButton()==EKeys::LeftMouseButton) {
                if (HUD->IsAtlas()) {
                    Held=true;
                    Drag=false;
                    Last=Start=Point(Geo,Event);
                    return FReply::Handled().CaptureMouse(SharedThis(this));
                }
                HUD->SelectAt(Point(Geo,Event),true);
            }
            if (Event.GetEffectingButton()==EKeys::RightMouseButton) HUD->Cancel();
        }
        return FReply::Handled();
    }
    FReply OnMouseButtonUp(const FGeometry& Geo,const FPointerEvent& Event) override {
        if (Held && Event.GetEffectingButton()==EKeys::LeftMouseButton) {
            Held=false;
            if (!Drag && HUD.IsValid() && HUD->IsAtlas()) HUD->SelectAt(Point(Geo,Event),true);
            return FReply::Handled().ReleaseMouseCapture();
        }
        return FReply::Handled();
    }
    void OnMouseCaptureLost(const FCaptureLostEvent&) override { Held=false; }
    FReply OnMouseWheel(const FGeometry& Geo,const FPointerEvent& Event) override {
        if (HUD.IsValid() && HUD->IsAtlas()) {
            HUD->ZoomChart(Point(Geo,Event),Event.GetWheelDelta());
            return FReply::Handled();
        }
        if (HUD.IsValid()) HUD->Navigate(Event.GetWheelDelta()>0?-1:1);
        return FReply::Handled();
    }
    FCursorReply OnCursorQuery(const FGeometry& Geo,const FPointerEvent& Event) const override {
        return FCursorReply::Cursor(HUD.IsValid() && HUD->Hit(Point(Geo,Event))>=0 ? EMouseCursor::Hand : EMouseCursor::Default);
    }
private:
    bool Held=false,Drag=false;
    FVector2D Last,Start;
    TWeakObjectPtr<AFlightHUD> HUD;
};

void AFlightHUD::ShowPointer(bool Visible)
{
    Hover=-1;
    Buttons.Reset();
    Labels.Reset();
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
    int Nearest=INDEX_NONE;
    double Best=DBL_MAX;
    for (int I=0; I<Buttons.Num(); ++I) {
        const auto& B=Buttons[I];
        if (!B.IsInside(Point)) continue;
        if (!Labels.IsValidIndex(I)) return I;
        double D=((B.GetCenter()-Point)/B.GetExtent()).SizeSquared();
        if (D<=1 && D<Best) { Best=D; Nearest=I; }
    }
    if (Nearest>=0) return Nearest;
    return Labels.IndexOfByPredicate([&](const FBox2D& B){ return B.IsInside(Point); });
}
void AFlightHUD::SelectAt(FVector2D Point,bool Pressed)
{
    Hover=Hit(Point);
    if (auto* Crew=Cast<AOrbitalCharacter>(PlayerOwner->GetPawn()); Crew && Hover>=0) {
        // Once zoomed, moving the cursor over a passing neighbour should
        // not pan away from the zoom target. A deliberate click still picks it.
        if (!Pressed && IsAtlas() && Crew->Chart->Magnification>1 && Labels.IsValidIndex(Hover)) return;
        Crew->ChartFocus(Hover);
        if (Pressed) Crew->Pick(Hover);
    }
}
bool AFlightHUD::IsAtlas() const
{
    auto* Crew=Cast<AOrbitalCharacter>(PlayerOwner->GetPawn());
    return Crew && Crew->Page==EPanel::Helm && Crew->Chart;
}
void AFlightHUD::RotateChart(FVector2D Delta)
{
    if (IsAtlas()) CastChecked<AOrbitalCharacter>(PlayerOwner->GetPawn())->Chart->RotateBy(Delta);
}
void AFlightHUD::ZoomChart(FVector2D Position,float Steps)
{
    if (!IsAtlas()) return;
    auto* Crew=CastChecked<AOrbitalCharacter>(PlayerOwner->GetPawn());
    auto* Chart=Crew->Chart.Get();
    int Index=Hit(Position);
    if (Steps>0 && Chart->Magnification<=1 && Chart->Bodies.IsValidIndex(Index)) Chart->Focus=Index;
    auto Before=Chart->Scale;
    Chart->Zoom(Steps);
    Crew->Choice=Chart->Focus;
    if (Before!=Chart->Scale) ShowPointer(true);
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
