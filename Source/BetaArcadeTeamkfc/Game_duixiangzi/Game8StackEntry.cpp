#include "Game8StackEntry.h"
#include "Game8StackWidget.h"
#include "ArcadeInputSubsystem.h"
#include "Camera/CameraComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogGame8Stack, Log, All);

AGame8StackEntry::AGame8StackEntry()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    MinigameWidgetClass = UGame8StackWidget::StaticClass();
    Mover = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MovingChest"));
    Mover->SetupAttachment(GetRootComponent());
    Mover->SetMobility(EComponentMobility::Movable);
    Mover->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mover->SetGenerateOverlapEvents(false);
    Mover->SetCanEverAffectNavigation(false);

    LandingGhost = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LandingGhost"));
    LandingGhost->SetupAttachment(GetRootComponent());
    LandingGhost->SetMobility(EComponentMobility::Movable);
    LandingGhost->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    LandingGhost->SetGenerateOverlapEvents(false);
    LandingGhost->SetCanEverAffectNavigation(false);
    LandingGhost->SetCastShadow(false);
    LandingGhost->bDisallowNanite = true; // The prototype landing material is translucent.
    LandingGhost->SetVisibility(false);
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> LandingMaterial(
        TEXT("/Game/Fan/Game8/Material/M_Game8Landing.M_Game8Landing"));
    if (LandingMaterial.Succeeded()) LandingGhost->SetMaterial(0, LandingMaterial.Object);
}

bool AGame8StackEntry::ReadLevel()
{
    TArray<UStaticMeshComponent*> Chests;
    for (AActor* Actor : GetLevel()->Actors)
    {
        if (!IsValid(Actor)) continue;
        if (!StageLight) StageLight = Actor->FindComponentByClass<URectLightComponent>();
        if (auto* MeshActor = Cast<AStaticMeshActor>(Actor))
        {
            auto* Mesh = MeshActor->GetStaticMeshComponent();
            if (Mesh && Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetFName() == TEXT("SM_chest"))
                Chests.Add(Mesh);
        }
    }
    View = GetMinigameCamera();
    if (!IsValid(View) || View->GetOwner() != CameraSourceActor || Chests.Num() != 7) return false;
    const FVector Right = View->GetRightVector();
    Chests.Sort([Right](const UStaticMeshComponent& A, const UStaticMeshComponent& B)
    {
        return FVector::DotProduct(A.GetComponentLocation() - B.GetComponentLocation(), Right) < 0;
    });
    Bases.Reset();
    for (auto* Chest : Chests) Bases.Add(Chest->GetComponentLocation());
    auto* Source = Chests[3];
    Template = Source->GetComponentTransform();
    SetActorLocation(Template.GetLocation());
    RowHeight = Source->Bounds.BoxExtent.Z * 2.0;
    if (RowHeight <= 0) return false;
    Mover->SetStaticMesh(Source->GetStaticMesh());
    for (int32 I = 0; I < Source->GetNumMaterials(); ++I) Mover->SetMaterial(I, Source->GetMaterial(I));
    LandingGhost->SetStaticMesh(Source->GetStaticMesh());
    for (int32 I = 1; I < Source->GetNumMaterials(); ++I) LandingGhost->SetMaterial(I, LandingGhost->GetMaterial(0));
    if (StageLight)
    {
        InitialLight = StageLight->GetComponentLocation();
        StageLight->SetMobility(EComponentMobility::Movable);
    }
    InitialCamera = View->GetComponentLocation();
    return true;
}

