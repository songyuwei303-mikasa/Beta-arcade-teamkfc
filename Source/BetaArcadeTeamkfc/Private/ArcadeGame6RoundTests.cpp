#if WITH_DEV_AUTOMATION_TESTS
#include "ArcadeGame6Round.h"
#include "ArcadeGame6Entry.h"
#include "ArcadeMinigameTestGameMode.h"
#include "ArcadeGame6Widget.h"
#include "ArcadeBoardCharacter.h"
#include "ArcadeBoardGameMode.h"
#include "ArcadeBoardRound.h"
#include "ArcadeInputSubsystem.h"
#include "ArcadeMinigameInstanceHost.h"
#include "Camera/CameraComponent.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "UObject/StrongObjectPtr.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace Game6Tests
{
    static int32 FindSlot(const FGame6Round& Game, EGame6Item Item)
    {
        for (int32 Slot = 0; Slot < FGame6Round::RingCount; ++Slot)
            if (Game.Rings[Game.RingAt(Slot)].Item == Item) return Slot;
        return INDEX_NONE;
    }

    static bool SameBoard(const FGame6Round& A, const FGame6Round& B)
    {
        if (A.Offset != B.Offset || A.BombsSpawned != B.BombsSpawned || A.Score != B.Score ||
            A.Now != B.Now || A.NextRotation != B.NextRotation || A.bRunning != B.bRunning) return false;
        for (int32 I = 0; I < FGame6Round::RingCount; ++I)
        {
            const FGame6Ring& X = A.Rings[I];
            const FGame6Ring& Y = B.Rings[I];
            if (X.Item != Y.Item || X.Spawned != Y.Spawned || X.Expires != Y.Expires) return false;
        }
        return true;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGame6ScoringTest, "Arcade.Game6.Rules.Scoring", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FGame6ScoringTest::RunTest(const FString&)
{
    FGame6Settings Settings;
    Settings.TargetInterval = 10.f;
    FGame6Round Game;
    Game.Start(Settings, 21);
    const int32 Slot = Game6Tests::FindSlot(Game, EGame6Item::Target);
    if (!TestTrue(TEXT("Starts with a target"), Slot != INDEX_NONE)) return false;
    const uint8 Key = 1 << Slot;
    Game.Advance(1.0);
    Game.SetInput(Key);
    TestEqual(TEXT("Exactly one second still counts as quick"), Game.Score, 3);
    TestTrue(TEXT("Hit consumes target"), Game.Rings[Slot].Item == EGame6Item::Empty);
    Game.SetInput(Key);
    TestEqual(TEXT("Holding does not fire again"), Game.Score, 3);
    Game.SetInput(0);
    Game.SetInput(Key);
    TestEqual(TEXT("New press on empty ring costs one"), Game.Score, 2);

    Game.Start(Settings, 21);
    Game.Advance(1.01);
    Game.SetInput(Key);
    TestEqual(TEXT("Restart clears score and held keys, later hit scores one"), Game.Score, 1);
    Game.Start(Settings, 21);
    Game.Advance(2.0);
    Game.SetInput(Key);
    TestEqual(TEXT("Target expires before same-time input, score may go negative"), Game.Score, -1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGame6DirectionTest, "Arcade.Game6.Rules.DirectionAndRotation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FGame6DirectionTest::RunTest(const FString&)
{
    FGame6Settings Settings;
    Settings.TargetInterval = 10.f;
    Settings.TargetLifetime = 5.f;
    Settings.Duration = 30.f;
    Settings.BombInterval = 6.f;
    FGame6Round Game;
    Game.Start(Settings, 7);
    const int32 Original = Game6Tests::FindSlot(Game, EGame6Item::Target);
    if (!TestTrue(TEXT("Initial target present"), Original != INDEX_NONE)) return false;
    Game.Advance(2.99);
    TestEqual(TEXT("No early rotation"), Game.Offset, 0);
    Game.Advance(3.0);
    const int32 Moved = Game6Tests::FindSlot(Game, EGame6Item::Target);
    if (!TestEqual(TEXT("Clockwise by default"), Moved, (Original + 1) % 4)) return false;
    TestEqual(TEXT("The same physical ring moved"), Game.RingAt(Moved), Original);
    const FVector2D Directions[] = {{0, 1}, {1, 0}, {0, -1}, {-1, 0}};
    Game.SetInput(FGame6Round::DirectionMask(Directions[Moved]));
    TestEqual(TEXT("The new slot hits without refreshing target age"), Game.Score, 1);
    Game.SetInput(0);
    Game.SetInput(FGame6Round::DirectionMask(FVector2D(0.707, 0.707)));
    TestEqual(TEXT("Diagonal presses two empty slots"), Game.Score, -1);
    Game.SetInput(FGame6Round::DirectionMask(FVector2D(0, 1)));
    Game.SetInput(FGame6Round::DirectionMask(FVector2D::ZeroVector, false, true));
    Game.SetInput(FGame6Round::DirectionMask(FVector2D(0, 1)));
    TestEqual(TEXT("Adding then releasing down while up is held fires down once"), Game.Score, -2);
    Game.SetInput(0);
    Game.SetInput(FGame6Round::DirectionMask(FVector2D::ZeroVector, true, false));
    TestEqual(TEXT("Left and right together are separate presses"), Game.Score, -4);

    Settings.TurnMode = EGame6TurnMode::Counterclockwise;
    Game.Start(Settings, 7);
    Game.Advance(3.0);
    TestEqual(TEXT("Counterclockwise moves up to left"), Game.RingAt(3), 0);
    Settings.TurnMode = EGame6TurnMode::Random;
    bool bClockwise = false, bCounterclockwise = false;
    for (int32 Seed = 0; Seed < 32; ++Seed)
    {
        Game.Start(Settings, Seed);
        Game.Advance(3.0);
        TestTrue(TEXT("Random mode moves one slot"), Game.Offset == 1 || Game.Offset == 3);
        bClockwise |= Game.Offset == 1;
        bCounterclockwise |= Game.Offset == 3;
    }
    TestTrue(TEXT("Random mode can choose either direction"), bClockwise && bCounterclockwise);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGame6BombTest, "Arcade.Game6.Rules.BombAndStun", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FGame6BombTest::RunTest(const FString&)
{
    FGame6Settings Settings;
    Settings.TargetInterval = 20.f;
    Settings.RotationInterval = 20.f;
    FGame6Round Game;
    Game.Start(Settings, 44);
    for (int32 Step = 1; Step < 160 && !Game.BombsSpawned; ++Step) Game.Advance(Step / 20.0);
    const int32 Slot = Game6Tests::FindSlot(Game, EGame6Item::Bomb);
    if (!TestTrue(TEXT("First bomb appears"), Slot != INDEX_NONE)) return false;
    FGame6Round Untouched = Game;
    const double Expiry = Game.Rings[Slot].Spawned + 3.0;
    Untouched.Advance(Expiry - 0.001);
    TestTrue(TEXT("Bomb persists until three seconds"), Untouched.Rings[Slot].Item == EGame6Item::Bomb);
    Untouched.Advance(Expiry);
    TestTrue(TEXT("Bomb disappears on its own"), Untouched.Rings[Slot].Item == EGame6Item::Empty);

    const double HitTime = Game.Now;
    Game.SetInput(1 << Slot);
    TestTrue(TEXT("Bomb consumed and stun starts"), Game.Rings[Slot].Item == EGame6Item::Empty && Game.IsStunned());
    const uint8 Other = 1 << ((Slot + 1) % 4);
    Game.Advance(HitTime + 1.499);
    Game.SetInput(Other);
    TestTrue(TEXT("Stunned input ignored"), Game.IsStunned() && Game.Score == 0);
    Game.Advance(HitTime + 1.5);
    Game.SetInput(Other);
    TestTrue(TEXT("Stun ends without buffered shot"), !Game.IsStunned() && Game.Score == 0);
    Game.SetInput(0);
    Game.SetInput(Other);
    TestEqual(TEXT("Fresh shot immediately allowed"), Game.Score, -1);
    TestEqual(TEXT("Other round stays independent"), Untouched.Score, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGame6ScheduleTest, "Arcade.Game6.Rules.ScheduleAndStop", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FGame6ScheduleTest::RunTest(const FString&)
{
    for (int32 Seed = 0; Seed < 32; ++Seed)
    {
        FGame6Settings Settings;
        if (Seed % 2)
        {
            Settings.Duration = 8.f;
            Settings.TargetInterval = 0.1f;
            Settings.TargetLifetime = 3.f;
            Settings.BombLifetime = 8.f;
        }
        FGame6Round Fine, Coarse;
        Fine.Start(Settings, Seed);
        Coarse.Start(Settings, Seed);
        for (int32 Step = 1; Step < Settings.Duration * 60; ++Step) Fine.Advance(Step / 60.0);
        Coarse.Advance(Fine.Now);
        TestTrue(TEXT("Frame hitches produce the same seeded state"), Game6Tests::SameBoard(Fine, Coarse));
        TestEqual(TEXT("Always four bombs before timeout"), Fine.BombsSpawned, 4);
        if (Seed % 2)
            for (const FGame6Ring& Ring : Fine.Rings)
                TestTrue(TEXT("Four long-lived bombs occupy distinct rings"), Ring.Item == EGame6Item::Bomb);

        Fine.Advance(Settings.Duration);
        TestTrue(TEXT("Round stops at zero"), !Fine.bRunning && Fine.Remaining() == 0.0);
        const FGame6Round Final = Fine;
        Fine.SetInput(15);
        Fine.Advance(60);
        TestTrue(TEXT("No late events or scoring"), Game6Tests::SameBoard(Final, Fine));
        Coarse.Start(Settings, Seed);
        Coarse.Stop();
        const FGame6Round Stopped = Coarse;
        Coarse.Advance(60);
        Coarse.SetInput(15);
        TestTrue(TEXT("Host cancellation also freezes state"), Game6Tests::SameBoard(Stopped, Coarse));
    }
    return true;
}

// Launch L_Game6Cpp -game. Automation may start several seconds after the host.
namespace Game6Tests
{
    static bool HudFitsImage(const AArcadeMinigamePresentation* View)
    {
        auto* Image = View && View->Frame ? View->Frame->GetWidgetFromName(TEXT("ViewImage")) : nullptr;
        if (!Image || !View->GameUI) return false;
        const auto& Hud = View->GameUI->GetCachedGeometry();
        const auto& Picture = Image->GetCachedGeometry();
        return Hud.GetAbsoluteSize().GetMin() > 0 && Picture.GetAbsoluteSize().GetMin() > 0 &&
            Hud.GetAbsoluteSize().Equals(Picture.GetAbsoluteSize(), .5f) &&
            Hud.GetAbsolutePosition().Equals(Picture.GetAbsolutePosition(), .5f);
    }

    // A session retains the direction. Wait for the entry to sample it on two separate ticks.
    struct FShotCheck
    {
        double LastTick = -1;
        int32 Score = 0;
        bool bDone = false;

        void Update(FAutomationTestBase* Test, UArcadeMinigameSession* Run, const FGame6Round& Game)
        {
            if (bDone || Game.Now <= LastTick) return;
            if (LastTick < 0)
            {
                const int32 Slot = FindSlot(Game, EGame6Item::Target);
                if (Slot == INDEX_NONE || Game.NextRotation - Game.Now < .4 ||
                    Game.Rings[Game.RingAt(Slot)].Expires - Game.Now < .4) return;
                const FVector2D Keys[] = {{0, 1}, {1, 0}, {0, -1}, {-1, 0}};
                Test->TestEqual(TEXT("No score before the first shot"), Game.Score, 0);
                IArcadeInputReceiver::Execute_ArcadeDirection(Run, Run->Seat, Keys[Slot]);
                LastTick = Game.Now;
                return;
            }
            if (!Score)
            {
                if (!Game.Score) return;
                Score = Game.Score;
                LastTick = Game.Now;
                Test->TestTrue(TEXT("One target scored"), Score == Game.Settings.QuickPoints || Score == Game.Settings.NormalPoints);
                return;
            }
            Test->TestTrue(TEXT("Held direction did not fire twice"), !Run->Direction.IsNearlyZero() && Game.Score == Score);
            IArcadeInputReceiver::Execute_ArcadeInputCancelled(Run, Run->Seat);
            Test->TestTrue(TEXT("Input cancelled without stopping play"), Game.bRunning && Run->Direction.IsNearlyZero());
            bDone = true;
        }
    };

    class FTestModeCommand final : public IAutomationLatentCommand
    {
    public:
        FTestModeCommand(FAutomationTestBase* InTest, AArcadeMinigameTestGameMode* InMode, AArcadeGame6Entry* InEntry)
            : Test(InTest), Mode(InMode), Entry(InEntry), Deadline(FPlatformTime::Seconds() + InEntry->Settings.Duration + 35.0) {}

        virtual bool Update() override
        {
            if (!Entry.IsValid() || !Mode.IsValid() || !Mode->TestSession || FPlatformTime::Seconds() > Deadline)
            {
                Test->AddError(TEXT("Test mode lost the Game 6 session or exceeded its deadline"));
                return true;
            }
            auto* Run = Mode->TestSession.Get();
            const auto& Game = Entry->GetRound();
            if (Run->State == EArcadeMinigameState::Ended)
            {
                Test->TestTrue(TEXT("Checked HUD and held input"), bChecked && bCaptured && Shot.bDone);
                Test->TestEqual(TEXT("Only one hit before timeout"), Game.Score, Shot.Score);
                Test->TestTrue(TEXT("Reached natural timeout"), !Game.bRunning && Game.Remaining() == 0 && Game.BombsSpawned == 4);
                Test->TestEqual(TEXT("Completed"), Run->Result.Outcome, EArcadeMinigameOutcome::Completed);
                Test->TestEqual(TEXT("Session accepted score"), Run->Result.Reason, EArcadeMinigameEndReason::Submitted);
                Test->TestEqual(TEXT("Host retained correct score"), Run->Result.Score, double(Game.Score));
                Test->TestTrue(TEXT("Entry disabled and released"), !Entry->IsActorTickEnabled() && !Entry->GetSession());
                const auto Final = Game;
                IArcadeInputReceiver::Execute_ArcadeDirection(Run, Run->Seat, FVector2D(1,0));
                Test->TestTrue(TEXT("No scoring after timeout"), SameBoard(Game, Final));
                Test->TestFalse(TEXT("Duplicate finish refused"), Run->Finish(999));
                FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Screenshots/Game6ArcadeFinish.png"), true, false);
                return true;
            }
            if (Run->State != EArcadeMinigameState::Running || !Entry->IsPlaying()) return false;
            if (!bChecked)
            {
                const auto* View = Mode->Presentation.Get();
                Test->TestTrue(TEXT("Session started the native entry"), Entry->GetSession() == Run && Game.bRunning);
                Test->TestTrue(TEXT("HUD hosted by the common frame"), View && View->IsReady() && View->GameUI &&
                    View->GameUI == Entry->GetMinigameWidget() && View->GameUI->IsA<UArcadeGame6Widget>() &&
                    View->GameUI->GetParent() && View->Frame->IsInViewport());
                Test->TestTrue(TEXT("The physical rotor follows the session"),
                    FMath::Abs(FMath::FindDeltaAngleDegrees(Entry->GetRotor()->GetRelativeRotation().Roll, double(Game.TurnDegrees()))) < .1);
                bChecked = true;
            }
            const int32 Index = FindSlot(Game, EGame6Item::Target);
            if (!bCaptured && Index != INDEX_NONE && (FindSlot(Game, EGame6Item::Bomb) != INDEX_NONE || Game.Remaining() < 3))
            {
                Test->TestTrue(TEXT("Test HUD fits camera image"), HudFitsImage(Mode->Presentation.Get()));
                FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Screenshots/Game6ArcadePlay.png"), true, false);
                bCaptured = true;
                return false;
            }
            if (bCaptured) Shot.Update(Test, Run, Game);
            return false;
        }

    private:
        FAutomationTestBase* Test;
        TWeakObjectPtr<AArcadeMinigameTestGameMode> Mode;
        TWeakObjectPtr<AArcadeGame6Entry> Entry;
        double Deadline;
        bool bChecked = false;
        bool bCaptured = false;
        FShotCheck Shot;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGame6ArcadeTest, "Arcade.Game6.TestModeRuntime", EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FGame6ArcadeTest::RunTest(const FString&)
{
    for (const auto& Context : GEngine->GetWorldContexts())
    {
        auto* World = Context.World();
        if (Context.WorldType != EWorldType::Game || !World) continue;
        auto* Mode = World->GetAuthGameMode<AArcadeMinigameTestGameMode>();
        if (!Mode || Mode->GetClass() != AArcadeMinigameTestGameMode::StaticClass()) continue;
        for (TActorIterator<AArcadeGame6Entry> It(World); It; ++It)
        {
            ADD_LATENT_AUTOMATION_COMMAND(Game6Tests::FTestModeCommand(this, Mode, *It));
            return true;
        }
    }
    AddError(TEXT("Launch L_Game6Cpp with ArcadeMinigameTestGameMode"));
    return false;
}

// Run on L_Main -game. Supply the map to seat 0's host for this request only.
// No catalog change or pending cell is needed to test the streamed session contract.
namespace Game6Tests
{
    class FStreamedCommand final : public IAutomationLatentCommand
    {
    public:
        FStreamedCommand(FAutomationTestBase* InTest, AArcadeBoardRound* InBoard)
            : Test(InTest), Board(InBoard) {}

        virtual bool Update() override
        {
            if (!Board.IsValid()) return Fail(TEXT("Lost the board world"));
            auto* Host = Board->Seat0Host.Get();
            if (!IsValid(Host)) return Fail(TEXT("Missing seat 0 host"));
            if (!Host->LastError.IsEmpty()) return Fail(Host->LastError);
            if (FPlatformTime::Seconds() > Deadline) return Fail(TEXT("Game 6 did not finish and unload"));
            auto* World = Board->GetWorld();
            auto* Input = World->GetGameInstance()->GetSubsystem<UArcadeInputSubsystem>();
            if (!Input) return Fail(TEXT("Missing arcade input router"));
            if (Host->State == EArcadeInstanceState::Idle)
            {
                if (!Run.IsValid()) return Fail(TEXT("The host unloaded before Game 6 started"));
                const auto& Result = Run->Result;
                Test->TestEqual(TEXT("Session ended"), Run->State, EArcadeMinigameState::Ended);
                Test->TestEqual(TEXT("Natural submission"), Result.Reason, EArcadeMinigameEndReason::Submitted);
                Test->TestEqual(TEXT("Successful outcome"), Result.Outcome, EArcadeMinigameOutcome::Completed);
                Test->TestTrue(TEXT("Countdown reached zero"), Result.ElapsedSeconds >= Duration);
                Test->TestTrue(TEXT("Checked streamed HUD and held input"), bCaptured && Shot.bDone);
                Test->TestEqual(TEXT("Final score is one hit"), Result.Score, double(Shot.Score));
                Test->TestTrue(TEXT("Instance released"), !Host->StreamingLevel && !Host->ActiveEntry &&
                    !Host->ActiveRun && !Host->Presentation && !World->GetSubsystem<UArcadeMinigameSubsystem>()->GetSession(0));
                Test->TestTrue(TEXT("Board input restored"), Input->GetInputReceiver(0) ==
                    World->GetAuthGameMode<AArcadeBoardGameMode>()->GetSeatCharacter(0));
                Test->TestTrue(TEXT("Return to menu accepted"), Board->ReturnToMainMenu());
                return true;
            }
            if (Host->State != EArcadeInstanceState::Running) return false;
            auto* Entry = Cast<AArcadeGame6Entry>(Host->ActiveEntry);
            if (!Entry) return Fail(TEXT("Missing streamed Game 6 entry"));
            if (!Entry->IsPlaying()) return false;
            if (!Run.IsValid())
            {
                auto* View = Host->Presentation.Get();
                Run.Reset(Host->ActiveRun.Get());
                if (!Run.IsValid() || Entry->GetSession() != Run.Get() || !View || !View->IsReady())
                    return Fail(TEXT("Missing streamed Game 6 entry, session or presentation"));
                auto* Camera = Entry->GetMinigameCamera();
                Test->TestTrue(TEXT("Streamed instance owns camera"), Camera && Camera->GetOwner() == Entry &&
                    Entry->GetLevel() != World->PersistentLevel);
                auto* PC = World->GetFirstPlayerController();
                Test->TestTrue(TEXT("Board retains main view"), PC && PC->GetViewTarget() &&
                    PC->GetViewTarget()->GetLevel() == World->PersistentLevel);
                Test->TestTrue(TEXT("HUD nested in shared frame"), View->GameUI && View->GameUI->GetParent() &&
                    View->GameUI == Entry->GetMinigameWidget() && View->Frame->IsInViewport());
                Test->TestTrue(TEXT("Seat 0 routed to session"), Run->Seat == 0 && Input->GetInputReceiver(0) == Run.Get());
                Duration = Entry->GetRound().Settings.Duration;
                Deadline += Duration;
            }
            Shot.Update(Test, Run.Get(), Entry->GetRound());
            if (!bCaptured && Run->GetElapsedSeconds() >= FMath::Min(5.05, Duration * .6))
            {
                Test->TestTrue(TEXT("Streamed HUD fits camera image"), HudFitsImage(Host->Presentation.Get()));
                FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Screenshots/Game6Streamed.png"), true, false);
                bCaptured = true;
            }
            return false;
        }

    private:
        bool Fail(const FString& Reason)
        {
            Test->AddError(Reason);
            if (Board.IsValid()) Board->ReturnToMainMenu();
            return true;
        }
        FAutomationTestBase* Test;
        TWeakObjectPtr<AArcadeBoardRound> Board;
        TStrongObjectPtr<UArcadeMinigameSession> Run;
        double Deadline = FPlatformTime::Seconds() + 65;
        double Duration = 0;
        FShotCheck Shot;
        bool bCaptured = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGame6StreamedTest, "Arcade.Game6.StreamedRuntime", EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FGame6StreamedTest::RunTest(const FString&)
{
    for (const auto& Context : GEngine->GetWorldContexts())
    {
        auto* World = Context.World();
        if (Context.WorldType != EWorldType::Game || !World || !World->GetAuthGameMode<AArcadeBoardGameMode>()) continue;
        TActorIterator<AArcadeBoardRound> Board(World);
        if (!Board || !Board->StartNewRound(6)) break;
        auto* Host = Board->Seat0Host.Get();
        if (!IsValid(Host)) { AddError(TEXT("No seat 0 host")); return false; }
        const TSoftObjectPtr<UWorld> Game6(FSoftObjectPath(TEXT("/Game/syw/Game_dart_CPP/L_Game6Cpp.L_Game6Cpp")));
        TGuardValue<TSoftObjectPtr<UWorld>> MapOverride(Host->MinigameMap, Game6);
        if (!Host->StartMinigame())
        {
            AddError(Host->LastError);
            Board->ReturnToMainMenu();
            return false;
        }
        ADD_LATENT_AUTOMATION_COMMAND(Game6Tests::FStreamedCommand(this, *Board));
        return true;
    }
    AddError(TEXT("Launch on L_Main -game with a ready board"));
    return false;
}
#endif
