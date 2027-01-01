#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ArcadeInputReceiver.h"
#include "ArcadeBoardCharacter.generated.h"

/** A logical seat's board character. No LocalPlayer or possession is required. */
UCLASS()
class BETAARCADETEAMKFC_API AArcadeBoardCharacter : public ACharacter, public IArcadeInputReceiver
{
    GENERATED_BODY()
public:
    AArcadeBoardCharacter();
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void ArcadeDirection_Implementation(int32 Seat, FVector2D Direction) override;
    virtual void ArcadeButton_Implementation(int32 Seat, EArcadeInputAction Action, bool bPressed) override;
    virtual void ArcadeInputCancelled_Implementation(int32 Seat) override;

    // Called by the GameMode before binding input. Screen-up follows this yaw in world XY.
    void InitializeSeat(int32 InSeat, float InMovementYaw);

    UFUNCTION(BlueprintPure, Category="Arcade|Board") int32 GetSeat() const { return LogicalSeat; }
    UFUNCTION(BlueprintPure, Category="Arcade|Board") FVector2D GetMoveDirection() const { return MoveDirection; }
    /** Cosmetic only. Input, record ownership and player color still follow GetSeat(). */
    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Arcade|Board|Appearance") bool bIsAngel = false;
    void SetAngelAppearance(bool bAngel);

protected:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Arcade|Board|Appearance") TObjectPtr<class USkeletalMesh> AngelMesh;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Arcade|Board|Appearance") TObjectPtr<class USkeletalMesh> DemonMesh;
    /** Shared motion clips. The horizontal axis is ground speed as a percentage of Max Walk Speed. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Arcade|Board|Appearance") TObjectPtr<class UBlendSpace1D> BoardLocomotion;
    UFUNCTION(BlueprintImplementableEvent, Category="Arcade|Board|Appearance") void OnAppearanceAssigned(bool bAngel);
    /** Receives unconsumed board input. Confirm first attempts native cell interaction. */
    UFUNCTION(BlueprintImplementableEvent, Category="Arcade|Board")
    void OnBoardButton(int32 Seat, EArcadeInputAction Action, bool bPressed);
    UFUNCTION(BlueprintImplementableEvent, Category="Arcade|Board") void OnBoardInputCancelled(int32 Seat);

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Arcade|Board") TObjectPtr<class UStaticMeshComponent> PlaceholderBody;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Arcade|Board") TObjectPtr<class UTextRenderComponent> SeatLabel;

public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Arcade|Board|Hold Interaction", meta=(ClampMin="0.1", Units="s")) float ConfirmHoldSeconds = 1.f;
    UFUNCTION(BlueprintPure, Category="Arcade|Board|Hold Interaction") float GetConfirmHoldProgress() const { return HoldProgress; }
    UFUNCTION(BlueprintPure, Category="Arcade|Board|Hold Interaction") bool IsHoldingConfirm() const { return HoldCell.IsValid(); }
protected:
    /** Progress is 0..1. Inactive means hide the character's progress widget. */
    UFUNCTION(BlueprintImplementableEvent, Category="Arcade|Board|Hold Interaction") void OnConfirmHoldProgressChanged(float Progress, bool bActive);
private:
    void ResetConfirmHold();
    bool bConfirmDown = false;
    float HoldElapsed = 0.f;
    float HoldProgress = 0.f;
    TWeakObjectPtr<class AArcadeBoardCell> HoldCell;

    int32 LogicalSeat = INDEX_NONE;
    float MovementYaw = 0.f;
    FVector2D MoveDirection = FVector2D::ZeroVector;
    void StopBoardMovement();
};
