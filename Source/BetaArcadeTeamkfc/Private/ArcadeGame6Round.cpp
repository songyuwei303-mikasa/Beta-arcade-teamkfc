#include "ArcadeGame6Round.h"

void FGame6Round::Start(const FGame6Settings& InSettings, int32 Seed)
{
    const FGame6Settings Snapshot = InSettings;
    *this = FGame6Round();
    Settings = Snapshot;
    Settings.Duration = FMath::Clamp(Settings.Duration, 5.f, 600.f);
    Settings.RotationInterval = FMath::Max(0.5f, Settings.RotationInterval);
    Settings.RotationTime = FMath::Clamp(Settings.RotationTime, .05f, FMath::Min(1.f, Settings.RotationInterval));
    Settings.TargetInterval = FMath::Max(0.1f, Settings.TargetInterval);
    Settings.TargetLifetime = FMath::Max(0.1f, Settings.TargetLifetime);
    Settings.BombInterval = FMath::Clamp(Settings.BombInterval, 0.5f, Settings.Duration / (BombCount + 1));
    Settings.BombLifetime = FMath::Max(0.1f, Settings.BombLifetime);
    Settings.StunDuration = FMath::Max(0.f, Settings.StunDuration);
    Settings.QuickWindow = FMath::Max(0.f, Settings.QuickWindow);
    Settings.QuickPoints = FMath::Clamp(Settings.QuickPoints, 0, 1000);
    Settings.NormalPoints = FMath::Clamp(Settings.NormalPoints, 0, 1000);
    Settings.MissPenalty = FMath::Clamp(Settings.MissPenalty, 0, 1000);

    Random.Initialize(Seed);
    for (int32 I = 0; I < BombCount; ++I)
        BombTimes[I] = (I + 1.0 + Random.FRandRange(-0.18f, 0.18f)) * Settings.BombInterval;
    NextRotation = Settings.RotationInterval;
    bRunning = true;
    Advance(0);
}

void FGame6Round::Expire(double Seconds)
{
    for (FGame6Ring& Ring : Rings)
        if (Ring.Item != EGame6Item::Empty && Seconds >= Ring.Expires)
            Ring.Item = EGame6Item::Empty;
}

void FGame6Round::Spawn(EGame6Item Item, double Seconds)
{
    int32 Free[RingCount];
    int32 Count = 0;
    for (int32 I = 0; I < RingCount; ++I)
        if (Rings[I].Item == EGame6Item::Empty) Free[Count++] = I;

    if (Item == EGame6Item::Target)
    {
        if (!Count) return;
        // Only accept a target if every bomb due during its lifetime will still fit,
        // even if nobody shoots. This never has to overwrite a live target or bomb.
        for (int32 I = BombsSpawned; I < BombCount && BombTimes[I] < Seconds + Settings.TargetLifetime; ++I)
        {
            int32 Occupied = 1; // the proposed target
            for (const FGame6Ring& Ring : Rings)
                if (Ring.Item != EGame6Item::Empty && Ring.Expires > BombTimes[I]) ++Occupied;
            for (int32 J = BombsSpawned; J < I; ++J)
                if (BombTimes[J] + Settings.BombLifetime > BombTimes[I]) ++Occupied;
            if (Occupied >= RingCount) return;
        }
    }
    if (!ensure(Count > 0)) return;
    FGame6Ring& Ring = Rings[Free[Random.RandRange(0, Count - 1)]];
    Ring.Item = Item;
    Ring.Spawned = Seconds;
    Ring.Expires = Seconds + (Item == EGame6Item::Bomb ? Settings.BombLifetime : Settings.TargetLifetime);
}

void FGame6Round::Advance(double Seconds)
{
    if (!bRunning || Seconds < Now || !FMath::IsFinite(Seconds)) return;
    Now = FMath::Min(Seconds, double(Settings.Duration));
    // Resolve events in chronological order, including after a hitch. At equal times
    // expiration precedes the turn, then bombs have priority over regular targets.
    for (;;)
    {
        const double NextBomb = BombsSpawned < BombCount ? BombTimes[BombsSpawned] : Settings.Duration;
        const double Due = FMath::Min3(NextTarget, NextRotation, NextBomb);
        if (Due > Now || Due >= Settings.Duration) break;
        Expire(Due);
        if (Due == NextRotation)
        {
            LastTurn = Settings.TurnMode == EGame6TurnMode::Random ? (Random.RandRange(0, 1) ? 1 : -1)
                : (Settings.TurnMode == EGame6TurnMode::Clockwise ? 1 : -1);
            Offset = (Offset + LastTurn + RingCount) % RingCount;
            RotatedAt = Due;
            NextRotation += Settings.RotationInterval;
        }
        if (Due == NextBomb)
        {
            Spawn(EGame6Item::Bomb, Due);
            ++BombsSpawned;
        }
        if (Due == NextTarget)
        {
            Spawn(EGame6Item::Target, Due);
            NextTarget += Settings.TargetInterval;
        }
    }
    Expire(Now);
    if (Now >= Settings.Duration) Stop();
}

float FGame6Round::TurnDegrees() const
{
    const float Progress = FMath::SmoothStep(0.f, Settings.RotationTime, float(Now - RotatedAt));
    return 90.f * (Offset - LastTurn * (1.f - Progress));
}

uint8 FGame6Round::DirectionMask(FVector2D Value, bool bBothHorizontal, bool bBothVertical)
{
    return ((bBothVertical || Value.Y > 0.5) ? 1 : 0)
         | ((bBothHorizontal || Value.X > 0.5) ? 2 : 0)
         | ((bBothVertical || Value.Y < -0.5) ? 4 : 0)
         | ((bBothHorizontal || Value.X < -0.5) ? 8 : 0);
}

void FGame6Round::SetInput(uint8 PressedMask)
{
    if (!bRunning) return;
    const uint8 NewPresses = PressedMask & ~Held;
    Held = PressedMask; // Presses during stun are consumed, never queued.
    for (int32 RingIndex = 0; RingIndex < RingCount && !IsStunned(); ++RingIndex)
        if (NewPresses & (1 << RingIndex)) Shoot(RingIndex);
}

void FGame6Round::Shoot(int32 RingIndex)
{
    FGame6Ring& Ring = Rings[RingIndex];
    Ring.ShotAt = Now;
    switch (Ring.Item)
    {
        case EGame6Item::Bomb:
            Ring.Feedback = EGame6Hit::Bomb;
            StunUntil = Now + Settings.StunDuration;
            break;
        case EGame6Item::Target:
            if (Now - Ring.Spawned <= Settings.QuickWindow)
            {
                Ring.Feedback = EGame6Hit::Quick;
                Score += Settings.QuickPoints;
            }
            else
            {
                Ring.Feedback = EGame6Hit::Normal;
                Score += Settings.NormalPoints;
            }
            break;
        default:
            Ring.Feedback = EGame6Hit::Miss;
            Score -= Settings.MissPenalty;
            break;
    }
    Ring.Item = EGame6Item::Empty;
}
