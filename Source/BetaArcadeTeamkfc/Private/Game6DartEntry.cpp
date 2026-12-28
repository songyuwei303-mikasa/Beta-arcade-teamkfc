#include "Game6DartEntry.h"
#include "Game6DartGun.h"
#include "Game6DartScoreWidget.h"
#include "Engine/World.h"

AGame6DartEntry::AGame6DartEntry()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    MinigameWidgetClass = UGame6DartScoreWidget::StaticClass();
}

AGame6DartGun* AGame6DartEntry::GetLevelGun() const
{
    return IsValid(GunRef) && GunRef->GetLevel() == GetLevel() ? GunRef.Get() : nullptr;
}

void AGame6DartEntry::OnPrepare_Implementation(UArcadeMinigameSession* Run)
{
    if (!IsValid(Run) || Run != GetSession()) return;
    SetActorTickEnabled(false);

    if (!IsValid(DartBoardRef) || DartBoardRef->GetLevel() != GetLevel() || !GetMinigameCamera())
    {
        UE_LOG(LogTemp, Warning, TEXT("[Game6Dart] %s needs a board and camera in its own level."), *GetName());
        Run->Cancel();
        return;
    }

    auto* Sessions = GetWorld()->GetSubsystem<UArcadeMinigameSubsystem>();
    if (!Sessions || !DartBoardRef->ResetForRun(RoundSeconds))
    {
        Run->Cancel();
        return;
    }
    ActiveRound = Run->SessionId;
    Score = 0;
    HeldDirections = 0;
    FeedbackUntil = 0;
    StunUntil = 0;
    if (auto* Gun = GetLevelGun()) Gun->ResetPose();
    Sessions->OnSessionEnded.AddUniqueDynamic(this, &AGame6DartEntry::HandleSessionEnd);
    if (Run->MarkReady()) SetActorTickEnabled(true);
    else Run->Cancel();
}

void AGame6DartEntry::HandleSessionEnd(FArcadeMinigameResult Result)
{
    if (Result.SessionId != ActiveRound) return;
    ActiveRound.Invalidate();
    HeldDirections = 0;
    StunUntil = 0;
    SetActorTickEnabled(false);
    if (IsValid(DartBoardRef)) DartBoardRef->ClearItems();
    if (auto* Gun = GetLevelGun()) Gun->ResetPose();
    if (auto* Sessions = GetWorld()->GetSubsystem<UArcadeMinigameSubsystem>())
        Sessions->OnSessionEnded.RemoveDynamic(this, &AGame6DartEntry::HandleSessionEnd);
}

float AGame6DartEntry::GetStunSecondsRemaining() const
{
    const auto* Run = GetSession();
    if (!IsValid(Run) || Run->State != EArcadeMinigameState::Running || Run->SessionId != ActiveRound) return 0.f;
    const double Elapsed = Run->GetElapsedSeconds();
    return Elapsed < RoundSeconds ? float(FMath::Max(0.0, StunUntil - Elapsed)) : 0.f;
}

void AGame6DartEntry::HandleDartDirection(UArcadeMinigameSession* Run, FVector2D Value)
{
    if (!IsValid(Run) || Run != GetSession() || Run->SessionId != ActiveRound ||
        Run->State != EArcadeMinigameState::Running) return;

    // The input router reports a normalized direction, including both axes on diagonals.
    // Each bit follows its original ring for the whole game, even between quarter turns.
    const uint8 Down = (Value.Y > 0.5 ? 1 : 0) | (Value.X > 0.5 ? 2 : 0) |
        (Value.Y < -0.5 ? 4 : 0) | (Value.X < -0.5 ? 8 : 0);
    const uint8 Pressed = Down & ~HeldDirections;
    HeldDirections = Down;
    if (!Pressed || !IsValid(DartBoardRef) || DartBoardRef->GetLevel() != GetLevel()) return;

    // Dispatch on the input event, not Tick, so a press and release in one frame still count.
    const double Elapsed = Run->GetElapsedSeconds();
    // Still track releases while locked. A held key must never queue a shot for later.
    if (Elapsed >= RoundSeconds || Elapsed < StunUntil) return;
    DartBoardRef->UpdateFromClock(Elapsed);
    constexpr EDartRing Rings[] = { EDartRing::W, EDartRing::D, EDartRing::S, EDartRing::A };
    for (int32 I = 0; I < UE_ARRAY_COUNT(Rings); ++I)
    {
        if (!(Pressed & (1 << I))) continue;
        ShootRing(Rings[I], Elapsed);
        // A bomb also cancels the other half of this diagonal input.
        if (Elapsed < StunUntil || Run != GetSession() || !IsValid(DartBoardRef)) return;
    }
}

void AGame6DartEntry::ShootRing(EDartRing Ring, double Elapsed)
{
    const bool bQuick = DartBoardRef->IsQuickTarget(Ring);
    const EDartItem Item = DartBoardRef->TakeItem(Ring);
    const bool bBomb = Item == EDartItem::BombA || Item == EDartItem::BombB;
    if (bBomb) StunUntil = Elapsed + FMath::Max(0.1f, BombStunDuration);
    LastDelta = Item == EDartItem::Target ? (bQuick ? QuickHitScore : NormalHitScore) :
        (bBomb ? 0 : MissScore);
    // Keep negative scores. Only guard against designer values overflowing the integer.
    Score = static_cast<int32>(FMath::Clamp<int64>(int64(Score) + LastDelta, MIN_int32, MAX_int32));
    FeedbackUntil = Elapsed + 0.65;
    UpdateDisplay(Elapsed);
    USceneComponent* Point = DartBoardRef->GetEffectPoint(Ring);
    if (auto* Gun = GetLevelGun()) Gun->PlayShot(Point, Elapsed, StunUntil);
    OnDartShot(Ring, Item, LastDelta, Point);
}

void AGame6DartEntry::UpdateDisplay(double Elapsed)
{
    if (auto* HUD = Cast<UGame6DartScoreWidget>(GetMinigameWidget()))
    {
        const int32 Remaining = FMath::CeilToInt(FMath::Max(0.0, RoundSeconds - Elapsed));
        const bool bFeedback = Elapsed < FeedbackUntil && Remaining > 0;
        HUD->Present(Score, Remaining, bFeedback ? LastDelta : 0);
    }
}

void AGame6DartEntry::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    // The shared entry exposes OnStarted/OnStopped as Blueprint-only events.
    // Use the framework's current session and clock; no independent timer survives cancellation.
    UArcadeMinigameSession* Run = GetSession();
    if (!IsValid(Run) || Run->State == EArcadeMinigameState::Ending || Run->State == EArcadeMinigameState::Ended)
    {
        SetActorTickEnabled(false);
        return;
    }
    if (Run->State != EArcadeMinigameState::Running) return;
    if (!IsValid(DartBoardRef) || DartBoardRef->GetLevel() != GetLevel())
    {
        SetActorTickEnabled(false);
        Run->Cancel();
        return;
    }

    const double Elapsed = Run->GetElapsedSeconds();
    UpdateDisplay(Elapsed);
    if (Elapsed >= RoundSeconds)
    {
        SetActorTickEnabled(false);
        Run->Finish(Score, true);
        return;
    }
    DartBoardRef->UpdateFromClock(Elapsed);
    if (auto* Gun = GetLevelGun()) Gun->UpdateFromClock(Elapsed);
}