void AGame8StackEntry::OnPrepare_Implementation(UArcadeMinigameSession* Run)
{
    if (!IsValid(Run) || Run != GetSession()) return;
    if (Scroll > 0)
    {
        if (IsValid(View)) View->SetWorldLocation(InitialCamera);
        if (IsValid(StageLight)) StageLight->SetWorldLocation(InitialLight);
    }
    if (!ReadLevel())
    {
        UE_LOG(LogGame8Stack, Error, TEXT("L_Game8Final needs its camera and seven SM_chest foundation meshes."));
        Run->Cancel();
        return;
    }
    for (UStaticMeshComponent* Box : Stack) if (IsValid(Box)) Box->DestroyComponent();
    Stack.Reset();
    Score = BoxesUsed = Highest = 0;
    Scroll = FromRow = ToRow = ScrollStart = 0;
    DropStart = -1;
    bHeld = false;
    Round.Reset(Bases.Num(), RoundSeconds, StartSpeed, SpeedPerPoint, MaxSpeed,
        FMath::Max(0.1f, RespawnDelay), PointsPerLayer);
    UpdateRound(0);
    if (Run->MarkReady()) SetActorTickEnabled(true);
    else Run->Cancel();
}

int32 AGame8StackEntry::GetColumnHeight(int32 Column) const
{
    return Round.Heights.IsValidIndex(Column) ? Round.Heights[Column] : 0;
}

bool AGame8StackEntry::BeatsRecord(int32 RecordScore, int32 RecordBoxes) const
{
    return Round.Beats(RecordScore, RecordBoxes);
}

FTransform AGame8StackEntry::SlotTransform(int32 Column, double Row) const
{
    FTransform Pose = Template;
    Pose.SetLocation(Bases[Column] + FVector::UpVector * (RowHeight * Row));
    return Pose;
}

void AGame8StackEntry::UpdateDrop(double Time)
{
    if (DropStart < 0) return;
    const double Duration = FMath::Clamp(RespawnDelay, .1f, .2f);
    const double T = Round.IsOver(Time) ? 1.0 : FMath::Clamp((Time - DropStart) / Duration, 0.0, 1.0);
    for (int32 I = 0; I < Stack.Num(); ++I)
    {
        if (!IsValid(Stack[I])) continue;
        const double Row = 1 + I / Bases.Num() + (1.0 - T*T);
        Stack[I]->SetWorldLocation(SlotTransform(I % Bases.Num(), Row).GetLocation());
    }
    if (T >= 1.0) DropStart = -1;
}

bool AGame8StackEntry::PlaceChest()
{
    auto* Run = GetSession();
    if (!IsValid(Run) || Run->State != EArcadeMinigameState::Running) return false;
    const double Time = Run->GetElapsedSeconds();
    bool bCleared = false;
    const int32 Column = Round.Place(Time, &bCleared);
    if (Column == INDEX_NONE) return false;
    UpdateDrop(Time);
    if (bCleared)
    {
        // The final box fills an empty column and disappears with the first row.
        for (int32 I = 0; I < Bases.Num(); ++I)
            if (IsValid(Stack[I])) Stack[I]->DestroyComponent();
        Stack.RemoveAt(0, Bases.Num(), EAllowShrinking::No);
        DropStart = Stack.IsEmpty() ? -1.0 : Time;
    }
    else
    {
        const int32 Row = Round.Heights[Column];
        const FTransform Placed = SlotTransform(Column, Row);
        auto* Box = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
        Box->SetMobility(EComponentMobility::Movable);
        Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Box->SetGenerateOverlapEvents(false);
        Box->SetCanEverAffectNavigation(false);
        Box->SetStaticMesh(Mover->GetStaticMesh());
        for (int32 I = 0; I < Mover->GetNumMaterials(); ++I) Box->SetMaterial(I, Mover->GetMaterial(I));
        Box->SetupAttachment(GetRootComponent());
        Box->SetRelativeTransform(Placed.GetRelativeTransform(GetActorTransform()));
        Box->RegisterComponent();
        if (Stack.Num() < Row * Bases.Num()) Stack.SetNum(Row * Bases.Num());
        Stack[(Row - 1) * Bases.Num() + Column] = Box;
    }
    Mover->SetVisibility(false);
    LandingGhost->SetVisibility(false);
    Score = Round.Score;
    BoxesUsed = Round.BoxesUsed;
    Highest = Round.Highest;
    // Reserve one row between the moving box and the highest possible landing.
    const int32 Goal = FMath::Max(0, Round.CurrentHighest + 1 - FMath::Clamp(FollowAfterRows,1,3));
    if (Goal != ToRow)
    {
        ScrollStart = Time;
        FromRow = Scroll;
        ToRow = Goal;
    }
    UE_LOG(LogGame8Stack, Verbose, TEXT("Placed column=%d height=%d score=%d boxes=%d speed=%.2f"),
        Column, Round.Heights[Column], Score, BoxesUsed, Round.Speed());
    return true;
}

