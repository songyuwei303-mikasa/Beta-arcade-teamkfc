#include "Game6DartEntry.h"
#include "Game6DartBullet.h"
#include "Game6DartGun.h"
#include "Game6DartScoreWidget.h"
#include "Components/SceneComponent.h"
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
    ClearShots();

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
    ClearShots();
    if (IsValid(DartBoardRef)) DartBoardRef->ClearItems();
    if (auto* Gun = GetLevelGun()) Gun->ResetPose();
    if (auto* Sessions = GetWorld()->GetSubsystem<UArcadeMinigameSubsystem>())
        Sessions->OnSessionEnded.RemoveDynamic(this, &AGame6DartEntry::HandleSessionEnd);
}

void AGame6DartEntry::ClearShots()
{
    AimingShot.Reset();
    for (const FShot& Shot : InFlight)
        if (auto* Bullet = Shot.Bullet.Get()) Bullet->Destroy();
    InFlight.Reset();
}

void AGame6DartEntry::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    ClearShots();
    Super::EndPlay(EndPlayReason);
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
    UpdateShots(Elapsed);
    if (Run != GetSession() || Run->SessionId != ActiveRound || !IsValid(DartBoardRef)) return;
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
    // A quick second tap releases the first round from the current muzzle before
    // the gun turns to the next ring. Never replace an accepted shot.
    if (AimingShot.IsSet()) LaunchShot(Elapsed);
    if (!ActiveRound.IsValid() || !IsValid(DartBoardRef)) return;
    const bool bQuick = DartBoardRef->IsQuickTarget(Ring);
    const EDartItem Item = DartBoardRef->ReserveItem(Ring);
    const bool bBomb = Item == EDartItem::BombA || Item == EDartItem::BombB;
    if (bBomb) StunUntil = Elapsed + FMath::Max(0.1f, BombStunDuration);
    const int32 Delta = Item == EDartItem::Target ? (bQuick ? QuickHitScore : NormalHitScore) :
        (bBomb ? 0 : MissScore);
    FShot Shot{ Ring, Item, Delta };
    if (auto* Gun = GetLevelGun())
    {
        USceneComponent* Point = DartBoardRef->GetEffectPoint(Ring);
        Shot.FireAt = Gun->PlayShot(Point, Elapsed, StunUntil);
        if (Gun->BulletClass && IsValid(Point))
        {
            AimingShot = Shot;
            if (Shot.FireAt <= Elapsed) LaunchShot(Elapsed);
            return;
        }
    }
    // A level without a gun or a bullet class keeps the original instant hit.
    ResolveShot(Shot, Elapsed);
}

void AGame6DartEntry::LaunchShot(double Elapsed)
{
    FShot Shot = AimingShot.GetValue();
    AimingShot.Reset();
    AGame6DartGun* Gun = GetLevelGun();
    USceneComponent* Point = DartBoardRef->GetEffectPoint(Shot.Ring);
    if (Gun && IsValid(Point))
        Shot.Bullet = Gun->FireBullet(Point->GetComponentLocation(), Elapsed);
    if (!ActiveRound.IsValid())
    {
        if (auto* Bullet = Shot.Bullet.Get()) Bullet->Destroy();
        return;
    }
    if (Shot.Bullet.IsValid()) InFlight.Add(Shot);
    else ResolveShot(Shot, Elapsed);
}

void AGame6DartEntry::UpdateShots(double Elapsed)
{
    // The board and muzzle must already be in this frame's pose before firing.
    if (auto* Gun = GetLevelGun()) Gun->UpdateFromClock(Elapsed);
    if (AimingShot.IsSet() && Elapsed >= AimingShot->FireAt) LaunchShot(Elapsed);

    for (int32 I = 0; I < InFlight.Num() && IsValid(DartBoardRef);)
    {
        const FShot Shot = InFlight[I];
        auto* Bullet = Shot.Bullet.Get();
        USceneComponent* Point = DartBoardRef->GetEffectPoint(Shot.Ring);
        if (Bullet && IsValid(Point) && !Bullet->Advance(Elapsed, Point->GetComponentLocation()))
        {
            ++I;
            continue;
        }
        // Remove before callbacks so cancellation can't settle the same shot twice.
        InFlight.RemoveAt(I);
        if (Bullet) Bullet->Destroy();
        if (!ActiveRound.IsValid()) return;
        ResolveShot(Shot, Elapsed);
    }
}

void AGame6DartEntry::AddScore(int32 Delta)
{
    // Keep negative scores. Only guard against designer values overflowing the integer.
    Score = static_cast<int32>(FMath::Clamp<int64>(int64(Score) + Delta, MIN_int32, MAX_int32));
}

void AGame6DartEntry::ResolveShot(const FShot& Shot, double Elapsed)
{
    if (!IsValid(DartBoardRef)) return;
    // A shot that missed at key-down cannot remove a later spawn.
    if (Shot.Item != EDartItem::Empty) DartBoardRef->TakeItem(Shot.Ring);
    LastDelta = Shot.Delta;
    AddScore(Shot.Delta);
    FeedbackUntil = Elapsed + 0.65;
    UpdateDisplay(Elapsed);
    OnDartShot(Shot.Ring, Shot.Item, Shot.Delta, DartBoardRef->GetEffectPoint(Shot.Ring));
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
    if (Elapsed >= RoundSeconds)
    {
        SetActorTickEnabled(false);
        // Shots pressed before the buzzer count even if their animation hasn't ended.
        for (const FShot& Shot : InFlight) AddScore(Shot.Delta);
        if (AimingShot.IsSet()) AddScore(AimingShot->Delta);
        ClearShots();
        UpdateDisplay(Elapsed);
        Run->Finish(Score, true);
        return;
    }
    UpdateDisplay(Elapsed);
    DartBoardRef->UpdateFromClock(Elapsed);
    UpdateShots(Elapsed);
}
