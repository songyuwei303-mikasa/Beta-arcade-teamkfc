#if WITH_DEV_AUTOMATION_TESTS
#include "ArcadeBoardCharacter.h"
#include "ArcadeBoardGameMode.h"
#include "ArcadeBoardRound.h"
#include "ArcadeClubMenu.h"
#include "ArcadeInputSubsystem.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Animation/BlendSpace1D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "UnrealClient.h"

namespace
{
// Run with L_Main -game. Play once with default cards and once with explicit reversed choices.
class FBoardAppearanceCommand final : public IAutomationLatentCommand
{
public:
    explicit FBoardAppearanceCommand(FAutomationTestBase* InTest) : Test(InTest) {}
    bool Update() override
    {
        UWorld* World = nullptr;
        for (const auto& Context : GEngine->GetWorldContexts())
            if (Context.WorldType == EWorldType::Game) { World = Context.World(); break; }
        auto* Board = World ? World->GetAuthGameMode<AArcadeBoardGameMode>() : nullptr;
        if (!Test->TestTrue(TEXT("Requires the two players in L_Main"), Board && Board->AreBoardCharactersReady())) return true;
        TActorIterator<AArcadeBoardRound> Round(World);
        if (!Test->TestTrue(TEXT("Board round exists"), !!Round)) return true;
        const double Now = World->GetTimeSeconds();
        if (Phase == 3)
        {
            // Compare local poses over a run cycle. Two fixed instants can hit identical poses.
            for (int32 I = 0; I < 2; ++I)
            {
                auto* Mesh = Board->GetSeatCharacter(I)->GetMesh();
                const FVector Ankle = Mesh->GetSocketTransform(TEXT("Ankle_L"), RTS_Component).GetTranslation();
                if (Now >= NextCheck - 0.3)
                {
                    if (!RunStart[I].IsSet()) RunStart[I] = Ankle;
                    Excursion[I] = FMath::Max(Excursion[I], FVector::Distance(Ankle, RunStart[I].GetValue()));
                }
            }
        }
        // Screenshot readback can advance the world clock in a single large step.
        // Wait for the animation and the movement component to evaluate on successive frames.
        if (Now < NextCheck || GFrameCounter < CheckFrame) return false;
        auto* Input = World->GetGameInstance()->GetSubsystem<UArcadeInputSubsystem>();
        if (Phase == 7)
        {
            if (Round->FlowState != EArcadeFlowState::MainMenu)
            {
                if (Now < NextCheck + 5) return false;
                Test->AddError(TEXT("Timed out returning to the main menu"));
                return true;
            }
            if (bSwap)
            {
                Test->TestTrue(TEXT("Restore default appearance"), Round->SetAngelSeat(0));
                return true;
            }
            Phase = 0;
            bSwap = true;
        }
        auto CheckModels = [&](int32 AngelSeat)
        {
            Test->TestEqual(TEXT("Round role matches models"), Round->AngelSeat, AngelSeat);
            for (int32 I = 0; I < 2; ++I)
            {
                auto* Player = Board->GetSeatCharacter(I);
                auto* Mesh = Player->GetMesh();
                Test->TestEqual(TEXT("Logical seat unchanged"), Player->GetSeat(), I);
                Test->TestEqual(TEXT("Assigned role"), Player->bIsAngel, I == AngelSeat);
                Test->TestEqual(TEXT("Visible character model"), GetNameSafe(Mesh->GetSkeletalMeshAsset()),
                    FString(I == AngelSeat ? TEXT("ANI_01") : TEXT("demon-RIG")));
                for (auto* Part : TInlineComponentArray<UStaticMeshComponent*>(Player))
                    if (Part->GetFName() == TEXT("PlaceholderBody"))
                        Test->TestFalse(TEXT("No placeholder cube"), Part->IsVisible());
            }
        };
        if (Phase == 0)
        {
            if (!bSwap) CheckModels(0);
            auto* Menu = Input ? Cast<UArcadeClubMenu>(Input->GetInputReceiver(0)) : nullptr;
            if (!Test->TestNotNull(TEXT("Local game menu"), Menu)) return true;
            Menu->Pointer(EClubControl::Home, 0, true);
            for (int32 I = 0; I < 2; ++I)
            {
                RunStart[I].Reset();
                Excursion[I] = 0;
                if (bSwap)
                {
                    IArcadeInputReceiver::Execute_ArcadeDirection(Menu, I, FVector2D(I == 0 ? -1 : 1, 0));
                    IArcadeInputReceiver::Execute_ArcadeDirection(Menu, I, FVector2D::ZeroVector);
                }
                else Menu->Pointer(EClubControl::Player, I, true);
            }
            for (int32 I = 0; I < 2; ++I)
            {
                IArcadeInputReceiver::Execute_ArcadeButton(Menu, I, EArcadeInputAction::Confirm, true);
                IArcadeInputReceiver::Execute_ArcadeButton(Menu, I, EArcadeInputAction::Confirm, false);
            }
            if (!Test->TestEqual(TEXT("Two ready players start local game"), Round->FlowState, EArcadeFlowState::Playing)) return true;
            CheckModels(bSwap ? 1 : 0);
        }
        else
        {
            for (int32 I = 0; I < 2; ++I)
            {
                auto* Player = Board->GetSeatCharacter(I);
                auto* Mesh = Player->GetMesh();
                auto* Anim = Mesh->GetSingleNodeInstance();
                if (!Test->TestTrue(TEXT("Each seat owns its receiver"), Input && Input->GetInputReceiver(I) == Player) ||
                    !Test->TestTrue(TEXT("Active locomotion player"), Anim && Cast<UBlendSpace1D>(Anim->GetCurrentAsset()))) return true;

                FVector Position, Filtered;
                Anim->GetBlendSpaceState(Position, Filtered);
                const bool bMoving = Phase == 3 || (Phase == 2 && I == 0) || (Phase == 4 && I == 1);
                Test->TestTrue(TEXT("Independent speed input"), bMoving ? Position.X > 60 : Position.X < 1);
                const FVector Head = Mesh->GetSocketLocation(TEXT("Head_M"));
                const FVector Foot = Mesh->GetSocketLocation(TEXT("Ankle_L"));
                Test->TestTrue(TEXT("Upright animated pose"), Head.Z > Foot.Z + 35);
                if (Phase == 3)
                {
                    Test->TestTrue(TEXT("Feet animate during sustained movement"), Excursion[I] > 1.0);
                    Test->AddInfo(FString::Printf(TEXT("P%d %s running ankle excursion %.1f cm"),
                        I+1, *GetNameSafe(Mesh->GetSkeletalMeshAsset()), Excursion[I]));
                }
                if (bMoving)
                {
                    const double Distance = FVector::Dist2D(Player->GetActorLocation(), PreviousLocation[I]);
                    Test->TestTrue(TEXT("The controlled player travels"), Distance > 25);
                    Test->TestTrue(TEXT("Mesh faces travel direction"),
                        FVector::DotProduct(Mesh->GetRightVector(), Player->GetVelocity().GetSafeNormal2D()) > 0.9);
                }
                else
                {
                    Test->TestTrue(TEXT("Idle after braking"), Player->GetVelocity().Size2D() < 1.0);
                    if (Phase > 1 && !WasMoving[I])
                        Test->TestTrue(TEXT("Idle player stays put"), Player->GetActorLocation().Equals(PreviousLocation[I], 1.0));
                }
                WasMoving[I] = bMoving;
                PreviousLocation[I] = Player->GetActorLocation();
                const bool bGo = Phase == 2 || Phase == (I == 0 ? 1 : 3);
                IArcadeInputReceiver::Execute_ArcadeDirection(Player, I, bGo ?
                    FVector2D(I == 0 ? 0.94 : -0.94, -0.32) : FVector2D::ZeroVector);
            }
            if (Phase == 1 || Phase == 3 || Phase == 5)
                FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() /
                    FString::Printf(TEXT("Screenshots/BoardPlayers%s%d.png"), bSwap ? TEXT("Swapped") : TEXT(""), Phase), true, false);
            if (Phase == 6 && !Test->TestTrue(TEXT("Finish match"), Round->ReturnToMainMenu())) return true;
        }
        NextCheck = Now + (Phase == 2 ? 0.68 : 0.4);
        CheckFrame = GFrameCounter + 6;
        ++Phase;
        return false;
    }
private:
    FAutomationTestBase* Test;
    double NextCheck = 0;
    uint64 CheckFrame = 0;
    int32 Phase = 0;
    bool bSwap = false;
    FVector PreviousLocation[2];
    TOptional<FVector> RunStart[2];
    double Excursion[2] = {};
    bool WasMoving[2] = {};
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBoardAppearanceRuntime, "Arcade.Board.AppearanceRuntime",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)
bool FBoardAppearanceRuntime::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FBoardAppearanceCommand(this));
    return true;
}
#endif
