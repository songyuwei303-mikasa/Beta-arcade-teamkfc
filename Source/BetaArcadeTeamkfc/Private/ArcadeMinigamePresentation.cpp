#include "ArcadeMinigamePresentation.h"
#include "Blueprint/WidgetTree.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Camera/CameraComponent.h"
#include "Camera/CameraTypes.h"
#include "Components/Image.h"
#include "Components/LightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/PostProcessVolume.h"
#include "SceneView.h"
#include "Components/Border.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/GameInstance.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"

bool UArcadeMinigameView::Configure(UTextureRenderTarget2D* Texture, UUserWidget* GameUI, int32 InSeat, FVector2D DesignSize)
{
    Seat = InSeat;
    ViewTexture = Texture;
    MinigameUI = GameUI;
    SetIsFocusable(false);
    if (!WidgetTree->RootWidget)
    {
        auto* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("FitView"));
        Scale->SetStretch(EStretch::ScaleToFit);
        auto* Background = WidgetTree->ConstructWidget<UBorder>();
        Background->SetBrushColor(FLinearColor::Black);
        Background->SetPadding(FMargin(0));
        Background->AddChild(Scale);
        WidgetTree->RootWidget = Background;
        DesignSurface = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("DesignSurface"));
        Scale->AddChild(DesignSurface);
        auto* Layers = WidgetTree->ConstructWidget<UOverlay>();
        Layers->SetClipping(EWidgetClipping::ClipToBounds);
        DesignSurface->AddChild(Layers);
        ViewImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ViewImage"));
        auto* ImageSlot = Layers->AddChildToOverlay(ViewImage);
        ImageSlot->SetHorizontalAlignment(HAlign_Fill);
        ImageSlot->SetVerticalAlignment(VAlign_Fill);
        GameUIRoot = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("GameUIRoot"));
        auto* UISlot = Layers->AddChildToOverlay(GameUIRoot);
        UISlot->SetHorizontalAlignment(HAlign_Fill);
        UISlot->SetVerticalAlignment(VAlign_Fill);
    }
    if (!ViewImage || !GameUIRoot || !DesignSurface) return false;
    FSlateBrush Brush;
    Brush.SetResourceObject(Texture);
    if (ViewMaterial)
    {
        ViewMID = UMaterialInstanceDynamic::Create(ViewMaterial, this);
        ViewMID->SetTextureParameterValue(TEXT("MinigameTexture"), Texture);
        Brush.SetResourceObject(ViewMID);
    }
    ViewImage->SetBrush(Brush);
    SetDesignSize(DesignSize);
    ViewImage->SetVisibility(ESlateVisibility::HitTestInvisible);
    GameUIRoot->ClearChildren();
    if (GameUI)
    {
        auto* ContentSlot = GameUIRoot->AddChildToOverlay(GameUI);
        ContentSlot->SetHorizontalAlignment(HAlign_Fill);
        ContentSlot->SetVerticalAlignment(VAlign_Fill);
    }
    SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    return true;
}

void UArcadeMinigameView::SetDesignSize(FVector2D DesignSize)
{
    DesignSurface->SetWidthOverride(DesignSize.X);
    DesignSurface->SetHeightOverride(DesignSize.Y);
    FSlateBrush Brush = ViewImage->GetBrush();
    Brush.ImageSize = DesignSize;
    ViewImage->SetBrush(Brush);
}

void UArcadeMinigameView::Open() { bOpeningFinished = false; OnPresentationOpened(); }
void UArcadeMinigameView::Close(FArcadeMinigameResult Result) { bClosingFinished = false; OnPresentationClosing(Result); }
void UArcadeMinigameView::OnPresentationOpened_Implementation() { FinishOpening(); }
void UArcadeMinigameView::OnPresentationClosing_Implementation(FArcadeMinigameResult Result) { FinishClosing(); }

AArcadeMinigamePresentation::AArcadeMinigamePresentation()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PostUpdateWork;
    Capture = CreateDefaultSubobject<UArcadeMinigameCapture>(TEXT("Capture"));
    SetRootComponent(Capture);
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->bAlwaysPersistRenderingState = true;
    // Keep tone mapping, but output linear color. Slate/UI performs the final display
    // conversion; feeding display-encoded LDR through that path can lift midtones twice.
    Capture->CaptureSource = SCS_FinalToneCurveHDR;
    Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
}

