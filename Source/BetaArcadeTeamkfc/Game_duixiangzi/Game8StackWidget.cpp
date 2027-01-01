#include "Game8StackWidget.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"

void UGame8StackWidget::Present(int32 Seconds, int32 Points, int32 Boxes)
{
    const FString Label = FString::Printf(TEXT("%s    %02d:%02d    Score %d    Boxes %d"),
        Seconds == 0 ? TEXT("Time up") : TEXT("Time"), Seconds / 60, Seconds % 60, Points, Boxes);
    if (Label == Readout) return;
    Readout = Label;
    InvalidateLayoutAndVolatility();
}

int32 UGame8StackWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip,
    FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
    Layer = Super::NativePaint(Args, Geometry, Clip, Out, Layer, Style, bEnabled);
    if (Readout.IsEmpty()) return Layer;
    const auto Font = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 23);
    const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
    const FVector2f Size = Measure->Measure(FStringView(Readout), Font);
    const FVector2f Origin((Geometry.GetLocalSize().X - Size.X) * .5f, 14.f);
    for (int32 Pass = 0; Pass < 2; ++Pass)
    {
        const FVector2f Pos = Origin + (Pass ? FVector2f::ZeroVector : FVector2f(2,2));
        FSlateDrawElement::MakeText(Out, ++Layer, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(Pos)),
            Readout, Font, ESlateDrawEffect::None, Pass ? FLinearColor::White : FLinearColor::Black);
    }
    return Layer;
}
