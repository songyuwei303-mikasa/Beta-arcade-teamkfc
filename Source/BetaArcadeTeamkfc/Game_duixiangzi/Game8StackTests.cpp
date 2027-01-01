#include "Game8StackRules.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGame8StackRoundTest, "BetaArcade.Game8.StackRound",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FGame8StackRoundTest::RunTest(const FString&)
{
    FGame8StackRules Game;
    Game.Reset(7, 60, 2, 1, 3.5, 0.25, 1);
    TestEqual(TEXT("Seven columns"), Game.Heights.Num(), 7);
    TestEqual(TEXT("Continuous sweep"), Game.ColumnAt(0.625), 1.25);
    TestEqual(TEXT("Nearest column"), Game.TargetColumn(0.8), 2);
    TestEqual(TEXT("Right edge"), Game.ColumnAt(3), 6.0);
    TestEqual(TEXT("Reversed"), Game.ColumnAt(4), 4.0);
    TestEqual(TEXT("Back to left"), Game.Place(6), 0);
    TestEqual(TEXT("First layer scores"), Game.Score, 1);
    TestEqual(TEXT("Faster next box"), Game.Speed(), 3.0);
    TestEqual(TEXT("No double tap during delay"), Game.Place(6.2), INDEX_NONE);
    TestEqual(TEXT("Waiting at opposite edge"), Game.ColumnAt(6.2), 6.0);
    TestEqual(TEXT("Second column at same height"), Game.Place(6.25), 6);
    TestEqual(TEXT("No extra point"), Game.Score, 1);
    TestEqual(TEXT("No extra speed"), Game.Speed(), 3.0);
    TestEqual(TEXT("Third box starts left"), Game.Place(6.5), 0);
    TestEqual(TEXT("Stack height"), Game.Heights[0], 2);
    TestEqual(TEXT("New record"), Game.Score, 2);
    TestEqual(TEXT("Count includes non-scoring boxes"), Game.BoxesUsed, 3);
    TestEqual(TEXT("Capped speed"), Game.Speed(), 3.5);

    FGame8StackRules Efficient;
    Efficient.Reset(7, 60, 2, 1, 3.5, 0.25, 1);
    Efficient.Place(0);
    TestTrue(TEXT("Score takes priority"), Game.Beats(Efficient.Score, Efficient.BoxesUsed));
    Efficient.Place(2.25);
    TestTrue(TEXT("Fewer boxes break a score tie"), Efficient.Beats(Game.Score, Game.BoxesUsed));
    TestFalse(TEXT("More boxes lose"), Game.Beats(Efficient.Score, Efficient.BoxesUsed));
    TestFalse(TEXT("Identical results tie"), Game.Beats(Game.Score, Game.BoxesUsed));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGame8StackClearTest, "BetaArcade.Game8.StackClear",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FGame8StackClearTest::RunTest(const FString&)
{
    FGame8StackRules Game;
    Game.Reset(7, 60, 3, .32, 10, .32, 1);
    auto Drop = [&](int32 Column, bool bExpectClear)
    {
        const int32 Distance = (Game.BoxesUsed & 1) ? 6 - Column : Column;
        const double Time = Game.NextSpawnAt + Distance / Game.Speed();
        TestEqual(TEXT("Preview snaps to target"), Game.LandingColumn(Time), Column);
        bool bCleared = false;
        TestEqual(TEXT("Box lands on preview"), Game.Place(Time, &bCleared), Column);
        TestEqual(TEXT("Only a full bottom row clears"), bCleared, bExpectClear);
        TestEqual(TEXT("Preview hidden during respawn"), Game.LandingColumn(Time), INDEX_NONE);
        TestEqual(TEXT("No double drop"), Game.Place(Time, &bCleared), INDEX_NONE);
        TestFalse(TEXT("Rejected input does not clear again"), bCleared);
    };

    for (int32 I = 0; I < 3; ++I) Drop(3, false);
    Drop(0, false);
    Drop(0, false);
    for (int32 I : {1, 2, 4, 5}) Drop(I, false);
    TestEqual(TEXT("Incomplete row stays"), Game.Heights[3], 3);
    const double Speed = Game.Speed();
    Drop(6, true);
    TestTrue(TEXT("Uneven columns all fall one row"), Game.Heights == TArray<int32>({1,0,0,2,0,0,0}));
    TestEqual(TEXT("Camera follows current stack"), Game.CurrentHighest, 2);
    TestEqual(TEXT("Peak survives clear"), Game.Highest, 3);
    TestEqual(TEXT("Score survives clear"), Game.Score, 3);
    TestEqual(TEXT("Speed survives clear"), Game.Speed(), Speed);
    TestEqual(TEXT("Cleared boxes still count"), Game.BoxesUsed, 10);
    for (int32 I : {1, 2, 4, 5}) Drop(I, false);
    Drop(6, true);
    TestTrue(TEXT("Second clear"), Game.Heights == TArray<int32>({0,0,0,1,0,0,0}));
    for (int32 I : {0, 1, 2, 4, 5}) Drop(I, false);
    Drop(6, true);
    TestEqual(TEXT("Empty after last row clears"), Game.CurrentHighest, 0);
    TestEqual(TEXT("All placements counted"), Game.BoxesUsed, 21);
    TestEqual(TEXT("No preview at timeout"), Game.LandingColumn(60), INDEX_NONE);
    for (int32 I = 0; I < 4; ++I) Drop(4, false);
    TestEqual(TEXT("New record after clears"), Game.Score, 4);
    Game.Reset(7, 60, 3, .32, 10, .32, 1);
    TestEqual(TEXT("Reset clears current height"), Game.CurrentHighest, 0);
    TestEqual(TEXT("Reset clears record"), Game.Highest, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGame8StackBoundsTest, "BetaArcade.Game8.StackBounds",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)
bool FGame8StackBoundsTest::RunTest(const FString&)
{
    FGame8StackRules Game;
    Game.Reset(7, 60, 2, 1, 12, 0, 1);
    TestFalse(TEXT("No early input"), Game.CanPlace(-0.01));
    TestTrue(TEXT("Last instant counts"), Game.Place(59.999) != INDEX_NONE);
    TestTrue(TEXT("Exactly 60 seconds ends round"), Game.IsOver(60));
    TestEqual(TEXT("No placement at buzzer"), Game.Place(60), INDEX_NONE);
    TestEqual(TEXT("No late placement"), Game.Place(65), INDEX_NONE);
    TestEqual(TEXT("Movement stops"), Game.ColumnAt(65), Game.ColumnAt(60));
    TestEqual(TEXT("Final score frozen"), Game.Score, 1);
    TestEqual(TEXT("Final box count frozen"), Game.BoxesUsed, 1);

    Game.Reset(0, 60, -1, -2, -3, -4, MAX_int32);
    TestEqual(TEXT("Reset clears score"), Game.Score, 0);
    TestEqual(TEXT("Minimum board width"), Game.Place(0), 0);
    TestEqual(TEXT("One column stays in bounds"), Game.Place(1), 0);
    TestEqual(TEXT("Score saturates"), Game.Score, MAX_int32);
    Game.Reset(7, 0, 2, 1, 12, 0.25, 1);
    TestFalse(TEXT("Zero duration has no active frames"), Game.CanPlace(0));
    return true;
}
#endif