bool AArcadeMinigamePresentation::Initialize(AArcadeMinigameEntry* InEntry, int32 Seat, const FArcadePresentationSettings& Settings, bool Fullscreen)
{
    if (Entry || !IsValid(InEntry) || InEntry->GetWorld() != GetWorld()) return false;
    Entry = InEntry;
    Config = Settings;
    Config.bSquareCamera = false;
    PresentationSeat = Seat;
    bFullscreen = Fullscreen;
    if (Config.DesignResolution.GetMin() < 1 || Config.RenderResolution.GetMin() < 16 ||
        Config.RenderResolution.GetMax() > 4096 || Config.WindowSize.ContainsNaN() ||
        Config.WindowSize.X <= 0 || Config.WindowSize.Y <= 0 || !SyncCamera(0)) return false;
    const FIntPoint D = Config.GetDesignSize();
    const FIntPoint R = Config.GetRenderSize();
    auto* GI = GetGameInstance();
    auto* PC = GI ? GI->GetFirstLocalPlayerController() : nullptr;
    if (!PC) return false;
    RenderTarget = NewObject<UTextureRenderTarget2D>(this);
    RenderTarget->ClearColor = FLinearColor::Black;
    RenderTarget->TargetGamma = 1.f;
    RenderTarget->InitCustomFormat(R.X, R.Y, PF_FloatRGBA, true);
    RenderTarget->UpdateResourceImmediate(true);
    Capture->TextureTarget = RenderTarget;
    if (Entry->MinigameWidgetClass)
    {
        GameUI = CreateWidget<UUserWidget>(PC, Entry->MinigameWidgetClass);
        if (!GameUI) return false;
    }
    Entry->SetPresentationWidget(GameUI);
    Frame = CreateWidget<UArcadeMinigameView>(PC, Config.FrameClass ? Config.FrameClass.Get() : UArcadeMinigameView::StaticClass());
    if (!Frame || !Frame->Configure(RenderTarget, GameUI, Seat, FVector2D(D))) return false;
    Frame->AddToViewport(100 + Seat);
    Layout();
    Capture->CaptureScene();
    LastCapture = FPlatformTime::Seconds();
    Frame->Open();
    return true;
}

bool AArcadeMinigamePresentation::SyncCamera(float DeltaSeconds)
{
    if (!IsValid(Entry)) return false;
    auto* Camera = Entry->GetMinigameCamera();
    if (!IsValid(Camera) || !Camera->GetOwner() || Camera->GetOwner()->GetLevel() != Entry->GetLevel()) return false;
    FMinimalViewInfo View;
    Camera->GetCameraView(DeltaSeconds, View);

    // SceneCapture derives its vertical field of view from the texture, not the camera's
    // aspect flag. Resolve both the texture and the HUD before the very first capture.
    const bool bSquare = FMath::IsNearlyEqual(View.AspectRatio, 1.f, KINDA_SMALL_NUMBER);
    if (!RenderTarget || bSquare != Config.bSquareCamera)
    {
        if (bSquare != Config.bSquareCamera) SetSquareEnvironment(bSquare);
        Config.bSquareCamera = bSquare;
        const FIntPoint D = Config.GetDesignSize();
        const FIntPoint R = Config.GetRenderSize();
        if (FMath::Abs(double(D.X) / D.Y - double(R.X) / R.Y) > 0.01) return false;
        if (RenderTarget)
        {
            // Camera switches must not recreate the gameplay widget or replay the opening.
            RenderTarget->ResizeTarget(R.X, R.Y);
            Frame->SetDesignSize(FVector2D(D));
            Capture->bCameraCutThisFrame = true;
            LastCapture = -1;
        }
    }
    Capture->SetWorldLocationAndRotation(View.Location, View.Rotation);
    Capture->ProjectionType = View.ProjectionMode;
    Capture->FOVAngle = View.FOV;
    CastChecked<UArcadeMinigameCapture>(Capture)->CameraOwner = Camera->GetOwner();
    Capture->FirstPersonFieldOfView = View.FirstPersonFOV;
    Capture->FirstPersonScale = View.FirstPersonScale;
    Capture->bEnableFirstPersonFieldOfView = Camera->bEnableFirstPersonFieldOfView;
    Capture->bEnableFirstPersonScale = Camera->bEnableFirstPersonScale;
    Capture->bOverride_CustomNearClippingPlane = View.PerspectiveNearClipPlane > 0;
    Capture->CustomNearClippingPlane = View.GetFinalPerspectiveNearClipPlane();
    Capture->OrthoWidth = View.OrthoWidth;
    Capture->PostProcessSettings = View.PostProcessSettings;
    Capture->PostProcessBlendWeight = View.PostProcessBlendWeight;
    Capture->ShowOnlyActors.Reset();
    ULevel* Level = Entry->GetLevel();
    const bool bRoomLights = bSquare && Level != GetWorld()->PersistentLevel;
    for (AActor* Actor : Level->Actors)
    {
        if (!IsValid(Actor) || Actor == this) continue;
        Capture->ShowOnlyActors.Add(Actor);
        if (bRoomLights)
            Actor->ForEachComponent<ULightComponentBase>(false, [this](auto* Light) { ConfigureRoomLight(Light); });
    }
    return true;
}

