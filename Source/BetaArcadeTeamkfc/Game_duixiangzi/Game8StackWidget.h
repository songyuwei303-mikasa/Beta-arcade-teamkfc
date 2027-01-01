#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Game8StackWidget.generated.h"

/** Minimal readout for the existing arcade view. */
UCLASS()
class UGame8StackWidget : public UUserWidget
{
    GENERATED_BODY()
public:
    void Present(int32 Seconds, int32 Points, int32 Boxes);

protected:
    virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Clip,
        FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;

private:
    FString Readout;
};
