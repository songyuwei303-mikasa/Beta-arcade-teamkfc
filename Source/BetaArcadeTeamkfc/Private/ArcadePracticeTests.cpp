#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "ArcadeBoardCell.h"
#include "ArcadeBoardCharacter.h"
#include "ArcadeBoardGameMode.h"
#include "ArcadeBoardRound.h"
#include "ArcadeInputSubsystem.h"
#include "ArcadeMinigameInstanceHost.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArcadePracticeCatalogTest, "Arcade.Practice.CatalogAndLayout",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FArcadePracticeCatalogTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    auto* Round = World->SpawnActor<AArcadeBoardRound>();
    auto* Game = NewObject<UArcadeMinigameDefinition>();
    auto* Duplicate = NewObject<UArcadeMinigameDefinition>();
    auto* Bonus = NewObject<UArcadeMinigameDefinition>();
    auto* Missing = NewObject<UArcadeMinigameDefinition>();
    Game->Map = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Example.Example")));
    Duplicate->Map = Game->Map;
    Bonus->Map = TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/Bonus.Bonus")));
    auto* Pool = NewObject<UArcadeMinigamePool>();
    Pool->Games = {nullptr, Game, Duplicate, Missing};
    Round->AdditionalPracticeGames = {Bonus, Duplicate, nullptr};
    for (int32 Index = 0; Index < 9; ++Index)
    {
        auto* Cell = World->SpawnActor<AArcadeBoardCell>();
        Cell->Pool = Pool;
        Cell->Row = Index / 3;
        Cell->Column = Index % 3;
    }
    World->InitializeActorsForPlay(FURL());
    World->GetWorldSettings()->NotifyBeginPlay();
    const auto Games = Round->GetPracticeGames();
    TestTrue(TEXT("First map definition wins. Bonuses follow pool games"), Games.Num() == 2 && Games[0] == Game && Games[1] == Bonus);
    TestFalse(TEXT("Unknown seat"), Round->StartPractice(-1, Game));
    TestFalse(TEXT("Only listed games"), Round->StartPractice(0, Duplicate));
    TestFalse(TEXT("Missing input subsystem rejects startup"), Round->StartPractice(0, Bonus));
    TestFalse(TEXT("Failed request releases practice seat"), Round->IsPracticing(0));
    TestTrue(TEXT("Failed request leaves match available"), Round->StartNewRound(4));
    for (const AArcadeBoardCell* Cell : Round->Cells)
        TestTrue(TEXT("Bonus does not leak into board"), Cell->AssignedGame == Game);
    TestFalse(TEXT("Cannot open practice during match"), Round->StartPractice(0, Game));
    TestTrue(TEXT("Cleanup accepted"), Round->ReturnToMainMenu());
    Round->Tick(0);

    auto* Character = World->SpawnActor<AArcadeBoardCharacter>();
    if (TestNotNull(TEXT("Character spawned"), Character))
    {
        Character->InitializeSeat(0, 0.f);
        TestTrue(TEXT("P1 defaults to angel"), Character->bIsAngel && Round->AngelSeat == 0);
        Character->SetAngelAppearance(false);
        TestTrue(TEXT("Changing appearance preserves logical seat"), !Character->bIsAngel && Character->GetSeat() == 0);
    }
    World->EndPlay(EEndPlayReason::Quit);
    GEngine->DestroyWorldContext(World);
    World->DestroyWorld(false);

    FArcadePresentationSettings View;
    for (FVector2D Screen : {FVector2D(1920,1080), FVector2D(800,900), FVector2D(3840,720)})
    {
        FVector2D Left, Right, Size0, Size1;
        View.GetPracticeFrame(Screen, 0, Left, Size0);
        View.GetPracticeFrame(Screen, 1, Right, Size1);
        TestTrue(TEXT("Both windows have matching dimensions and preserve design aspect"),
            Size0.Equals(Size1) && FMath::IsNearlyEqual(Size0.X / Size0.Y, 16.0 / 9.0));
        TestTrue(TEXT("Split windows never overlap or exceed their layout"),
            Left.X + Size0.X < Right.X && Left.X > 0.0 && Right.X + Size1.X < Screen.X &&
            Size0.Y <= Screen.Y * 0.75 + 0.01 && Size0.X <= Screen.X * 0.46 + 0.01);
        TestTrue(TEXT("Frames center on each half after resize"),
            (Left + Size0 * 0.5).Equals(FVector2D(Screen.X * 0.25, Screen.Y * 0.5)) &&
            (Right + Size1 * 0.5).Equals(FVector2D(Screen.X * 0.75, Screen.Y * 0.5)));
    }
    return true;
}