// ShowOnlyActors filters geometry, not lights. Also catch lights spawned after OnStarted.
// Only remap the default channel. An explicit channel selection belongs to the designer.
void AArcadeMinigamePresentation::ConfigureRoomLight(ULightComponentBase* Component)
{
    if (auto* Light = Cast<ULightComponent>(Component))
    {
        if (Light->ViewLightingChannels.GetMaskForStruct() != FViewLightingChannels::GetMaskDefault()) return;
        LocalLights.AddUnique(Light);
        Light->ViewLightingChannels = Capture->ViewLightingChannels;
        Light->MarkRenderStateDirty();
    }
    else if (auto* Sky = Cast<USkyLightComponent>(Component); Sky && Sky->IsVisible())
    {
        // A SkyLight is world-wide and cannot be assigned to a single capture.
        LocalSkyLights.AddUnique(Sky);
        Sky->SetVisibility(false);
    }
}

void AArcadeMinigamePresentation::SetSquareEnvironment(bool bEnabled)
{
    // Square rooms use local lighting in both preview and match. The main view keeps its sky.
    Capture->ShowFlags.SetSkyLighting(!bEnabled);
    Capture->ShowFlags.SetAtmosphere(!bEnabled);
    Capture->ShowFlags.SetFog(!bEnabled);
    Capture->ShowFlags.SetVolumetricFog(!bEnabled);
    Capture->ShowFlags.SetCloud(!bEnabled);
    UWorld* World = GetWorld();
    if (bEnabled)
    {
        if (Entry->GetLevel() == World->PersistentLevel) return;
        Capture->ViewLightingChannels.bViewChannel0 = false;
        Capture->ViewLightingChannels.bViewChannel1 = PresentationSeat == 0;
        Capture->ViewLightingChannels.bViewChannel2 = PresentationSeat == 1;

        // Keep authored priority order. An infinite exposure volume must not affect the board
        // or the other seat, even while both players run copies of the same level.
        for (auto* Item : World->PostProcessVolumes)
        {
            auto* Volume = Cast<APostProcessVolume>(Item->_getUObject());
            if (Volume && Volume->GetLevel() == Entry->GetLevel() && Volume->bUnbound)
                LocalVolumes.Add(Volume);
        }
        for (auto Volume : LocalVolumes) World->RemovePostProcessVolume(Volume.Get());
        if (!LocalVolumes.IsEmpty())
            World->OnBeginPostProcessSettings.AddUObject(this, &AArcadeMinigamePresentation::ApplyLocalVolumes);
        return;
    }

    World->OnBeginPostProcessSettings.RemoveAll(this);
    if (World->bIsTearingDown) return;
    for (auto Volume : LocalVolumes)
        if (Volume.IsValid() && Volume->GetLevel()->bIsVisible) World->InsertPostProcessVolume(Volume.Get());
    LocalVolumes.Reset();
    for (auto Light : LocalLights)
        if (Light.IsValid() && Light->ViewLightingChannels.GetMaskForStruct() == Capture->ViewLightingChannels.GetMaskForStruct())
        {
            Light->ViewLightingChannels = FViewLightingChannels();
            Light->MarkRenderStateDirty();
        }
    LocalLights.Reset();
    for (auto Sky : LocalSkyLights)
        if (Sky.IsValid()) Sky->SetVisibility(true);
    LocalSkyLights.Reset();
    Capture->ViewLightingChannels = FViewLightingChannels();
}

void AArcadeMinigamePresentation::ApplyLocalVolumes(FVector, FSceneView* View)
{
    if (!View->bIsSceneCapture || !View->State || View->State != Capture->GetViewState(0)) return;
    for (auto Volume : LocalVolumes)
        if (Volume.IsValid() && Volume->bEnabled)
            View->OverridePostProcessSettings(Volume->Settings, Volume->BlendWeight);
}

// Match L_Main's authored HUD coordinates and render resolution in standalone PIE too.
// Explicit square sizes (including a cheaper render target) are already compatible.
static FIntPoint ResolveViewSize(FIntPoint Size, bool bSquare)
{
    return bSquare && Size.X != Size.Y ? FIntPoint(1600, 1600) : Size;
}

FIntPoint FArcadePresentationSettings::GetDesignSize() const
{
    return ResolveViewSize(DesignResolution, bSquareCamera);
}

FIntPoint FArcadePresentationSettings::GetRenderSize() const
{
    return ResolveViewSize(RenderResolution, bSquareCamera);
}

