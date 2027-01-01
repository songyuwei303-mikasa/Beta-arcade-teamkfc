#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Game6DartBullet.generated.h"

class USceneComponent;
class UStaticMeshComponent;

/** Visual projectile for a Game 6 shot. The entry owns the clock and hit result. */
UCLASS(Blueprintable)
class BETAARCADETEAMKFC_API AGame6DartBullet : public AActor
{
    GENERATED_BODY()

public:
    AGame6DartBullet();

    /** Assign a mesh, then rotate it so the nose points along the actor's local +X. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Bullet")
    TObjectPtr<UStaticMeshComponent> BulletMesh;

    /** Empty attachment points for a later art pass. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Bullet")
    TObjectPtr<USceneComponent> TrailPoint;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Bullet")
    TObjectPtr<USceneComponent> ImpactPoint;

    /** Seconds of round time from leaving the muzzle to reaching the ring. */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Dart|Bullet", meta=(ClampMin="0.01", Units="s"))
    float FlightTime = 0.1f;

    void Launch(double Elapsed);
    bool Advance(double Elapsed, const FVector& Destination);

private:
    FVector Origin = FVector::ZeroVector;
    double LaunchedAt = 0;
};
