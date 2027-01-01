#include "ArcadeMinigamePresentation.h"
#include "ArcadeMinigameInstanceHost.h"
#include "ArcadeMinigameTestGameMode.h"
#include "ArcadeInputSubsystem.h"
#include "ArcadeBoardGameMode.h"
#include "ArcadeBoardRound.h"
#include "ArcadeBoardCharacter.h"
#include "Engine/GameInstance.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/Level.h"
#include "Engine/TextureRenderTarget2D.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/FileHelper.h"
#include "ImageUtils.h"
#include "UnrealClient.h"
#include "Tests/AutomationCommon.h"

#if WITH_DEV_AUTOMATION_TESTS
struct FArcadePresentationTestAccess
{
    static void Bind(AArcadeMinigamePresentation* Presenter, AArcadeMinigameEntry* Entry)
    { Presenter->Entry = Entry; }
    static const FArcadePresentationSettings& Settings(const AArcadeMinigamePresentation* Presenter)
    { return Presenter->Config; }
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArcadeCameraPresentationTest, "Arcade.Minigame.CameraAndView", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FArcadeCameraPresentationTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    World->InitializeActorsForPlay(FURL());
    World->GetWorldSettings()->NotifyBeginPlay();
    auto* Entry = World->SpawnActor<AArcadeMinigameEntry>();
    auto* Camera = World->SpawnActor<ACameraActor>();
    Camera->Tags.Add(TEXT("ArcadeMinigameCamera"));
    TestTrue(TEXT("Legacy CameraActor resolved"), Entry->GetMinigameCamera() == Camera->GetCameraComponent());
    auto* Duplicate = World->SpawnActor<ACameraActor>();
    Duplicate->Tags.Add(TEXT("ArcadeMinigameCamera"));
    TestNull(TEXT("Ambiguous fallback rejected"), Entry->GetMinigameCamera());
    Entry->CameraSourceActor = Camera;
    TestTrue(TEXT("Explicit source overrides tag search"), Entry->GetMinigameCamera() == Camera->GetCameraComponent());
    auto* CameraPawn = World->SpawnActor<AArcadeMinigameEntry>();
    auto* FirstPerson = NewObject<UCameraComponent>(CameraPawn);
    FirstPerson->RegisterComponent();
    FirstPerson->ComponentTags.Add(TEXT("FirstPerson"));
    auto* ThirdPerson = NewObject<UCameraComponent>(CameraPawn);
    ThirdPerson->RegisterComponent();
    ThirdPerson->ComponentTags.Add(TEXT("ThirdPerson"));
    Entry->CameraSourceActor = CameraPawn;
    TestNull(TEXT("Two active components require selection"), Entry->GetMinigameCamera());
    Entry->CameraComponentTag = TEXT("FirstPerson");
    TestTrue(TEXT("Select camera inside actor"), Entry->GetMinigameCamera() == FirstPerson);
    auto* Presenter = World->SpawnActor<AArcadeMinigamePresentation>();
    TestEqual(TEXT("UI receives tone-mapped linear color"), Presenter->Capture->CaptureSource.GetValue(), SCS_FinalToneCurveHDR);
    FArcadePresentationTestAccess::Bind(Presenter, Entry);
    FirstPerson->SetWorldLocation(FVector(500, 200, 90));
    FirstPerson->SetFieldOfView(75);
    TestTrue(TEXT("Camera sync succeeds"), Presenter->SyncCamera(0));
    const auto& Format = FArcadePresentationTestAccess::Settings(Presenter);
    TestTrue(TEXT("Wide preview keeps original sizes"), Format.GetDesignSize() == FIntPoint(1920, 1080) &&
        Format.GetRenderSize() == FIntPoint(1280, 720));
    FirstPerson->SetAspectRatio(1.f);
    TestTrue(TEXT("Square perspective uses board canvas and texture"), Presenter->SyncCamera(0) &&
        Format.GetDesignSize() == FIntPoint(1600, 1600) && Format.GetRenderSize() == FIntPoint(1600, 1600));
    TestTrue(TEXT("Source transform copied"), Presenter->Capture->GetComponentLocation().Equals(FirstPerson->GetComponentLocation()));
    TestEqual(TEXT("FOV copied"), Presenter->Capture->FOVAngle, 75.f);
    TestTrue(TEXT("Owner visibility uses source actor"), Presenter->Capture->GetViewOwner() == CameraPawn);
    Entry->CameraComponentTag = TEXT("ThirdPerson");
    ThirdPerson->SetProjectionMode(ECameraProjectionMode::Orthographic);
    ThirdPerson->SetOrthoWidth(800);
    ThirdPerson->SetAspectRatio(1.f);
    TestTrue(TEXT("Runtime camera switching supported"), Presenter->SyncCamera(0));
    TestEqual(TEXT("Orthographic mode copied"), Presenter->Capture->ProjectionType.GetValue(), ECameraProjectionMode::Orthographic);
    TestEqual(TEXT("Ortho width copied"), Presenter->Capture->OrthoWidth, 800.f);
    TestTrue(TEXT("Square ortho has equal horizontal and vertical spans"), Format.GetRenderSize().X == Format.GetRenderSize().Y);
    ThirdPerson->SetAspectRatio(16.f / 9.f);
    TestTrue(TEXT("Switch back restores wide preview"), Presenter->SyncCamera(0) &&
        Format.GetDesignSize() == FIntPoint(1920, 1080) && Format.GetRenderSize() == FIntPoint(1280, 720));
    TestTrue(TEXT("Instance actors enter show-only list"), Presenter->Capture->ShowOnlyActors.Contains(CameraPawn));
    auto* ForeignLevel = NewObject<ULevel>(World);
    ForeignLevel->OwningWorld = World;
    FActorSpawnParameters Spawn;
    Spawn.OverrideLevel = ForeignLevel;
    auto* ForeignCamera = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Spawn);
    Entry->CameraSourceActor = ForeignCamera;
    Entry->CameraComponentTag = NAME_None;
    TestNull(TEXT("Cross-instance camera rejected"), Entry->GetMinigameCamera());
    TestFalse(TEXT("Capture refuses foreign camera"), Presenter->SyncCamera(0));
    TestFalse(TEXT("Other instance excluded from render list"), Presenter->Capture->ShowOnlyActors.Contains(ForeignCamera));
    // Mimic an instance in a different level. Its lighting and exposure must not reach the board.
    auto* Room = World->SpawnActor<AArcadeMinigameEntry>(AArcadeMinigameEntry::StaticClass(),
        FVector::ZeroVector, FRotator::ZeroRotator, Spawn);
    Room->CameraSourceActor = ForeignCamera;
    auto* LocalLight = NewObject<UPointLightComponent>(Room);
    LocalLight->RegisterComponent();
    auto* BoardLight = NewObject<UPointLightComponent>(Entry);
    BoardLight->RegisterComponent();
    auto* Volume = World->SpawnActor<APostProcessVolume>(APostProcessVolume::StaticClass(),
        FVector::ZeroVector, FRotator::ZeroRotator, Spawn);
    Volume->bUnbound = true;
    ForeignLevel->bIsVisible = true;
    FArcadePresentationTestAccess::Bind(Presenter, Room);
    ForeignCamera->GetCameraComponent()->SetAspectRatio(1.f);
    TestTrue(TEXT("Square room capture enabled"), Presenter->SyncCamera(0));
    TestTrue(TEXT("Room lighting reaches only the matching view"), LocalLight->ViewLightingChannels.bViewChannel1 &&
        !LocalLight->ViewLightingChannels.bViewChannel0 && Presenter->Capture->ViewLightingChannels.bViewChannel1 &&
        BoardLight->ViewLightingChannels.GetMaskForStruct() == FViewLightingChannels::GetMaskDefault());
    TestFalse(TEXT("Room exposure excluded from global volumes"), World->PostProcessVolumes.Contains(Volume));
    ForeignCamera->GetCameraComponent()->SetAspectRatio(16.f / 9.f);
    TestTrue(TEXT("Changing format restores the original room settings"), Presenter->SyncCamera(0) &&
        World->PostProcessVolumes.Contains(Volume) && LocalLight->ViewLightingChannels.GetMaskForStruct() ==
        FViewLightingChannels::GetMaskDefault() && Presenter->Capture->ShowFlags.SkyLighting);
    Room->Destroy();
    Volume->Destroy();
    auto* Frame = NewObject<UArcadeMinigameView>(World);
    Frame->Initialize();
    auto* UI = NewObject<UArcadeMinigameView>(World);
    UI->Initialize();
    auto* Texture = NewObject<UTextureRenderTarget2D>(World);
    TestTrue(TEXT("Native layout built without designer assets"), Frame->Configure(Texture, UI, 1, FVector2D(1920, 1080)));
    TestNotNull(TEXT("Gameplay UI is nested in frame"), UI->GetParent());
    TestEqual(TEXT("Frame seat assigned"), Frame->Seat, 1);
    Frame->Open();
    TestTrue(TEXT("Default opening completes"), Frame->IsOpeningFinished());
    Frame->Close(FArcadeMinigameResult());
    TestTrue(TEXT("Default closing completes"), Frame->IsClosingFinished());
    ForeignCamera->Destroy();
    World->EndPlay(EEndPlayReason::Quit);
    GEngine->DestroyWorldContext(World);
    World->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArcadeSquareLayoutTest, "Arcade.Minigame.SquareLayout", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FArcadeSquareLayoutTest::RunTest(const FString&)
{
    FArcadePresentationSettings Settings;
    Settings.bSquareCamera = true;
    Settings.WindowSize = FVector2D(800, 800);
    Settings.RenderResolution = FIntPoint(768, 768);
    TestTrue(TEXT("Explicit square texture budget is preserved"), Settings.GetRenderSize() == FIntPoint(768, 768));
    TestTrue(TEXT("Full-size board window on widescreen"), Settings.GetBoardWindowSize(FVector2D(1920, 1080)) == Settings.WindowSize);
    for (const FVector2D Screen : {FVector2D(1440, 1080), FVector2D(800, 900), FVector2D(3840, 720)})
    {
        const FVector2D Board = Settings.GetBoardWindowSize(Screen);
        TestTrue(TEXT("Board squares fit each half"), Board.X == Board.Y && Board.X > 0 &&
            Board.X + Settings.ScreenMargin.X <= Screen.X / 2 && Board.Y + Settings.ScreenMargin.Y <= Screen.Y);
        FVector2D Left, Right, Size0, Size1;
        Settings.GetPracticeFrame(Screen, 0, Left, Size0);
        Settings.GetPracticeFrame(Screen, 1, Right, Size1);
        TestTrue(TEXT("Split practice keeps two separate squares"), Size0 == Size1 && Size0.X == Size0.Y &&
            Left.X + Size0.X < Right.X && Left.Y >= 0 && Left.Y + Size0.Y <= Screen.Y);
    }
    return true;
}

