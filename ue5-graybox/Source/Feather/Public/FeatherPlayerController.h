#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "FeatherPlayerController.generated.h"

class AFeatherMatchMode;
enum class EFeatherInput : uint8 { Idle, Swing, Counter, Skill };

// Gives the local controller normal possession. The simulation owns the athlete's movement.
UCLASS(NotBlueprintable)
class FEATHER_API AFeatherInputPawn : public APawn
{
    GENERATED_BODY()

public:
    AFeatherInputPawn();
};

UCLASS()
class FEATHER_API AFeatherPlayerController : public APlayerController
{
    GENERATED_BODY()

public:
    AFeatherPlayerController();
    FVector2D MoveAxis() const { return FVector2D(Depth, Width); }
    EFeatherInput TakeAction();
    bool TakeDash();
    void ClearActions();

protected:
    virtual void BeginPlay() override;
    virtual void SetupInputComponent() override;

private:
    AFeatherMatchMode* MatchMode() const;
    void DepthInput(float Value) { Depth = Value; }
    void WidthInput(float Value) { Width = Value; }
    void Primary();
    void Counter();
    void Skill();
    void Dash();
    void Select1();
    void Select2();
    void Select3();
    void Select4();
    void Select5();
    void Select(int32 Number);
    void Pause();
    void Assist();
    void Difficulty();
    void Restart();

    float Depth = 0.f;
    float Width = 0.f;
    EFeatherInput Pending = EFeatherInput::Idle;
    bool bDash = false;
};
