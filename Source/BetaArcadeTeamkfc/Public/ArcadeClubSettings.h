#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "ArcadeClubSettings.generated.h"

class USoundClass;
class USoundMix;
struct FActorsInitializedParams;

/** Preferences shared by the two local seats. The menu owns navigation and presentation. */
UCLASS()
class BETAARCADETEAMKFC_API UArcadeClubSettings : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    UArcadeClubSettings();
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    /** Row 0 controls all game audio. Row 1 controls the SFX sound class and its children. */
    UFUNCTION(BlueprintPure, Category="Arcade|Settings") int32 GetVolume(int32 Row) const;
    UFUNCTION(BlueprintCallable, Category="Arcade|Settings") void SetVolume(int32 Row, int32 Level);

    /** 0 = windowed, 1 = borderless, 2 = fullscreen. */
    UFUNCTION(BlueprintPure, Category="Arcade|Settings") int32 GetWindowMode() const;
    /** Returns an empty string on success. Previewing in PIE never resizes the editor. */
    UFUNCTION(BlueprintCallable, Category="Arcade|Settings") FString SetWindowMode(int32 Mode);
    UFUNCTION(BlueprintPure, Category="Arcade|Settings") bool GetShowHints() const { return bShowHints; }
    UFUNCTION(BlueprintCallable, Category="Arcade|Settings") void SetShowHints(bool bShow);
    UFUNCTION(BlueprintCallable, Category="Arcade|Settings") void SavePreferences();

private:
    void OnActorsInitialized(const FActorsInitializedParams& Params);
    void OnWorldCleanup(UWorld* World, bool bSessionEnded, bool bCleanupResources);
    void ApplyAudio();
    void ReleaseAudio();

    UPROPERTY() TObjectPtr<USoundClass> EffectsClass;
    UPROPERTY(Transient) TObjectPtr<USoundMix> EffectsMix;
    TWeakObjectPtr<UWorld> AudioWorld;
    uint32 AudioDeviceId = MAX_uint32;
    int32 Volumes[2] = {10, 10};
    int32 PreviewMode = INDEX_NONE;
    bool bShowHints = true;
    bool bDirty = false;
};
