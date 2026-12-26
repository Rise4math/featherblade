#include "FeatherHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "FeatherMatchMode.h"
#include "GameFramework/PlayerController.h"

namespace
{
const FLinearColor Panel(.025f, .045f, .055f, .94f);
const FLinearColor Stroke(.12f, .22f, .26f, 1.f);
const FLinearColor White(.94f, .97f, .96f);
const FLinearColor Muted(.62f, .71f, .74f);
const FLinearColor Blue(.27f, .80f, .98f);
const FLinearColor Coral(1.f, .48f, .34f);
const FLinearColor Mint(.44f, 1.f, .72f);
const FLinearColor Amber(1.f, .76f, .28f);
const TCHAR* const ShotNames[] = {TEXT("CLEAR"), TEXT("SMASH"), TEXT("DROP"), TEXT("DRIVE"), TEXT("NET")};
const TCHAR* const Levels[] = {TEXT("EASY"), TEXT("STANDARD"), TEXT("HARD")};
const TCHAR* const Blessings[] = {TEXT(""), TEXT("WIND"), TEXT("THUNDER"), TEXT("MIRROR")};
}

AFeatherMatchMode* AFeatherHUD::MatchMode() const
{
    return GetWorld()->GetAuthGameMode<AFeatherMatchMode>();
}

void AFeatherHUD::Label(const FString& Text, float X, float Y, const FLinearColor& Color, float Size, bool bCenter)
{
    UFont* Font = GEngine->GetMediumFont();
    if (!Font) return;
    const float TextScale = Size * Scale;
    float TextWidth = 0.f;
    float TextHeight = 0.f;
    if (bCenter) GetTextSize(Text, TextWidth, TextHeight, Font, TextScale);
    DrawText(Text, Color, X * Scale - TextWidth * .5f, Y * Scale, Font, TextScale);
}

void AFeatherHUD::Rect(float X, float Y, float W, float H, const FLinearColor& Color)
{
    DrawRect(Color, X * Scale, Y * Scale, W * Scale, H * Scale);
}

void AFeatherHUD::Meter(const FString& Name, float Value, float X, float Y, float W, const FLinearColor& Color)
{
    Label(Name, X, Y, Muted, .74f);
    Label(FString::Printf(TEXT("%d"), FMath::RoundToInt(Value)), X+W-24, Y, White, .74f);
    Rect(X, Y+15, W, 4, Stroke);
    Rect(X, Y+15, W * FMath::Clamp(Value/100.f, 0.f, 1.f), 4, Color);
}

void AFeatherHUD::Button(EButton Kind, const FString& Title, const FString& Detail, float X, float Y, float W, float H)
{
    Buttons.Add({Kind, FVector2D(X,Y), FVector2D(W,H)});
    float MouseX = 0;
    float MouseY = 0;
    const auto* PC = GetOwningPlayerController();
    const bool bHover = PC && PC->GetMousePosition(MouseX, MouseY) &&
        MouseX >= X*Scale && MouseX <= (X+W)*Scale && MouseY >= Y*Scale && MouseY <= (Y+H)*Scale;
    Rect(X, Y, W, H, bHover ? FLinearColor(.12f,.27f,.31f,1.f) : FLinearColor(.065f,.123f,.145f,1.f));
    Rect(X, Y, W, 2, bHover ? Blue : Stroke);
    Label(Title, X+W/2, Y+(Detail.IsEmpty() ? 18 : 12), White, 1.05f, true);
    if (!Detail.IsEmpty()) Label(Detail, X+W/2, Y+42, Muted, .73f, true);
}

bool AFeatherHUD::TryClick(float X, float Y)
{
    auto* Game = MatchMode();
    if (!Game || Scale <= 0.f) return false;
    const auto State = Game->GetFeatherFrame();
    if (!State.bPaused && State.Phase != EFeatherPhase::Blessing &&
        State.Phase != EFeatherPhase::Won && State.Phase != EFeatherPhase::Lost) return false;
    const FVector2D Mouse(X/Scale, Y/Scale);
    for (const auto& ButtonItem : Buttons)
    {
        const FVector2D Diff = Mouse - ButtonItem.Position;
        if (Diff.X < 0 || Diff.Y < 0 || Diff.X > ButtonItem.Size.X || Diff.Y > ButtonItem.Size.Y) continue;
        switch (ButtonItem.Kind)
        {
            case EButton::Resume: Game->TogglePause(); break;
            case EButton::Restart: Game->RestartRun(); break;
            case EButton::Wind: Game->Select(1); break;
            case EButton::Thunder: Game->Select(2); break;
            case EButton::Mirror: Game->Select(3); break;
        }
        return true;
    }
    return true; // Consume clicks on modal backgrounds.
}

