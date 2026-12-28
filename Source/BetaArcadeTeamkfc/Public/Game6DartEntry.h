#pragma once

#include "CoreMinimal.h"
#include "ArcadeMinigame.h"
#include "Game6DartBoard.h"
#include "Game6DartEntry.generated.h"

class AGame6DartGun;
class UFXSystemAsset;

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

    /** Optional gun in the same level. Leaving this empty does not affect shooting. */
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category="Dart")
    TObjectPtr<AGame6DartGun> GunRef;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dart", meta=(ClampMin="0.1", Units="s"))
    float RoundSeconds = 20.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dart|Scoring")
    int32 QuickHitScore = 3;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dart|Scoring")
    int32 NormalHitScore = 1;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dart|Scoring")
    int32 MissScore = -1;

    /** Both bomb variants block new shots for this many seconds of round time. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dart|Bomb", meta=(ClampMin="0.1", Units="s"))
    float BombStunDuration = 1.5f;

    /** Reserved for the art pass. Gameplay does not load or play this asset. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dart|Bomb", meta=(AllowedClasses="/Script/Niagara.NiagaraSystem"))
    TSoftObjectPtr<UFXSystemAsset> BombStunEffect;

    UFUNCTION(BlueprintPure, Category="Dart|Bomb")
    float GetStunSecondsRemaining() const;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Dart|Round")
    int32 Score = 0;

    /** Forward OnDirection to this function. OnInputCancelled forwards zero. */
    UFUNCTION(BlueprintCallable, Category="Dart|Input")
    void HandleDartDirection(UArcadeMinigameSession* Run, FVector2D Value);

    /** Fires after scoring. The effect point stays attached to the moving ring. */
    UFUNCTION(BlueprintImplementableEvent, Category="Dart|Feedback")
    void OnDartShot(EDartRing Ring, EDartItem Item, int32 ScoreDelta, USceneComponent* EffectPoint);

    virtual void OnPrepare_Implementation(UArcadeMinigameSession* Run) override;
    virtual void Tick(float DeltaSeconds) override;

private:
    FGuid ActiveRound;
    uint8 HeldDirections = 0;
    double FeedbackUntil = 0;
    int32 LastDelta = 0;
    double StunUntil = 0;

    AGame6DartGun* GetLevelGun() const;
    void ShootRing(EDartRing Ring, double Elapsed);
    void UpdateDisplay(double Elapsed);

    UFUNCTION()
    void HandleSessionEnd(FArcadeMinigameResult Result);
};
