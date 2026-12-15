#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ArcadeGame6Art.h"
#include "ArcadeGame6Round.h"
#include "ArcadeGame6Entry.generated.h"

class UArcadeGame6Widget;
class UCameraComponent;
class UUserWidget;
class UMaterialInstanceDynamic;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FGame6Finished, int32, FinalScore);

/** A single local, self-contained rotating target machine. No board or session dependencies. */
UCLASS(Blueprintable)
class BETAARCADETEAMKFC_API AArcadeGame6Entry : public AActor
{
    GENERATED_BODY()
public:
    AArcadeGame6Entry();
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Game6")
    FGame6Settings Settings;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Game6")
    FGame6Art Art;

    UPROPERTY(BlueprintAssignable, Category="Game6")
    FGame6Finished OnGameFinished;

    UFUNCTION(BlueprintCallable, Category="Game6")
    void StartGame(UUserWidget* HUD, bool bUseArrows = false);

    UFUNCTION(BlueprintCallable, Category="Game6")
    void SetDirection(FVector2D Direction);

    UFUNCTION(BlueprintCallable, Category="Game6")
    void StopGame();

    UFUNCTION(BlueprintPure, Category="Game6")
    bool IsPlaying() const { return Round.bRunning; }

    UFUNCTION(BlueprintPure, Category="Game6")
    int32 GetScore() const { return Round.Score; }

    void SetInputMask(uint8 Mask, bool bUseArrows);
    const FGame6Round& GetRound() const { return Round; }
    USceneComponent* GetRotor() const { return Rotor; }

private:
    UPROPERTY(VisibleAnywhere, Category="Game6")
    TObjectPtr<UCameraComponent> Camera;
    UPROPERTY(VisibleAnywhere, Category="Game6")
    TObjectPtr<USceneComponent> Rotor;
    UPROPERTY() TObjectPtr<USceneComponent> Mounts[4];
    UPROPERTY() TObjectPtr<USceneComponent> Targets[4];
    UPROPERTY() TObjectPtr<USceneComponent> Bombs[4];
    UPROPERTY() TObjectPtr<UStaticMesh> Cube;
    UPROPERTY() TObjectPtr<UStaticMesh> Cylinder;
    UPROPERTY() TObjectPtr<UStaticMesh> Sphere;
    UPROPERTY() TObjectPtr<UStaticMesh> Plane;
    UPROPERTY() TObjectPtr<UMaterialInterface> Surface;
    UPROPERTY() TObjectPtr<UMaterialInterface> Glow;
    UPROPERTY() TObjectPtr<UMaterialInterface> BackdropMaterial;
    UPROPERTY(Transient) TObjectPtr<UArcadeGame6Widget> GameUI;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> TargetStripes[4];
    bool bQuickPaint[4] = {};

    FGame6Round Round;
    double Started = 0;
    bool bArrows = false;
    void BuildStage();
    void Step(int32 Mask = INDEX_NONE);
    void DrawState();
};
