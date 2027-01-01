#include "ArcadeClubMenu.h"
#include "ArcadeClubSettings.h"
#include "ArcadeMinigameCatalog.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/WidgetSwitcher.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"

namespace
{
int32 LoopIndex(int32 Index, int32 Count)
{
    return Count > 0 ? (Index % Count + Count) % Count : 0;
}
}

UArcadeClubButton::UArcadeClubButton(const FObjectInitializer& Init) : Super(Init)
{
    InitIsFocusable(false);
}

void UArcadeClubButton::Click()
{
    if (auto* Menu = GetTypedOuter<UArcadeClubMenu>()) Menu->Pointer(Command, Item, true);
}
void UArcadeClubButton::Hover()
{
    if (auto* Menu = GetTypedOuter<UArcadeClubMenu>()) Menu->Pointer(Command, Item, false);
}
void UArcadeClubButton::PaintSelection(bool bActive, bool bEnlarge)
{
    SetBackgroundColor(bActive ? FocusColor : RestColor);
    if (bEnlarge)
    {
        const auto* Menu = GetTypedOuter<UArcadeClubMenu>();
        const float Scale = bActive && Menu ? Menu->HighlightScale : 1.f;
        SetRenderScale(FVector2D(Scale, Scale));
    }
}

void UArcadeClubMenu::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    WidgetTree->ForEachWidget([this](UWidget* Child)
    {
        if (auto* B = Cast<UArcadeClubButton>(Child))
        {
            Controls.Add(B);
            B->OnClicked.AddDynamic(B, &UArcadeClubButton::Click);
            B->OnHovered.AddDynamic(B, &UArcadeClubButton::Hover);
        }
    });
    if (auto* S = Cast<USlider>(GetWidgetFromName(TEXT("MasterSlider"))))
        S->OnValueChanged.AddDynamic(this, &ThisClass::MasterChanged);
    if (auto* S = Cast<USlider>(GetWidgetFromName(TEXT("EffectsSlider"))))
        S->OnValueChanged.AddDynamic(this, &ThisClass::EffectsChanged);
}

void UArcadeClubMenu::NativeConstruct()
{
    Super::NativeConstruct();
    Router = GetGameInstance()->GetSubsystem<UArcadeInputSubsystem>();
    Prefs = GetGameInstance()->GetSubsystem<UArcadeClubSettings>();
    for (TActorIterator<AArcadeBoardRound> It(GetWorld()); It; ++It) { Round = *It; break; }
    if (Round) Round->OnPracticeFinished.AddUniqueDynamic(this, &ThisClass::PracticeFinished);
    Router->OnSeatChanged.AddUniqueDynamic(this, &ThisClass::DeviceChanged);
    Show(EClubPage::Home);
}

void UArcadeClubMenu::NativeDestruct()
{
    if (IsValid(Round)) Round->OnPracticeFinished.RemoveAll(this);
    if (IsValid(Router))
    {
        Router->OnSeatChanged.RemoveAll(this);
        if (bCapturing) Router->CancelRebind();
    }
    if (IsValid(Prefs) && ClubPage == EClubPage::Settings) Prefs->SavePreferences();
    Super::NativeDestruct();
}

// BP_ArcadeUIManager calls PrepareForDisplay on every return from a match.
// The two legacy buttons remain the final start/quit dispatchers, not the home navigation list.
void UArcadeClubMenu::SetNavigationButtons(const TArray<UButton*>&)
{
    HomeIndex = 0;
    if (Router) Show(EClubPage::Home);
}

int32 UArcadeClubMenu::GetSelectedButton(int32 Seat) const
{
    return Seat == 0 || Seat == 1 ? Cursor : INDEX_NONE;
}

