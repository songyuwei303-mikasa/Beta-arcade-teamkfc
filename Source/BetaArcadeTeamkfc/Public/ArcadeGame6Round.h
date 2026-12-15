#pragma once

#include "CoreMinimal.h"
#include "ArcadeGame6Round.generated.h"

UENUM(BlueprintType)
enum class EGame6TurnMode : uint8 { Clockwise, Counterclockwise, Random };

/** The map instance owns the tuning. A running game uses a snapshot of these values. */
USTRUCT(BlueprintType)
struct BETAARCADETEAMKFC_API FGame6Settings
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Timing", meta=(ClampMin="5", ClampMax="600", Units="s"))
    float Duration = 20.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Timing", meta=(ClampMin="0.5", Units="s"))
    float RotationInterval = 3.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Timing")
    EGame6TurnMode TurnMode = EGame6TurnMode::Clockwise;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Timing", meta=(ClampMin="0.05", ClampMax="1.0", Units="s"))
    float RotationTime = 0.38f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Timing", meta=(ClampMin="0.1", Units="s"))
    float TargetInterval = 1.2f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Timing", meta=(ClampMin="0.1", Units="s"))
    float TargetLifetime = 2.f;

    /** Four appearances per game. Spacing is shortened if required to fit all four. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Timing", meta=(ClampMin="0.5", Units="s"))
    float BombInterval = 4.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Timing", meta=(ClampMin="0.1", Units="s"))
    float BombLifetime = 3.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Timing", meta=(ClampMin="0", Units="s"))
    float StunDuration = 1.5f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scoring", meta=(ClampMin="0", Units="s"))
    float QuickWindow = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scoring", meta=(ClampMin="0", ClampMax="1000"))
    int32 QuickPoints = 3;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scoring", meta=(ClampMin="0", ClampMax="1000"))
    int32 NormalPoints = 1;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Scoring", meta=(ClampMin="0", ClampMax="1000"))
    int32 MissPenalty = 1;
};

enum class EGame6Item : uint8 { Empty, Target, Bomb };
enum class EGame6Hit : uint8 { None, Quick, Normal, Miss, Bomb };

struct FGame6Ring
{
    EGame6Item Item = EGame6Item::Empty;
    double Spawned = 0;
    double Expires = 0;
    EGame6Hit Feedback = EGame6Hit::None;
    double ShotAt = -10;
};

/** Timestamps are seconds since this round began.
 * Ring IDs 0..3 stay bound to W, D, S, A. Only their screen positions rotate. */
struct BETAARCADETEAMKFC_API FGame6Round
{
    static constexpr int32 RingCount = 4;
    static constexpr int32 BombCount = 4;

    void Start(const FGame6Settings& InSettings, int32 Seed);
    void Advance(double Seconds);
    void SetInput(uint8 PressedMask);
    void Stop() { bRunning = false; Held = 0; }
    // Destination after a turn, for spatial queries only. Input always uses ring IDs.
    int32 RingAt(int32 Slot) const { return (Slot - Offset + RingCount) % RingCount; }
    float TurnDegrees() const;
    double Remaining() const { return FMath::Max(0.0, Settings.Duration - Now); }
    bool IsStunned() const { return Now < StunUntil; }
    static uint8 DirectionMask(FVector2D Value, bool bBothHorizontal = false, bool bBothVertical = false);

    FGame6Settings Settings;
    FGame6Ring Rings[RingCount];
    int32 Score = 0;
    int32 BombsSpawned = 0;
    int32 Offset = 0;
    int32 LastTurn = 0;
    double Now = 0;
    double StunUntil = 0;
    double RotatedAt = -10;
    double NextRotation = 0;
    bool bRunning = false;

private:
    FRandomStream Random;
    uint8 Held = 0;
    double NextTarget = 0;
    double BombTimes[BombCount] = {};
    void Expire(double Seconds);
    void Spawn(EGame6Item Item, double Seconds);
    void Shoot(int32 RingIndex);
};
