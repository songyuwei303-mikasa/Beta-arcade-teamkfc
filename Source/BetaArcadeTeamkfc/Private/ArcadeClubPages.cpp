#include "ArcadeClubMenu.h"
#include "ArcadeClubSettings.h"
#include "ArcadeMinigameCatalog.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/WidgetSwitcher.h"

namespace
{
FName Field(const TCHAR* Base, int32 I)
{
    return FName(*FString::Printf(TEXT("%s%d"), Base, I));
}


FString GameTitle(const UArcadeMinigameDefinition* Game)
{
    FString Name = Game->DisplayName.IsEmpty() ? Game->GetName() : Game->DisplayName.ToString();
    Name.RemoveFromStart(TEXT("DA_"));
    // Temporary labels only for the two numeric placeholders. Authored titles take precedence.
    if (Name == TEXT("Game3")) return TEXT("Coin Run");
    if (Name == TEXT("Game8")) return TEXT("Block Drop");
    return Name.Contains(TEXT(" ")) ? Name : FName::NameToDisplayString(Name, false);
}
}

int32 UArcadeClubMenu::BindingSlot(int32 Tile)
{
    // Designer order is Action / Up / Back over Left / Down / Right.
    constexpr int32 KeySlots[] = {0, 1, 5, 2, 3, 4};
    return KeySlots[Tile % 6];
}

void UArcadeClubMenu::Visible(FName Name, bool bVisible)
{
    if (UWidget* Widget = GetWidgetFromName(Name))
        Widget->SetVisibility(!bVisible ? ESlateVisibility::Collapsed :
            Widget->IsA<UButton>() ? ESlateVisibility::Visible : ESlateVisibility::SelfHitTestInvisible);
}

void UArcadeClubMenu::Label(FName Name, const FString& Text)
{
    if (auto* Block = Cast<UTextBlock>(GetWidgetFromName(Name)))
        Block->SetText(FText::FromString(Text));
}

FString UArcadeClubMenu::KeyHint(int32 Seat) const
{
    const auto State = Router->GetSeatState(Seat);
    if (!State.bConnected) return TEXT("Disconnected");
    if (State.Source >= EArcadeInputSource::PlayStation1) return TEXT("Stick   /   Cross   /   Circle");
    if (State.Source >= EArcadeInputSource::Gamepad1) return TEXT("Stick   /   A   /   B");
    const int32 Layout = State.Source == EArcadeInputSource::Keyboard1 ? 0 : 1;
    auto Key = [&](int32 BindingIndex) { return Router->GetBinding(Layout, BindingIndex).GetDisplayName().ToString(); };
    const bool Arrows = Router->GetBinding(Layout,1) == EKeys::Up && Router->GetBinding(Layout,2) == EKeys::Left &&
        Router->GetBinding(Layout,3) == EKeys::Down && Router->GetBinding(Layout,4) == EKeys::Right;
    FString Motion = Arrows ? FString(TEXT("Arrows")) : Key(1) + Key(2) + Key(3) + Key(4);
    if (!Arrows && Motion.Len() > 4) Motion = Key(1) + TEXT(" ") + Key(2) + TEXT(" ") + Key(3) + TEXT(" ") + Key(4);
    return Motion + TEXT("   /   ") + Key(0) + TEXT("   /   ") + Key(5);
}

