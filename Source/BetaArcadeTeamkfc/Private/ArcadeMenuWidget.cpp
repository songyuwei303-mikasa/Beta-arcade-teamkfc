#include "ArcadeMenuWidget.h"
#include "ArcadeInputSubsystem.h"
#include "Components/Button.h"
#include "Engine/GameInstance.h"

void UArcadeMenuWidget::SetNavigationButtons(const TArray<UButton*>& Buttons)
{
    for (UButton* Button : NavigationButtons)
    {
        if (!IsValid(Button)) continue;
        Button->OnHovered.RemoveDynamic(this, &ThisClass::SelectHoveredButton);
        Button->OnPressed.RemoveDynamic(this, &ThisClass::SelectHoveredButton);
        Button->SetBackgroundColor(IdleColor);
    }
    NavigationButtons.Reset();
    for (UButton* Button : Buttons)
    {
        if (!IsValid(Button) || NavigationButtons.Contains(Button)) continue;
        NavigationButtons.Add(Button);
        Button->OnHovered.AddDynamic(this, &ThisClass::SelectHoveredButton);
        Button->OnPressed.AddDynamic(this, &ThisClass::SelectHoveredButton);
        Button->SetBackgroundColor(IdleColor);
    }
    Selection = INDEX_NONE;
    NavigationStep[0] = NavigationStep[1] = RepeatStep = 0;
    MoveSelection(INDEX_NONE, 1);
}

int32 UArcadeMenuWidget::GetSelectedButton(int32 Seat) const
{
    return Seat == 0 || Seat == 1 ? Selection : INDEX_NONE;
}

bool UArcadeMenuWidget::CanSelect(int32 Index) const
{
    if (!NavigationButtons.IsValidIndex(Index)) return false;
    const UButton* B = NavigationButtons[Index];
    if (!IsValid(B) || !B->GetIsEnabled()) return false;
    // A list can be supplied before the underlying Slate buttons have been constructed.
    const ESlateVisibility ButtonVisibility = B->GetVisibility();
    return ButtonVisibility != ESlateVisibility::Collapsed && ButtonVisibility != ESlateVisibility::Hidden;
}

void UArcadeMenuWidget::SelectButton(int32 Seat, int32 Index)
{
    if (Selection == Index) return;
    if (NavigationButtons.IsValidIndex(Selection) && IsValid(NavigationButtons[Selection]))
        NavigationButtons[Selection]->SetBackgroundColor(IdleColor);
    Selection = Index;
    if (NavigationButtons.IsValidIndex(Selection)) NavigationButtons[Selection]->SetBackgroundColor(SelectedColor);
    OnSelectionChanged(Seat, Selection);
}

void UArcadeMenuWidget::SelectHoveredButton()
{
    // Event-driven, so a stationary pointer cannot override subsequent controller navigation.
    for (int32 I = 0; I < NavigationButtons.Num(); ++I)
        if (CanSelect(I) && NavigationButtons[I]->IsHovered())
        {
            SelectButton(INDEX_NONE, I);
            return;
        }
}

void UArcadeMenuWidget::MoveSelection(int32 Seat, int32 Step)
{
    const int32 Count = NavigationButtons.Num();
    int32 Candidate = Selection == INDEX_NONE && Step < 0 ? 0 : Selection;
    for (int32 I = 0; I < Count; ++I)
    {
        Candidate = (Candidate + Step + Count) % Count;
        if (CanSelect(Candidate))
        {
            SelectButton(Seat, Candidate);
            return;
        }
    }
    SelectButton(Seat, INDEX_NONE);
}

void UArcadeMenuWidget::ResolveDirection(int32 Seat, bool bMove)
{
    // Two matching directions share a single repeat timer. Opposite directions pause it.
    const int32 Step = FMath::Clamp(NavigationStep[0] + NavigationStep[1], -1, 1);
    if (RepeatStep == Step) return;
    RepeatStep = Step;
    RepeatRemaining = 0.4f;
    if (bMove && Step != 0) MoveSelection(Seat, Step);
}

void UArcadeMenuWidget::ArcadeDirection_Implementation(int32 Seat, FVector2D Direction)
{
    if (Seat < 0 || Seat > 1) return;
    const double Axis = FMath::Abs(Direction.Y) >= FMath::Abs(Direction.X) ? -Direction.Y : Direction.X;
    NavigationStep[Seat] = FMath::Abs(Axis) > 0.5 ? (Axis > 0 ? 1 : -1) : 0;
    ResolveDirection(Seat, NavigationStep[Seat] != 0);
}

void UArcadeMenuWidget::ArcadeButton_Implementation(int32 Seat, EArcadeInputAction Action, bool bPressed)
{
    if (Seat < 0 || Seat > 1) return;
    bool* Down = Action == EArcadeInputAction::Exit ? ExitDown : ConfirmDown;
    const bool bAlreadyDown = Down[0] || Down[1];
    Down[Seat] = bPressed;
    if (!bPressed || bAlreadyDown) return;
    if (Action == EArcadeInputAction::Exit) { OnMenuExit(Seat); return; }
    if (CanSelect(Selection)) NavigationButtons[Selection]->OnClicked.Broadcast();
}

void UArcadeMenuWidget::ArcadeInputCancelled_Implementation(int32 Seat)
{
    if (Seat < 0 || Seat > 1) return;
    NavigationStep[Seat] = 0;
    ConfirmDown[Seat] = ExitDown[Seat] = false;
    ResolveDirection(Seat, false);
}

void UArcadeMenuWidget::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
    Super::NativeTick(Geometry, DeltaSeconds);
    if (NavigationButtons.IsEmpty()) return;
    if (!CanSelect(Selection)) MoveSelection(INDEX_NONE, 1);
    if (!RepeatStep) return;
    auto* Input = GetGameInstance() ? GetGameInstance()->GetSubsystem<UArcadeInputSubsystem>() : nullptr;
    const int32 Seat = NavigationStep[0] == RepeatStep ? 0 : 1;
    if (!Input || !Input->CanProcessInput() || Input->GetInputReceiver(Seat) != this) return;
    if ((RepeatRemaining -= DeltaSeconds) <= 0.f)
    {
        RepeatRemaining = 0.12f;
        MoveSelection(Seat, RepeatStep);
    }
}

void UArcadeMenuWidget::NativeDestruct()
{
    if (auto* GI = GetGameInstance()) if (auto* Input = GI->GetSubsystem<UArcadeInputSubsystem>())
        for (int32 I = 0; I < 2; ++I) if (Input->GetInputReceiver(I) == this) Input->SetInputReceiver(I, nullptr);
    Super::NativeDestruct();
}
