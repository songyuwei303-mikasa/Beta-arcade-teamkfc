#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Game6DartBoard.generated.h"

class USceneComponent;
class UStaticMeshComponent;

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

    void ResetForRun();
    void UpdateFromClock(double Elapsed);

private:
    FQuat RestRotation = FQuat::Identity;
    FRandomStream Random;
    bool bHasRestRotation = false;
    int32 TurnIndex = 0;
    int32 PreviousQuarter = 0;
    int32 Step = 0;
};
