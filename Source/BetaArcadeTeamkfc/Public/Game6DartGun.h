#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Game6DartGun.generated.h"

class AGame6DartBullet;
class USceneComponent;
class UStaticMeshComponent;

/** Optional gun for a Game 6 machine. The entry owns all input, scoring and timing. */
UCLASS(Blueprintable)
class BETAARCADETEAMKFC_API AGame6DartGun : public AActor
{
    GENERATED_BODY()

public:
    AGame6DartGun();

    /** Place this joint at the gun's swivel. Its authored rotation is the idle pose. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Gun")
    TObjectPtr<USceneComponent> AimPivot;

    /** Moves the barrel back along its firing axis. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Gun")
    TObjectPtr<USceneComponent> RecoilPivot;

    /** Assign and align the gun model here. The mesh origin can be anywhere. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Gun")
    TObjectPtr<UStaticMeshComponent> GunMesh;

    /** Move this to the barrel tip. The line from AimPivot to this point defines forward. */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Dart|Gun")
    TObjectPtr<USceneComponent> MuzzlePoint;

    /** Select a child of Game6DartBullet. Leave empty for immediate, mesh-free shots. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dart|Bullet")
    TSubclassOf<AGame6DartBullet> BulletClass;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dart|Aim", meta=(ClampMin="0.0", Units="s"))
    float AimDuration = 0.08f;

    /** Time spent tracking the selected ring after turning toward it. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dart|Aim", meta=(ClampMin="0.0", Units="s"))
    float ReturnDelay = 0.2f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dart|Aim", meta=(ClampMin="0.0", Units="s"))
    float ReturnDuration = 0.15f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dart|Recoil", meta=(ClampMin="0.0", Units="cm"))
    float RecoilDistance = 3.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dart|Recoil", meta=(ClampMin="0.0", Units="s"))
    float RecoilRecoveryTime = 0.12f;

    /** Downward angle from idle during the entry's bomb lockout. Zero disables the drop. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Dart|Aim", meta=(ClampMin="0.0", ClampMax="90.0", Units="deg"))
    float StunDropAngle = 25.f;

    virtual void BeginPlay() override;

    double PlayShot(USceneComponent* AimPoint, double Elapsed, double StunUntil);
    AGame6DartBullet* FireBullet(const FVector& Destination, double Elapsed);
    void UpdateFromClock(double Elapsed);
    void ResetPose();

private:
    FQuat RestRotation = FQuat::Identity;
    FVector RestLocation = FVector::ZeroVector;
    FVector RestForward = FVector::ForwardVector;
    FVector RecoilAxis = FVector::ForwardVector;

    TWeakObjectPtr<USceneComponent> TrackedPoint;
    FQuat StartRotation = FQuat::Identity;
    FVector StartLocation = FVector::ZeroVector;
    double ShotTime = 0;
    double AimTime = 0;
    double StunTime = 0;
    bool bAnimating = false;

    FQuat RotationForDirection(const FVector& WorldDirection) const;
};
