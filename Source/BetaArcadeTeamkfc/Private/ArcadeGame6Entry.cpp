#include "ArcadeGame6Entry.h"
#include "ArcadeGame6Widget.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "ArcadeInputSubsystem.h"
#include "Engine/GameInstance.h"
#include "Materials/MaterialInstanceDynamic.h"

void AArcadeGame6Entry::BeginPlay()
{
    Super::BeginPlay();
    BuildStage();
    DrawState();
}

UCameraComponent* AArcadeGame6Entry::GetMinigameCamera_Implementation() const
{
    return Camera;
}

// The shared Entry exposes preparation to C++. Other callbacks are Blueprint-only.
// Read the session's public state so neither the base class nor the input router needs a change.
void AArcadeGame6Entry::OnPrepare_Implementation(UArcadeMinigameSession* Run)
{
    if (!Run || Run != GetSession()) return;
    Round.Stop();
    SetActorTickEnabled(true);
    Super::OnPrepare_Implementation(Run);
}

void AArcadeGame6Entry::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* Run = GetSession();
    if (!Run)
    {
        // The host cancelled or released this instance.
        Round.Stop();
        SetActorTickEnabled(false);
        return;
    }
    if (Run->State != EArcadeMinigameState::Running) return;
    if (!Round.bRunning) Round.Start(Settings, int32(GetTypeHash(Run->SessionId)));

    Round.Advance(Run->GetElapsedSeconds());
    if (!Round.bRunning)
    {
        SetActorTickEnabled(false);
        DrawState();
        const int32 FinalScore = Round.Score;
        if (Run->Finish(FinalScore, true)) OnGameFinished.Broadcast(FinalScore);
        return;
    }

    // Use only this run's routed direction. Cancellation resets it to zero.
    const auto* GI = GetGameInstance();
    const auto* Router = GI ? GI->GetSubsystem<UArcadeInputSubsystem>() : nullptr;
    const auto Source = Router ? Router->GetSeatState(Run->Seat).Source : EArcadeInputSource::None;
    bArrows = Source == EArcadeInputSource::None ? Run->Seat == 1 : Source != EArcadeInputSource::Keyboard1;
    Round.SetInput(FGame6Round::DirectionMask(Run->Direction));
    DrawState();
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
    if (auto* GameUI = Cast<UArcadeGame6Widget>(GetMinigameWidget()))
        GameUI->Present(Round, bArrows, Art, Screen);
}
