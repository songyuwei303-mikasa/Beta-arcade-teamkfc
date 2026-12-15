#include "ArcadeGame6Widget.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Fonts/FontMeasure.h"
#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"

namespace Game6Art
{
using V = FVector2f;
using Color = FLinearColor;

static Color RGB(uint32 Hex, float Alpha = 1.f)
{
    return Color::FromSRGBColor(FColor(Hex >> 16, (Hex >> 8) & 255, Hex & 255)).CopyWithNewOpacity(Alpha);
}

static V Radial(float Radians)
{
    return V(FMath::Sin(Radians), -FMath::Cos(Radians));
}

const Color Ink = RGB(0x0A1023);
const Color Paper = RGB(0xFFF9E5);
const Color Mint = RGB(0x58F5CE);
const Color Gold = RGB(0xFFD354);
const Color Red = RGB(0xFF5369);
const Color Blue = RGB(0x88B4FF);
const Color Rims[] = { Mint, Gold, RGB(0xFF8FAE), RGB(0xA79BFF) };
const V Centre(640, 360);

struct FCanvas
{
    const FGeometry& G;
    FSlateWindowElementList& Out;
    int32 Layer;

    void Box(V P, V Size, Color Fill, float Radius = 0)
    {
        const FSlateRoundedBoxBrush Brush(Color::White, Radius);
        FSlateDrawElement::MakeBox(Out, ++Layer, G.ToPaintGeometry(Size, FSlateLayoutTransform(P)),
            &Brush, ESlateDrawEffect::None, Fill);
    }

    void Disc(V P, float R, Color Fill)
    {
        Box(P - V(R, R), V(2*R, 2*R), Fill, R);
    }

    void Line(TArray<V> Points, Color Tint, float Width)
    {
        FSlateDrawElement::MakeLines(Out, ++Layer, G.ToPaintGeometry(), MoveTemp(Points),
            ESlateDrawEffect::None, Tint, true, Width);
    }

    void Arc(V P, float R, float Start, float Sweep, Color Tint, float Width)
    {
        if (FMath::Abs(Sweep) < 0.001f) return;
        const int32 Steps = FMath::Max(3, FMath::CeilToInt(FMath::Abs(Sweep) * 13.f));
        TArray<V> Points;
        Points.Reserve(Steps + 1);
        for (int32 I = 0; I <= Steps; ++I)
            Points.Add(P + Radial(Start + Sweep * I / Steps) * R);
        Line(MoveTemp(Points), Tint, Width);
    }

    void Label(V P, const FString& Text, float Size, Color Tint, FName Face = TEXT("Bold"))
    {
        const auto Font = FCoreStyle::GetDefaultFontStyle(Face, Size);
        const V Bounds = FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(FStringView(Text), Font);
        FSlateDrawElement::MakeText(Out, ++Layer, G.ToPaintGeometry(Bounds, FSlateLayoutTransform(P - Bounds * 0.5f)),
            Text, Font, ESlateDrawEffect::None, Tint);
    }

    void Target(V P, float R, bool bQuick)
    {
        const Color Paint = bQuick ? RGB(0xF24845) : RGB(0x477AE5);
        Disc(P + V(0, .08f * R), R, Ink);
        Disc(P, R, bQuick ? Gold : Blue);
        Disc(P, R * .93f, Paint);
        Disc(P, R * .74f, Paper);
        Disc(P, R * .55f, Paint);
        Disc(P, R * .36f, Paper);
        Disc(P, R * .19f, Paint);
        Disc(P - V(R * .045f, R * .055f), R * .055f, RGB(0xFFFFFF, .8f));
    }

    void Bomb(V P, float Scale, float Time)
    {
        auto At = [=](float X, float Y) { return P + V(X, Y) * Scale; };
        Line({ At(12,-32), At(17,-54), At(36,-59), At(42,-72) }, Gold, 7 * Scale);
        for (int32 I = 0; I < 6; ++I)
        {
            const auto Ray = Radial(Time * 3 + I * PI / 3);
            Line({At(42,-72) + Ray * (7*Scale), At(42,-72) + Ray * (17*Scale)}, Red, 4 * Scale);
        }
        Disc(At(42,-72), 7 * Scale, Paper);
        Box(At(-4,-47), V(30, 20) * Scale, Red, 5 * Scale);
        Disc(P, 49 * Scale, Red);
        Disc(P, 43 * Scale, Ink);
        Arc(P, 34 * Scale, -.95f, .72f, RGB(0x8A9BBF), 5 * Scale);
        Line({At(-14,-12), At(14,16)}, Red, 10 * Scale);
        Line({At(-14,16), At(14,-12)}, Red, 10 * Scale);
    }

