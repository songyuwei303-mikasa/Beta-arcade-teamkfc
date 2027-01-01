#include "Game6DartBullet.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"

AGame6DartBullet::AGame6DartBullet()
{
    PrimaryActorTick.bCanEverTick = false;
    SetActorEnableCollision(false);
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

    BulletMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BulletMesh"));
    BulletMesh->SetupAttachment(RootComponent);
    BulletMesh->SetMobility(EComponentMobility::Movable);
    BulletMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    BulletMesh->SetGenerateOverlapEvents(false);
    BulletMesh->SetCanEverAffectNavigation(false);

    TrailPoint = CreateDefaultSubobject<USceneComponent>(TEXT("TrailPoint"));
    TrailPoint->SetupAttachment(RootComponent);
    ImpactPoint = CreateDefaultSubobject<USceneComponent>(TEXT("ImpactPoint"));
    ImpactPoint->SetupAttachment(RootComponent);
}

void AGame6DartBullet::Launch(double Elapsed)
{
    Origin = GetActorLocation();
    LaunchedAt = Elapsed;
}

bool AGame6DartBullet::Advance(double Elapsed, const FVector& Destination)
{
    // Keep the muzzle fixed at the launch position, but follow the rotating ring.
    const double Alpha = FMath::Clamp((Elapsed - LaunchedAt) / FMath::Max(0.01, double(FlightTime)), 0.0, 1.0);
    SetActorLocationAndRotation(FMath::Lerp(Origin, Destination, Alpha), (Destination - Origin).Rotation());
    return Alpha >= 1.0;
}
