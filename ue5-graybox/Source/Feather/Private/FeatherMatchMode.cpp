#include "FeatherMatchMode.h"

#include "Bot.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FeatherHUD.h"
#include "FeatherPlayerController.h"
#include "FeatherRulesFile.h"
#include "FeatherViews.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

DEFINE_LOG_CATEGORY_STATIC(LogFeather, Log, All);

struct FFeatherRuntime
{
    explicit FFeatherRuntime(const feather::Rules& Rules, uint32 InSeed, bool bInAuto)
        : Game(Rules, InSeed), Opponent(feather::Side::Far, InSeed + 211), AutoPlayer(feather::Side::Near, InSeed + 101),
          Seed(InSeed), bAuto(bInAuto)
    {
    }

    feather::Match Game;
    feather::Bot Opponent;
    feather::Bot AutoPlayer;
    feather::FixedClock Clock;
    uint32 Seed;
    bool bAuto;
    bool bSmokeFinished = false;
    int32 AutoSteps = 0;
    int32 LongestRally = 0;
};

namespace
{
FVector ToUU(feather::Vec V) { return FVector(V.x, V.y, V.z) * 100.; }
feather::Vec ToSim(const FVector& V) { return { V.X / 100., V.Y / 100., V.Z / 100. }; }

const TCHAR* FaultName(feather::Fault Fault)
{
    switch (Fault)
    {
        case feather::Fault::Inside: return TEXT("IN");
        case feather::Fault::Out: return TEXT("OUT");
        case feather::Fault::Net: return TEXT("NET FAULT");
        case feather::Fault::WrongSide: return TEXT("WRONG HALF");
        case feather::Fault::ServiceBox: return TEXT("SERVICE FAULT");
    }
    return TEXT("");
}

feather::Action ToAction(EFeatherInput Action)
{
    switch (Action)
    {
        case EFeatherInput::Swing: return feather::Action::Swing;
        case EFeatherInput::Counter: return feather::Action::Counter;
        case EFeatherInput::Skill: return feather::Action::Skill;
        default: return feather::Action::None;
    }
}

bool IsBallContact(EFeatherCue Cue)
{
    return Cue == EFeatherCue::Serve || Cue == EFeatherCue::Hit || Cue == EFeatherCue::Perfect ||
           Cue == EFeatherCue::Rescue || Cue == EFeatherCue::DashRescue || Cue == EFeatherCue::Skill;
}
}

AFeatherMatchMode::AFeatherMatchMode()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PostPhysics;
    DefaultPawnClass = AFeatherInputPawn::StaticClass();
    PlayerControllerClass = AFeatherPlayerController::StaticClass();
    HUDClass = AFeatherHUD::StaticClass();
    CourtClass = AFeatherCourtView::StaticClass();
    PlayerViewClass = AFeatherFighterView::StaticClass();
    OpponentViewClass = AFeatherFighterView::StaticClass();
    ShuttleClass = AFeatherShuttleView::StaticClass();
}

