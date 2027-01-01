#pragma once

#include "CoreMinimal.h"
#include "ArcadeMenuWidget.h"
#include "ArcadeBoardRound.h"
#include "ArcadeInputSubsystem.h"
#include "Components/Button.h"
#include "ArcadeClubMenu.generated.h"

class UArcadeClubSettings;
class UArcadeInputSubsystem;
class UArcadeMinigameDefinition;

UENUM(BlueprintType)
enum class EClubPage : uint8 { Home, Local, Practice, Settings, Online, Quit };

UENUM(BlueprintType)
enum class EClubControl : uint8
{
    Home, Back, Dismiss, Leave, PickSide, Player, PrevGame, NextGame, Launch, Mode,
    Tab, ToggleHints, PrevWindow, NextWindow, Quieter, Louder, Binding, ResetKeys, CancelKey
};

/** Designer buttons carry their action. Moving the layout never changes navigation order. */
UCLASS()
class BETAARCADETEAMKFC_API UArcadeClubButton : public UButton
{
    GENERATED_BODY()
public:
    UArcadeClubButton(const FObjectInitializer& Init);
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Club") EClubControl Command = EClubControl::Home;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Club", meta=(ClampMin="0")) int32 Item = 0;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Club") FLinearColor RestColor = FLinearColor::Transparent;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Club") FLinearColor FocusColor = FLinearColor(0.02f,0.12f,1.f);
    void PaintSelection(bool bActive, bool bEnlarge = false);
private:
    friend class UArcadeClubMenu;
    UFUNCTION() void Click();
    UFUNCTION() void Hover();
};

/** Nested page controller in WBP_MainMenu. The existing manager retains ownership of match flow. */
UCLASS()
class BETAARCADETEAMKFC_API UArcadeClubMenu : public UArcadeMenuWidget
{
    GENERATED_BODY()
public:
    virtual void SetNavigationButtons(const TArray<UButton*>& Buttons) override;
    virtual int32 GetSelectedButton(int32 Seat) const override;
    virtual void ArcadeDirection_Implementation(int32 Seat, FVector2D Direction) override;
    virtual void ArcadeButton_Implementation(int32 Seat, EArcadeInputAction Action, bool bPressed) override;
    virtual void ArcadeInputCancelled_Implementation(int32 Seat) override;

    UPROPERTY(BlueprintReadOnly, Transient, Category="Club") EClubPage ClubPage = EClubPage::Home;
    UPROPERTY(BlueprintReadOnly, Transient, Category="Club") int32 SettingsTab = 0;
    UPROPERTY(BlueprintReadOnly, Transient, Category="Club") bool bSolo = false;
    UPROPERTY(EditDefaultsOnly, Category="Club", meta=(ClampMin="1.0",ClampMax="1.3")) float HighlightScale = 1.12f;
    /** The practice illustration places the devil on the left. Does not change the board default. */
    UPROPERTY(EditDefaultsOnly, Category="Club") bool bAngelOnLeftInPractice = false;
    UFUNCTION(BlueprintImplementableEvent, Category="Club") void OnClubPageChanged(EClubPage Page);
    void Pointer(EClubControl Command, int32 Item, bool bClick);
protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual void NativeTick(const FGeometry& Geometry, float DeltaSeconds) override;
    virtual FReply NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event) override;
private:
    UPROPERTY(Transient) TObjectPtr<AArcadeBoardRound> Round;
    UPROPERTY(Transient) TObjectPtr<UArcadeInputSubsystem> Router;
    UPROPERTY(Transient) TObjectPtr<UArcadeClubSettings> Prefs;
    UPROPERTY(Transient) TArray<TObjectPtr<UArcadeClubButton>> Controls;
    UPROPERTY(Transient) TArray<TObjectPtr<UArcadeMinigameDefinition>> Games;

    int32 Cursor = 0;
    int32 HomeIndex = 0;
    int32 Side[2] = {-1, -1};
    bool Ready[2] = {};
    int32 GameIndex[2] = {};
    FString PracticeStatus[2];
    int32 SoloSeat = 0;
    int32 Held[2] = {};
    float Repeat[2] = {};
    bool Down[2][2] = {};
    bool bWaitForRelease[2] = {};
    bool bCapturing = false;
    bool bUpdatingSliders = false;
    bool bAwaitPointerMotion = true;
    FVector2D PointerOrigin = FVector2D::ZeroVector;
    FString Notice;

    void WaitForPointerMotion();
    static int32 BindingSlot(int32 Tile);
    void Show(EClubPage Page);
    void Back(int32 Seat);
    void Move(int32 Seat, int32 Direction);
    void Confirm(int32 Seat);
    void Pick(int32 Seat, int32 Choice);
    void ToggleReady(int32 Seat);
    void CycleGame(int32 Panel, int32 Step);
    void LaunchGame(int32 Seat);
    void Adjust(int32 Step);
    void ChangeTab(int32 Tab);
    void Refresh();
    void PaintLocal();
    void PaintPractice();
    void PaintSettings();
    void SetVolume(int32 Row, float Value);
    bool IsBusy() const;
    FString KeyHint(int32 Seat) const;
    void Label(FName Name, const FString& Text);
    void Visible(FName Name, bool bVisible);
    UFUNCTION() void MasterChanged(float Value);
    UFUNCTION() void EffectsChanged(float Value);
    UFUNCTION() void PracticeFinished(int32 Seat, FArcadeMinigameResult Result, FString Error);
    UFUNCTION() void DeviceChanged(int32 Seat, FArcadeInputState State);
};