void AFeatherHUD::DrawMatch(const FFeatherFrame& State)
{
    const float Centre = Width/2;
    Rect(Centre-171, 18, 342, 80, Panel);
    Rect(Centre-171, 18, 171, 2, Blue);
    Rect(Centre, 18, 171, 2, Coral);
    Label(TEXT("YOU"), Centre-92, 30, Blue, .76f, true);
    Label(State.bBoss ? TEXT("TOWER KEEPER") : TEXT("CHALLENGER"), Centre+92, 30, Coral, .76f, true);
    Label(FString::Printf(TEXT("%d"), State.PlayerScore), Centre-92, 47, White, 2.1f, true);
    Label(FString::Printf(TEXT("%d"), State.OpponentScore), Centre+92, 47, White, 2.1f, true);
    Label(State.bBoss ? (State.bBossPhase2 ? TEXT("PHASE II") : TEXT("PHASE I")) : TEXT("MATCH 1"),
        Centre, 61, Muted, .76f, true);

    Rect(20, 22, 252, 63, Panel);
    Meter(TEXT("OPPONENT BALANCE"), State.OpponentBalance, 34, 35, 224, Coral);
    Label(State.bOpponentAttacks ? TEXT("ATTACKING") : TEXT("RALLYING"), 34, 61, Muted, .75f);

    Rect(Width-248, 22, 228, 63, Panel);
    Label(FString::Printf(TEXT("K   DIFFICULTY    %s"), Levels[static_cast<uint8>(State.Difficulty)]),
        Width-235, 35, White, .72f);
    Label(State.bAssist ? TEXT("T   LANDING AID    ON") : TEXT("T   LANDING AID    OFF"), Width-235, 60, Muted, .72f);

    Rect(20, Height-151, 252, 108, Panel);
    Meter(TEXT("BALANCE"), State.PlayerBalance, 34, Height-137, 224, Blue);
    Meter(TEXT("STAMINA"), State.Stamina, 34, Height-108, 224, Mint);
    Meter(TEXT("AP"), State.AP, 34, Height-79, 224, State.AP>=State.SkillCost ? Amber : Blue);

    constexpr float Cell = 68;
    const float ShotX = Width - 20 - 5*Cell;
    Rect(ShotX-8, Height-123, 5*Cell+8, 80, Panel);
    const FString Skill = State.AP>=State.SkillCost ? TEXT("Q  GALE BREAK READY")
        : FString::Printf(TEXT("Q  GALE BREAK   %d / %d AP"), FMath::RoundToInt(State.AP), FMath::RoundToInt(State.SkillCost));
    Label(Skill, ShotX+6, Height-113, State.AP>=State.SkillCost ? Amber : Muted, .78f);
    for (int32 Index = 0; Index < 5; ++Index)
    {
        const float X = ShotX + Index*Cell;
        const bool bActive = Index == static_cast<uint8>(State.Shot);
        Rect(X+2, Height-90, Cell-5, 36, bActive ? FLinearColor(.07f,.28f,.35f,1.f) : Panel);
        if (bActive) Rect(X+2, Height-90, Cell-5, 2, Blue);
        Label(FString::Printf(TEXT("%d"), Index+1), X+Cell/2, Height-86, bActive ? Blue : Muted, .70f, true);
        Label(ShotNames[Index], X+Cell/2, Height-72, White, .70f, true);
    }
    if (State.Blessing != EFeatherBlessing::None)
    {
        Label(FString::Printf(TEXT("BLESSING  /  %s"), Blessings[static_cast<uint8>(State.Blessing)]),
            ShotX+4, Height-147, Amber, .79f);
    }

    if (!State.Feedback.IsEmpty())
    {
        Rect(Centre-190, 116, 380, 33, Panel);
        Label(State.Feedback, Centre, 124, Amber, .88f, true);
    }
    if (State.Phase == EFeatherPhase::Serve)
    {
        Rect(Centre-164, Height-115, 328, 42, Panel);
        Label(State.bPlayerServes ? TEXT("LEFT CLICK TO SERVE") : TEXT("OPPONENT SERVING"), Centre, Height-104,
            State.bPlayerServes ? Blue : Coral, 1.05f, true);
    }
    else if (State.bInReach)
    {
        Rect(Centre-142, Height-115, 284, 42, Panel);
        Label(State.bCounterWindow ? TEXT("COUNTER NOW  [RMB]") : TEXT("IN REACH  [LMB]"), Centre, Height-104,
            State.bCounterWindow ? Mint : White, .98f, true);
    }
    else if (State.bPredictionVisible)
    {
        Rect(Centre-108, Height-112, 216, 34, Panel);
        Label(FString::Printf(TEXT("LANDING  %.1f s  /  %s"), State.LandingSeconds, State.bPredictedIn ? TEXT("IN") : TEXT("OUT")),
            Centre, Height-104, State.bPredictedIn ? Amber : Coral, .84f, true);
    }

    Rect(0, Height-31, Width, 31, FLinearColor(.024f,.04f,.052f,.85f));
    Label(TEXT("WASD  Move      Mouse  Aim      LMB  Hit      RMB  Counter      Space  Dash      Esc  Pause"),
        Centre, Height-23, Muted, .81f, true);
}

