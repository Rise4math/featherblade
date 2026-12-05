#pragma once

#include "CoreMinimal.h"
#include "FeatherTypes.h"
#include "GameFramework/HUD.h"
#include "FeatherHUD.generated.h"

class AFeatherMatchMode;

UCLASS()
class FEATHER_API AFeatherHUD : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;
    bool TryClick(float X, float Y);

private:
    enum class EButton : uint8 { Resume, Restart, Wind, Thunder, Mirror };
    struct FButton { EButton Kind; FVector2D Position, Size; };
    TArray<FButton> Buttons;
    float Scale = 1.f;
    float Width = 0.f;
    float Height = 0.f;

    void Label(const FString& Text, float X, float Y, const FLinearColor& Color, float Size = 1.f, bool bCenter = false);
    void Rect(float X, float Y, float W, float H, const FLinearColor& Color);
    void Meter(const FString& Name, float Value, float X, float Y, float W, const FLinearColor& Color);
    void Button(EButton Kind, const FString& Title, const FString& Detail, float X, float Y, float W, float H);
    void DrawMatch(const FFeatherFrame& State);
    void DrawShuttle(const FFeatherFrame& State);
    void DrawMenu(const FFeatherFrame& State);
    AFeatherMatchMode* MatchMode() const;
};