void UArcadeClubMenu::Refresh()
{
    if (!Router || !Prefs) return;
    using C = EClubControl;
    for (UArcadeClubButton* B : Controls)
    {
        switch (B->Command)
        {
        case C::Home: B->PaintSelection(HomeIndex == B->Item, true); break;
        case C::Dismiss: B->PaintSelection(!Cursor); break;
        case C::Leave: B->PaintSelection(Cursor == 1); break;
        case C::Mode: B->PaintSelection(Cursor == 1); break;
        case C::Binding: case C::ResetKeys: case C::ToggleHints: B->PaintSelection(Cursor == B->Item); break;
        case C::Tab:
            B->PaintSelection(SettingsTab == B->Item, true);
            if (Cursor >= 0)
            {
                B->SetRenderScale(FVector2D(1,1));
                if (SettingsTab == B->Item) B->SetBackgroundColor(B->RestColor * 1.5f);
            }
            break;
        case C::Player: if (B->Item >= 0 && B->Item < 2) B->PaintSelection(Ready[B->Item]); break;
        default: break;
        }
    }
    const bool bHints = Prefs->GetShowHints();
    Visible(TEXT("HomeHints"), bHints);
    if (bHints) for (int32 I = 0; I < 2; ++I)
        Label(Field(TEXT("HomeKeys"), I), FString::Printf(TEXT("P%d     %s"), I+1, *KeyHint(I)));
    if (ClubPage == EClubPage::Local) PaintLocal();
    if (ClubPage == EClubPage::Practice) PaintPractice();
    if (ClubPage == EClubPage::Settings) PaintSettings();
    if (auto* B = GetWidgetFromName(TEXT("Back"))) B->SetIsEnabled(!IsBusy());
    Label(TEXT("Notice"), Notice);
}

void UArcadeClubMenu::DeviceChanged(int32 Seat, FArcadeInputState State)
{
    if (Seat >= 0 && Seat <= 1 && !State.bConnected) Ready[Seat] = false;
    Refresh();
}

void UArcadeClubMenu::Pick(int32 Seat, int32 Choice)
{
    Notice.Reset();
    if (Side[1-Seat] == Choice)
    {
        Notice = TEXT("Taken! Tap the other side or go back to release.");
    }
    else if (Side[Seat] != Choice)
    {
        Side[Seat] = Choice;
        Ready[0] = Ready[1] = false;
    }
    Refresh();
}

void UArcadeClubMenu::ToggleReady(int32 Seat)
{
    if (Side[0] < 0 || Side[1] < 0 || !Round) return;
    Notice.Reset();
    Ready[Seat] = !Ready[Seat];
    if (Ready[0] && Ready[1])
    {
        if (Round->SetAngelSeat(Side[0] == 1 ? 0 : 1))
            if (auto* Start = Cast<UButton>(GetWidgetFromName(TEXT("BTN_StartGame"))))
                Start->OnClicked.Broadcast();
        if (Round->FlowState == EArcadeFlowState::Playing) return;
        Ready[0] = Ready[1] = false;
        Notice = Round->LastError.IsEmpty() ? TEXT("Unable to start the match.") : Round->LastError;
    }
    Refresh();
}

void UArcadeClubMenu::PaintLocal()
{
    const bool bBoth = Side[0] >= 0 && Side[1] >= 0;
    Label(TEXT("LocalPrompt"), bBoth ? TEXT("Press confirm\nto start!") : TEXT("Pick a side"));
    Label(TEXT("LocalHint"), bBoth ? TEXT("Both players must be ready") : TEXT("Move left or right"));
    for (int32 I = 0; I < 2; ++I)
    {
        const int32 Choice = Side[I];
        Label(Field(TEXT("PlayerTitle"), I), FString::Printf(TEXT("P%d    %s"), I + 1,
            Choice < 0 ? TEXT("CHOOSE") : Ready[I] ? TEXT("READY!") : Choice == 0 ? TEXT("DEVIL") : TEXT("ANGEL")));
        Label(Field(TEXT("PlayerKeys"), I), Prefs->GetShowHints() ? KeyHint(I) : FString());
        auto* Card = GetWidgetFromName(Field(TEXT("PlayerCard"), I));
        auto* Target = GetWidgetFromName(Field(TEXT("RoleAnchor"), Choice < 0 ? I : Choice + 2));
        if (Target && Card)
            Card->SetRenderTranslation(Target->GetRenderTransform().Translation);
        const bool bLit = (Side[0] == I && Ready[0]) || (Side[1] == I && Ready[1]);
        Visible(Field(TEXT("Spotlight"), I), bLit);
        if (auto* Shade = GetWidgetFromName(Field(TEXT("Shade"), I))) Shade->SetRenderOpacity(bLit ? 0.f : 0.54f);
    }
}

