#include "Game6DartBoard.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

AGame6DartBoard::AGame6DartBoard()
{
    PrimaryActorTick.bCanEverTick = false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

    auto Anchor = [this](FName Name, USceneComponent* Parent)
    {
        auto* Component = CreateDefaultSubobject<USceneComponent>(Name);
        Component->SetupAttachment(Parent);
        Component->SetMobility(EComponentMobility::Movable);
        return Component;
    };
    auto Mesh = [this](FName Name, USceneComponent* Parent)
    {
        auto* Component = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Component->SetupAttachment(Parent);
        Component->SetMobility(EComponentMobility::Movable);
        Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Component->SetGenerateOverlapEvents(false);
        Component->SetCanEverAffectNavigation(false);
        return Component;
    };

    RotationPivot = Anchor(TEXT("RotationPivot"), RootComponent);
    CrossHorizontal = Mesh(TEXT("CrossHorizontal"), RotationPivot);
    CrossVertical = Mesh(TEXT("CrossVertical"), RotationPivot);

    RingW = Anchor(TEXT("RingW"), RotationPivot);
    RimW = Mesh(TEXT("RimW"), RingW);
    CrosshairW = Mesh(TEXT("CrosshairW"), RingW);
    SpawnPointW = Anchor(TEXT("SpawnPointW"), RingW);
    EffectPointW = Anchor(TEXT("EffectPointW"), RingW);
    PreviewW = Mesh(TEXT("PreviewW"), SpawnPointW);

    RingD = Anchor(TEXT("RingD"), RotationPivot);
    RimD = Mesh(TEXT("RimD"), RingD);
    CrosshairD = Mesh(TEXT("CrosshairD"), RingD);
    SpawnPointD = Anchor(TEXT("SpawnPointD"), RingD);
    EffectPointD = Anchor(TEXT("EffectPointD"), RingD);
    PreviewD = Mesh(TEXT("PreviewD"), SpawnPointD);

    RingS = Anchor(TEXT("RingS"), RotationPivot);
    RimS = Mesh(TEXT("RimS"), RingS);
    CrosshairS = Mesh(TEXT("CrosshairS"), RingS);
    SpawnPointS = Anchor(TEXT("SpawnPointS"), RingS);
    EffectPointS = Anchor(TEXT("EffectPointS"), RingS);
    PreviewS = Mesh(TEXT("PreviewS"), SpawnPointS);

    RingA = Anchor(TEXT("RingA"), RotationPivot);
    RimA = Mesh(TEXT("RimA"), RingA);
    CrosshairA = Mesh(TEXT("CrosshairA"), RingA);
    SpawnPointA = Anchor(TEXT("SpawnPointA"), RingA);
    EffectPointA = Anchor(TEXT("EffectPointA"), RingA);
    PreviewA = Mesh(TEXT("PreviewA"), SpawnPointA);
}

void AGame6DartBoard::BeginPlay()
{
    Super::BeginPlay();
    ClearItems();
}

bool AGame6DartBoard::ResetForRun(double RoundSeconds)
{
    ClearItems();
    Clock = NextTargetTime = 0;
    BombsSpawned = 0;
    if (!IsValid(TargetMesh) || (BombCount > 0 && (!IsValid(BombMeshA) || !IsValid(BombMeshB))))
    {
        UE_LOG(LogTemp, Warning, TEXT("[Game6Dart] Assign Target Mesh and both Bomb Mesh slots on %s."), *GetName());
        return false;
    }
    RoundLength = FMath::Max(0.1, RoundSeconds);
    SpawnRandom.GenerateNewSeed();
    PlanBombs();
    if (!bHasRestRotation)
    {
        RestRotation = RotationPivot->GetRelativeRotation().Quaternion();
        bHasRestRotation = true;
    }
    RotationPivot->SetRelativeRotation(RestRotation);
    TurnIndex = PreviousQuarter = Step = 0;
    Random.GenerateNewSeed();
    return true;
}

