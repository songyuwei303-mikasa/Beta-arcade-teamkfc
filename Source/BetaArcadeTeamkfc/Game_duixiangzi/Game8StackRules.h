#pragma once

#include "CoreMinimal.h"

/** Round time is measured in session seconds. Positions and speeds use column units. */
struct FGame8StackRules
{
    TArray<int32> Heights;
    int32 Score = 0;
    int32 BoxesUsed = 0;
    int32 Highest = 0; // Round record. Clearing a row does not take points away.
    int32 CurrentHighest = 0;
    double Duration = 0;
    double NextSpawnAt = 0;

    void Reset(int32 Columns, double Seconds, double StartSpeed, double SpeedPerPoint,
        double MaxSpeed, double RespawnDelay, int32 PointsPerLayer)
    {
        Heights.Init(0, FMath::Clamp(Columns, 1, 1024));
        Score = BoxesUsed = Highest = CurrentHighest = 0;
        NextSpawnAt = 0;
        Duration = FMath::IsFinite(Seconds) ? FMath::Clamp(Seconds, 0.0, 86400.0) : 0.0;
        SpeedLimit = FMath::IsFinite(MaxSpeed) ? FMath::Clamp(MaxSpeed, 0.01, 10000.0) : 10.0;
        InitialSpeed = FMath::Clamp(FMath::IsFinite(StartSpeed) ? StartSpeed : 1.0, 0.01, SpeedLimit);
        Acceleration = FMath::IsFinite(SpeedPerPoint) ? FMath::Clamp(SpeedPerPoint, 0.0, SpeedLimit) : 0.0;
        Delay = FMath::IsFinite(RespawnDelay) ? FMath::Clamp(RespawnDelay, 0.0, Duration) : 0.0;
        LayerValue = FMath::Max(1, PointsPerLayer);
    }

    double Speed() const { return FMath::Min(SpeedLimit, InitialSpeed + Score * Acceleration); }
    bool IsOver(double Elapsed) const { return !FMath::IsFinite(Elapsed) || Elapsed >= Duration; }

    double ColumnAt(double Elapsed) const
    {
        if (Heights.Num() < 2) return 0.0;
        const double Span = Heights.Num() - 1;
        const double Now = IsOver(Elapsed) ? Duration : Elapsed;
        const double Age = FMath::Max(0.0, Now - NextSpawnAt);
        const double Phase = FMath::Fmod(Age * Speed(), 2.0 * Span);
        const double FromStart = Span - FMath::Abs(Phase - Span);
        return (BoxesUsed & 1) ? Span - FromStart : FromStart;
    }

    int32 TargetColumn(double Elapsed) const
    {
        return Heights.IsEmpty() ? INDEX_NONE : FMath::RoundToInt32(ColumnAt(Elapsed));
    }

    bool CanPlace(double Elapsed) const
    {
        return !Heights.IsEmpty() && BoxesUsed < MAX_int32 && !IsOver(Elapsed) && Elapsed >= NextSpawnAt;
    }

    int32 LandingColumn(double Elapsed) const
    {
        return CanPlace(Elapsed) ? TargetColumn(Elapsed) : INDEX_NONE;
    }

    int32 Place(double Elapsed, bool* OutCleared = nullptr)
    {
        if (OutCleared) *OutCleared = false;
        const int32 Column = LandingColumn(Elapsed);
        if (Column == INDEX_NONE) return INDEX_NONE;
        ++BoxesUsed;
        CurrentHighest = FMath::Max(CurrentHighest, ++Heights[Column]);
        if (CurrentHighest > Highest)
        {
            Highest = CurrentHighest;
            Score = int32(FMath::Min<int64>(int64(Highest) * LayerValue, MAX_int32));
        }
        // Each column is solid. One placement can complete only the bottom row.
        if (!Heights.Contains(0))
        {
            for (int32& Height : Heights) --Height;
            --CurrentHighest;
            if (OutCleared) *OutCleared = true;
        }
        NextSpawnAt = Elapsed + Delay;
        return Column;
    }

    bool Beats(int32 OtherScore, int32 OtherBoxes) const
    {
        return Score != OtherScore ? Score > OtherScore : BoxesUsed < OtherBoxes;
    }

private:
    double InitialSpeed = 0;
    double SpeedLimit = 0;
    double Acceleration = 0;
    double Delay = 0;
    int32 LayerValue = 1;
};