void UArcadeClubMenu::CycleGame(int32 Panel, int32 Step)
{
    if (!Round || Games.IsEmpty() || (bSolo ? IsBusy() : Round->IsPracticing(Panel))) return;
    GameIndex[Panel] = (GameIndex[Panel] + Games.Num() + Step) % Games.Num();
    PracticeStatus[Panel].Reset();
}

void UArcadeClubMenu::LaunchGame(int32 Seat)
{
    const int32 Panel = bSolo ? 0 : Seat;
    if (!Round || !Games.IsValidIndex(GameIndex[Panel]) || (bSolo ? IsBusy() : Round->IsPracticing(Seat))) return;
    if (!Round->SetAngelSeat(bSolo ? Seat : int32(!bAngelOnLeftInPractice))) return;
    if (bSolo) SoloSeat = Seat;
    PracticeStatus[Panel] = TEXT("Loading...");
    Cursor = 0;
    if (!Round->StartPractice(Seat, Games[GameIndex[Panel]], bSolo)) PracticeStatus[Panel] = Round->LastError;
}

void UArcadeClubMenu::PracticeFinished(int32 Seat, FArcadeMinigameResult Result, FString Error)
{
    if (ClubPage != EClubPage::Practice || Seat < 0 || Seat > 1) return;
    const int32 Panel = bSolo ? 0 : Seat;
    FString& Message = PracticeStatus[Panel];
    if (!Error.IsEmpty()) Message = Error;
    else if (Result.Outcome == EArcadeMinigameOutcome::Cancelled) Message = TEXT("Cancelled");
    else if (Result.Outcome != EArcadeMinigameOutcome::Completed) Message = TEXT("Try again!");
    else if (Games.IsValidIndex(GameIndex[Panel]) && Games[GameIndex[Panel]]->Metric == EArcadeRecordMetric::ElapsedSeconds)
        Message = FString::Printf(TEXT("Time   %.2f s"), Result.ElapsedSeconds);
    else Message = FString::Printf(TEXT("Score   %g"), Result.Score);
    Refresh();
}

void UArcadeClubMenu::PaintPractice()
{
    Visible(TEXT("Picker1"), !bSolo);
    Visible(TEXT("Mode"), !IsBusy());
    Label(TEXT("ModeText"), bSolo ? TEXT("<    Solo    >") : TEXT("<    Two players    >"));
    if (auto* P = GetWidgetFromName(TEXT("Picker0"))) P->SetRenderTranslation(FVector2D(bSolo ? 400 : 0, 0));
    Visible(TEXT("ModeHint"), Prefs->GetShowHints() && !IsBusy());
    if (Games.IsEmpty()) { Notice = TEXT("No minigames in the current pool."); return; }
    for (int32 I = 0; I < (bSolo ? 1 : 2); ++I)
    {
        const bool bPlaying = Round && Round->IsPracticing(bSolo ? SoloSeat : I);
        if (auto* P = GetWidgetFromName(Field(TEXT("Picker"), I))) P->SetIsEnabled(!bPlaying);
        const int32 G = GameIndex[I];
        Label(Field(TEXT("Role"), I), bSolo ? FString(TEXT("SOLO   /   ANGEL")) :
            FString::Printf(TEXT("P%d   /   %s"), I + 1, I == int32(!bAngelOnLeftInPractice) ? TEXT("ANGEL") : TEXT("DEVIL")));
        Label(Field(TEXT("Game"), I), GameTitle(Games[G]));
        Label(Field(TEXT("Prev"), I), GameTitle(Games[(G+Games.Num()-1)%Games.Num()]));
        Label(Field(TEXT("Next"), I), GameTitle(Games[(G+1)%Games.Num()]));
        Label(Field(TEXT("GameCount"), I), FString::Printf(TEXT("%02d    /    %02d"), G+1, Games.Num()));
        Label(Field(TEXT("Metric"), I), Games[G]->Metric == EArcadeRecordMetric::ElapsedSeconds ? TEXT("TIME") : TEXT("SCORE"));
        Label(Field(TEXT("GameKeys"), I), Prefs->GetShowHints() ? (bSolo ? TEXT("Either player can start") : KeyHint(I)) : FString());
        Label(Field(TEXT("PracticeResult"), I), PracticeStatus[I]);
    }
}

