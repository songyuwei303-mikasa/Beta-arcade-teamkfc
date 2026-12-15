#include "ArcadeGame6Entry.h"
#include "ArcadeGame6Widget.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Scene.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AArcadeGame6Entry::AArcadeGame6Entry()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    MinigameWidgetClass = UArcadeGame6Widget::StaticClass();
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("PreviewCamera"));
    Camera->SetupAttachment(GetRootComponent());
    Camera->SetRelativeLocationAndRotation(FVector(-1100, 0, 76), FRotator(-4,0,0));
    Camera->FieldOfView = 60;
    Camera->AspectRatio = 16.f / 9;
    Camera->bConstrainAspectRatio = true;
    auto& Post = Camera->PostProcessSettings;
    Post.bOverride_AutoExposureMethod = true;
    Post.AutoExposureMethod = AEM_Manual;
    Post.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
    Post.AutoExposureApplyPhysicalCameraExposure = false;
    Post.bOverride_AutoExposureBias = true;
    Post.AutoExposureBias = 0.f;
    Post.bOverride_BloomIntensity = true;
    Post.BloomIntensity = .22f;
    Post.bOverride_MotionBlurAmount = true;
    Post.MotionBlurAmount = 0;

    Rotor = CreateDefaultSubobject<USceneComponent>(TEXT("CrossRotor"));
    Rotor->SetupAttachment(GetRootComponent());
    for (int32 I = 0; I < 4; ++I)
    {
        Mounts[I] = CreateDefaultSubobject<USceneComponent>(*FString::Printf(TEXT("Ring%d"), I));
        Mounts[I]->SetupAttachment(Rotor);
        Targets[I] = CreateDefaultSubobject<USceneComponent>(*FString::Printf(TEXT("Target%d"), I));
        Targets[I]->SetupAttachment(Mounts[I]);
        Bombs[I] = CreateDefaultSubobject<USceneComponent>(*FString::Printf(TEXT("Bomb%d"), I));
        Bombs[I]->SetupAttachment(Mounts[I]);
    }
    for (int32 I : {-1, 1})
    {
        auto* Light = CreateDefaultSubobject<UPointLightComponent>(I < 0 ? TEXT("Key") : TEXT("Fill"));
        Light->SetupAttachment(GetRootComponent());
        Light->SetRelativeLocation(FVector(-405, I * 335, I < 0 ? 250 : -165));
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetCastShadows(false);
        Light->bUseInverseSquaredFalloff = false;
        Light->SetIntensity(I < 0 ? 3.9f : 3.6f);
        Light->SetLightColor(I < 0 ? FLinearColor(1,.87f,.75f) : FLinearColor(.59f,.82f,1));
        Light->SetAttenuationRadius(1260);
    }
    static ConstructorHelpers::FObjectFinder<UStaticMesh> BoxMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> DiscMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> BallMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneMesh(TEXT("/Engine/BasicShapes/Plane.Plane"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Paint(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Emissive(TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Poster(TEXT("/Engine/EngineMaterials/EmissiveTexturedMaterial.EmissiveTexturedMaterial"));
    Cube = BoxMesh.Object;
    Cylinder = DiscMesh.Object;
    Sphere = BallMesh.Object;
    Plane = PlaneMesh.Object;
    Surface = Paint.Object;
    Glow = Emissive.Object;
    BackdropMaterial = Poster.Object;
}

void AArcadeGame6Entry::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    BuildStage();
}

void AArcadeGame6Entry::BuildStage()
{
    // Transient display parts keep generated primitives and material instances out of the map.
    static const FName PartTag(TEXT("Game6Generated"));
    TInlineComponentArray<UStaticMeshComponent*> Old(this);
    for (auto* Piece : Old)
        if (Piece->ComponentHasTag(PartTag)) Piece->DestroyComponent();

    auto Part = [&](USceneComponent* Parent, UStaticMesh* Mesh, const FTransform& Transform, UMaterialInterface* Material)
    {
        auto* C = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient | RF_DuplicateTransient);
        C->CreationMethod = EComponentCreationMethod::UserConstructionScript;
        C->ComponentTags.Add(PartTag);
        C->SetupAttachment(Parent);
        C->SetMobility(EComponentMobility::Movable);
        C->SetRelativeTransform(Transform);
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetGenerateOverlapEvents(false);
        C->SetCanEverAffectNavigation(false);
        C->SetCastShadow(false);
        C->SetStaticMesh(Mesh);
        if (Material) C->SetMaterial(0, Material);
        C->RegisterComponent();
        return C;
    };
    auto Custom = [&](USceneComponent* Parent, const FGame6Model& Model)
    {
        if (!Model.Mesh) return false;
        Part(Parent, Model.Mesh, Model.LocalTransform, Model.MaterialOverride);
        return true;
    };
    TMap<uint32, UMaterialInstanceDynamic*> Swatches;
    auto Paint = [&](uint32 RGB, bool bLit)
    {
        auto*& Mat = Swatches.FindOrAdd(RGB | (bLit ? 0 : 0x1000000));
        if (!Mat)
        {
            Mat = UMaterialInstanceDynamic::Create(bLit ? Surface.Get() : Glow.Get(), this);
            const auto Color = FLinearColor::FromSRGBColor(FColor(RGB >> 16, (RGB >> 8) & 255, RGB & 255));
            Mat->SetVectorParameterValue(TEXT("Color"), Color * (bLit ? 1.f : 2.4f));
        }
        return Mat;
    };
    using V = FVector;
    auto Box = [&](USceneComponent* Parent, V Pos, V Size, uint32 Color, float Roll = 0, bool bLit = true)
    {
        Part(Parent, Cube, FTransform(FRotator(0,0,Roll), Pos, Size/100), Paint(Color, bLit));
    };
    auto Disc = [&](USceneComponent* Parent, V Pos, float Diameter, float Depth, uint32 Color, bool bLit = true)
    {
        Part(Parent, Cylinder, FTransform(FRotator(90,0,0), Pos, V(Diameter,Diameter,Depth)/100), Paint(Color, bLit));
    };

    constexpr uint32 Night = 0x101831, Steel = 0x263556, Brass = 0xDE8B36, Cream = 0xFFEECB;
    constexpr uint32 Rims[] = {0x34E7C5, 0xFFAD28, 0xFF497D, 0x9470FF};
    auto* Base = GetRootComponent();
    if (!Custom(Base, Art.Cabinet))
    {
        Box(Base, V(150,0,0), V(30,2200,1250), 0x111C37);
        Box(Base, V(94,0,0), V(38,920,690), Steel);
        Box(Base, V(67,0,0), V(18,854,624), Night);
        Box(Base, V(50,0,0), V(15,836,610), 0x304862);
        Disc(Base, V(40,0,0), 522, 5, 0x243651);
        Disc(Base, V(36,0,0), 512, 5, 0x17263E);
        Disc(Base, V(32,0,0), 500, 5, 0x253955);
        for (int32 Side : {-1,1})
        {
            const int32 Y = Side * 455;
            Box(Base, V(-65,Y,0), V(310,80,940), Night);
            Box(Base, V(-222,Y,0), V(28,64,930), Steel);
            Box(Base, V(-238,Y-Side*23,0), V(9,12,830), Brass);
            Box(Base, V(-244,Y-Side*23,0), V(4,4,795), 0xFF9D33, 0, false);
            Box(Base, V(-33,Y-Side*62,0), V(116,35,770), Steel);
            Box(Base, V(-95,Y-Side*62,0), V(10,8,704), 0x3ECACD, 0, false);
            for (int32 I : {-1,1})
            {
                Disc(Base, V(36,Side*350,I*238), 24, 18, Night);
                Disc(Base, V(24,Side*350,I*238), 15, 9, Brass);
                Box(Base, V(18,Side*350,I*238), V(5,10,3), Steel, 45);
            }
            for (int32 I = -2; I <= 2; ++I)
                Box(Base, V(31,Side*328,I*29), V(9,56,10), Night, -Side*12.f);
            Box(Base, V(-82,Side*490,-84), V(355,52,808), Steel);
            Box(Base, V(-229,Side*490,195), V(87,72,44), Brass);
            for (int32 I = 0; I < 4; ++I)
                Box(Base, V(-251,Side*461,122-I*32), V(21,24,12), 0x4CD9DA, -Side*14.f, false);
        }
        Box(Base, V(-94,0,-284), V(380,856,38), Night);
        Box(Base, V(-112,0,-264), V(320,775,12), 0x48617D);
        Box(Base, V(-250,0,-263), V(53,812,20), Brass);
        Box(Base, V(-252,0,-251), V(10,722,4), 0xFF9534, 0, false);
        Box(Base, V(-27,0,306), V(250,845,65), Steel);
        Box(Base, V(-138,0,276), V(20,740,10), 0x69DCE6, 0, false);
    }
    if (Art.Backdrop)
    {
        auto* Image = UMaterialInstanceDynamic::Create(BackdropMaterial, this);
        Image->SetTextureParameterValue(TEXT("Texture"), Art.Backdrop);
        Part(Base, Plane, FTransform(FRotator(0,90,90), V(20,0,0), V(7.95,5.35,1)), Image);
    }

    if (!Custom(Rotor, Art.Cross))
    {
        for (int32 I = 0; I < 2; ++I)
        {
            const float Roll = I * 90.f;
            Box(Rotor, V(7,0,0), V(12,2*Art.ArmLength,25), Night, Roll);
            Box(Rotor, V(-2,0,0), V(9,2*Art.ArmLength,15), Brass, Roll);
            Box(Rotor, V(-8,0,0), V(4,2*Art.ArmLength,4), 0xFFC36A, Roll, false);
        }
        Disc(Rotor, V(-9,0,0), 87, 16, Night);
        Disc(Rotor, V(-20,0,0), 75, 10, Brass);
        Disc(Rotor, V(-27,0,0), 63, 10, Night);
    }

    for (int32 I = 0; I < 4; ++I)
    {
        auto* Mount = Mounts[I].Get();
        Mount->SetRelativeLocation(FVector(0, FMath::Sin(I*HALF_PI), FMath::Cos(I*HALF_PI)) * Art.ArmLength);
        if (!Art.RimIcon(I) && !Custom(Mount, Art.Ring))
        {
            Disc(Mount, V(0,0,0), 138, 25, Night);
            Disc(Mount, V(-15,0,0), 130, 8, Rims[I]);
            Disc(Mount, V(-21,0,0), 119, 7, Rims[I], false);
            Disc(Mount, V(-27,0,0), 111, 7, Steel);
            Disc(Mount, V(-32,0,0), 98, 6, Night);
        }
        auto* Target = Targets[I].Get();
        auto* Bomb = Bombs[I].Get();
        Target->SetRelativeLocation(V(-39,0,0));
        Bomb->SetRelativeLocation(V(-39,0,0));
        TargetStripes[I] = nullptr;
        if (!Art.TargetIcon && !Custom(Target, Art.Target))
        {
            TargetStripes[I] = UMaterialInstanceDynamic::Create(Surface, this);
            TargetStripes[I]->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.35f,.052f,.026f));
            bQuickPaint[I] = true;
            for (int32 Band = 0; Band < 5; ++Band)
            {
                const double Diameter = 82 - Band * 16.5;
                Part(Target, Cylinder, FTransform(FRotator(90,0,0), V(-4*Band,0,0), V(Diameter,Diameter,5)/100),
                    Band % 2 ? Paint(Cream, true) : TargetStripes[I].Get());
            }
        }
        if (!Art.BombIcon && !Custom(Bomb, Art.Bomb))
        {
            Part(Bomb, Sphere, FTransform(FQuat::Identity, V(-7,0,-7), V(.62)), Paint(0x252331,true));
            Box(Bomb, V(-7,5,22), V(15,19,12), Brass, 15);
            Box(Bomb, V(-7,14,32), V(6,4,21), Cream, 43);
            Disc(Bomb, V(-9,22,40), 12, 9, 0xFFB725, false);
            for (int32 Sign : {-1,1})
                Box(Bomb, V(-39,0,-5), V(4,33,7), 0xFF143A, Sign*45.f, false);
        }
        const bool bPreview = GetWorld() && !GetWorld()->IsGameWorld();
        Target->SetVisibility(bPreview && I == 1, true);
        Bomb->SetVisibility(bPreview && I == 3, true);
    }
}