void AGame6DartBoard::UpdateFromClock(double Elapsed)
{
    if (RoundLength <= 0 || !FMath::IsFinite(Elapsed) || Elapsed < Clock) return;
    if (Elapsed >= RoundLength)
    {
        ClearItems();
        return;
    }
    Clock = Elapsed;
    UpdateItems(Elapsed);

    const double Interval = FMath::Max(0.1, double(TurnInterval));
    const double Duration = FMath::Clamp(double(TurnDuration), 0.01, Interval);
    const int32 Index = FMath::FloorToInt(Elapsed / Interval);
    if (Index <= 0) return;

    // Choose once per boundary, including any missed during a slow frame.
    while (TurnIndex < Index)
    {
        PreviousQuarter = (PreviousQuarter + Step + 4) % 4;
        const bool bClockwise = TurnDirection == EDartTurnDirection::Clockwise ||
            (TurnDirection == EDartTurnDirection::Random && Random.RandRange(0, 1) == 1);
        Step = bClockwise ? 1 : -1;
        ++TurnIndex;
    }

    // Evaluate from the stored rest pose so that a full revolution has no accumulated error.
    const double T = FMath::Clamp((Elapsed - Index * Interval) / Duration, 0.0, 1.0);
    const double Ease = T * T * (3.0 - 2.0 * T);
    const double Radians = (PreviousQuarter + Step * Ease) * (UE_DOUBLE_PI / 2.0);
    RotationPivot->SetRelativeRotation(RestRotation * FQuat(FVector::ForwardVector, Radians));
}

UStaticMeshComponent* AGame6DartBoard::DisplayFor(int32 Index) const
{
    UStaticMeshComponent* const Displays[] = { PreviewW, PreviewD, PreviewS, PreviewA };
    return Displays[Index];
}

EDartItem AGame6DartBoard::GetItem(EDartRing Ring) const
{
    const int32 Index = static_cast<int32>(Ring);
    return Index < RingCount ? Slots[Index].Item : EDartItem::Empty;
}

bool AGame6DartBoard::IsQuickTarget(EDartRing Ring) const
{
    return GetItem(Ring) == EDartItem::Target &&
        Clock - Slots[static_cast<int32>(Ring)].SpawnedAt <= QuickHitWindow;
}

void AGame6DartBoard::ClearItems()
{
    RoundLength = 0;
    BombTimes.Reset();
    for (int32 I = 0; I < RingCount; ++I)
    {
        Slots[I] = {};
        if (UStaticMeshComponent* View = DisplayFor(I); IsValid(View))
        {
            View->SetVisibility(false);
            View->SetStaticMesh(nullptr);
        }
    }
}

void AGame6DartBoard::PlanBombs()
{
    // Spread the quota over the whole round. Each window can fit up to four
    // simultaneous bombs and reserves the full lifespan before its end.
    BombSeconds = FMath::Clamp(double(BombLifetime), 0.05, RoundLength);
    const int32 Requested = FMath::Clamp(BombCount, 0, 64);
    if (Requested == 0) return;
    const int32 Windows = FMath::Clamp(FMath::FloorToInt(RoundLength / BombSeconds), 1, Requested);
    const int32 Count = FMath::Min(Requested, RingCount * Windows);
    if (Count < Requested)
    {
        UE_LOG(LogTemp, Warning, TEXT("[Game6Dart] Only %d of %d bombs fit. Increase round time or shorten bomb lifetime."), Count, Requested);
    }
    const double Width = RoundLength / Windows;
    const double Slack = FMath::Max(0.0, Width - BombSeconds);
    for (int32 I = 0; I < Count; ++I)
    {
        const int32 Window = (I * Windows) / Count;
        BombTimes.Add(Window * Width + Slack * SpawnRandom.FRandRange(0.2f, 0.95f));
    }
    BombTimes.Sort();
}