void AFeatherMatchMode::StartPlay()
{
    Super::StartPlay();

    feather::Rules Rules;
    const bool bAuto = FParse::Param(FCommandLine::Get(), TEXT("FeatherAuto"));
    if (!LoadFeatherRules(Rules, Frame.Feedback))
    {
        UE_LOG(LogFeather, Error, TEXT("%s"), *Frame.Feedback);
        if (bAuto) FPlatformMisc::RequestExitWithStatus(false, 1);
        return;
    }

    uint32 Seed = bAuto ? 1 : GetTypeHash(FGuid::NewGuid());
    FParse::Value(FCommandLine::Get(), TEXT("FeatherSeed="), Seed);
    Runtime = MakeShared<FFeatherRuntime>(Rules, Seed, bAuto);
    UWorld* World = GetWorld();
    for (TActorIterator<AFeatherCourtView> It(World); It; ++It)
    {
        Court = *It;
        break;
    }

    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    if (!Court)
    {
        Court = World->SpawnActor<AFeatherCourtView>(CourtClass, FVector::ZeroVector, FRotator::ZeroRotator, Spawn);
    }
    PlayerView = World->SpawnActor<AFeatherFighterView>(PlayerViewClass, FVector::ZeroVector, FRotator::ZeroRotator, Spawn);
    OpponentView = World->SpawnActor<AFeatherFighterView>(OpponentViewClass, FVector::ZeroVector, FRotator(0, 180, 0), Spawn);
    Shuttle = World->SpawnActor<AFeatherShuttleView>(ShuttleClass, FVector::ZeroVector, FRotator::ZeroRotator, Spawn);
    Camera = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Spawn);
    if (!Court || !PlayerView || !OpponentView || !Shuttle || !Camera)
    {
        Runtime.Reset();
        Frame.Feedback = TEXT("The court, fighter, shuttle or camera class could not be spawned.");
        UE_LOG(LogFeather, Error, TEXT("%s"), *Frame.Feedback);
        if (bAuto) FPlatformMisc::RequestExitWithStatus(false, 1);
        return;
    }

    Court->Build(Rules);
    Camera->GetCameraComponent()->SetFieldOfView(80.f);
    Camera->GetCameraComponent()->bConstrainAspectRatio = false;
    UE_LOG(LogFeather, Display, TEXT("Graybox started. Seed=%u, simulation=%.0f Hz"), Seed, Rules.hz);
    auto* Controller = Cast<AFeatherPlayerController>(World->GetFirstPlayerController());
    SyncFrame(0.f, Controller, MouseAim(Controller));
}

FVector AFeatherMatchMode::MouseAim(AFeatherPlayerController* Controller) const
{
    const auto& Game = Runtime->Game;
    const auto& Rules = Game.rules();
    const FVector Neutral = ToUU(Game.defaultAim(feather::Side::Near, static_cast<feather::Shot>(Frame.Shot)));
    FVector Origin;
    FVector Ray;
    if (!Controller || !Controller->DeprojectMousePositionToWorld(Origin, Ray) || Ray.Z >= -KINDA_SMALL_NUMBER)
    {
        return Neutral;
    }

    FVector Aim = Origin - Ray * (Origin.Z / Ray.Z);
    if (Aim.X <= 0 || Aim.X > (Rules.halfLength + Rules.runOff) * 100. ||
        FMath::Abs(Aim.Y) > (Rules.halfWidth + Rules.runOff) * 100.)
    {
        return Neutral;
    }
    Aim.X = FMath::Clamp(Aim.X, 24., Rules.halfLength * 100.);
    Aim.Y = FMath::Clamp(Aim.Y, -Rules.halfWidth * 100., Rules.halfWidth * 100.);
    Aim.Z = 0;
    return Aim;
}

void AFeatherMatchMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!Runtime) return;

    auto* Controller = Cast<AFeatherPlayerController>(GetWorld()->GetFirstPlayerController());
    const FVector Aim = MouseAim(Controller);
    if (Frame.bPaused)
    {
        if (Controller) Controller->ClearActions();
        return;
    }

    FeedbackLeft = FMath::Max(0.f, FeedbackLeft - DeltaSeconds);
    if (FeedbackLeft <= 0.f) Frame.Feedback.Reset();
    if (Runtime->bAuto)
    {
        for (int32 Step = 0; Step < 128 && !Runtime->bSmokeFinished; ++Step)
        {
            Simulate(nullptr, Aim, false);
        }
    }
    else
    {
        Runtime->Clock.frame(DeltaSeconds, Runtime->Game.rules().hz, [&](bool bNewestStep)
        {
            Simulate(Controller, Aim, bNewestStep);
        });
    }
    SyncFrame(DeltaSeconds, Controller, Aim);
}

