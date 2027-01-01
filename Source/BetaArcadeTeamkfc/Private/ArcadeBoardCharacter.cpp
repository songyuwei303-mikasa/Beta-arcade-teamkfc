#include "ArcadeBoardCharacter.h"
#include "ArcadeBoardCell.h"
#include "ArcadeBoardRound.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Animation/BlendSpace1D.h"
#include "Components/SkeletalMeshComponent.h"
#include "EngineUtils.h"
#include "ArcadeInputSubsystem.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UObject/ConstructorHelpers.h"

AArcadeBoardCharacter::AArcadeBoardCharacter()
{
    PrimaryActorTick.bCanEverTick = true;
    AutoPossessPlayer = EAutoReceiveInput::Disabled;
    AutoPossessAI = EAutoPossessAI::Disabled;
    bUseControllerRotationYaw = false;
    GetCapsuleComponent()->InitCapsuleSize(34.f, 88.f);
    auto* Movement = GetCharacterMovement();
    Movement->bRunPhysicsWithNoController = true;
    Movement->MaxWalkSpeed = 400.f;
    Movement->MaxAcceleration = 2400.f;
    Movement->BrakingDecelerationWalking = 2400.f;
    Movement->bOrientRotationToMovement = true;
    Movement->RotationRate = FRotator(0, 720, 0);
    Movement->bEnablePhysicsInteraction = false;

    PlaceholderBody = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlaceholderBody"));
    PlaceholderBody->SetupAttachment(GetRootComponent());
    PlaceholderBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    PlaceholderBody->SetRelativeScale3D(FVector(0.6f, 0.6f, 1.5f));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (Cube.Succeeded()) PlaceholderBody->SetStaticMesh(Cube.Object);

    SeatLabel = CreateDefaultSubobject<UTextRenderComponent>(TEXT("SeatLabel"));
    SeatLabel->SetupAttachment(GetRootComponent());
    SeatLabel->SetAbsolute(false, true, false);
    SeatLabel->SetRelativeLocation(FVector(0, 0, 110));
    SeatLabel->SetHorizontalAlignment(EHTA_Center);
    SeatLabel->SetWorldSize(45.f);
}

void AArcadeBoardCharacter::InitializeSeat(int32 InSeat, float InMovementYaw)
{
    StopBoardMovement();
    LogicalSeat = InSeat >= 0 && InSeat < 2 ? InSeat : INDEX_NONE;
    MovementYaw = InMovementYaw;
    SeatLabel->SetTextRenderColor(LogicalSeat == 0 ? FColor(70, 150, 255) : FColor(255, 150, 40));
    SeatLabel->SetWorldRotation(FRotator(60.f, MovementYaw + 180.f, 0.f));
    SetAngelAppearance(LogicalSeat == AArcadeBoardRound::DefaultAngelSeat);
}

void AArcadeBoardCharacter::SetAngelAppearance(bool bAngel)
{
    bIsAngel = bAngel;
    if (USkeletalMesh* Model = bAngel ? AngelMesh.Get() : DemonMesh.Get())
    {
        USkeletalMeshComponent* Body = GetMesh();
        Body->SetSkeletalMesh(Model);
        if (BoardLocomotion)
            Body->PlayAnimation(BoardLocomotion, true);
    }
    SeatLabel->SetText(FText::FromString(FString::Printf(TEXT("P%d  %s"), LogicalSeat + 1, bAngel ? TEXT("Angel") : TEXT("Devil"))));
    OnAppearanceAssigned(bAngel);
}

void AArcadeBoardCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (BoardLocomotion)
    {
        UAnimSingleNodeInstance* Player = GetMesh()->GetSingleNodeInstance();
        if (Player && Player->GetCurrentAsset() == BoardLocomotion)
        {
            const double MaxSpeed = GetCharacterMovement()->MaxWalkSpeed;
            const double Fraction = MaxSpeed > 0.0 ? FMath::Min(GetVelocity().Size2D() / MaxSpeed, 1.0) : 0.0;
            Player->SetBlendSpacePosition(FVector(100.0 * Fraction, 0.0, 0.0));
        }
    }
    const FRotationMatrix Basis(FRotator(0, MovementYaw, 0));
    AddMovementInput(Basis.GetUnitAxis(EAxis::X), MoveDirection.Y);
    AddMovementInput(Basis.GetUnitAxis(EAxis::Y), MoveDirection.X);
    if (HoldCell.IsValid())
    {
        auto* Input = GetGameInstance() ? GetGameInstance()->GetSubsystem<UArcadeInputSubsystem>() : nullptr;
        if (!bConfirmDown || !Input || Input->GetInputReceiver(LogicalSeat) != this || !HoldCell->ContainsCharacter(this))
        { ResetConfirmHold(); return; }
        HoldElapsed += FMath::Max(0.f, DeltaSeconds);
        HoldProgress = FMath::Clamp(HoldElapsed / FMath::Max(0.1f, ConfirmHoldSeconds), 0.f, 1.f);
        if (HoldProgress >= 1.f)
        {
            auto* Cell = HoldCell.Get();
            ResetConfirmHold(); // Clear before TryInteract switches input receivers.
            if (IsValid(Cell)) Cell->TryInteract(this);
        }
        else OnConfirmHoldProgressChanged(HoldProgress, true);
    }
    else if (HoldProgress > 0.f) ResetConfirmHold();
}

void AArcadeBoardCharacter::ArcadeDirection_Implementation(int32 Seat, FVector2D Direction)
{
    if (Seat != LogicalSeat || LogicalSeat == INDEX_NONE) return;
    MoveDirection = Direction.ContainsNaN() ? FVector2D::ZeroVector : Direction.GetClampedToMaxSize(1.0);
}

void AArcadeBoardCharacter::ArcadeButton_Implementation(int32 Seat, EArcadeInputAction Action, bool bPressed)
{
    if (Seat != LogicalSeat || LogicalSeat == INDEX_NONE) return;
    if (Action == EArcadeInputAction::Confirm)
    {
        if (!bPressed) { bConfirmDown = false; ResetConfirmHold(); return; }
        if (bConfirmDown) return;
        bConfirmDown = true;
    }
    if (Action == EArcadeInputAction::Confirm && bPressed)
    {
        AArcadeBoardCell* Nearest = nullptr;
        double BestDistance = TNumericLimits<double>::Max();
        for (TActorIterator<AArcadeBoardCell> It(GetWorld()); It; ++It)
        {
            if (!It->ContainsCharacter(this)) continue;
            const double Distance = FVector::DistSquared(GetActorLocation(), It->GetActorLocation());
            if (Distance < BestDistance || (Distance == BestDistance && Nearest && It->GetPathName() < Nearest->GetPathName()))
            { Nearest = *It; BestDistance = Distance; }
        }
        if (Nearest)
        {
            HoldCell = Nearest;
            HoldElapsed = HoldProgress = 0.f;
            OnConfirmHoldProgressChanged(0.f, true);
        }
        return;
    }
    OnBoardButton(Seat, Action, bPressed);
}

void AArcadeBoardCharacter::StopBoardMovement()
{
    bConfirmDown = false;
    ResetConfirmHold();
    MoveDirection = FVector2D::ZeroVector;
    ConsumeMovementInputVector();
    GetCharacterMovement()->StopMovementImmediately();
}

void AArcadeBoardCharacter::ArcadeInputCancelled_Implementation(int32 Seat)
{
    if (Seat != LogicalSeat || LogicalSeat == INDEX_NONE) return;
    StopBoardMovement();
    OnBoardInputCancelled(Seat);
}

void AArcadeBoardCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (auto* GI = GetGameInstance())
        if (auto* Input = GI->GetSubsystem<UArcadeInputSubsystem>(); Input && LogicalSeat != INDEX_NONE && Input->GetInputReceiver(LogicalSeat) == this)
            Input->SetInputReceiver(LogicalSeat, nullptr);
    StopBoardMovement();
    Super::EndPlay(EndPlayReason);
}

void AArcadeBoardCharacter::ResetConfirmHold()
{
    const bool bWasActive = HoldCell.IsValid() || HoldProgress > 0.f;
    HoldCell.Reset();
    HoldElapsed = HoldProgress = 0.f;
    if (bWasActive) OnConfirmHoldProgressChanged(0.f, false);
}