bool AGame6DartBoard::CanFitTarget(double Until) const
{
    // A target may only take a ring if every scheduled bomb during its
    // lifetime still has a place. Never evict an item that is already visible.
    for (int32 I = BombsSpawned; I < BombTimes.Num() && BombTimes[I] < Until; ++I)
    {
        const double At = BombTimes[I];
        int32 Busy = 0;
        for (const FSlot& Slot : Slots)
            if (Slot.Item != EDartItem::Empty && Slot.ExpiresAt > At) ++Busy;
        for (int32 J = I; J >= BombsSpawned && BombTimes[J] + BombSeconds > At; --J)
            ++Busy;
        if (Busy >= RingCount) return false;
    }
    return true;
}

void AGame6DartBoard::ExpireItems(double Time)
{
    for (int32 I = 0; I < RingCount; ++I)
    {
        FSlot& Slot = Slots[I];
        if (Slot.Item == EDartItem::Empty || Time < Slot.ExpiresAt) continue;
        Slot.Item = EDartItem::Empty;
        DisplayFor(I)->SetVisibility(false);
    }
}

void AGame6DartBoard::ShowItem(int32 Index, EDartItem Item, double Time, double Lifetime)
{
    UStaticMesh* Mesh = Item == EDartItem::Target ? TargetMesh.Get() :
        (Item == EDartItem::BombA ? BombMeshA.Get() : BombMeshB.Get());
    const FTransform& Offset = Item == EDartItem::Target ? TargetOffset :
        (Item == EDartItem::BombA ? BombAOffset : BombBOffset);
    UStaticMeshComponent* View = DisplayFor(Index);
    // Imported mesh origins can be far from their visual centers. Correct the
    // pivot after applying per-item scale/rotation, in SpawnPoint local space.
    FTransform Local = Offset;
    Local.AddToTranslation(-Offset.TransformVector(Mesh->GetBounds().Origin));
    View->EmptyOverrideMaterials();
    View->SetStaticMesh(Mesh);
    View->SetRelativeTransform(Local);
    View->SetHiddenInGame(false);
    View->SetVisibility(true);
    Slots[Index] = { Item, Time, Time + Lifetime };
}

void AGame6DartBoard::UpdateItems(double Elapsed)
{
    // Resolve deadlines in session time, not in frame counts. A bomb takes
    // priority over a target with the same timestamp.
    for (;;)
    {
        const bool bBomb = BombTimes.IsValidIndex(BombsSpawned) && BombTimes[BombsSpawned] <= NextTargetTime;
        const double Time = bBomb ? BombTimes[BombsSpawned] : NextTargetTime;
        if (Time > Elapsed) break;
        ExpireItems(Time);

        int32 Free[RingCount], Count = 0;
        for (int32 I = 0; I < RingCount; ++I)
            if (Slots[I].Item == EDartItem::Empty) Free[Count++] = I;

        if (bBomb)
        {
            if (!ensure(Count > 0)) break;
            const EDartItem Kind = SpawnRandom.FRand() < 0.5f ? EDartItem::BombA : EDartItem::BombB;
            ShowItem(Free[SpawnRandom.RandRange(0, Count - 1)], Kind, Time, BombSeconds);
            ++BombsSpawned;
        }
        else
        {
            NextTargetTime += FMath::Max(0.05, double(TargetSpawnInterval));
            const double Lifetime = FMath::Max(0.05, double(TargetLifetime));
            if (Count == 0 || !CanFitTarget(Time + Lifetime)) continue;
            // Leave a visible gap when possible, instead of replacing a target
            // on the exact frame it disappears on that same ring.
            int32 Preferred = 0;
            for (int32 I = 0; I < Count; ++I)
            {
                if (Time == 0 || Slots[Free[I]].ExpiresAt < Time)
                {
                    if (Preferred != I) Swap(Free[Preferred], Free[I]);
                    ++Preferred;
                }
            }
            ShowItem(Free[SpawnRandom.RandRange(0, (Preferred ? Preferred : Count) - 1)], EDartItem::Target, Time, Lifetime);
        }
    }
    ExpireItems(Elapsed);
}