void AFeatherMatchMode::Simulate(AFeatherPlayerController* Controller, const FVector& Aim, bool bSampleButtons)
{
    auto& Run = *Runtime;
    auto& Game = Run.Game;
    const feather::Phase Previous = Game.state().phase;
    feather::Intent Player;
    auto OpponentLevel = static_cast<feather::Difficulty>(Frame.Difficulty);
    if (Run.bAuto)
    {
        Player = Run.AutoPlayer.think(Game, feather::Difficulty::Hard);
        OpponentLevel = feather::Difficulty::Easy;
    }
    else if (Controller)
    {
        const FVector2D Move = Controller->MoveAxis();
        Player.move = {Move.X, Move.Y, 0};
        Player.shot = static_cast<feather::Shot>(Frame.Shot);
        Player.aim = ToSim(Aim);
        if (bSampleButtons)
        {
            Player.action = ToAction(Controller->TakeAction());
            Player.dash = Controller->TakeDash();
        }
    }
    Game.tick({Player, Run.Opponent.think(Game, OpponentLevel)});

    if (Previous != feather::Phase::Serve && Game.state().phase == feather::Phase::Serve)
    {
        bSnapCamera = true;
    }
    DispatchEvents();
    if (!Run.bAuto) return;

    const auto& State = Game.state();
    Run.LongestRally = FMath::Max(Run.LongestRally, static_cast<int32>(State.strokes));
    ++Run.AutoSteps;
    if (State.phase == feather::Phase::Blessing) Game.choose(feather::Blessing::Thunder);
    const bool bResult = State.phase == feather::Phase::Won || State.phase == feather::Phase::Lost;
    if (!bResult && Run.AutoSteps <= Game.rules().hz * 600) return;

    Run.bSmokeFinished = true;
    if (bResult && State.boss && State.bossPhase2 && Run.LongestRally >= 8)
    {
        UE_LOG(LogFeather, Display, TEXT("[FeatherSmoke] PASS score=%d-%d longest=%d ticks=%d"),
            State.score[0], State.score[1], Run.LongestRally, Run.AutoSteps);
        FPlatformMisc::RequestExitWithStatus(false, 0);
    }
    else
    {
        UE_LOG(LogFeather, Error, TEXT("[FeatherSmoke] FAIL phase=%d boss=%d phase2=%d longest=%d ticks=%d"),
            static_cast<int32>(State.phase), State.boss, State.bossPhase2, Run.LongestRally, Run.AutoSteps);
        FPlatformMisc::RequestExitWithStatus(false, 1);
    }
}

void AFeatherMatchMode::DispatchEvents()
{
    using EC = EFeatherCue;
    const auto& Game = Runtime->Game;
    const auto Phase = static_cast<EFeatherPhase>(Game.state().phase);
    for (const auto& Notice : Game.events())
    {
        FFeatherPresentationEvent Event;
        Event.Cue = static_cast<EFeatherCue>(Notice.kind);
        Event.Shot = static_cast<EFeatherShot>(Notice.shot);
        Event.bPlayer = Notice.side == feather::Side::Near;
        Event.Phase = Phase;
        Event.bLanded = Notice.pointContact == feather::Contact::Ground;
        const bool bContact = IsBallContact(Event.Cue);
        const bool bAthlete = Event.Cue == EC::Windup || Event.Cue == EC::Dash;
        const bool bHasNoticeTransform = bContact || bAthlete || Event.Cue == EC::Tape || Event.Cue == EC::Point;
        Event.Contact = ToUU(bHasNoticeTransform ? Notice.position : Game.state().ball.pos);
        Event.Velocity = ToUU(bHasNoticeTransform ? Notice.velocity : Game.state().ball.vel);
        (Event.bPlayer ? PlayerView : OpponentView)->Notify(Event);
        if (bContact || Event.Cue == EC::Tape || Event.Cue == EC::Point)
        {
            Shuttle->OnFeatherCue(Event);
        }

        FString Text;
        switch (Event.Cue)
        {
            case EC::Perfect: Text = Event.bPlayer ? TEXT("PERFECT COUNTER  /  AP GAINED") : TEXT("OPPONENT COUNTER"); break;
            case EC::Rescue: if (Event.bPlayer) Text = TEXT("DESPERATE LIFT"); break;
            case EC::DashRescue: if (Event.bPlayer) Text = TEXT("DASH SAVE"); break;
            case EC::Skill: Text = Event.bPlayer ? TEXT("GALE BREAK") : TEXT("OPPONENT GALE BREAK"); break;
            case EC::Miss: if (Event.bPlayer) Text = TEXT("MISSED SWING"); break;
            case EC::NeedAP: if (Event.bPlayer) Text = TEXT("MORE AP NEEDED"); break;
            case EC::Tape: Text = TEXT("TAPE CLIP"); break;
            case EC::Point: Text = FString::Printf(TEXT("%s  /  %s"),
                Event.bPlayer ? TEXT("YOUR POINT") : TEXT("OPPONENT POINT"), FaultName(Game.state().fault)); break;
            case EC::BossPhase: Text = TEXT("BOSS PHASE II  /  ACTIVE ATTACK"); break;
            default: break;
        }
        if (!Text.IsEmpty())
        {
            Frame.Feedback = MoveTemp(Text);
            FeedbackLeft = Event.Cue == EC::BossPhase ? 2.4f : 1.1f;
        }
    }
}