void AFeatherHUD::DrawShuttle(const FFeatherFrame& State)
{
    const auto* PC = GetOwningPlayerController();
    FVector2D Screen;
    if (!PC || !PC->ProjectWorldLocationToScreen(State.Shuttle, Screen)) return;
    const float X = FMath::Clamp(static_cast<float>(Screen.X), 12.f*Scale, (Width-12)*Scale);
    const float Y = FMath::Clamp(static_cast<float>(Screen.Y), 106.f*Scale, (Height-40)*Scale);
    const float Radius = (State.bInReach ? 12.f : 8.f) * Scale;
    const float Length = 4.f * Scale;
    const FLinearColor Color = State.bCounterWindow ? Mint : State.bInReach ? Blue : White;
    DrawLine(X-Radius, Y, X-Radius+Length, Y, Color, 2.f*Scale);
    DrawLine(X+Radius-Length, Y, X+Radius, Y, Color, 2.f*Scale);
    DrawLine(X, Y-Radius, X, Y-Radius+Length, Color, 2.f*Scale);
    DrawLine(X, Y+Radius-Length, X, Y+Radius, Color, 2.f*Scale);
}

void AFeatherHUD::DrawMenu(const FFeatherFrame& State)
{
    const float Centre = Width/2;
    const float Y = Height/2 - 124;
    Rect(0, 0, Width, Height, FLinearColor(.012f,.026f,.038f,.79f));
    Rect(Centre-338, Y, 676, 247, Panel);
    Rect(Centre-338, Y, 676, 2, Blue);
    if (State.Phase == EFeatherPhase::LoadError)
    {
        Label(TEXT("GRAYBOX LOAD FAILED"), Centre, Y+39, Coral, 1.5f, true);
        Label(State.Feedback.Left(108), Centre, Y+95, White, .88f, true);
    }
    else if (State.bPaused)
    {
        Label(TEXT("PAUSED"), Centre, Y+44, White, 1.8f, true);
        Button(EButton::Resume, TEXT("RESUME  [ESC]"), TEXT(""), Centre-215, Y+115, 208, 60);
        Button(EButton::Restart, TEXT("RESTART  [R]"), TEXT(""), Centre+7, Y+115, 208, 60);
    }
    else if (State.Phase == EFeatherPhase::Blessing)
    {
        Label(TEXT("CHOOSE A BLESSING"), Centre, Y+33, White, 1.58f, true);
        Label(TEXT("Your choice applies against the Tower Keeper."), Centre, Y+70, Muted, .92f, true);
        Button(EButton::Wind, TEXT("1  WIND"), TEXT("Move and recover faster"), Centre-312, Y+122, 200, 70);
        Button(EButton::Thunder, TEXT("2  THUNDER"), TEXT("Attacks break more balance"), Centre-100, Y+122, 200, 70);
        Button(EButton::Mirror, TEXT("3  MIRROR"), TEXT("Counters yield more AP"), Centre+112, Y+122, 200, 70);
    }
    else
    {
        Label(State.Phase == EFeatherPhase::Won ? TEXT("EXPEDITION COMPLETE") : TEXT("EXPEDITION LOST"),
            Centre, Y+39, State.Phase == EFeatherPhase::Won ? Mint : Coral, 1.66f, true);
        Label(FString::Printf(TEXT("%d  -  %d"), State.PlayerScore, State.OpponentScore), Centre, Y+82, White, 1.3f, true);
        Button(EButton::Restart, TEXT("RESTART  [R]"), TEXT(""), Centre-112, Y+139, 224, 60);
    }
}

void AFeatherHUD::DrawHUD()
{
    Super::DrawHUD();
    Buttons.Reset();
    if (!Canvas || Canvas->ClipX <= 1.f || Canvas->ClipY <= 1.f) return;
    const auto* Game = MatchMode();
    if (!Game) return;
    Scale = FMath::Min(Canvas->ClipX/1280.f, Canvas->ClipY/720.f);
    Width = Canvas->ClipX/Scale;
    Height = Canvas->ClipY/Scale;
    const auto State = Game->GetFeatherFrame();
    if (State.Phase != EFeatherPhase::LoadError)
    {
        DrawShuttle(State);
        DrawMatch(State);
    }
    if (State.bPaused || State.Phase == EFeatherPhase::Blessing || State.Phase == EFeatherPhase::Won ||
        State.Phase == EFeatherPhase::Lost || State.Phase == EFeatherPhase::LoadError)
    {
        DrawMenu(State);
    }
}