    void Key(V P, int32 Slot, Color Rim, bool bArrows)
    {
        Box(P - V(32,28), V(64,64), Ink, 15);
        Box(P - V(28,25), V(56,56), Rim * .45f, 11);
        Box(P - V(28,27), V(56,52), Rim, 11);
        if (bArrows)
        {
            const V D = Radial(Slot * HALF_PI);
            const V Side(-D.Y, D.X);
            Line({ P - D*14, P + D*14 }, Ink, 6);
            Line({ P + Side*13, P + D*14, P - Side*13 }, Ink, 6);
        }
        else
        {
            static const TCHAR* Keys[] = {TEXT("W"), TEXT("D"), TEXT("S"), TEXT("A")};
            Label(P - V(0,1), Keys[Slot], 25, Ink);
        }
    }

    void Image(UTexture2D* Texture, V P, float Size, float Opacity = 1.f)
    {
        if (!Texture) return;
        FSlateBrush Brush;
        Brush.SetResourceObject(Texture);
        const V Pixels(Texture->GetSizeX(), Texture->GetSizeY());
        const V Extent = Pixels * (Size / FMath::Max(1.f, FMath::Max(Pixels.X, Pixels.Y)));
        FSlateDrawElement::MakeBox(Out, ++Layer, G.ToPaintGeometry(Extent, FSlateLayoutTransform(P - Extent*.5f)),
            &Brush, ESlateDrawEffect::None, Color::White.CopyWithNewOpacity(Opacity));
    }

    void Ring(const FGame6Round& Game, int32 Slot, bool bArrows, const FGame6Art& Art, V P)
    {
        const int32 Index = Game.RingAt(Slot);
        const auto& Data = Game.Rings[Index];
        const auto Rim = Rims[Index];
        Image(Art.RimIcon(Index), P, 145);
        if (Data.Item != EGame6Item::Empty)
        {
            const bool bBomb = Data.Item == EGame6Item::Bomb;
            const bool bQuick = Game.Now - Data.Spawned <= Game.Settings.QuickWindow;
            const float Fraction = float((Data.Expires - Game.Now) / (Data.Expires - Data.Spawned));
            auto* Icon = bBomb ? Art.BombIcon.Get() :
                (bQuick && Art.QuickTargetIcon ? Art.QuickTargetIcon.Get() : Art.TargetIcon.Get());
            Image(Icon, P, 88);
            Arc(P, 49, 0, 2*PI*Fraction, bBomb ? Red : (bQuick ? Gold : Blue), 4);
            if (!bBomb)
            {
                Box(P + V(-22,38), V(44,27), bQuick ? Gold : Blue, 9);
                Label(P + V(0,51), FString::Printf(TEXT("+%d"), bQuick ? Game.Settings.QuickPoints : Game.Settings.NormalPoints), 15, Ink);
            }
        }

        const float FX = float((Game.Now - Data.ShotAt) / .53);
        if (FX >= 0 && FX < 1)
        {
            const bool bBlast = Data.Feedback == EGame6Hit::Bomb;
            const bool bMiss = Data.Feedback == EGame6Hit::Miss;
            const bool bQuick = Data.Feedback == EGame6Hit::Quick;
            const auto Tint = (bBlast || bMiss ? Red : (bQuick ? Gold : Blue)).CopyWithNewOpacity(1 - FX*FX);
            if (!bMiss) Image(bBlast ? Art.Explosion.Get() : Art.HitEffect.Get(), P, 128 + 60*FX, 1-FX);
            Arc(P, 67 + 34*FX, 0, 2*PI, Tint, 8*(1-FX));
            if (!bMiss)
                for (int32 I = 0; I < 10; ++I)
                {
                    V D = Radial(I * PI / 5 + FX * .4f);
                    Line({P + D*(48 + 76*FX), P + D*(62 + 85*FX)}, Tint, 5);
                }
            const int32 Delta = bMiss ? -Game.Settings.MissPenalty :
                (bQuick ? Game.Settings.QuickPoints : Game.Settings.NormalPoints);
            const V Pop = P - V(0, FX * 20 + (Data.Item == EGame6Item::Empty ? 0 : 48));
            Label(Pop, bBlast ? TEXT("BOOM") : FString::Printf(TEXT("%+d"), Delta), bBlast ? 26 : 36, Tint);
        }
        Key(P + V(82, 35), Slot, Rim, bArrows);
    }

