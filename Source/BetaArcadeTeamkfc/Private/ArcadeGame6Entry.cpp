#include "ArcadeGame6Entry.h"
#include "ArcadeGame6Widget.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"

void AArcadeGame6Entry::BeginPlay()
{
    Super::BeginPlay();
    BuildStage();
    DrawState();
}

void AArcadeGame6Entry::StartGame(UUserWidget* HUD, bool bUseArrows)
{
    if (HUD) GameUI = Cast<UArcadeGame6Widget>(HUD);
    bArrows = bUseArrows;
    Started = GetWorld()->GetTimeSeconds();
    Round.Start(Settings, int32(GetTypeHash(FGuid::NewGuid())));
    SetActorTickEnabled(true);
    DrawState();
}

void AArcadeGame6Entry::SetDirection(FVector2D Direction)
{
    SetInputMask(FGame6Round::DirectionMask(Direction), bArrows);
}

void AArcadeGame6Entry::SetInputMask(uint8 Mask, bool bUseArrows)
{
    if (!IsPlaying()) return;
    bArrows = bUseArrows;
    Step(Mask);
}

void AArcadeGame6Entry::StopGame()
{
    SetActorTickEnabled(false);
    Round.Stop();
    DrawState();
}

void AArcadeGame6Entry::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    Step();
}

void AArcadeGame6Entry::Step(int32 Mask)
{
    if (!IsPlaying()) return;
    // Input may arrive between ticks. Always expire items and check the deadline first.
    Round.Advance(GetWorld()->GetTimeSeconds() - Started);
    if (Mask != INDEX_NONE && IsPlaying()) Round.SetInput(uint8(Mask));
    DrawState();
    if (!IsPlaying())
    {
        SetActorTickEnabled(false);
        OnGameFinished.Broadcast(Round.Score);
    }
}

void AArcadeGame6Entry::DrawState()
{
    const float Angle = Round.TurnDegrees();
    Rotor->SetRelativeRotation(FRotator(0, 0, Angle));
    FVector2f Screen[4];
    const float Lens = 640.f / FMath::Tan(FMath::DegreesToRadians(Camera->FieldOfView * .5f));
    for (int32 I = 0; I < 4; ++I)
    {
        // Mounts travel with the cross but the contents stay upright.
        Mounts[I]->SetRelativeRotation(FRotator(0, 0, -Angle));
        const auto& Data = Round.Rings[I];
        const bool bQuick = Round.Now - Data.Spawned <= Round.Settings.QuickWindow;
        const bool bTarget = Data.Item == EGame6Item::Target && !Art.TargetIcon && !(bQuick && Art.QuickTargetIcon);
        const bool bBomb = Data.Item == EGame6Item::Bomb && !Art.BombIcon;
        if (bTarget && TargetStripes[I] && bQuickPaint[I] != bQuick)
        {
            bQuickPaint[I] = bQuick;
            TargetStripes[I]->SetVectorParameterValue(TEXT("Color"),
                bQuick ? FLinearColor(1.35f,.052f,.026f) : FLinearColor(.025f,.18f,1.2f));
        }
        if (Targets[I]->IsVisible() != bTarget) Targets[I]->SetVisibility(bTarget, true);
        if (Bombs[I]->IsVisible() != bBomb) Bombs[I]->SetVisibility(bBomb, true);
        if (bTarget || bBomb)
        {
            const float Pop = FMath::Clamp(float((Round.Now - Data.Spawned) / .2), 0.f, 1.f);
            auto* Part = bTarget ? Targets[I].Get() : Bombs[I].Get();
            Part->SetRelativeScale3D(FVector(1.f + .12f * FMath::Sin(Pop * PI)));
        }
        const FVector Point = Camera->GetComponentTransform().InverseTransformPosition(Mounts[I]->GetComponentLocation());
        const double Scale = Lens / FMath::Max(1.0, Point.X);
        Screen[I] = FVector2f(640 + Scale * Point.Y, 360 - Scale * Point.Z);
    }
    if (IsValid(GameUI)) GameUI->Present(Round, bArrows, Art, Screen);
}
