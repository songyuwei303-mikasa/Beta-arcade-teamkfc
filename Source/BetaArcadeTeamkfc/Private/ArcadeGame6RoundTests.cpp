#if WITH_DEV_AUTOMATION_TESTS
#include "ArcadeGame6Round.h"
#include "ArcadeGame6Entry.h"
#include "ArcadeGame6Preview.h"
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

// Launch L_Game6Cpp -game. Observe a full round on the actor's own clock.
namespace Game6Tests
{
    class FPreviewCommand final : public IAutomationLatentCommand
    {
    public:
        FPreviewCommand(FAutomationTestBase* InTest, AArcadeGame6Entry* InEntry) : Test(InTest), Entry(InEntry) {}

        virtual bool Update() override
        {
            if (!Entry.IsValid() || FPlatformTime::Seconds() - Started > 60.0)
            {
                Test->AddError(TEXT("Game 6 preview disappeared or timed out"));
                return true;
            }
            const FGame6Round& Round = Entry->GetRound();
            if (!bTurnCaptured && Round.Now >= 3.17)
            {
                FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Screenshots/Game6Turn.png"), true, false);
                bTurnCaptured = true;
            }
            if (!bTurnChecked && Round.Now >= 3.5 && Round.Now < 5.9)
            {
                if (!Test->TestNotNull(TEXT("Physical rotor"), Entry->GetRotor())) return true;
                Test->TestTrue(TEXT("Clockwise quarter turn matches slot mapping"),
                    Round.RingAt(1) == 0 && FMath::IsNearlyEqual(Entry->GetRotor()->GetRelativeRotation().Roll, 90.0, 0.1));
                bTurnChecked = true;
            }
            if (!bCaptured && Round.Now >= 5.05)
            {
                FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Screenshots/Game6Play.png"), true, false);
                bCaptured = true;
                return false;
            }
            if (bCaptured && !bHit && Entry->IsPlaying())
            {
                const int32 Slot = FindSlot(Round, EGame6Item::Target);
                if (Slot == INDEX_NONE) return false;
                const int32 Before = Entry->GetScore();
                Entry->SetInputMask(1 << Slot, false);
                Entry->SetInputMask(0, false);
                Test->TestTrue(TEXT("Rotated target scores via gameplay input"), Entry->GetScore() > Before);
                bHit = true;
            }
            if (Entry->IsPlaying() || Round.Now == 0) return false;
            Test->TestTrue(TEXT("Observed turn and hit"), bTurnChecked && bHit);
            if (!bEndCaptured)
            {
                FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Screenshots/Game6Finish.png"), true, false);
                bEndCaptured = true;
                return false;
            }
            Test->TestEqual(TEXT("Countdown completed naturally"), Round.Now, 20.0);
            Test->TestEqual(TEXT("Four bombs during live play"), Round.BombsSpawned, 4);
            const FGame6Round Final = Round;
            Entry->SetInputMask(15, true);
            Test->TestTrue(TEXT("Post-game input ignored"), SameBoard(Round, Final));
            return true;
        }

    private:
        FAutomationTestBase* Test;
        TWeakObjectPtr<AArcadeGame6Entry> Entry;
        const double Started = FPlatformTime::Seconds();
        bool bTurnCaptured = false;
        bool bTurnChecked = false;
        bool bCaptured = false;
        bool bEndCaptured = false;
        bool bHit = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGame6PreviewTest, "Arcade.Game6.PreviewRuntime", EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FGame6PreviewTest::RunTest(const FString&)
{
    for (const auto& Context : GEngine->GetWorldContexts())
        if (Context.WorldType == EWorldType::Game && Context.World() && Context.World()->GetAuthGameMode<AArcadeGame6Preview>())
            for (TActorIterator<AArcadeGame6Entry> It(Context.World()); It; ++It)
            {
                It->StartGame(nullptr, false);
                ADD_LATENT_AUTOMATION_COMMAND(Game6Tests::FPreviewCommand(this, *It));
                return true;
            }
    AddError(TEXT("Launch this test on L_Game6Cpp -game"));
    return false;
}
#endif