    void Hub(const FGame6Round& Game)
    {
        const float ToTurn = float(Game.NextRotation - Game.Now);
        const bool bFlash = Game.Now - Game.RotatedAt < .55;
        const auto Signal = bFlash ? Mint : (ToTurn < .65 ? Gold : Blue);
        Disc(Centre, 32, Ink);
        Arc(Centre, 29, 0, 2*PI*ToTurn/Game.Settings.RotationInterval, Signal, 4);
        if (bFlash)
        {
            const float Sign = float(Game.LastTurn);
            Arc(Centre, 15, 2.1f * Sign, 4.3f * Sign, Signal, 4);
            Line({Centre + V(-6*Sign,-23), Centre + V(6*Sign,-15), Centre + V(-6*Sign,-6)}, Signal, 4);
        }
        else Label(Centre, FString::FromInt(FMath::CeilToInt(ToTurn)), 21, Signal);
    }

    void Banner(const FGame6Round& Game, bool bArrows)
    {
        Box(V(0,0), V(1280,84), Ink);
        Box(V(0,81), V(1280,4), RGB(0x304365));
        const float Progress = float(Game.Remaining() / Game.Settings.Duration);
        const Color Clock = Game.Remaining() <= 5 ? Red : Mint;
        Box(V(0,81), V(FMath::Max(1.f,1280*Progress),4), Clock);
        Target(V(54,40), 24, true);
        Label(V(137,40), TEXT("RING"), 29, Paper, TEXT("BoldItalic"));
        Label(V(247,40), TEXT("RUSH"), 29, Gold, TEXT("BoldItalic"));
        Box(V(330,19), V(108,42), Mint, 12);
        Label(V(384,40), bArrows ? TEXT("ARROWS") : TEXT("WASD"), 16, Ink);
        const int32 Left = FMath::CeilToInt(Game.Remaining());
        Label(V(640,39), FString::Printf(TEXT("%02d:%02d"), Left/60, Left%60), 39, Clock);
        Label(V(1018,41), TEXT("SCORE"), 19, Blue);
        Label(V(1164,39), FString::FromInt(Game.Score), FMath::Abs(Game.Score) < 10000 ? 39 : 27, Paper);
        Box(V(0,647), V(1280,73), Ink);
        Target(V(64,683), 19, true);
        Label(V(184,683), FString::Printf(TEXT("QUICK  +%d"), Game.Settings.QuickPoints), 20, Gold);
        Target(V(382,683), 19, false);
        Label(V(476,683), FString::Printf(TEXT("HIT  +%d"), Game.Settings.NormalPoints), 20, Blue);
        Label(V(733,683), FString::Printf(TEXT("MISS  -%d"), Game.Settings.MissPenalty), 20, Red);
        Bomb(V(939,687), .36f, float(Game.Now));
        Label(V(1082,683), FString::Printf(TEXT("STUN  %.1fs"), Game.Settings.StunDuration), 20, Paper);
    }
};
}

void UArcadeGame6Widget::Present(const FGame6Round& Round, bool bArrows, const FGame6Art& InArt, const FVector2f* Points)
{
    View = Round;
    Artwork = InArt;
    for (int32 I = 0; I < 4; ++I) Centres[I] = Points[I];
    bReady = true;
    bUseArrows = bArrows;
    if (const auto Widget = GetCachedWidget()) Widget->Invalidate(EInvalidateWidgetReason::Paint);
}

int32 UArcadeGame6Widget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip,
    FSlateWindowElementList& Elements, int32 LayerId, const FWidgetStyle& Style, bool bParentEnabled) const
{
    using namespace Game6Art;
    const V Size = Geometry.GetLocalSize();
    const float Scale = FMath::Min(Size.X / 1280, Size.Y / 720);
    if (Scale <= 0 || !bReady) return LayerId;
    const V Design(1280,720);
    const auto Surface = Geometry.MakeChild(Design, FSlateLayoutTransform(Scale, (Size - Design * Scale)*.5f));
    Game6Art::FCanvas Art{Surface, Elements, LayerId};
    Art.Hub(View);
    for (int32 I = 0; I < FGame6Round::RingCount; ++I)
        Art.Ring(View, I, bUseArrows, Artwork, Centres[View.RingAt(I)]);
    Art.Banner(View, bUseArrows);
    if (!View.bRunning || View.IsStunned())
    {
        Art.Box(V(0,85), V(1280,562), RGB(0x080B20, View.bRunning ? .3f : .75f));
        Art.Box(V(425,316), V(430,98), Ink, 24);
        const FString Message = View.bRunning ?
            FString::Printf(TEXT("STUNNED  %.1fs"), View.StunUntil - View.Now) :
            FString::Printf(TEXT("FINAL   %d"), View.Score);
        Art.Label(Centre, Message, 33, View.bRunning ? Red : Gold);
        if (!View.bRunning) Art.Label(Centre + V(0,88), TEXT("R   /   PLAY AGAIN"), 20, Paper);
    }
    return Art.Layer;
}
