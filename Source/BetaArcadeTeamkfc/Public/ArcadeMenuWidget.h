#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ArcadeInputReceiver.h"
#include "ArcadeMenuWidget.generated.h"

class UButton;

/** One cursor shared by both seats and the mouse. The button list sets the navigation order. */
UCLASS()
class BETAARCADETEAMKFC_API UArcadeMenuWidget : public UUserWidget, public IArcadeInputReceiver
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category="Arcade|UI") virtual void SetNavigationButtons(const TArray<UButton*>& Buttons);
    /** Legacy seat argument: 0 and 1 both return the same selection. */
    UFUNCTION(BlueprintPure, Category="Arcade|UI") virtual int32 GetSelectedButton(int32 Seat) const;
    virtual void ArcadeDirection_Implementation(int32 Seat, FVector2D Direction) override;
    virtual void ArcadeButton_Implementation(int32 Seat, EArcadeInputAction Action, bool bPressed) override;
    virtual void ArcadeInputCancelled_Implementation(int32 Seat) override;
    UFUNCTION(BlueprintImplementableEvent, Category="Arcade|UI") void OnMenuExit(int32 Seat);
    /** Seat identifies the action source, or -1 for setup / mouse. */
    UFUNCTION(BlueprintImplementableEvent, Category="Arcade|UI") void OnSelectionChanged(int32 Seat, int32 Index);
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Arcade|UI") FLinearColor SelectedColor = FLinearColor(0.025f, 0.115f, 0.9f);
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category="Arcade|UI") FLinearColor IdleColor = FLinearColor(0.2f, 0.2f, 0.25f);
protected:
    virtual void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;
    virtual void NativeDestruct() override;
    UPROPERTY(Transient) TArray<TObjectPtr<UButton>> NavigationButtons;
private:
    UFUNCTION() void SelectHoveredButton();
    bool CanSelect(int32 Index) const;
    void SelectButton(int32 Seat, int32 Index);
    void MoveSelection(int32 Seat, int32 Step);
    void ResolveDirection(int32 Seat, bool bMove);
    int32 Selection = INDEX_NONE;
    int32 NavigationStep[2] = {0, 0};
    int32 RepeatStep = 0;
    float RepeatRemaining = 0.f;
    bool ConfirmDown[2] = {false, false};
    bool ExitDown[2] = {false, false};
};
