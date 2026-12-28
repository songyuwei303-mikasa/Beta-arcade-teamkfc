#include "Game6DartScoreWidget.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"

void UGame6DartScoreWidget::Present(int32 Score, int32 Seconds, int32 Delta)
{
    if (Points == Score && TimeLeft == Seconds && Change == Delta) return;
    Points = Score;
    TimeLeft = Seconds;
    Change = Delta;
    InvalidateLayoutAndVolatility();
}

int32 UGame6DartScoreWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry,
    const FSlateRect& Clip, FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const
{
    Layer = Super::NativePaint(Args, Geometry, Clip, Out, Layer, Style, bEnabled);
    if (TimeLeft < 0) return Layer;
    using V = FVector2f;
    const V Size = Geometry.GetLocalSize();
    const float Scale = FMath::Min(Size.Y / 1080.f, Size.X / 1080.f);
    if (Scale <= 0) return Layer;
    const FLinearColor Ink(.004f, .006f, .045f, .91f);
    const FLinearColor Cyan(.11f, .92f, 1.f);
    const FLinearColor Pink(1.f, .2f, .53f);
    const FLinearColor Mint(.17f, 1.f, .65f);
    const auto Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();

    auto Box = [&](V Pos, V Extent, FLinearColor Color, float Radius)
    {
        const FSlateRoundedBoxBrush Brush(FLinearColor::White, Radius);
        FSlateDrawElement::MakeBox(Out, ++Layer, Geometry.ToPaintGeometry(Extent, FSlateLayoutTransform(Scale, Pos * Scale)),
            &Brush, ESlateDrawEffect::None, Color);
    };
    auto Label = [&](V Center, const FString& Text, int32 FontSize, FLinearColor Color)
    {
        const auto Font = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), FontSize);
        const V Bounds = Measure->Measure(FStringView(Text), Font);
        const V Origin = (Center - Bounds * 0.5f) * Scale;
        FSlateDrawElement::MakeText(Out, ++Layer, Geometry.ToPaintGeometry(Bounds, FSlateLayoutTransform(Scale, Origin)),
            Text, Font, ESlateDrawEffect::None, Color);
    };
    auto Readout = [&](float X, const TCHAR* Title, const FString& Value, FLinearColor Accent)
    {
        Box(V(X, 36), V(208, 94), Ink, 14);
        Box(V(X + 2, 53), V(5, 60), Accent, 2.5f);
        Label(V(X + 54, 82), Title, 17, Accent);
        Label(V(X + 149, 81), Value, FMath::Min(38, 126 / Value.Len()), FLinearColor::White);
    };
    Readout(38.f, TEXT("SCORE"), FString::FromInt(Points), Cyan);
    Readout(Size.X / Scale - 246.f, TEXT("TIME"), FString::Printf(TEXT("%02d"), TimeLeft), TimeLeft <= 5 ? Pink : Cyan);
    if (Change)
    {
        const FString Delta = FString::Printf(TEXT("%+d"), Change);
        Box(V(258, 50), V(120, 66), Change > 0 ? Mint : Pink, 12);
        Label(V(318, 82), Delta, FMath::Min(30, 99 / Delta.Len()), Ink);
    }
    return Layer;
}
