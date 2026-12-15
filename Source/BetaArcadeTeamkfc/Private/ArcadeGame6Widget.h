#pragma once

#include "Blueprint/UserWidget.h"
#include "ArcadeGame6Round.h"
#include "ArcadeGame6Art.h"
#include "ArcadeGame6Widget.generated.h"

/** Transparent overlay for the 3D machine. */
UCLASS()
class UArcadeGame6Widget : public UUserWidget
{
    GENERATED_BODY()
public:
    void Present(const FGame6Round& Round, bool bArrows, const FGame6Art& InArt, const FVector2f* Points);

protected:
    virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip,
        FSlateWindowElementList& Elements, int32 LayerId, const FWidgetStyle& Style, bool bParentEnabled) const override;

private:
    FGame6Round View;
    UPROPERTY(Transient) FGame6Art Artwork;
    FVector2f Centres[4] = {};
    bool bReady = false;
    bool bUseArrows = false;
};
