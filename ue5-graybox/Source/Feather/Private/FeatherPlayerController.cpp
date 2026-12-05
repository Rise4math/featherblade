#include "FeatherPlayerController.h"

#include "Components/InputComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "FeatherHUD.h"
#include "FeatherMatchMode.h"

AFeatherInputPawn::AFeatherInputPawn()
{
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("InputOrigin"));
}

AFeatherPlayerController::AFeatherPlayerController()
{
    bShowMouseCursor = true;
    bAutoManageActiveCameraTarget = false;
}

void AFeatherPlayerController::BeginPlay()
{
    Super::BeginPlay();
    if (IsLocalController())
    {
        FInputModeGameAndUI InputMode;
        InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        InputMode.SetHideCursorDuringCapture(false);
        SetInputMode(InputMode);
    }
}

void AFeatherPlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();
    InputComponent->BindAxis(TEXT("CourtDepth"), this, &AFeatherPlayerController::DepthInput);
    InputComponent->BindAxis(TEXT("CourtWidth"), this, &AFeatherPlayerController::WidthInput);
    InputComponent->BindAction(TEXT("FeatherSwing"), IE_Pressed, this, &AFeatherPlayerController::Primary);
    InputComponent->BindAction(TEXT("FeatherCounter"), IE_Pressed, this, &AFeatherPlayerController::Counter);
    InputComponent->BindAction(TEXT("FeatherDash"), IE_Pressed, this, &AFeatherPlayerController::Dash);
    InputComponent->BindAction(TEXT("FeatherSkill"), IE_Pressed, this, &AFeatherPlayerController::Skill);
    InputComponent->BindAction(TEXT("FeatherSelect1"), IE_Pressed, this, &AFeatherPlayerController::Select1);
    InputComponent->BindAction(TEXT("FeatherSelect2"), IE_Pressed, this, &AFeatherPlayerController::Select2);
    InputComponent->BindAction(TEXT("FeatherSelect3"), IE_Pressed, this, &AFeatherPlayerController::Select3);
    InputComponent->BindAction(TEXT("FeatherSelect4"), IE_Pressed, this, &AFeatherPlayerController::Select4);
    InputComponent->BindAction(TEXT("FeatherSelect5"), IE_Pressed, this, &AFeatherPlayerController::Select5);
    InputComponent->BindAction(TEXT("FeatherPause"), IE_Pressed, this, &AFeatherPlayerController::Pause);
    InputComponent->BindAction(TEXT("FeatherAssist"), IE_Pressed, this, &AFeatherPlayerController::Assist);
    InputComponent->BindAction(TEXT("FeatherDifficulty"), IE_Pressed, this, &AFeatherPlayerController::Difficulty);
    InputComponent->BindAction(TEXT("FeatherRestart"), IE_Pressed, this, &AFeatherPlayerController::Restart);
}

AFeatherMatchMode* AFeatherPlayerController::MatchMode() const
{
    return GetWorld()->GetAuthGameMode<AFeatherMatchMode>();
}

void AFeatherPlayerController::Primary()
{
    if (auto* HUD = Cast<AFeatherHUD>(GetHUD()))
    {
        float X = 0.f;
        float Y = 0.f;
        if (GetMousePosition(X, Y) && HUD->TryClick(X, Y))
        {
            return;
        }
    }
    Pending = EFeatherInput::Swing;
}

void AFeatherPlayerController::Counter() { Pending = EFeatherInput::Counter; }
void AFeatherPlayerController::Skill() { Pending = EFeatherInput::Skill; }
void AFeatherPlayerController::Dash() { bDash = true; }
void AFeatherPlayerController::Select1() { Select(1); }
void AFeatherPlayerController::Select2() { Select(2); }
void AFeatherPlayerController::Select3() { Select(3); }
void AFeatherPlayerController::Select4() { Select(4); }
void AFeatherPlayerController::Select5() { Select(5); }
void AFeatherPlayerController::Select(int32 Number) { if (auto* Mode = MatchMode()) Mode->Select(Number); }
void AFeatherPlayerController::Pause() { if (auto* Mode = MatchMode()) Mode->TogglePause(); }
void AFeatherPlayerController::Assist() { if (auto* Mode = MatchMode()) Mode->ToggleAssist(); }
void AFeatherPlayerController::Difficulty() { if (auto* Mode = MatchMode()) Mode->CycleDifficulty(); }
void AFeatherPlayerController::Restart() { if (auto* Mode = MatchMode()) Mode->RestartRun(); }

EFeatherInput AFeatherPlayerController::TakeAction()
{
    const EFeatherInput Action = Pending;
    Pending = EFeatherInput::Idle;
    return Action;
}

bool AFeatherPlayerController::TakeDash()
{
    const bool Pressed = bDash;
    bDash = false;
    return Pressed;
}

void AFeatherPlayerController::ClearActions()
{
    Pending = EFeatherInput::Idle;
    bDash = false;
}