// Check the actual image inside the border and ScaleBox, not the outer viewport size.
static void CheckSquareView(FAutomationTestBase& Test, AArcadeMinigamePresentation* P, UCameraComponent* Camera)
{
    if (!Test.TestNotNull(TEXT("Selected camera"), Camera) || !FMath::IsNearlyEqual(Camera->AspectRatio, 1.f, KINDA_SMALL_NUMBER)) return;
    if (!Test.TestNotNull(TEXT("Square texture"), P->RenderTarget.Get()) || !Test.TestNotNull(TEXT("Square frame"), P->Frame.Get())) return;
    auto* Image = P->Frame->GetWidgetFromName(TEXT("ViewImage"));
    auto* UI = P->Frame->GetWidgetFromName(TEXT("GameUIRoot"));
    if (!Test.TestNotNull(TEXT("Scene image"), Image) || !Test.TestNotNull(TEXT("HUD layer"), UI)) return;
    const auto& Geometry = Image->GetCachedGeometry();
    const FVector2D Pixels = Geometry.GetAbsoluteSize();
    const FVector2D Canvas = Geometry.GetLocalSize();
    const FVector2D Offset = Geometry.GetAbsolutePosition();
    const auto& Outer = P->Frame->GetCachedGeometry();
    const FVector2D Origin = Outer.GetAbsolutePosition();
    const FVector2D Bounds = Outer.GetAbsoluteSize();
    Test.AddInfo(FString::Printf(TEXT("Square RT %dx%d, canvas %s, displayed %s at %s"), P->RenderTarget->SizeX,
        P->RenderTarget->SizeY, *Canvas.ToString(), *Pixels.ToString(), *Offset.ToString()));
    Test.TestTrue(TEXT("Square render target"), P->RenderTarget->SizeX == P->RenderTarget->SizeY);
    if (Camera->GetOwner()->GetLevel() != Camera->GetWorld()->PersistentLevel)
        Test.TestEqual(TEXT("Only room lights on this seat"), int32(P->Capture->ViewLightingChannels.GetMaskForStruct()),
            1 << (P->Frame->Seat + 1));
    Test.TestTrue(TEXT("Shared square HUD coordinates"), Canvas.Equals(FVector2D(1600, 1600), 0.1));
    Test.TestTrue(TEXT("Image displayed without stretching"), Pixels.X > 0 && FMath::Abs(Pixels.X - Pixels.Y) < 1);
    Test.TestTrue(TEXT("No image edges clipped by outer frame"), Offset.X >= Origin.X - 1 && Offset.Y >= Origin.Y - 1 &&
        Offset.X + Pixels.X <= Origin.X + Bounds.X + 1 && Offset.Y + Pixels.Y <= Origin.Y + Bounds.Y + 1);
    Test.TestTrue(TEXT("HUD covers the same image"), Offset.Equals(UI->GetCachedGeometry().GetAbsolutePosition(), 0.5) &&
        Pixels.Equals(UI->GetCachedGeometry().GetAbsoluteSize(), 0.5));
    FMinimalViewInfo Source;
    Camera->GetCameraView(0.f, Source);
    Test.TestTrue(TEXT("Capture follows source camera"), P->Capture->GetComponentLocation().Equals(Source.Location, 0.01) &&
        P->Capture->GetComponentRotation().Equals(Source.Rotation, 0.01) &&
        FMath::IsNearlyEqual(P->Capture->FOVAngle, Source.FOV));
}