void AFeatherMatchMode::SyncFrame(float DeltaSeconds, AFeatherPlayerController* Controller, const FVector& Aim)
{
    const auto& Game = Runtime->Game;
    const auto& State = Game.state();
    const auto& Rules = Game.rules();
    const auto& Near = State.players[0];
    const auto& Far = State.players[1];
    const auto& Prediction = Game.forecast();

    Frame.Phase = static_cast<EFeatherPhase>(State.phase);
    Frame.Blessing = static_cast<EFeatherBlessing>(State.blessing);
    Frame.PlayerScore = State.score[0];
    Frame.OpponentScore = State.score[1];
    Frame.Strokes = static_cast<int32>(State.strokes);
    Frame.PlayerBalance = static_cast<float>(Near.balance);
    Frame.OpponentBalance = static_cast<float>(Far.balance);
    Frame.Stamina = static_cast<float>(Near.stamina);
    Frame.AP = static_cast<float>(Near.ap);
    Frame.SkillCost = static_cast<float>(Rules.skillCost);
    Frame.Shuttle = ToUU(State.ball.pos);
    Frame.bPlayerServes = State.server == feather::Side::Near;
    Frame.bIncoming = State.phase == feather::Phase::Rally && State.last == feather::Side::Far;
    Frame.bInReach = Frame.bIncoming && Game.reachable(feather::Side::Near, State.ball.pos);
    Frame.bCounterWindow = Game.counterReady(feather::Side::Near);
    Frame.bPredictionVisible = Frame.bAssist && Frame.bIncoming && Prediction.end == feather::Contact::Ground;
    Frame.bPredictedIn = Frame.bPredictionVisible &&
        feather::judge(Rules, State, feather::Contact::Ground, Prediction.landing).winner == feather::Side::Far;
    Frame.Landing = ToUU(Prediction.landing);
    Frame.LandingSeconds = static_cast<float>(FMath::Max(0., Prediction.duration - State.flightTime));
    Frame.bBoss = State.boss;
    Frame.bBossPhase2 = State.bossPhase2;
    Frame.bOpponentAttacks = Runtime->Opponent.tactic() == feather::Tactic::Attack;

    const FVector NearPosition = ToUU(Near.pos);
    PlayerView->Present(NearPosition, ToUU(Near.velocity), Frame.PlayerBalance, FColor(74, 192, 229), DeltaSeconds);
    OpponentView->Present(ToUU(Far.pos), ToUU(Far.velocity), Frame.OpponentBalance, FColor(239, 122, 89), DeltaSeconds);
    Shuttle->Present(Frame.Shuttle, ToUU(State.ball.vel));
    const bool bServeAim = State.phase == feather::Phase::Serve && Frame.bPlayerServes;
    Court->PresentMarkers(bServeAim || Frame.bIncoming, bServeAim ? ToUU(Game.serviceTarget()) : Aim,
        Frame.bPredictionVisible, Frame.Landing, Frame.bPredictedIn);
    Follow(DeltaSeconds, NearPosition);
    if (Controller && Controller->GetViewTarget() != Camera)
    {
        Controller->SetViewTarget(Camera);
    }
}

