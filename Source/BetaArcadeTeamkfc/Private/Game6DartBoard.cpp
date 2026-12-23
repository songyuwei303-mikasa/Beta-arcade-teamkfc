#include "Game6DartBoard.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"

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

void AGame6DartBoard::ResetForRun()
{
    if (!bHasRestRotation)
    {
        RestRotation = RotationPivot->GetRelativeRotation().Quaternion();
        bHasRestRotation = true;
    }
    RotationPivot->SetRelativeRotation(RestRotation);
    TurnIndex = PreviousQuarter = Step = 0;
    Random.GenerateNewSeed();
}

void AGame6DartBoard::UpdateFromClock(double Elapsed)
{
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
