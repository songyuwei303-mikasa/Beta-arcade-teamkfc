#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Game6DartBoard.generated.h"

class USceneComponent;
class UStaticMeshComponent;
class UStaticMesh;

// Fixed identities carried by the rotor, in clockwise order from the top.
UENUM(BlueprintType)
enum class EDartRing : uint8 { W, D, S, A };

UENUM(BlueprintType)
enum class EDartItem : uint8 { Empty, Target, BombA, BombB };

UENUM(BlueprintType)
enum class EDartTurnDirection : uint8
{
    Random, Clockwise, Counterclockwise
};

/** A movable, local-space cross. A ring and its sockets keep their key throughout a turn. */
UCLASS(Blueprintable)
class BETAARCADETEAMKFC_API AGame6DartBoard : public AActor
{
    GENERATED_BODY()
public:
    AGame6DartBoard();

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Cross")
    TObjectPtr<USceneComponent> RotationPivot;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Cross")
    TObjectPtr<UStaticMeshComponent> CrossHorizontal;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Cross")
    TObjectPtr<UStaticMeshComponent> CrossVertical;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dart|Rotation", meta=(ClampMin="0.1", Units="s"))
    float TurnInterval = 3.f;

    /** Time between beginning and completing one quarter turn, limited to the interval. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dart|Rotation", meta=(ClampMin="0.01", Units="s"))
    float TurnDuration = 0.4f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dart|Rotation")
    EDartTurnDirection TurnDirection = EDartTurnDirection::Random;

    // Each mesh's bounding-box center is placed at the corresponding SpawnPoint.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dart|Items", meta=(DisplayName="Target Mesh"))
    TObjectPtr<UStaticMesh> TargetMesh;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dart|Items", meta=(DisplayName="Bomb Mesh A"))
    TObjectPtr<UStaticMesh> BombMeshA;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dart|Items", meta=(DisplayName="Bomb Mesh B"))
    TObjectPtr<UStaticMesh> BombMeshB;

    /** Local translation after centering, rotation about the visual center and mesh scale. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dart|Items")
    FTransform TargetOffset = FTransform::Identity;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dart|Items")
    FTransform BombAOffset = FTransform::Identity;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dart|Items")
    FTransform BombBOffset = FTransform::Identity;

    /** Delay from a successful hit to the next target. An unhit target stays until the round ends. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dart|Timing", meta=(ClampMin="0.05", Units="s"))
    float TargetSpawnInterval = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dart|Timing", meta=(ClampMin="0.05", Units="s"))
    float BombLifetime = 3.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dart|Timing", meta=(ClampMin="0", ClampMax="64"))
    int32 BombCount = 4;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dart|Timing", meta=(ClampMin="0", Units="s"))
    float QuickHitWindow = 1.f;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category="Dart|Round")
    int32 BombsSpawned = 0;

    UFUNCTION(BlueprintPure, Category="Dart|Round")
    EDartItem GetItem(EDartRing Ring) const;

    UFUNCTION(BlueprintPure, Category="Dart|Round")
    bool IsQuickTarget(EDartRing Ring) const;

    /** Lock a hit until impact. Subsequent shots at the same item count as misses. */
    EDartItem ReserveItem(EDartRing Ring);

    /** Only taking a target schedules the next one. The caller advances the board clock first. */
    EDartItem TakeItem(EDartRing Ring);
    USceneComponent* GetEffectPoint(EDartRing Ring) const;

    // Ring roots are the visual centers. The imported meshes may have unrelated origins.
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Ring W")
    TObjectPtr<USceneComponent> RingW;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Ring W")
    TObjectPtr<UStaticMeshComponent> RimW;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Ring W")
    TObjectPtr<UStaticMeshComponent> CrosshairW;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Ring W")
    TObjectPtr<USceneComponent> SpawnPointW;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Ring W")
    TObjectPtr<USceneComponent> EffectPointW;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Ring W")
    TObjectPtr<UStaticMeshComponent> PreviewW;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Ring D")
    TObjectPtr<USceneComponent> RingD;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Ring D")
    TObjectPtr<UStaticMeshComponent> RimD;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Ring D")
    TObjectPtr<UStaticMeshComponent> CrosshairD;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Ring D")
    TObjectPtr<USceneComponent> SpawnPointD;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Ring D")
    TObjectPtr<USceneComponent> EffectPointD;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Ring D")
    TObjectPtr<UStaticMeshComponent> PreviewD;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Ring S")
    TObjectPtr<USceneComponent> RingS;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Ring S")
    TObjectPtr<UStaticMeshComponent> RimS;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Ring S")
    TObjectPtr<UStaticMeshComponent> CrosshairS;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Ring S")
    TObjectPtr<USceneComponent> SpawnPointS;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Ring S")
    TObjectPtr<USceneComponent> EffectPointS;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Ring S")
    TObjectPtr<UStaticMeshComponent> PreviewS;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Ring A")
    TObjectPtr<USceneComponent> RingA;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Ring A")
    TObjectPtr<UStaticMeshComponent> RimA;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Ring A")
    TObjectPtr<UStaticMeshComponent> CrosshairA;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Ring A")
    TObjectPtr<USceneComponent> SpawnPointA;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Ring A")
    TObjectPtr<USceneComponent> EffectPointA;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Ring A")
    TObjectPtr<UStaticMeshComponent> PreviewA;

    virtual void BeginPlay() override;
    bool ResetForRun(double RoundSeconds = 20.0);
    void UpdateFromClock(double Elapsed);
    void ClearItems();

private:
    struct FSlot
    {
        EDartItem Item = EDartItem::Empty;
        double SpawnedAt = 0;
        bool bReserved = false;
    };

    static constexpr int32 RingCount = 4;
    FSlot Slots[RingCount];
    TArray<double> BombTimes;
    FRandomStream SpawnRandom;
    double RoundLength = 0;
    double Clock = 0;
    TOptional<double> NextTargetTime;
    double BombSeconds = 0;

    void PlanBombs();
    void UpdateItems(double Elapsed);
    void ShowItem(EDartItem Item, double Time);
    UStaticMeshComponent* DisplayFor(int32 Index) const;

    FQuat RestRotation = FQuat::Identity;
    FRandomStream Random;
    bool bHasRestRotation = false;
    int32 TurnIndex = 0;
    int32 PreviousQuarter = 0;
    int32 Step = 0;
};
