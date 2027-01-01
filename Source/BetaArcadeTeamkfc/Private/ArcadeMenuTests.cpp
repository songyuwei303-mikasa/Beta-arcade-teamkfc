#include "ArcadeBoardRound.h"
#include "ArcadeClubMenu.h"
#include "ArcadeClubSettings.h"
#include "ArcadeMinigameCatalog.h"
#include "ArcadeMinigameInstanceHost.h"
#include "Engine/GameInstance.h"
#include "Engine/Level.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Components/Slider.h"
#include "Components/WidgetSwitcher.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "UObject/UnrealType.h"
#include "UnrealClient.h"

#if WITH_DEV_AUTOMATION_TESTS
namespace
{
UObject* ReadMenuReference(AActor* Manager, const TCHAR* Name)
{
    const auto* Property = FindFProperty<FObjectPropertyBase>(Manager->GetClass(), Name);
    return Property ? Property->GetObjectPropertyValue_InContainer(Manager) : nullptr;
}

class FArcadeMenuRuntimeCommand : public IAutomationLatentCommand
{
public:
    explicit FArcadeMenuRuntimeCommand(FAutomationTestBase* InTest)
        : Test(InTest), Started(FPlatformTime::Seconds()) {}

    virtual bool Update() override
    {
        if (FPlatformTime::Seconds() - Started < 2) return false;
        UWorld* World = nullptr;
        for (const auto& Context : GEngine->GetWorldContexts())
            if (Context.WorldType == EWorldType::Game) { World = Context.World(); break; }
        if (!World) { Test->AddError(TEXT("Menu test requires L_Main in a game world")); return true; }

        AActor* Manager = nullptr;
        for (TActorIterator<AActor> It(World); It; ++It)
            if (It->GetClass()->GetName() == TEXT("BP_ArcadeUIManager_C")) { Manager = *It; break; }
        if (!Test->TestNotNull(TEXT("Main map has blueprint UI manager"), Manager)) return true;
        auto* Root = Cast<UUserWidget>(ReadMenuReference(Manager, TEXT("RootUI")));
        auto* Menu = Cast<UArcadeClubMenu>(ReadMenuReference(Manager, TEXT("MainMenuUI")));
        auto* Round = Cast<AArcadeBoardRound>(ReadMenuReference(Manager, TEXT("RoundRef")));
        if (!Test->TestNotNull(TEXT("Blueprint BeginPlay creates root UI"), Root) ||
            !Test->TestNotNull(TEXT("Nested main menu is bound"), Menu) ||
            !Test->TestNotNull(TEXT("UI manager binds actual round"), Round)) return true;
        auto* Pages = Cast<UWidgetSwitcher>(Root->GetWidgetFromName(TEXT("WS_Pages")));
        if (!Test->TestNotNull(TEXT("Root page switcher exists"), Pages)) return true;
        Test->TestTrue(TEXT("Root UI is in viewport"), Root->IsInViewport());

        auto* Input = World->GetGameInstance()->GetSubsystem<UArcadeInputSubsystem>();
        auto* Prefs = World->GetGameInstance()->GetSubsystem<UArcadeClubSettings>();
        auto Direction = [Menu](int32 Seat, FVector2D D)
        {
            IArcadeInputReceiver::Execute_ArcadeDirection(Menu, Seat, D);
            IArcadeInputReceiver::Execute_ArcadeDirection(Menu, Seat, FVector2D::ZeroVector);
        };
        auto Press = [Menu](int32 Seat, EArcadeInputAction Action = EArcadeInputAction::Confirm)
        {
            IArcadeInputReceiver::Execute_ArcadeButton(Menu, Seat, Action, true);
            IArcadeInputReceiver::Execute_ArcadeButton(Menu, Seat, Action, false);
        };
        auto Click = [&](const TCHAR* Name)
        {
            auto* B = Cast<UButton>(Menu->GetWidgetFromName(Name));
            if (Test->TestNotNull(Name, B)) B->OnClicked.Broadcast();
        };
        auto Shot = [&](const TCHAR* Name)
        {
            FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Screenshots") / (FString(TEXT("Club_")) + Name + TEXT(".png")), true, false);
            ++Phase;
            return false;
        };
        if (FPlatformTime::Seconds() - Started > 45) { Test->AddError(TEXT("Menu timed out")); return true; }
        if (FScreenshotRequest::IsScreenshotRequested()) return false;
        if (Phase == 0)
        {
            Test->TestEqual(TEXT("World begins at main menu"), Round->FlowState, EArcadeFlowState::MainMenu);
            Test->TestTrue(TEXT("Main menu page is active"), Pages->GetActiveWidget() == Menu);
            Test->TestTrue(TEXT("Both seats receive the menu"), Input->GetInputReceiver(0) == Menu && Input->GetInputReceiver(1) == Menu);
            Direction(0, FVector2D(0,-1));
            Test->TestEqual(TEXT("P2 sees P1 selection"), Menu->GetSelectedButton(1), 1);
            Press(1);
            Test->TestEqual(TEXT("P2 opens selected modal"), Menu->ClubPage, EClubPage::Online);
            return Shot(TEXT("Online"));
        }
        if (Phase == 1)
        {
            Press(0);
            Click(TEXT("BTN_ExitGame"));
            Test->TestEqual(TEXT("Exit requires explicit confirmation"), Menu->ClubPage, EClubPage::Quit);
            Press(1, EArcadeInputAction::Exit);
            Direction(1, FVector2D(0,1));
            Direction(0, FVector2D(0,1));
            IArcadeInputReceiver::Execute_ArcadeButton(Menu, 0, EArcadeInputAction::Confirm, true);
            Press(1);
            IArcadeInputReceiver::Execute_ArcadeButton(Menu, 0, EArcadeInputAction::Confirm, false);
            Test->TestEqual(TEXT("Both confirmations only open practice once"), Menu->ClubPage, EClubPage::Practice);
            Test->TestFalse(TEXT("No click through to player two"), Round->IsPracticing(1));
            Test->TestTrue(TEXT("Catalog not empty"), !Round->GetPracticeGames().IsEmpty());
            Direction(1, FVector2D(1,0));
            return Shot(TEXT("Dual"));
        }
        if (Phase == 2)
        {
            Direction(1, FVector2D(0,-1));
            Press(0);
            Test->TestTrue(TEXT("Both players share mode selector"), Menu->bSolo);
            return Shot(TEXT("Solo"));
        }
        if (Phase == 3)
        {
            Click(TEXT("Mode"));
            Test->TestFalse(TEXT("Mouse restores dual"), Menu->bSolo);
            Click(TEXT("Back"));
            Click(TEXT("BTN_Settings"));
            Test->TestEqual(TEXT("Settings page"), Menu->ClubPage, EClubPage::Settings);
            return Shot(TEXT("Game"));
        }
        if (Phase == 4)
        {
            Direction(1, FVector2D(1,0));
            Test->TestEqual(TEXT("Next tab"), Menu->SettingsTab, 1);
            Test->TestEqual(TEXT("Tab navigation keeps focus on tabs"), Menu->GetSelectedButton(0), INDEX_NONE);
            return Shot(TEXT("Display"));
        }
        if (Phase == 5)
        {
            Click(TEXT("Tab2"));
            Test->TestEqual(TEXT("Audio tab"), Menu->SettingsTab, 2);
            const int32 Before = Prefs->GetVolume(0);
            Direction(0, FVector2D(0,-1));
            Direction(1, FVector2D(Before ? -1 : 1,0));
            Test->TestTrue(TEXT("Adjust shared volume row"), Prefs->GetVolume(0) != Before);
            auto* Slider = Cast<USlider>(Menu->GetWidgetFromName(TEXT("MasterSlider")));
            if (!Test->TestNotNull(TEXT("Master volume slider"), Slider)) return true;
            Slider->OnValueChanged.Broadcast(0.6f);
            Test->TestEqual(TEXT("Slider drag syncs level"), Prefs->GetVolume(0), 6);
            Prefs->SetVolume(0, Before);
            return Shot(TEXT("Audio"));
        }
        if (Phase == 6)
        {
            Click(TEXT("Tab3"));
            return Shot(TEXT("Input"));
        }
        if (Phase == 7)
        {
            Click(TEXT("Bind0"));
            Test->TestTrue(TEXT("Modal captures next key"), Input->IsRebinding());
            return Shot(TEXT("Capture"));
        }
        if (Phase == 8)
        {
            Click(TEXT("CancelKey"));
            Test->TestFalse(TEXT("Cancelled binding"), Input->IsRebinding());
            ++Phase;
            return false;
        }
        if (Phase == 9)
        {
            Press(1, EArcadeInputAction::Exit);
            Click(TEXT("BTN_LocalGame"));
            Test->TestEqual(TEXT("Lobby first"), Menu->ClubPage, EClubPage::Local);
            return Shot(TEXT("Local"));
        }
        if (Phase == 10)
        {
            Direction(0, FVector2D(-1,0));
            Direction(1, FVector2D(-1,0));
            Press(1);
            Test->TestTrue(TEXT("Cannot start on same side"), Round->FlowState == EArcadeFlowState::MainMenu);
            Direction(1, FVector2D(1,0));
            Press(0);
            Test->TestTrue(TEXT("One ready waits"), Round->FlowState == EArcadeFlowState::MainMenu);
            return Shot(TEXT("Ready"));
        }
        if (Phase == 11)
        {
            Press(1);
            Test->TestEqual(TEXT("Both ready dispatch through UI manager"), Round->FlowState, EArcadeFlowState::Playing);
            Test->TestEqual(TEXT("Right role belongs to P2"), Round->AngelSeat, 1);
            Test->TestTrue(TEXT("Flow delegate switches to game HUD"),
                Pages->GetActiveWidget() == Root->GetWidgetFromName(TEXT("Page_GameHUD")));
            if (!Test->TestTrue(TEXT("System can return to menu"), Round->ReturnToMainMenu())) return true;
            ++Phase;
            return false;
        }
        if (Round->FlowState != EArcadeFlowState::MainMenu) return false;
        Test->TestEqual(TEXT("Lobby cleared after cleanup"), Menu->ClubPage, EClubPage::Home);
        Test->TestTrue(TEXT("Cleanup restores main menu page"), Pages->GetActiveWidget() == Menu);
        FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Screenshots/MenuRuntime.png"), true, false);
        return true;
    }
private:
    FAutomationTestBase* Test;
    double Started;
    int32 Phase = 0;
};
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArcadeMenuRuntimeTest, "Arcade.UI.MenuRuntime", EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FArcadeMenuRuntimeTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FArcadeMenuRuntimeCommand(this));
    return true;
}

