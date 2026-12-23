#include "Game6DartEntry.h"
#include "Game6DartBoard.h"

AGame6DartEntry::AGame6DartEntry()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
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

    DartBoardRef->ResetForRun();
    if (Run->MarkReady()) SetActorTickEnabled(true);
    else Run->Cancel();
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
        // Rotation preview only. Never award an unplayed board cell.
        Run->Finish(0.0, false);
        return;
    }
    DartBoardRef->UpdateFromClock(Elapsed);
}
