#pragma once

#include "CoreMinimal.h"
#include "ArcadeMinigame.h"
#include "Game8StackRules.h"
#include "Game8StackEntry.generated.h"

class UCameraComponent;
class URectLightComponent;
class UStaticMeshComponent;

/** One placed entry per level instance. The arcade host owns the session and view. */
UCLASS()
class BETAARCADETEAMKFC_API AGame8StackEntry : public AArcadeMinigameEntry
{
    GENERATED_BODY()
public:
    AGame8StackEntry();
    virtual void OnPrepare_Implementation(UArcadeMinigameSession* Run) override;
    virtual void Tick(float DeltaSeconds) override;

    UPROPERTY(EditAnywhere, Category="Stack", meta=(ClampMin="1", Units="s"))
    float RoundSeconds = 60.f;
    UPROPERTY(EditAnywhere, Category="Stack", meta=(ClampMin="1"))
    int32 PointsPerLayer = 1;
    /** Columns travelled per second. */
    UPROPERTY(EditAnywhere, Category="Stack", meta=(ClampMin="0.1"))
    float StartSpeed = 3.f;
    UPROPERTY(EditAnywhere, Category="Stack", meta=(ClampMin="0"))
    float SpeedPerPoint = 0.32f;
    UPROPERTY(EditAnywhere, Category="Stack", meta=(ClampMin="0.1"))
    float MaxSpeed = 10.f;
    UPROPERTY(EditAnywhere, Category="Stack", meta=(ClampMin="0.1", Units="s"))
    float RespawnDelay = 0.32f;
    /** Keep the landing preview within this many rows above the camera baseline. */
    UPROPERTY(EditAnywhere, Category="Stack", meta=(ClampMin="1", ClampMax="3"))
    int32 FollowAfterRows = 3;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Stack")
    int32 Score = 0;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Stack")
    int32 BoxesUsed = 0;
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Stack")
    int32 Highest = 0;

    UFUNCTION(BlueprintCallable, Category="Stack")
    bool PlaceChest();
    UFUNCTION(BlueprintPure, Category="Stack")
    int32 GetColumnHeight(int32 Column) const;
    UFUNCTION(BlueprintPure, Category="Stack")
    bool BeatsRecord(int32 RecordScore, int32 RecordBoxes) const;

private:
    FGame8StackRules Round;
    TArray<FVector> Bases;
    // Row-major slots above the level's permanent foundations. Empty slots are null.
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> Stack;
    UPROPERTY(Transient) TObjectPtr<URectLightComponent> StageLight;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Mover;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> LandingGhost;
    UPROPERTY(Transient) TObjectPtr<UCameraComponent> View;
    FVector InitialCamera;
    FVector InitialLight;
    FTransform Template;
    double RowHeight = 0;
    double Scroll = 0;
    double FromRow = 0;
    double ToRow = 0;
    double ScrollStart = 0;
    double DropStart = -1;
    bool bHeld = false;
    bool ReadLevel();
    FTransform SlotTransform(int32 Column, double Row) const;
    void UpdateDrop(double Time);
    void UpdateRound(double Time);
};