FVector2D FArcadePresentationSettings::GetBoardWindowSize(FVector2D Viewport) const
{
    if (!bSquareCamera) return WindowSize;
    // Keep both seats visible even on narrow viewports.
    const double Side = FMath::Min(FMath::Min(WindowSize.X, WindowSize.Y),
        FMath::Min(Viewport.X * 0.5 - ScreenMargin.X, Viewport.Y - ScreenMargin.Y));
    return FVector2D(FMath::Max(1.0, Side));
}

void FArcadePresentationSettings::GetPracticeFrame(FVector2D Viewport, int32 Seat, FVector2D& Position, FVector2D& Size) const
{
    const FVector2D Design(GetDesignSize());
    const double Scale = FMath::Min(Viewport.X * 0.46 / Design.X, Viewport.Y * 0.75 / Design.Y);
    Size = Design * Scale;
    Position = FVector2D(Viewport.X * (Seat == 1 ? 0.75 : 0.25), Viewport.Y * 0.5) - Size * 0.5;
}

void AArcadeMinigamePresentation::Layout()
{
    if (!Frame || !Frame->GetOwningPlayer()) return;
    int32 X = 0, Y = 0;
    Frame->GetOwningPlayer()->GetViewportSize(X, Y);
    const float DPI = FMath::Max(0.01f, UWidgetLayoutLibrary::GetViewportScale(this));
    const FVector2D Viewport = FVector2D(X, Y) / DPI;
    if (Viewport.X <= 0 || Viewport.Y <= 0) return;
    FVector2D Size = bFullscreen ? Viewport : Config.GetBoardWindowSize(Viewport);
    // SetPositionInViewport uses absolute viewport offsets. Compute the right-hand position
    // explicitly instead of combining it with an anchored/aligned negative offset.
    FVector2D Position = bFullscreen ? FVector2D::ZeroVector : FVector2D(
        PresentationSeat == 1 ? FMath::Max(0.0, Viewport.X - Size.X - Config.ScreenMargin.X) : Config.ScreenMargin.X,
        Config.ScreenMargin.Y);
    if (!bFullscreen && Config.bPracticeSplitLayout)
        Config.GetPracticeFrame(Viewport, PresentationSeat, Position, Size);
    Frame->SetAnchorsInViewport(FAnchors(0, 0));
    Frame->SetAlignmentInViewport(FVector2D::ZeroVector);
    Frame->SetPositionInViewport(Position, false);
    Frame->SetDesiredSizeInViewport(Size);
}

void AArcadeMinigamePresentation::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!bFrozen && !bFailed && !SyncCamera(DeltaSeconds)) bFailed = true;
    Layout();
    if (bFrozen || bFailed) return;
    const double Now = FPlatformTime::Seconds();
    if (Now - LastCapture >= 1.0 / FMath::Clamp(Config.CaptureFPS, 1.f, 60.f))
    {
        Capture->CaptureScene();
        LastCapture = Now;
    }
}

bool AArcadeMinigamePresentation::IsReady() const { return Frame && Frame->IsOpeningFinished() && !bFailed; }
void AArcadeMinigamePresentation::Freeze() { bFrozen = true; }
void AArcadeMinigamePresentation::BeginClose(FArcadeMinigameResult Result)
{
    if (bClosing) return;
    bClosing = true;
    Freeze();
    CloseStarted = FPlatformTime::Seconds();
    if (Frame) Frame->Close(Result);
}
bool AArcadeMinigamePresentation::IsClosed() const
{
    return bClosing && (!Frame || Frame->IsClosingFinished() || FPlatformTime::Seconds() - CloseStarted >= FMath::Clamp(Config.CloseTimeout, 0.f, 30.f));
}
void AArcadeMinigamePresentation::EndPlay(const EEndPlayReason::Type Reason)
{
    if (Config.bSquareCamera) SetSquareEnvironment(false);
    if (IsValid(Entry) && Entry->GetMinigameWidget() == GameUI) Entry->SetPresentationWidget(nullptr);
    if (Frame) Frame->RemoveFromParent();
    if (GameUI) GameUI->RemoveFromParent();
    Capture->TextureTarget = nullptr;
    Capture->ShowOnlyActors.Reset();
    Frame = nullptr;
    GameUI = nullptr;
    RenderTarget = nullptr;
    Super::EndPlay(Reason);
}

int32 AArcadeMinigamePresentation::GetVisibleBoardWindowSeat() const
{
    return !bFullscreen && !Config.bPracticeSplitLayout && IsValid(Frame) && Frame->IsInViewport() && Frame->IsVisible()
        ? PresentationSeat : INDEX_NONE;
}
