#pragma once

#include "CoreMinimal.h"
#include "FeatherTypes.generated.h"

UENUM(BlueprintType)
enum class EFeatherShot : uint8 { Clear, Smash, Drop, Drive, Net };

UENUM(BlueprintType)
enum class EFeatherPhase : uint8 { Serve, Rally, Point, Blessing, Won, Lost, LoadError };

UENUM(BlueprintType)
enum class EFeatherBlessing : uint8 { None, Wind, Thunder, Mirror };

UENUM(BlueprintType)
enum class EFeatherDifficulty : uint8 { Easy, Standard, Hard };

UENUM(BlueprintType)
enum class EFeatherCue : uint8
{
    Serve, Hit, Perfect, Rescue, DashRescue, Skill, Miss, NeedAP, Dash, Tape, Point, BossPhase, MatchEnd, Windup
};

USTRUCT(BlueprintType)
struct FFeatherFrame
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="Feather") EFeatherPhase Phase = EFeatherPhase::LoadError;
    UPROPERTY(BlueprintReadOnly, Category="Feather") EFeatherShot Shot = EFeatherShot::Clear;
    UPROPERTY(BlueprintReadOnly, Category="Feather") EFeatherDifficulty Difficulty = EFeatherDifficulty::Standard;
    UPROPERTY(BlueprintReadOnly, Category="Feather") EFeatherBlessing Blessing = EFeatherBlessing::None;
    UPROPERTY(BlueprintReadOnly, Category="Feather") int32 PlayerScore = 0;
    UPROPERTY(BlueprintReadOnly, Category="Feather") int32 OpponentScore = 0;
    UPROPERTY(BlueprintReadOnly, Category="Feather") int32 Strokes = 0;
    UPROPERTY(BlueprintReadOnly, Category="Feather") float PlayerBalance = 100.f;
    UPROPERTY(BlueprintReadOnly, Category="Feather") float OpponentBalance = 100.f;
    UPROPERTY(BlueprintReadOnly, Category="Feather") float Stamina = 100.f;
    UPROPERTY(BlueprintReadOnly, Category="Feather") float AP = 0.f;
    UPROPERTY(BlueprintReadOnly, Category="Feather") float SkillCost = 0.f;
    UPROPERTY(BlueprintReadOnly, Category="Feather") float LandingSeconds = 0.f;
    UPROPERTY(BlueprintReadOnly, Category="Feather") FVector Landing = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly, Category="Feather") FVector Shuttle = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly, Category="Feather") bool bPlayerServes = true;
    UPROPERTY(BlueprintReadOnly, Category="Feather") bool bIncoming = false;
    UPROPERTY(BlueprintReadOnly, Category="Feather") bool bInReach = false;
    UPROPERTY(BlueprintReadOnly, Category="Feather") bool bCounterWindow = false;
    UPROPERTY(BlueprintReadOnly, Category="Feather") bool bPredictedIn = false;
    UPROPERTY(BlueprintReadOnly, Category="Feather") bool bPredictionVisible = false;
    UPROPERTY(BlueprintReadOnly, Category="Feather") bool bAssist = true;
    UPROPERTY(BlueprintReadOnly, Category="Feather") bool bBoss = false;
    UPROPERTY(BlueprintReadOnly, Category="Feather") bool bBossPhase2 = false;
    UPROPERTY(BlueprintReadOnly, Category="Feather") bool bOpponentAttacks = false;
    UPROPERTY(BlueprintReadOnly, Category="Feather") bool bPaused = false;
    UPROPERTY(BlueprintReadOnly, Category="Feather") FString Feedback;
};

USTRUCT(BlueprintType)
struct FFeatherPresentationEvent
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category="Feather") EFeatherCue Cue = EFeatherCue::Hit;
    UPROPERTY(BlueprintReadOnly, Category="Feather") EFeatherShot Shot = EFeatherShot::Clear;
    UPROPERTY(BlueprintReadOnly, Category="Feather") bool bPlayer = true;
    UPROPERTY(BlueprintReadOnly, Category="Feather") FVector Contact = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly, Category="Feather") FVector Velocity = FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly, Category="Feather") EFeatherPhase Phase = EFeatherPhase::LoadError;
    UPROPERTY(BlueprintReadOnly, Category="Feather") bool bLanded = false;
};