/** Run in a fresh -game L_Main. Verify the real streaming, presentation and input route. */
class FArcadePracticeCommand final : public IAutomationLatentCommand
{
public:
    explicit FArcadePracticeCommand(FAutomationTestBase* InTest) : Test(InTest) {}

    virtual bool Update() override
    {
        UWorld* World = nullptr;
        for (const auto& Context : GEngine->GetWorldContexts())
            if (Context.WorldType == EWorldType::Game) { World = Context.World(); break; }
        if (!World || !World->GetGameInstance()) { Test->AddError(TEXT("Requires -game L_Main")); return true; }
        AArcadeBoardRound* Round = nullptr;
        for (TActorIterator<AArcadeBoardRound> It(World); It; ++It) { Round = *It; break; }
        auto* Board = Cast<AArcadeBoardGameMode>(World->GetAuthGameMode());
        auto* Input = World->GetGameInstance()->GetSubsystem<UArcadeInputSubsystem>();
        if (!Round || !Board || !Board->AreBoardCharactersReady() || !Input ||
            !IsValid(Round->Seat0Host) || !IsValid(Round->Seat1Host) || Round->FlowState != EArcadeFlowState::MainMenu)
        { Test->AddError(TEXT("Requires an initialized board at MainMenu")); return true; }

        auto* Left = Round->Seat0Host.Get();
        auto* Right = Round->Seat1Host.Get();
        auto Fail = [&](const TCHAR* Why)
        {
            Test->AddError(FString::Printf(TEXT("%s (phase %d). %s %s %s"), Why, Phase, *Round->LastError, *Left->LastError, *Right->LastError));
            if (Round->IsPracticing(0)) Left->StopForMatchEnd();
            if (Round->IsPracticing(1)) Right->StopForMatchEnd();
            return true;
        };
        if (FPlatformTime::Seconds() > Deadline) return Fail(TEXT("Practice timed out"));
        auto Game = [&](const TCHAR* Name)
        {
            auto Games = Round->GetPracticeGames();
            for (auto* Item : Games) if (Item->GetName() == Name) return Item;
            return Games.IsEmpty() ? static_cast<UArcadeMinigameDefinition*>(nullptr) : Games[0];
        };
        auto Running = [](AArcadeMinigameInstanceHost* Host)
        {
            return Host->State == EArcadeInstanceState::Running && IsValid(Host->ActiveRun) &&
                Host->ActiveRun->State == EArcadeMinigameState::Running && IsValid(Host->Presentation) &&
                IsValid(Host->Presentation->Frame) && Host->Presentation->Frame->IsInViewport();
        };
        if (Phase == 0)
        {
            for (int32 Seat = 0; Seat < 2; ++Seat)
            {
                Menu[Seat] = Input->GetInputReceiver(Seat);
                if (!Menu[Seat].IsValid())
                {
                    if (FPlatformTime::Seconds() < Started + 5.0) return false;
                    return Fail(TEXT("Missing menu receiver"));
                }
            }
            Test->AddInfo(FString::Printf(TEXT("Practice game count: %d"), Round->GetPracticeGames().Num()));
            if (!Round->SetAngelSeat(1) || !Round->StartPractice(0, Game(TEXT("DA_BubbleGame"))))
                return Fail(TEXT("Cannot launch left practice"));
            Test->TestFalse(TEXT("Match forbidden during practice"), Round->CanStartNewRound());
            Test->TestFalse(TEXT("Concurrent fullscreen forbidden"), Round->StartPractice(1, Game(TEXT("DA_BeltAndChest")), true));
            if (!Round->StartPractice(1, Game(TEXT("DA_BeltAndChest")))) return Fail(TEXT("Cannot launch right practice"));
            ++Phase;
        }
        else if (Phase == 1)
        {
            if (!Round->IsPracticing(0) || !Round->IsPracticing(1)) return Fail(TEXT("Practice ended before presentation"));
            if (!Running(Left) || !Running(Right)) return false;
            Test->TestTrue(TEXT("Frames independent"), Left->Presentation->RenderTarget != Right->Presentation->RenderTarget);
            Test->TestTrue(TEXT("Practice does not pan board"), Left->Presentation->GetVisibleBoardWindowSeat() == INDEX_NONE);
            Test->TestTrue(TEXT("One player finishes"), Left->ActiveRun->Finish(7));
            if (!Running(Right) || Input->GetInputReceiver(1) != Right->ActiveRun)
                return Fail(TEXT("Right player did not continue independently"));
            Test->TestTrue(TEXT("Left menu receiver restored"), Input->GetInputReceiver(0) == Menu[0].Get());
            Test->TestTrue(TEXT("System cancellation accepted"), Right->ActiveRun->Cancel());
            ++Phase;
        }
        else if (Phase == 2)
        {
            if (Round->IsPracticing(0) || Round->IsPracticing(1)) return false;
            Test->TestTrue(TEXT("Cancelled player gets menu back"), Input->GetInputReceiver(1) == Menu[1].Get());
            if (!Round->SetAngelSeat(0) || !Round->StartPractice(0, Game(TEXT("DA_Sheep")), true))
                return Fail(TEXT("Cannot launch fullscreen practice"));
            Test->TestTrue(TEXT("Solo player wears angel appearance"), Board->GetSeatCharacter(0)->bIsAngel && !Board->GetSeatCharacter(1)->bIsAngel);
            Test->TestFalse(TEXT("Cannot join a fullscreen session"), Round->StartPractice(1, Game(TEXT("DA_Sheep"))));
            ++Phase;
        }
        else if (Phase == 3)
        {
            if (!Round->IsPracticing(0)) return Fail(TEXT("Fullscreen game ended before presentation"));
            if (!Running(Left)) return false;
            Test->TestTrue(TEXT("Fullscreen layout active"), Left->GetActiveLayout() == EArcadeInstanceLayout::PracticeFullscreen);
            Test->TestTrue(TEXT("Solo completion"), Left->ActiveRun->Finish(12));
            ++Phase;
        }
        else if (!Round->IsPracticing(0))
        {
            Test->TestTrue(TEXT("Players returned to menu"), Input->GetInputReceiver(0) == Menu[0].Get() && Input->GetInputReceiver(1) == Menu[1].Get());
            Test->TestTrue(TEXT("Host ready for board layout"), Left->GetActiveLayout() == EArcadeInstanceLayout::Board);
            Test->TestTrue(TEXT("Match available after release"), Round->CanStartNewRound());
            Test->TestTrue(TEXT("No winner or reservations"), Round->WinnerSeat == INDEX_NONE && !Round->GetChallengedCell(0) && !Round->GetChallengedCell(1));
            for (const AArcadeBoardCell* Cell : Round->Cells)
                Test->TestTrue(TEXT("Practice did not allocate or claim cells"), IsValid(Cell) && !Cell->AssignedGame && !Cell->bHasRecord);
            Round->SetAngelSeat(AArcadeBoardRound::DefaultAngelSeat);
            return true;
        }
        return false;
    }

private:
    FAutomationTestBase* Test;
    double Started = FPlatformTime::Seconds();
    double Deadline = Started + 70.0;
    int32 Phase = 0;
    TWeakObjectPtr<UObject> Menu[2];
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArcadePracticeRuntimeTest, "Arcade.Practice.Runtime",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FArcadePracticeRuntimeTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FArcadePracticeCommand(this));
    return true;
}
#endif
