#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Game6DartScoreWidget.generated.h"

/** Lightweight, read-only overlay hosted inside the Arcade presentation. */
UCLASS()
class BETAARCADETEAMKFC_API UGame6DartScoreWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    void Present(int32 Score, int32 Seconds, int32 Delta);

protected:
    virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip,
        FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;

private:
    int32 Points = 0;
    int32 TimeLeft = -1;
    int32 Change = 0;
};