void AGame8StackEntry::UpdateRound(double Time)
{
    UpdateDrop(Time);
    // Keep the original lens and framing. Only follow the tower along the vertical axis.
    const double T = Round.IsOver(Time) ? 1.0 :
        FMath::Clamp((Time - ScrollStart) / FMath::Clamp(RespawnDelay, .1f, .25f), 0.0, 1.0);
    const double PreviousScroll = Scroll;
    Scroll = FMath::Lerp(FromRow, ToRow, T*T*(3-2*T));
    if (Scroll != PreviousScroll)
    {
        const FVector Shift = FVector::UpVector * (Scroll * RowHeight);
        View->SetWorldLocation(InitialCamera + Shift);
        // Without the existing light following, boxes above its height become completely black.
        if (IsValid(StageLight)) StageLight->SetWorldLocation(InitialLight + Shift);
    }
    const int32 Column = Round.LandingColumn(Time);
    Mover->SetVisibility(Column != INDEX_NONE);
    LandingGhost->SetVisibility(Column != INDEX_NONE);
    if (Column != INDEX_NONE)
    {
        LandingGhost->SetWorldTransform(SlotTransform(Column, Round.Heights[Column] + 1));
        const double Position = Round.ColumnAt(Time);
        const int32 Left = FMath::FloorToInt32(Position);
        const int32 Right = FMath::Min(Left + 1, Bases.Num()-1);
        FTransform Pose = Template;
        const FVector Anchor = FMath::Lerp(Bases[Left], Bases[Right], Position - Left);
        Pose.SetLocation(Anchor + FVector::UpVector * ((4.0 + Scroll) * RowHeight));
        Mover->SetWorldTransform(Pose);
    }
    if (auto* HUD = Cast<UGame8StackWidget>(GetMinigameWidget()))
        HUD->Present(FMath::CeilToInt32(FMath::Max(0.0, Round.Duration-Time)), Score, BoxesUsed);
}

void AGame8StackEntry::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* Run = GetSession();
    if (!IsValid(Run))
    {
        Mover->SetVisibility(false);
        LandingGhost->SetVisibility(false);
        SetActorTickEnabled(false);
        return;
    }
    if (Run->State != EArcadeMinigameState::Running) return;
    if (!IsValid(View)) { Run->Cancel(); return; }
    const double Time = Run->GetElapsedSeconds();
    if (Round.IsOver(Time))
    {
        UpdateRound(Round.Duration);
        SetActorTickEnabled(false);
        UE_LOG(LogGame8Stack, Log, TEXT("Finished score=%d highest=%d boxes=%d"), Score, Highest, BoxesUsed);
        Run->Finish(Score);
        return;
    }
    const bool Confirm = Run->bConfirmHeld && !bHeld;
    bHeld = Run->bConfirmHeld;
    bool Shortcut = false;
    if (auto* PC = GetWorld()->GetFirstPlayerController())
    {
        // Two streamed instances share one player controller. Respect logical keyboard assignments.
        const bool Standalone = GetLevel() == GetWorld()->PersistentLevel;
        const auto* Input = GetGameInstance()->GetSubsystem<UArcadeInputSubsystem>();
        if (Input && Input->GetInputReceiver(Run->Seat) == Run)
        {
            const auto Source = Input->GetSeatState(Run->Seat).Source;
            Shortcut = ((Standalone || Source == EArcadeInputSource::Keyboard1) && PC->WasInputKeyJustPressed(EKeys::F)) ||
                ((Standalone || Source == EArcadeInputSource::Keyboard2) &&
                    (PC->WasInputKeyJustPressed(EKeys::One) || PC->WasInputKeyJustPressed(EKeys::NumPadOne)));
        }
    }
    if (Confirm || Shortcut) PlaceChest();
    UpdateRound(Time);
}
