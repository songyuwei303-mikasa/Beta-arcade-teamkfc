#pragma once

#include "CoreMinimal.h"
#include "ArcadeGame6Art.generated.h"

class UStaticMesh;
class UTexture2D;
class UMaterialInterface;

USTRUCT(BlueprintType)
struct FGame6Model
{
    GENERATED_BODY()

    /** Mesh origin is the part's centre. Face the camera along local -X. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Model")
    TObjectPtr<UStaticMesh> Mesh = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Model")
    FTransform LocalTransform = FTransform::Identity;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Model")
    TObjectPtr<UMaterialInterface> MaterialOverride = nullptr;
};

USTRUCT(BlueprintType)
struct FGame6Art
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Stage")
    FGame6Model Cabinet;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Stage")
    FGame6Model Cross;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Stage")
    TObjectPtr<UTexture2D> Backdrop = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Stage", meta=(ClampMin="100", ClampMax="180", Units="cm"))
    float ArmLength = 163.f;

    /** One mesh for all four rims. The four icons below can identify individual rims. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Parts")
    FGame6Model Ring;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Parts")
    FGame6Model Target;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Parts")
    FGame6Model Bomb;

    /** Optional transparent images are drawn over their respective 3D anchors. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sprites")
    TObjectPtr<UTexture2D> TopRing = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sprites")
    TObjectPtr<UTexture2D> RightRing = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sprites")
    TObjectPtr<UTexture2D> BottomRing = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sprites")
    TObjectPtr<UTexture2D> LeftRing = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sprites")
    TObjectPtr<UTexture2D> TargetIcon = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sprites")
    TObjectPtr<UTexture2D> QuickTargetIcon = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sprites")
    TObjectPtr<UTexture2D> BombIcon = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sprites")
    TObjectPtr<UTexture2D> HitEffect = nullptr;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Sprites")
    TObjectPtr<UTexture2D> Explosion = nullptr;

    UTexture2D* RimIcon(int32 Index) const
    {
        const TObjectPtr<UTexture2D> Icons[] = {TopRing, RightRing, BottomRing, LeftRing};
        return Icons[Index].Get();
    }
};
