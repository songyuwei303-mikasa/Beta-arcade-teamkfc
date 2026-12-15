#include "ArcadeGame6Preview.h"
#include "ArcadeGame6Entry.h"
#include "ArcadeGame6Widget.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Widgets/SViewport.h"

class FGame6PreviewInput final : public IInputProcessor
{
public:
    FGame6PreviewInput(AArcadeGame6Entry* InEntry, UUserWidget* InUI) : Entry(InEntry), UI(InUI) {}

    virtual void Tick(float, FSlateApplication& App, TSharedRef<ICursor>) override
    {
        if (Held && !HasFocus(App)) ClearKeys();
    }

    virtual bool HandleKeyDownEvent(FSlateApplication& App, const FKeyEvent& Event) override
    { return Handle(App, Event, true); }

    virtual bool HandleKeyUpEvent(FSlateApplication& App, const FKeyEvent& Event) override
    { return Handle(App, Event, false); }

private:
    bool HasFocus(FSlateApplication& App) const
    {
        auto* World = Entry.IsValid() ? Entry->GetWorld() : nullptr;
        auto* Client = World ? World->GetGameViewport() : nullptr;
        const auto View = Client ? Client->GetGameViewportWidget() : nullptr;
        return App.IsActive() && View && (View->HasKeyboardFocus() || View->HasFocusedDescendants());
    }

    void ClearKeys()
    {
        Held = 0;
        if (Entry.IsValid() && Entry->IsPlaying()) Entry->SetInputMask(0, bArrows);
    }

    bool Handle(FSlateApplication& App, const FKeyEvent& Event, bool bDown)
    {
        if (!HasFocus(App)) return false;
        const FKey Key = Event.GetKey();
        if (Key == EKeys::R)
        {
            if (bDown && !Event.IsRepeat() && !Entry->IsPlaying() && UI.IsValid())
            {
                Held = 0;
                Entry->StartGame(UI.Get(), bArrows);
            }
            return true;
        }
        // Keep physical keys independent so releasing W while Up is held never fires twice.
        static const FKey Keys[] = { EKeys::W, EKeys::D, EKeys::S, EKeys::A,
                                     EKeys::Up, EKeys::Right, EKeys::Down, EKeys::Left };
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Keys); ++Index)
        {
            if (Key != Keys[Index]) continue;
            if (Event.IsRepeat() || !Entry->IsPlaying()) return true;
            if (bDown) { Held |= 1 << Index; bArrows = Index >= 4; }
            else Held &= ~(1 << Index);
            Entry->SetInputMask((Held & 15) | (Held >> 4), bArrows);
            return true;
        }
        return false;
    }

    TWeakObjectPtr<AArcadeGame6Entry> Entry;
    TWeakObjectPtr<UUserWidget> UI;
    uint8 Held = 0;
    bool bArrows = false;
};

AArcadeGame6Preview::AArcadeGame6Preview()
{
    DefaultPawnClass = nullptr;
}

void AArcadeGame6Preview::StartPlay()
{
    Super::StartPlay();
    auto* PC = GetWorld()->GetFirstPlayerController();
    if (GameUI || !PC || !PC->IsLocalController() || !FSlateApplication::IsInitialized()) return;
    TActorIterator<AArcadeGame6Entry> It(GetWorld());
    AArcadeGame6Entry* Found = It ? *It : nullptr;
    if (It) ++It;
    if (!Found || It)
    {
        UE_LOG(LogTemp, Error, TEXT("Game 6 preview requires exactly one ArcadeGame6Entry in the level."));
        return;
    }
    Entry = Found;
    PC->SetViewTarget(Entry);
    PC->SetInputMode(FInputModeGameOnly());
    GameUI = CreateWidget<UArcadeGame6Widget>(PC, UArcadeGame6Widget::StaticClass());
    if (!ensure(IsValid(GameUI))) return;
    GameUI->SetVisibility(ESlateVisibility::HitTestInvisible);
    GameUI->AddToViewport();
    PreviewInput = MakeShared<FGame6PreviewInput>(Entry.Get(), GameUI.Get());
    FSlateApplication::Get().RegisterInputPreProcessor(PreviewInput, 0);
    Entry->StartGame(GameUI, false);
}

void AArcadeGame6Preview::EndPlay(const EEndPlayReason::Type Reason)
{
    if (PreviewInput && FSlateApplication::IsInitialized())
        FSlateApplication::Get().UnregisterInputPreProcessor(PreviewInput);
    PreviewInput.Reset();
    if (IsValid(Entry)) Entry->StopGame();
    if (IsValid(GameUI)) GameUI->RemoveFromParent();
    Super::EndPlay(Reason);
}
