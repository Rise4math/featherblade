#pragma once

#include "CoreMinimal.h"
#include "FeatherTypes.h"
#include "GameFramework/GameModeBase.h"
#include "Templates/SharedPointer.h"
#include "FeatherMatchMode.generated.h"

class ACameraActor;
class AFeatherCourtView;
class AFeatherFighterView;
class AFeatherPlayerController;
class AFeatherShuttleView;
struct FFeatherRuntime;

UCLASS(Blueprintable)
class FEATHER_API AFeatherMatchMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    AFeatherMatchMode();
    virtual void StartPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    UFUNCTION(BlueprintPure, Category="Feather")
    FFeatherFrame GetFeatherFrame() const { return Frame; }

    void Select(int32 Number);
    void TogglePause();
    void ToggleAssist();
    void CycleDifficulty();
    void RestartRun();

    UPROPERTY(EditDefaultsOnly, Category="Feather|Presentation") TSubclassOf<AFeatherCourtView> CourtClass;
    UPROPERTY(EditDefaultsOnly, Category="Feather|Presentation") TSubclassOf<AFeatherFighterView> PlayerViewClass;
    UPROPERTY(EditDefaultsOnly, Category="Feather|Presentation") TSubclassOf<AFeatherFighterView> OpponentViewClass;
    UPROPERTY(EditDefaultsOnly, Category="Feather|Presentation") TSubclassOf<AFeatherShuttleView> ShuttleClass;

private:
    UPROPERTY(Transient) TObjectPtr<AFeatherCourtView> Court;
    UPROPERTY(Transient) TObjectPtr<AFeatherFighterView> PlayerView;
    UPROPERTY(Transient) TObjectPtr<AFeatherFighterView> OpponentView;
    UPROPERTY(Transient) TObjectPtr<AFeatherShuttleView> Shuttle;
    UPROPERTY(Transient) TObjectPtr<ACameraActor> Camera;
    TSharedPtr<FFeatherRuntime> Runtime;
    FFeatherFrame Frame;
    float FeedbackLeft = 0.f;
    bool bSnapCamera = true;

    FVector MouseAim(AFeatherPlayerController* Controller) const;
    void Simulate(AFeatherPlayerController* Controller, const FVector& Aim, bool bSampleButtons);
    void DispatchEvents();
    void SyncFrame(float DeltaSeconds, AFeatherPlayerController* Controller, const FVector& Aim);
    void Follow(float DeltaSeconds, const FVector& PlayerPosition);
};