// Run in a fresh -game L_Main process. Exercise the real carousel, dynamic level loads,
// presentation and return to the same menu. Each game is finished by the test.
class FClubCatalogCommand final : public IAutomationLatentCommand
{
public:
    explicit FClubCatalogCommand(FAutomationTestBase* InTest) : Test(InTest) {}
    virtual bool Update() override
    {
        UWorld* World = nullptr;
        for (const auto& Context : GEngine->GetWorldContexts())
            if (Context.WorldType == EWorldType::Game) { World = Context.World(); break; }
        if (!World || !World->GetGameInstance()) { Test->AddError(TEXT("Requires L_Main")); return true; }
        TActorIterator<AArcadeBoardRound> It(World);
        if (!It || !It->Seat0Host || !It->Seat1Host) { Test->AddError(TEXT("Missing practice hosts")); return true; }
        auto* Round = *It;
        auto* Router = World->GetGameInstance()->GetSubsystem<UArcadeInputSubsystem>();
        const double Now = FPlatformTime::Seconds();
        if (Now > Deadline) { Test->AddError(TEXT("Timed out in practice carousel")); return true; }
        if (!Menu.IsValid())
        {
            Menu = Cast<UArcadeClubMenu>(Router->GetInputReceiver(0));
            if (!Menu.IsValid()) return false;
            Menu->Pointer(EClubControl::Home, 2, true);
            if (Menu->bSolo) Menu->Pointer(EClubControl::Mode, 0, true);
        }
        const auto Catalog = Round->GetPracticeGames();
        if (Catalog.IsEmpty()) { Test->AddError(TEXT("Practice catalog is empty")); return true; }
        if (Index >= Catalog.Num())
        {
            Menu->Pointer(EClubControl::Back, 0, true);
            Test->TestEqual(TEXT("After all games, return home"), Menu->ClubPage, EClubPage::Home);
            return true;
        }
        auto* Host = Round->Seat0Host.Get();
        if (Step == 0)
        {
            if (Index) Menu->Pointer(EClubControl::NextGame, 0, true);
            Test->AddInfo(FString::Printf(TEXT("Launching %s"), *Catalog[Index]->GetPathName()));
            Menu->Pointer(EClubControl::Launch, 0, true);
            if (!Round->IsPracticing(0)) { Test->AddError(Round->LastError); return true; }
            Step = 1;
            Deadline = Now + 50;
        }
        else if (Step == 1)
        {
            if (!Round->IsPracticing(0))
            {
                Test->AddError(FString::Printf(TEXT("%s failed to run: %s"), *Catalog[Index]->GetName(), *Host->LastError));
                ++Index;
                Step = 0;
                return false;
            }
            if (Host->State != EArcadeInstanceState::Running || !Host->ActiveRun) return false;
            Test->TestTrue(TEXT("Active seat owns a live presentation"), Host->Presentation && Router->GetInputReceiver(0) == Host->ActiveRun);
            Test->TestTrue(TEXT("P2 remains on the carousel"), Router->GetInputReceiver(1) == Menu.Get());
            const auto* Entry = Host->ActiveEntry.Get();
            Test->TestTrue(TEXT("Correct map loaded"), Entry && Entry->GetLevel()->GetOutermost()->GetName().Contains(Catalog[Index]->Map.GetAssetName()));
            if (Index == 0) FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Screenshots/Club_Playing.png"), true, false);
            Step = 2;
        }
        else if (Step == 2)
        {
            if (IsValid(Host->ActiveRun)) Host->ActiveRun->Finish(7);
            Step = 3;
        }
        else if (!Round->IsPracticing(0))
        {
            Test->TestTrue(TEXT("Practice returned to picker"), Router->GetInputReceiver(0) == Menu.Get() &&
                Menu->ClubPage == EClubPage::Practice && Round->FlowState == EArcadeFlowState::MainMenu);
            ++Index;
            Step = 0;
        }
        return false;
    }
private:
    FAutomationTestBase* Test;
    TWeakObjectPtr<UArcadeClubMenu> Menu;
    int32 Step = 0;
    int32 Index = 0;
    double Deadline = FPlatformTime::Seconds() + 30;
};
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FClubCatalogTest, "Arcade.UI.PracticeCatalogRuntime", EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FClubCatalogTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FClubCatalogCommand(this));
    return true;
}
#endif
