#include "Game6DartGun.h"
#include "Game6DartBullet.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"

AGame6DartGun::AGame6DartGun()
{
    PrimaryActorTick.bCanEverTick = false;

    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
    AimPivot = CreateDefaultSubobject<USceneComponent>(TEXT("AimPivot"));
    AimPivot->SetupAttachment(RootComponent);
    RecoilPivot = CreateDefaultSubobject<USceneComponent>(TEXT("RecoilPivot"));
    RecoilPivot->SetupAttachment(AimPivot);

    GunMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GunMesh"));
    GunMesh->SetupAttachment(RecoilPivot);
    GunMesh->SetMobility(EComponentMobility::Movable);
    GunMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    GunMesh->SetGenerateOverlapEvents(false);
    GunMesh->SetCanEverAffectNavigation(false);

    MuzzlePoint = CreateDefaultSubobject<USceneComponent>(TEXT("MuzzlePoint"));
    MuzzlePoint->SetupAttachment(GunMesh);
    MuzzlePoint->SetRelativeLocation(FVector(100, 0, 0));
}

void AGame6DartGun::BeginPlay()
{
    Super::BeginPlay();
    RestRotation = AimPivot->GetRelativeRotation().Quaternion();
    RestLocation = RecoilPivot->GetRelativeLocation();

    // Use the two authored points, not the origin or axes of the imported mesh.
    FVector Forward = MuzzlePoint->GetComponentLocation() - AimPivot->GetComponentLocation();
    if (!Forward.Normalize()) Forward = AimPivot->GetForwardVector();
    RestForward = GetActorQuat().UnrotateVector(Forward);
    RecoilAxis = AimPivot->GetComponentTransform().InverseTransformVector(Forward);
}

void AGame6DartGun::ResetPose()
{
    if (!bAnimating) return;
    bAnimating = false;
    TrackedPoint.Reset();
    AimPivot->SetRelativeRotation(RestRotation);
    RecoilPivot->SetRelativeLocation(RestLocation);
}

FQuat AGame6DartGun::RotationForDirection(const FVector& WorldDirection) const
{
    if (WorldDirection.IsNearlyZero()) return RestRotation;
    const FVector LocalDirection = GetActorQuat().UnrotateVector(WorldDirection.GetSafeNormal());
    return FQuat::FindBetweenNormals(RestForward, LocalDirection) * RestRotation;
}

double AGame6DartGun::PlayShot(USceneComponent* AimPoint, double Elapsed, double StunUntil)
{
    if (!IsValid(AimPoint)) return Elapsed;

    // A second key can interrupt a turn or the return stroke without snapping to idle.
    UpdateFromClock(Elapsed);
    StartRotation = AimPivot->GetRelativeRotation().Quaternion();
    StartLocation = RecoilPivot->GetRelativeLocation();
    TrackedPoint = AimPoint;
    ShotTime = Elapsed;
    StunTime = FMath::Max(0.0, StunUntil - Elapsed);
    AimTime = StunTime > 0 && StunDropAngle > 0 ? FMath::Min<double>(AimDuration, StunTime * 0.2) : AimDuration;
    bAnimating = true;
    UpdateFromClock(Elapsed);
    return ShotTime + AimTime;
}

AGame6DartBullet* AGame6DartGun::FireBullet(const FVector& Destination, double Elapsed)
{
    if (!BulletClass || !IsValid(MuzzlePoint) || !GetWorld()) return nullptr;
    const FVector Origin = MuzzlePoint->GetComponentLocation();
    FActorSpawnParameters Params;
    Params.Owner = this;
    Params.OverrideLevel = GetLevel();
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Bullet = GetWorld()->SpawnActor<AGame6DartBullet>(BulletClass, Origin, (Destination - Origin).Rotation(), Params);
    if (!IsValid(Bullet)) return nullptr;
    Bullet->Launch(Elapsed);
    return Bullet;
}

void AGame6DartGun::UpdateFromClock(double Elapsed)
{
    if (!bAnimating) return;
    const double Age = FMath::Max(0.0, Elapsed - ShotTime);
    const bool bDrop = StunTime > 0 && StunDropAngle > 0;
    // Fit both transitions inside even a short designer-configured stun.
    const double Aim = AimTime;
    const double HoldEnd = bDrop ? FMath::Min(Aim + ReturnDelay, StunTime * 0.5) : Aim + ReturnDelay;
    const double Return = bDrop ? FMath::Min<double>(ReturnDuration, StunTime * 0.25) : ReturnDuration;
    const double ReturnStart = bDrop ? StunTime - Return : HoldEnd;
    const double End = bDrop ? StunTime : FMath::Max(ReturnStart + Return, Aim + RecoilRecoveryTime);
    if (Age >= End || !TrackedPoint.IsValid())
    {
        ResetPose();
        return;
    }

    const auto Ease = [](double Time, double Duration)
    {
        return Duration > 0 ? FMath::SmoothStep(0.0, Duration, Time) : 1.0;
    };
    const double Turn = Ease(Age, Aim);
    const FVector Direction = TrackedPoint->GetComponentLocation() - AimPivot->GetComponentLocation();
    FQuat Pose = FQuat::Slerp(StartRotation, RotationForDirection(Direction), Turn);
    if (bDrop && Age >= HoldEnd)
    {
        FRotator Down = GetActorQuat().RotateVector(RestForward).Rotation();
        Down.Pitch = FMath::Max(-90.0, Down.Pitch - StunDropAngle);
        Pose = FQuat::Slerp(Pose, RotationForDirection(Down.Vector()), Ease(Age - HoldEnd, Return));
    }
    if (Age >= ReturnStart)
        Pose = FQuat::Slerp(Pose, RestRotation, Ease(Age - ReturnStart, Return));
    AimPivot->SetRelativeRotation(Pose);

    const FVector Kick = RestLocation - RecoilAxis * RecoilDistance;
    const FVector Position = Age < Aim ? FMath::Lerp(StartLocation, Kick, Turn) :
        FMath::Lerp(Kick, RestLocation, Ease(Age - Aim, RecoilRecoveryTime));
    RecoilPivot->SetRelativeLocation(Position);
}