void UArcadeClubMenu::Show(EClubPage Page)
{
    WaitForPointerMotion();
    if (ClubPage == EClubPage::Settings && Page != ClubPage && Prefs) Prefs->SavePreferences();
    if (ClubPage == EClubPage::Practice && Page != ClubPage && Round && !IsBusy())
        Round->SetAngelSeat(AArcadeBoardRound::DefaultAngelSeat);
    ClubPage = Page;
    // Both seats can confirm independently in the lobby and in practice. A second
    // simultaneous press on the previous shared page must not launch a new game.
    for (int32 I = 0; I < 2; ++I) bWaitForRelease[I] = Down[0][I] || Down[1][I];
    Held[0] = Held[1] = 0;
    Cursor = Page == EClubPage::Home ? HomeIndex : 0;
    Notice.Reset();
    if (Page == EClubPage::Local)
    {
        Side[0] = Side[1] = -1;
        Ready[0] = Ready[1] = false;
    }
    if (Page == EClubPage::Practice)
    {
        if (Round) Games = Round->GetPracticeGames();
        for (int32 I = 0; I < 2; ++I)
        {
            GameIndex[I] = LoopIndex(GameIndex[I], Games.Num());
            PracticeStatus[I].Reset();
        }
    }
    if (Page == EClubPage::Settings) ChangeTab(0);
    const bool bDialog = Page == EClubPage::Online || Page == EClubPage::Quit;
    if (auto* Switcher = Cast<UWidgetSwitcher>(GetWidgetFromName(TEXT("ClubPages"))))
        Switcher->SetActiveWidgetIndex(bDialog ? 0 : int32(Page));
    Visible(TEXT("Dialog"), bDialog);
    Visible(TEXT("DialogLeave"), Page == EClubPage::Quit);
    Visible(TEXT("Back"), !bDialog && Page != EClubPage::Home);
    if (bDialog)
    {
        const bool bQuit = Page == EClubPage::Quit;
        Label(TEXT("DialogTitle"), bQuit ? TEXT("Leave the club?") : TEXT("Online Room"));
        Label(TEXT("DialogBody"), bQuit ? TEXT("Exit the game and return to desktop?") : TEXT("Still in development. Stay tuned!"));
        Label(TEXT("DialogDismissText"), bQuit ? TEXT("Stay") : TEXT("Got it"));
        if (auto* B = GetWidgetFromName(TEXT("DialogDismiss")))
            B->SetRenderTranslation(FVector2D(bQuit ? -116 : 0, 0));
    }
    Refresh();
    OnClubPageChanged(Page);
}

bool UArcadeClubMenu::IsBusy() const
{
    return IsValid(Round) && (Round->IsPracticing(0) || Round->IsPracticing(1));
}

void UArcadeClubMenu::Back(int32 Seat)
{
    if (IsBusy()) return;
    if (ClubPage == EClubPage::Local && Seat >= 0 && Side[Seat] >= 0)
    {
        if (Ready[Seat]) Ready[Seat] = false;
        else { Side[Seat] = -1; Ready[1-Seat] = false; }
        Notice.Reset();
        Refresh();
        return;
    }
    Show(ClubPage == EClubPage::Home ? EClubPage::Quit : EClubPage::Home);
}

void UArcadeClubMenu::ArcadeInputCancelled_Implementation(int32 Seat)
{
    if (Seat < 0 || Seat > 1) return;
    Held[Seat] = 0;
    Down[Seat][0] = Down[Seat][1] = false;
    for (int32 I = 0; I < 2; ++I)
        if (!Down[1-Seat][I]) bWaitForRelease[I] = false;
}

void UArcadeClubMenu::ArcadeDirection_Implementation(int32 Seat, FVector2D Direction)
{
    if (Seat < 0 || Seat > 1 || !Router || Router->IsRebinding()) return;
    const bool bVertical = FMath::Abs(Direction.Y) >= FMath::Abs(Direction.X);
    const float Axis = bVertical ? -Direction.Y : Direction.X;
    const int32 Step = FMath::Abs(Axis) > 0.5f ? (Axis > 0 ? 1 : -1) * (bVertical ? 2 : 1) : 0;
    if (Step == Held[Seat]) return;
    Held[Seat] = Step;
    const bool bTogether = ClubPage != EClubPage::Local && !(ClubPage == EClubPage::Practice && !bSolo);
    if (!Step)
    {
        if (bTogether) Repeat[1-Seat] = 0.4f;
        return;
    }
    Repeat[Seat] = 0.4f;
    if (!bTogether || !Held[1-Seat]) Move(Seat, Step);
}

void UArcadeClubMenu::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
    Super::NativeTick(Geometry, DeltaSeconds);
    if (!Router) return;
    if (bAwaitPointerMotion && FSlateApplication::IsInitialized() && !PointerOrigin.Equals(FSlateApplication::Get().GetCursorPos(), 0.5))
        bAwaitPointerMotion = false;
    if (bCapturing)
    {
        if (!Router->IsRebinding()) { bCapturing = false; WaitForPointerMotion(); Refresh(); }
        else Label(TEXT("KeyPrompt"), Router->GetRebindMessage());
        return;
    }
    if (!Router->CanProcessInput() || ClubPage == EClubPage::Local) return;
    for (int32 Seat = 0; Seat < 2; ++Seat)
    {
        if (!Held[Seat] || Router->GetInputReceiver(Seat) != this) continue;
        // A held direction may scroll lists and adjust volume, but never loop window resizes.
        if (ClubPage == EClubPage::Settings && Cursor >= 0 && SettingsTab < 2 && FMath::Abs(Held[Seat]) == 1) continue;
        if (ClubPage == EClubPage::Practice && FMath::Abs(Held[Seat]) == 2) continue;
        if ((ClubPage != EClubPage::Practice || bSolo) && Held[1-Seat] &&
            (Held[0] != Held[1] || Seat == 1)) continue;
        if ((Repeat[Seat] -= DeltaSeconds) <= 0.f)
        {
            Repeat[Seat] = 0.13f;
            Move(Seat, Held[Seat]);
        }
    }
}

