#include "ArcadeClubSettings.h"

#include "AudioDevice.h"
#include "AudioDeviceManager.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/PlatformProperties.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"
#include "UObject/ConstructorHelpers.h"

namespace ArcadePreferences
{
    constexpr TCHAR Section[] = TEXT("Arcade.Club");
    constexpr EWindowMode::Type Modes[] = { EWindowMode::Windowed, EWindowMode::WindowedFullscreen, EWindowMode::Fullscreen };

    bool IsInteractive()
    {
        // IsUnattended also covers UE automation tests.
        return !FApp::IsUnattended() && !IsRunningCommandlet() && !IsRunningDedicatedServer();
    }
}

UArcadeClubSettings::UArcadeClubSettings()
{
    static ConstructorHelpers::FObjectFinder<USoundClass> SFX(TEXT("/Engine/EngineSounds/SFX.SFX"));
    EffectsClass = SFX.Object;
}

void UArcadeClubSettings::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    if (!ArcadePreferences::IsInteractive()) return;
    if (GConfig && !GGameUserSettingsIni.IsEmpty())
    {
        GConfig->GetInt(ArcadePreferences::Section, TEXT("Master"), Volumes[0], GGameUserSettingsIni);
        GConfig->GetInt(ArcadePreferences::Section, TEXT("Effects"), Volumes[1], GGameUserSettingsIni);
        GConfig->GetBool(ArcadePreferences::Section, TEXT("ShowHints"), bShowHints, GGameUserSettingsIni);
        for (int32& Level : Volumes) Level = FMath::Clamp(Level, 0, 10);
    }
    // The game instance starts before the map's audio device is available.
    FWorldDelegates::OnWorldInitializedActors.AddUObject(this, &ThisClass::OnActorsInitialized);
    FWorldDelegates::OnWorldCleanup.AddUObject(this, &ThisClass::OnWorldCleanup);
}

void UArcadeClubSettings::Deinitialize()
{
    FWorldDelegates::OnWorldInitializedActors.RemoveAll(this);
    FWorldDelegates::OnWorldCleanup.RemoveAll(this);
    ReleaseAudio();
    SavePreferences();
    Super::Deinitialize();
}

int32 UArcadeClubSettings::GetVolume(int32 Row) const
{
    return Row == 0 || Row == 1 ? Volumes[Row] : 0;
}

void UArcadeClubSettings::SetVolume(int32 Row, int32 Level)
{
    if (Row != 0 && Row != 1) return;
    Level = FMath::Clamp(Level, 0, 10);
    if (Volumes[Row] == Level) return;
    Volumes[Row] = Level;
    bDirty = true;
    ApplyAudio();
}

void UArcadeClubSettings::OnActorsInitialized(const FActorsInitializedParams& Params)
{
    UWorld* World = Params.World;
    if (!World || World->GetGameInstance() != GetGameInstance() || !World->IsGameWorld() ||
        World == AudioWorld.Get() || !ArcadePreferences::IsInteractive()) return;
    ReleaseAudio();

    FAudioDeviceHandle Device = World->GetAudioDevice();
    auto* Manager = FAudioDeviceManager::Get();
    if (!Device || !Manager) return;
    // A shared PIE device would also change editor previews or another game instance.
    if (GIsEditor && Device->IsMainAudioDevice()) return;
    for (const UWorld* Other : Manager->GetWorldsUsingAudioDevice(Device.GetDeviceID()))
        if (Other && Other != World && Other->GetGameInstance() != GetGameInstance()) return;

    AudioWorld = World;
    AudioDeviceId = Device.GetDeviceID();
    if (EffectsClass)
    {
        EffectsMix = NewObject<USoundMix>(this, NAME_None, RF_Transient);
        EffectsMix->Duration = -1.f;
        EffectsMix->FadeInTime = EffectsMix->FadeOutTime = 0.f;
        Device->PushSoundMixModifier(EffectsMix);
    }
    ApplyAudio();
}

void UArcadeClubSettings::ApplyAudio()
{
    if (!AudioWorld.IsValid() || !ArcadePreferences::IsInteractive()) return;
    if (FAudioDeviceHandle Device = AudioWorld->GetAudioDevice())
    {
        if (Device.GetDeviceID() != AudioDeviceId) return;
        // Device-level volume includes classes outside the Master class hierarchy.
        Device->SetTransientPrimaryVolume(Volumes[0] / 10.f);
        if (EffectsMix)
            Device->SetSoundMixClassOverride(EffectsMix, EffectsClass, Volumes[1] / 10.f, 1.f, 0.04f, true);
    }
}

void UArcadeClubSettings::OnWorldCleanup(UWorld* World, bool, bool)
{
    if (World == AudioWorld.Get()) ReleaseAudio();
}

void UArcadeClubSettings::ReleaseAudio()
{
    // GetAudioDevice on a world in teardown can fall back to the editor's main device.
    if (auto* Manager = FAudioDeviceManager::Get(); Manager && AudioDeviceId != MAX_uint32)
    {
        if (FAudioDeviceHandle Device = Manager->GetAudioDevice(AudioDeviceId))
        {
            if (EffectsMix)
            {
                Device->ClearSoundMixClassOverride(EffectsMix, EffectsClass, 0.f);
                Device->PopSoundMixModifier(EffectsMix);
            }
            Device->SetTransientPrimaryVolume(1.f);
        }
    }
    AudioWorld.Reset();
    AudioDeviceId = MAX_uint32;
    EffectsMix = nullptr;
}

int32 UArcadeClubSettings::GetWindowMode() const
{
    if (PreviewMode != INDEX_NONE) return PreviewMode;
    const auto* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr;
    if (Settings)
        for (int32 Index = 0; Index < 3; ++Index)
            if (ArcadePreferences::Modes[Index] == Settings->GetFullscreenMode()) return Index;
    return 0;
}

FString UArcadeClubSettings::SetWindowMode(int32 Mode)
{
    if (Mode < 0 || Mode > 2) return TEXT("Unknown window mode.");
    const UWorld* World = GetGameInstance()->GetWorld();
    if (!ArcadePreferences::IsInteractive() || GIsEditor || !World || World->WorldType != EWorldType::Game)
    {
        PreviewMode = Mode;
        return TEXT("Preview only. Run Standalone to change the window.");
    }
    auto* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr;
    if (!Settings || FPlatformProperties::HasFixedResolution() || !FPlatformProperties::SupportsWindowedMode())
        return TEXT("Window mode is unavailable on this device.");
    PreviewMode = INDEX_NONE;
    Settings->SetFullscreenMode(ArcadePreferences::Modes[Mode]);
    Settings->ApplyResolutionSettings(false);
    Settings->ConfirmVideoMode();
    Settings->SaveSettings();
    return FString();
}

void UArcadeClubSettings::SetShowHints(bool bShow)
{
    if (bShowHints == bShow) return;
    bShowHints = bShow;
    bDirty = true;
}

void UArcadeClubSettings::SavePreferences()
{
    if (!bDirty || !ArcadePreferences::IsInteractive() || !GConfig || GGameUserSettingsIni.IsEmpty()) return;
    GConfig->SetInt(ArcadePreferences::Section, TEXT("Master"), Volumes[0], GGameUserSettingsIni);
    GConfig->SetInt(ArcadePreferences::Section, TEXT("Effects"), Volumes[1], GGameUserSettingsIni);
    GConfig->SetBool(ArcadePreferences::Section, TEXT("ShowHints"), bShowHints, GGameUserSettingsIni);
    GConfig->Flush(false, GGameUserSettingsIni);
    bDirty = false;
}
