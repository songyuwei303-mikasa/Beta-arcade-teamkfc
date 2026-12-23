#pragma once

#include "CoreMinimal.h"
#include "ArcadeMinigame.h"
#include "Game6DartEntry.generated.h"

class AGame6DartBoard;

/** Arcade session owner for the single-player dart machine. */
UCLASS(Blueprintable)
class BETAARCADETEAMKFC_API AGame6DartEntry : public AArcadeMinigameEntry
{
    GENERATED_BODY()
public:
    AGame6DartEntry();

    /** Select the board placed in the same minigame level. */
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category="Dart")
    TObjectPtr<AGame6DartBoard> DartBoardRef;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dart", meta=(ClampMin="0.1", Units="s"))
    float RoundSeconds = 20.f;

    virtual void OnPrepare_Implementation(UArcadeMinigameSession* Run) override;
    virtual void Tick(float DeltaSeconds) override;

private:
    FGuid ActiveRound;

    UFUNCTION()
    void HandleSessionEnd(FArcadeMinigameResult Result);
};
