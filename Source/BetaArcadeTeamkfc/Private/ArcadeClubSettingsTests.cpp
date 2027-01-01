#include "ArcadeClubSettings.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "GameFramework/GameUserSettings.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArcadeClubSettingsTest, "Arcade.UI.ClubSettings",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FArcadeClubSettingsTest::RunTest(const FString&)
{
    auto* Club = NewObject<UArcadeClubSettings>(NewObject<UGameInstance>());
    Club->SetVolume(0, -1);
    Club->SetVolume(1, 20);
    TestEqual(TEXT("Master accepts mute"), Club->GetVolume(0), 0);
    TestEqual(TEXT("Effects cannot amplify past 10"), Club->GetVolume(1), 10);
    Club->SetVolume(1, 4);
    Club->SetVolume(-1, 8);
    TestEqual(TEXT("Master stays muted"), Club->GetVolume(0), 0);
    TestEqual(TEXT("Effects remains independent"), Club->GetVolume(1), 4);
    Club->SetShowHints(false);
    TestFalse(TEXT("Hints toggle"), Club->GetShowHints());

    const auto* System = GEngine->GetGameUserSettings();
    if (!TestNotNull(TEXT("Engine settings exist"), System)) return false;
    const auto OriginalMode = System->GetFullscreenMode();
    for (int32 Mode = 0; Mode < 3; ++Mode)
    {
        TestFalse(TEXT("Warn when previewing"), Club->SetWindowMode(Mode).IsEmpty());
        TestEqual(TEXT("Preview changes"), Club->GetWindowMode(), Mode);
    }
    TestFalse(TEXT("Invalid mode rejected"), Club->SetWindowMode(99).IsEmpty());
    TestEqual(TEXT("Preview unchanged"), Club->GetWindowMode(), 2);
    TestTrue(TEXT("Editor window unaffected"), OriginalMode == System->GetFullscreenMode());
    return true;
}
#endif