void UArcadeClubMenu::ArcadeButton_Implementation(int32 Seat, EArcadeInputAction Action, bool bPressed)
{
    if (Seat < 0 || Seat > 1 || !Router) return;
    const int32 Key = Action == EArcadeInputAction::Confirm ? 0 : 1;
    if (Down[Seat][Key] == bPressed) return;
    Down[Seat][Key] = bPressed;
    if (bWaitForRelease[Key])
    {
        if (!Down[0][Key] && !Down[1][Key]) bWaitForRelease[Key] = false;
        return;
    }
    if (!bPressed || Router->IsRebinding()) return;
    if (Down[1-Seat][Key] && ClubPage != EClubPage::Local && !(ClubPage == EClubPage::Practice && !bSolo)) return;
    if (Key) Back(Seat); else Confirm(Seat);
}

void UArcadeClubMenu::Move(int32 Seat, int32 Direction)
{
    WaitForPointerMotion();
    const bool bHorizontal = FMath::Abs(Direction) == 1;
    const int32 Step = Direction > 0 ? 1 : -1;
    switch (ClubPage)
    {
    case EClubPage::Home:
        HomeIndex = Cursor = LoopIndex(Cursor + Step, 5);
        OnSelectionChanged(Seat, Cursor);
        break;
    case EClubPage::Online: return;
    case EClubPage::Quit: Cursor = 1 - Cursor; break;
    case EClubPage::Local:
        if (bHorizontal) Pick(Seat, Step > 0 ? 1 : 0);
        return;
    case EClubPage::Practice:
        if (!bHorizontal && !IsBusy() && !Held[1-Seat]) Cursor = 1 - Cursor;
        else if (bHorizontal) { Cursor = 0; CycleGame(bSolo ? 0 : Seat, Step); }
        break;
    case EClubPage::Settings:
        if (Cursor < 0)
        {
            if (bHorizontal) ChangeTab(LoopIndex(SettingsTab + Step, 4));
            else Cursor = 0;
        }
        else if (SettingsTab == 3)
        {
            // Two rows of three keys per keyboard, then a shared reset action.
            if (Cursor == 12) Cursor = Step < 0 ? 3 : -1;
            else
            {
                const int32 Row = (Cursor % 6) / 3;
                const int32 Col = (Cursor / 6) * 3 + Cursor % 3;
                if (bHorizontal)
                {
                    const int32 Next = LoopIndex(Col + Step, 6);
                    Cursor = (Next / 3) * 6 + Row * 3 + Next % 3;
                }
                else Cursor = Row + Step < 0 ? -1 : Row + Step > 1 ? 12 : Cursor + Step * 3;
            }
        }
        else if (bHorizontal) Adjust(Step);
        else
        {
            const int32 Rows = SettingsTab == 2 ? 2 : 1;
            Cursor += Step;
            if (Cursor >= Rows) Cursor = -1;
        }
        break;
    }
    Refresh();
}

void UArcadeClubMenu::Confirm(int32 Seat)
{
    switch (ClubPage)
    {
    case EClubPage::Home:
    {
        constexpr EClubPage Pages[] = {EClubPage::Local, EClubPage::Online, EClubPage::Practice, EClubPage::Settings, EClubPage::Quit};
        Show(Pages[HomeIndex]);
        return;
    }
    case EClubPage::Online: Back(-1); return;
    case EClubPage::Quit:
        if (!Cursor) Back(-1);
        else if (auto* Button = Cast<UButton>(GetWidgetFromName(TEXT("BTN_QuitGame")))) Button->OnClicked.Broadcast();
        return;
    case EClubPage::Local: ToggleReady(Seat); return;
    case EClubPage::Practice:
        if (!Cursor) LaunchGame(Seat);
        else if (!IsBusy())
        {
            bSolo = !bSolo;
            bWaitForRelease[0] = Down[0][0] || Down[1][0];
            PracticeStatus[0].Reset(); PracticeStatus[1].Reset();
            Cursor = 0;
        }
        break;
    case EClubPage::Settings:
        if (Cursor < 0) Cursor = 0;
        else if (SettingsTab == 3)
        {
            if (Cursor == 12) Router->ResetBindings();
            else bCapturing = Router->BeginRebind(Cursor / 6, BindingSlot(Cursor));
        }
        else if (SettingsTab != 2) Adjust(1);
        break;
    }
    Refresh();
}

