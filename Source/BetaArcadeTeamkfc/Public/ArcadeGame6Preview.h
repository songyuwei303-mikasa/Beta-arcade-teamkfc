#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ArcadeGame6Preview.generated.h"

class AArcadeGame6Entry;
class IInputProcessor;
class UUserWidget;

/** Standalone, single-player Game 6 preview. */
UCLASS()
class BETAARCADETEAMKFC_API AArcadeGame6Preview : public AGameModeBase
{
    GENERATED_BODY()
public:
    AArcadeGame6Preview();
    virtual void StartPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    UPROPERTY(Transient) TObjectPtr<AArcadeGame6Entry> Entry;
    UPROPERTY(Transient) TObjectPtr<UUserWidget> GameUI;
    TSharedPtr<IInputProcessor> PreviewInput;
};