void UArcadeClubMenu::ChangeTab(int32 Tab)
{
    WaitForPointerMotion();
    SettingsTab = Tab;
    Cursor = -1;
    Notice.Reset();
    if (auto* S = Cast<UWidgetSwitcher>(GetWidgetFromName(TEXT("SettingsPages")))) S->SetActiveWidgetIndex(Tab);
}

void UArcadeClubMenu::Adjust(int32 Step)
{
    if (SettingsTab == 0) Prefs->SetShowHints(!Prefs->GetShowHints());
    if (SettingsTab == 1) Notice = Prefs->SetWindowMode((Prefs->GetWindowMode() + Step + 3) % 3);
    if (SettingsTab == 2) Prefs->SetVolume(Cursor, FMath::Clamp(Prefs->GetVolume(Cursor) + Step, 0, 10));
}
void UArcadeClubMenu::SetVolume(int32 Row, float Value)
{
    if (bUpdatingSliders || SettingsTab != 2 || ClubPage != EClubPage::Settings) return;
    Cursor = Row;
    Prefs->SetVolume(Row, FMath::RoundToInt(Value * 10));
    Refresh();
}
void UArcadeClubMenu::MasterChanged(float Value) { SetVolume(0, Value); }
void UArcadeClubMenu::EffectsChanged(float Value) { SetVolume(1, Value); }

void UArcadeClubMenu::PaintSettings()
{
    const TCHAR* Modes[] = {TEXT("Windowed"), TEXT("Borderless"), TEXT("Fullscreen")};
    Label(TEXT("WindowMode"), Modes[Prefs->GetWindowMode()]);
    Label(TEXT("HintsValue"), Prefs->GetShowHints() ? TEXT("ON") : TEXT("OFF"));
    Visible(TEXT("WindowFocus"), Cursor == 0);
    for (int32 I = 0; I < 2; ++I)
    {
        Visible(Field(TEXT("AudioFocus"), I), Cursor == I);
        Label(Field(TEXT("Level"), I), FString::FromInt(Prefs->GetVolume(I)));
        // UE 5.7 broadcasts OnValueChanged from SetValue too. A view refresh must never move focus.
        if (auto* S = Cast<USlider>(GetWidgetFromName(I ? TEXT("EffectsSlider") : TEXT("MasterSlider"))))
        {
            TGuardValue<bool> Guard(bUpdatingSliders, true);
            const float Fraction = Prefs->GetVolume(I) / 10.f;
            S->SetValue(Fraction);
            S->SetSliderBarColor(FMath::Lerp(FLinearColor(0.22f,0.33f,0.58f), FLinearColor(0.1f,0.9f,0.73f), Fraction));
        }
    }
    Visible(TEXT("CaptureOverlay"), bCapturing);
    if (bCapturing) Label(TEXT("KeyPrompt"), Router->GetRebindMessage());
    if (SettingsTab == 3)
    {
        for (int32 I = 0; I < 12; ++I)
        {
            const FKey Key = Router->GetBinding(I/6, BindingSlot(I));
            Label(Field(TEXT("Key"), I), Key.GetDisplayName().ToString());
        }
    }
}