// Slate sends synthetic enter events when a switcher reveals a button under a stationary
// cursor. Only real pointer movement may transfer focus away from the controller.
void UArcadeClubMenu::WaitForPointerMotion()
{
    bAwaitPointerMotion = FSlateApplication::IsInitialized();
    if (bAwaitPointerMotion) PointerOrigin = FSlateApplication::Get().GetCursorPos();
}

FReply UArcadeClubMenu::NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event)
{
    if (!Event.GetCursorDelta().IsNearlyZero() && ClubPage == EClubPage::Settings && !bCapturing)
    {
        // Make the whole value row hoverable, including the slider and label.
        for (int32 I = 0; I < (SettingsTab == 2 ? 2 : SettingsTab == 1 ? 1 : 0); ++I)
        {
            const FName Name = SettingsTab == 1 ? TEXT("WindowRow") : I == 0 ? TEXT("MasterRow") : TEXT("EffectsRow");
            const UWidget* Row = GetWidgetFromName(Name);
            if (Cursor != I && Row && Row->GetCachedGeometry().IsUnderLocation(Event.GetScreenSpacePosition()))
            {
                Cursor = I;
                Refresh();
                break;
            }
        }
    }
    return Super::NativeOnMouseMove(Geometry, Event);
}

void UArcadeClubMenu::Pointer(EClubControl Command, int32 Item, bool bClick)
{
    if (!Router || !Round || Round->FlowState != EArcadeFlowState::MainMenu) return;
    if (!bClick && bAwaitPointerMotion && PointerOrigin.Equals(FSlateApplication::Get().GetCursorPos(), 0.5)) return;
    if (Item < 0 || Item > 12) return;
    if (bCapturing)
    {
        if (Command == EClubControl::CancelKey && bClick) Router->CancelRebind();
        return;
    }
    using C = EClubControl;
    if (Command == C::Back) { if (bClick) Back(-1); return; }
    switch (ClubPage)
    {
    case EClubPage::Home:
        if (Command != C::Home || Item < 0 || Item > 4) return;
        Cursor = HomeIndex = Item;
        if (bClick) { Confirm(0); return; }
        OnSelectionChanged(INDEX_NONE, Cursor);
        break;
    case EClubPage::Online:
    case EClubPage::Quit:
        if (Command != C::Dismiss && Command != C::Leave) return;
        Cursor = Command == C::Leave ? 1 : 0;
        if (bClick) { Confirm(0); return; }
        break;
    case EClubPage::Local:
        if (!bClick || Item > 1) return;
        if (Command == C::PickSide)
        {
            const int32 Occupant = Side[0] == Item ? 0 : Side[1] == Item ? 1 : -1;
            if (Occupant >= 0) Back(Occupant);
            else Pick(Side[0] == -1 ? 0 : 1, Item);
        }
        if (Command == C::Player)
        {
            if (Side[Item] == -1)
            {
                const int32 DefaultSide = Item == AArcadeBoardRound::DefaultAngelSeat ? 1 : 0;
                Pick(Item, Side[1-Item] == DefaultSide ? 1-DefaultSide : DefaultSide);
            }
            else if (Side[1-Item] < 0) Back(Item);
            else ToggleReady(Item);
        }
        return;
    case EClubPage::Practice:
        if (Item > 1) return;
        if (Command == C::Mode)
        {
            if (IsBusy()) return;
            Cursor = 1;
            if (bClick) { Confirm(0); return; }
        }
        else
        {
            Cursor = 0;
            if (bClick && Command == C::Launch) LaunchGame(Item);
            if (bClick && (Command == C::PrevGame || Command == C::NextGame))
                CycleGame(Item, Command == C::PrevGame ? -1 : 1);
        }
        break;
    case EClubPage::Settings:
        if (Command == C::Tab)
        {
            if (!bClick || Item > 3) return;
            ChangeTab(Item);
        }
        else
        {
            Cursor = Item;
            if (bClick)
            {
                if (Command == C::Quieter || Command == C::PrevWindow) Adjust(-1);
                else if (Command == C::Louder || Command == C::NextWindow) Adjust(1);
                else { Confirm(0); return; }
            }
        }
        break;
    }
    Refresh();
}