/** Opt-in rendered smoke test: launch -game L_Main; optionally supply -ArcadePresentationMap=/Game/Folder/Map.Map. */
DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FArcadeRenderedFinish, FAutomationTestBase*, Test);
bool FArcadeRenderedFinish::Update()
{
    for (const auto& Context : GEngine->GetWorldContexts())
        if (Context.WorldType == EWorldType::Game)
            for (TActorIterator<AArcadeMinigameInstanceHost> It(Context.World()); It; ++It)
                if (It->Seat == 0) Test->TestTrue(TEXT("Rendered run accepts completion"), It->ActiveRun && It->ActiveRun->Finish(2.5));
    return true;
}
DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FArcadeRenderedCleanup, FAutomationTestBase*, Test);
bool FArcadeRenderedCleanup::Update()
{
    for (const auto& Context : GEngine->GetWorldContexts())
        if (Context.WorldType == EWorldType::Game)
        {
            UWorld* World = Context.World();
            for (TActorIterator<AArcadeMinigameInstanceHost> It(World); It; ++It)
                if (It->Seat == 0)
                {
                    Test->TestEqual(TEXT("Finished rendered instance unloaded"), It->State, EArcadeInstanceState::Idle);
                    Test->TestNull(TEXT("Presentation released"), It->Presentation.Get());
                    auto* Board = Cast<AArcadeBoardGameMode>(World->GetAuthGameMode());
                    auto* Input = World->GetGameInstance()->GetSubsystem<UArcadeInputSubsystem>();
                    Test->TestTrue(TEXT("Rendered run restores board input"), Board && Input->GetInputReceiver(0) == Board->GetSeatCharacter(0));
                }
                else Test->TestTrue(TEXT("Other rendered instance continues"), It->State == EArcadeInstanceState::Running && It->Presentation && It->Presentation->Frame->IsInViewport());
        }
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArcadePresentationRuntimeTest, "Arcade.Minigame.PresentationRuntime", EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FArcadePresentationRuntimeTest::RunTest(const FString& Parameters)
{
    UWorld* World = nullptr;
    for (const auto& Context : GEngine->GetWorldContexts())
        if (Context.WorldType == EWorldType::Game) { World = Context.World(); break; }
    if (!TestNotNull(TEXT("Running game world"), World)) return false;
    TArray<AArcadeMinigameInstanceHost*> Hosts;
    for (TActorIterator<AArcadeMinigameInstanceHost> It(World); It; ++It) Hosts.Add(*It);
    TestEqual(TEXT("Two configured L_Main hosts"), Hosts.Num(), 2);
    if (Hosts.Num() != 2) return false;
    // Formal boards no longer auto-start. Keep this isolated presentation regression runnable.
    if (Parameters.IsEmpty())
    {
        for (TActorIterator<AArcadeBoardRound> It(World); It; ++It) TestTrue(TEXT("Explicit match start"), It->StartNewRound());
        FString Map;
        FParse::Value(FCommandLine::Get(), TEXT("ArcadePresentationMap="), Map);
        for (auto* Host : Hosts)
        {
            if (Host->State != EArcadeInstanceState::Idle) continue;
            const auto Original = Host->MinigameMap;
            if (!Map.IsEmpty()) Host->MinigameMap = TSoftObjectPtr<UWorld>(FSoftObjectPath(Map));
            TestTrue(TEXT("Explicit presentation test start"), Host->StartMinigame());
            Host->MinigameMap = Original;
        }
        ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(3.f));
        ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]() { RunTest(TEXT("VerifyStartedHosts")); return true; }));
        return true;
    }
    UTextureRenderTarget2D* FirstRT = nullptr;
    TOptional<FVector2D> FirstPosition;
    for (auto* Host : Hosts)
    {
        TestEqual(TEXT("Instance running with presentation"), Host->State, EArcadeInstanceState::Running);
        auto* P = Host->Presentation.Get();
        if (!TestNotNull(TEXT("Presentation exists"), P)) continue;
        if (!TestNotNull(TEXT("RenderTarget exists"), P->RenderTarget.Get())) continue;
        TestEqual(TEXT("Linear floating-point capture target"), P->RenderTarget->GetFormat(), PF_FloatRGBA);
        TestFalse(TEXT("No implicit sRGB texture conversion"), P->RenderTarget->IsSRGB());
        TestEqual(TEXT("Capture output gamma is linear"), P->RenderTarget->GetDisplayGamma(), 1.f);
        TestTrue(TEXT("Frame visible in viewport"), P->Frame && P->Frame->IsInViewport());
        if (P->Frame)
        {
            const FVector2D Position = P->Frame->GetCachedGeometry().GetAbsolutePosition();
            if (FirstPosition.IsSet()) TestTrue(TEXT("Seat windows occupy different screen positions"), FMath::Abs(Position.X - FirstPosition->X) > 10);
            FirstPosition = Position;
        }
        if (Host->ActiveEntry) CheckSquareView(*this, P, Host->ActiveEntry->GetMinigameCamera());
        TestTrue(TEXT("Sample HUD nested"), P->GameUI && P->GameUI->GetParent());
        if (FirstRT) TestTrue(TEXT("Each seat owns a separate RT"), FirstRT != P->RenderTarget);
        FirstRT = P->RenderTarget;
        TArray<FColor> Pixels;
        const bool Read = P->RenderTarget->GameThread_GetRenderTargetResource()->ReadPixels(Pixels);
        TestTrue(TEXT("GPU pixels read"), Read && Pixels.Num() > 0);
        if (Read && Pixels.Num())
        {
            bool NonUniform = false;
            uint8 MaxAlpha = 0;
            for (const auto& Pixel : Pixels)
            {
                NonUniform |= Pixel.R != Pixels[0].R || Pixel.G != Pixels[0].G || Pixel.B != Pixels[0].B;
                MaxAlpha = FMath::Max(MaxAlpha, Pixel.A);
            }
            TestTrue(TEXT("Capture contains scene detail"), NonUniform);
            TestTrue(TEXT("Texture not entirely transparent"), MaxAlpha > 0);
            TArray64<uint8> PNG;
            FImageUtils::PNGCompressImageArray(P->RenderTarget->SizeX, P->RenderTarget->SizeY, Pixels, PNG);
            FFileHelper::SaveArrayToFile(PNG, *FString::Printf(TEXT("%sScreenshots/MinigameSeat%d.png"), *FPaths::ProjectSavedDir(), Host->Seat));
        }
        auto* PC = World->GetFirstPlayerController();
        TestTrue(TEXT("Main camera not stolen"), PC && PC->GetViewTarget() && PC->GetViewTarget()->GetLevel() == World->PersistentLevel);
    }
    FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Screenshots/MinigamePresentation.png"), true, false);
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.f));
    ADD_LATENT_AUTOMATION_COMMAND(FArcadeRenderedFinish(this));
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.f));
    ADD_LATENT_AUTOMATION_COMMAND(FArcadeRenderedCleanup(this));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArcadeStandalonePresentationRuntimeTest, "Arcade.Minigame.StandalonePresentationRuntime", EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FArcadeStandalonePresentationRuntimeTest::RunTest(const FString&)
{
    UWorld* World = nullptr;
    for (const auto& Context : GEngine->GetWorldContexts())
        if (Context.WorldType == EWorldType::Game) { World = Context.World(); break; }
    if (!TestNotNull(TEXT("Standalone world"), World)) return false;
    auto* Mode = Cast<AArcadeMinigameTestGameMode>(World->GetAuthGameMode());
    if (!TestNotNull(TEXT("Shared standalone host"), Mode)) return false;
    if (!TestNotNull(TEXT("Standalone session"), Mode->TestSession.Get())) return false;
    TestEqual(TEXT("Standalone running through capture path"), Mode->TestSession->State, EArcadeMinigameState::Running);
    auto* P = Mode->Presentation.Get();
    if (!TestNotNull(TEXT("Common presenter"), P)) return false;
    TestTrue(TEXT("Standalone frame ready and displayed"), P->IsReady() && P->Frame->IsInViewport());
    for (TActorIterator<AArcadeMinigameEntry> It(World); It; ++It)
        if (It->GetLevel() == World->PersistentLevel) CheckSquareView(*this, P, It->GetMinigameCamera());
    TestTrue(TEXT("Standalone gameplay UI nested"), P->GameUI && P->GameUI->GetParent());
    TestTrue(TEXT("Standalone completion accepted"), Mode->TestSession->Finish(1.5));
    Mode->Tick(0);
    TestTrue(TEXT("Standalone retains result frame"), P->Frame->IsInViewport());
    FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Screenshots/MinigameStandalone.png"), true, false);
    ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.f));
    return true;
}
#endif



