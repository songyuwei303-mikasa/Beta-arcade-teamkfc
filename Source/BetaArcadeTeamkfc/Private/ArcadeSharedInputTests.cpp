#include "ArcadeInputSubsystem.h"
#include "ArcadeMenuWidget.h"
#include "Components/Button.h"
#include "Components/VerticalBox.h"
#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
struct FArcadeBindingTestAccess
{
    static void Process(UArcadeInputSubsystem* Input)
    {
        Input->ProcessSeat(0, true);
        Input->ProcessSeat(1, true);
    }
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArcadeSharedMenuTest, "Arcade.Input.SharedMenu",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FArcadeSharedMenuTest::RunTest(const FString&)
{
    auto* Menu = NewObject<UArcadeMenuWidget>();
    auto* First = NewObject<UButton>();
    auto* Disabled = NewObject<UButton>();
    auto* Second = NewObject<UButton>();
    Disabled->SetIsEnabled(false);
    Menu->SetNavigationButtons({First, nullptr, Disabled, First, Second});
    TestEqual(TEXT("Common initial selection"), Menu->GetSelectedButton(1), 0);
    Menu->ArcadeDirection_Implementation(0, FVector2D(0, -1));
    TestEqual(TEXT("P1 moves P2 past disabled button"), Menu->GetSelectedButton(1), 2);
    Menu->ArcadeDirection_Implementation(1, FVector2D(0, -1));
    TestEqual(TEXT("Matching input is a single step"), Menu->GetSelectedButton(0), 2);
    Menu->ArcadeDirection_Implementation(0, FVector2D(0, 1));
    TestEqual(TEXT("Opposing input stops repeating"), Menu->GetSelectedButton(1), 2);
    Menu->ArcadeInputCancelled_Implementation(0);
    Menu->ArcadeInputCancelled_Implementation(1);

    // A real dynamic click handler with an inspectable side effect.
    auto* Parent = NewObject<UVerticalBox>();
    UWidget* Marker = NewObject<UButton>();
    Parent->AddChild(Marker);
    Second->OnClicked.AddDynamic(Marker, &UWidget::RemoveFromParent);
    Menu->ArcadeButton_Implementation(1, EArcadeInputAction::Confirm, true);
    TestNull(TEXT("P2 confirms P1's selection"), Marker->GetParent());
    Parent->AddChild(Marker);
    Menu->ArcadeButton_Implementation(0, EArcadeInputAction::Confirm, true);
    TestTrue(TEXT("Overlapping confirmations do not double-click"), Marker->GetParent() == Parent);
    Menu->ArcadeInputCancelled_Implementation(0);
    Menu->ArcadeButton_Implementation(1, EArcadeInputAction::Confirm, false);
    Menu->ArcadeButton_Implementation(0, EArcadeInputAction::Confirm, true);
    TestNull(TEXT("Fresh press clicks again"), Marker->GetParent());
    Menu->ArcadeDirection_Implementation(1, FVector2D(1, 0));
    TestEqual(TEXT("P2 wraps selection for P1"), Menu->GetSelectedButton(0), 0);
    Menu->SetNavigationButtons({});
    TestEqual(TEXT("Empty list deselects"), Menu->GetSelectedButton(1), INDEX_NONE);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArcadeRebindTest, "Arcade.Input.KeyboardRebinding",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FArcadeRebindTest::RunTest(const FString&)
{
    auto* Input = NewObject<UArcadeInputSubsystem>(NewObject<UGameInstance>());
    const auto Process = [&] { FArcadeBindingTestAccess::Process(Input); };
    Input->AssignSeat(0, EArcadeInputSource::Keyboard2);
    Input->AssignSeat(1, EArcadeInputSource::Keyboard1);
    Process();
    TestFalse(TEXT("Invalid slot refused"), Input->BeginRebind(0, 6));
    TestTrue(TEXT("Rebinding started"), Input->BeginRebind(0, 0));
    Input->HandleKey(EKeys::F, true, true);
    TestTrue(TEXT("Repeat does not rebind"), Input->IsRebinding());
    TestFalse(TEXT("Pointer remains available to UMG"), Input->HandleKey(EKeys::LeftMouseButton, true));
    Input->HandleKey(EKeys::Up, true);
    Process();
    TestTrue(TEXT("Conflict leaves prompt open"), Input->IsRebinding() && !Input->GetRebindMessage().IsEmpty());
    TestTrue(TEXT("Conflicting input suppressed"), Input->GetSeatState(0).Direction.IsNearlyZero());
    Input->HandleKey(EKeys::Up, false);
    Input->HandleKey(EKeys::NumPadZero, true);
    TestTrue(TEXT("Secondary confirm key also protected"), Input->IsRebinding());
    Input->HandleKey(EKeys::NumPadZero, false);
    Input->HandleKey(EKeys::F, true);
    Process();
    TestTrue(TEXT("Binding changes only the requested layout"), !Input->IsRebinding() &&
        Input->GetBinding(0, 0) == EKeys::F && Input->GetBinding(1, 0) == EKeys::Enter);
    TestFalse(TEXT("Assignment cannot self-confirm"), Input->GetSeatState(1).bConfirm);
    Input->HandleKey(EKeys::F, false);
    Process();
    Input->HandleKey(EKeys::SpaceBar, true);
    Process();
    TestFalse(TEXT("Old key released from action"), Input->GetSeatState(1).bConfirm);
    Input->HandleKey(EKeys::SpaceBar, false);
    Input->HandleKey(EKeys::F, true);
    Process();
    TestTrue(TEXT("New confirm follows layout, independent of seat"),
        Input->GetSeatState(1).bConfirm && !Input->GetSeatState(0).bConfirm);
    Input->BeginRebind(0, 0);
    Input->HandleKey(EKeys::Escape, true);
    TestTrue(TEXT("Escape preserves binding"), !Input->IsRebinding() && Input->GetBinding(0, 0) == EKeys::F);
    Input->BeginRebind(1, 0);
    Input->HandleKey(EKeys::One, true);
    Input->HandleKey(EKeys::One, false);
    Process();
    Input->HandleKey(EKeys::NumPadZero, true);
    Process();
    TestFalse(TEXT("Changing second confirm removes default shortcut"), Input->GetSeatState(0).bConfirm);
    Input->ResetBindings();
    TestTrue(TEXT("Defaults restored for both layouts"), Input->GetBinding(0, 0) == EKeys::SpaceBar &&
        Input->GetBinding(1, 0) == EKeys::Enter && !Input->IsRebinding());
    return true;
}
#endif