void AFeatherMatchMode::Follow(float DeltaSeconds, const FVector& PlayerPosition)
{
    const FVector TargetPosition(PlayerPosition.X - 510., PlayerPosition.Y * .62 + Frame.Shuttle.Y * .12,
        443. + FMath::Clamp(Frame.Shuttle.Z * .16, 0., 89.));
    const FVector Focus(FMath::Clamp(Frame.Shuttle.X * .47, -130., 280.),
        PlayerPosition.Y * .48 + Frame.Shuttle.Y * .20,
        122. + FMath::Clamp(Frame.Shuttle.Z * .34, 0., 210.));
    const FVector NewPosition = bSnapCamera ? TargetPosition :
        FMath::VInterpTo(Camera->GetActorLocation(), TargetPosition, DeltaSeconds, 7.f);
    const FRotator TargetRotation = (Focus - NewPosition).Rotation();
    const FRotator NewRotation = bSnapCamera ? TargetRotation :
        FMath::RInterpTo(Camera->GetActorRotation(), TargetRotation, DeltaSeconds, 8.f);
    Camera->SetActorLocationAndRotation(NewPosition, NewRotation);
    bSnapCamera = false;
}

void AFeatherMatchMode::Select(int32 Number)
{
    if (!Runtime || Frame.bPaused || Number < 1 || Number > 5) return;
    if (Runtime->Game.state().phase == feather::Phase::Blessing)
    {
        if (Number <= 3 && Runtime->Game.choose(static_cast<feather::Blessing>(Number)))
        {
            Frame.Feedback.Reset();
            Frame.Shot = EFeatherShot::Clear;
            FeedbackLeft = 0.f;
            bSnapCamera = true;
            if (auto* PC = Cast<AFeatherPlayerController>(GetWorld()->GetFirstPlayerController())) PC->ClearActions();
        }
    }
    else
    {
        Frame.Shot = static_cast<EFeatherShot>(Number - 1);
    }
}

void AFeatherMatchMode::TogglePause()
{
    if (!Runtime) return;
    auto Phase = Runtime->Game.state().phase;
    if (Phase == feather::Phase::Blessing || Phase == feather::Phase::Won || Phase == feather::Phase::Lost) return;
    Frame.bPaused = !Frame.bPaused;
    Runtime->Clock.clear();
    if (auto* PC = Cast<AFeatherPlayerController>(GetWorld()->GetFirstPlayerController())) PC->ClearActions();
}

void AFeatherMatchMode::ToggleAssist()
{
    Frame.bAssist = !Frame.bAssist;
}

void AFeatherMatchMode::CycleDifficulty()
{
    Frame.Difficulty = static_cast<EFeatherDifficulty>((static_cast<uint8>(Frame.Difficulty) + 1) % 3);
}

void AFeatherMatchMode::RestartRun()
{
    if (!Runtime) return;
    const auto Phase = Runtime->Game.state().phase;
    if (!Frame.bPaused && Phase != feather::Phase::Won && Phase != feather::Phase::Lost) return;

    const auto Difficulty = Frame.Difficulty;
    const bool bAssist = Frame.bAssist;
    const feather::Rules Rules = Runtime->Game.rules();
    const uint32 Seed = GetTypeHash(FGuid::NewGuid());
    Runtime = MakeShared<FFeatherRuntime>(Rules, Seed, false);
    Frame = {};
    Frame.Difficulty = Difficulty;
    Frame.bAssist = bAssist;
    FeedbackLeft = 0.f;
    bSnapCamera = true;
    auto* Controller = Cast<AFeatherPlayerController>(GetWorld()->GetFirstPlayerController());
    if (Controller) Controller->ClearActions();
    SyncFrame(0.f, Controller, MouseAim(Controller));
}
