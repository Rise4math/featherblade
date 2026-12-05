#pragma once

#include "CoreMinimal.h"
#include "FeatherTypes.h"
#include "GameFramework/Actor.h"
#include "FeatherViews.generated.h"

class UMaterialInterface;
class UMaterialInstanceDynamic;
class USceneComponent;
class USkeletalMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;
namespace feather { struct Rules; }

UCLASS(Blueprintable)
class FEATHER_API AFeatherFighterView : public AActor
{
    GENERATED_BODY()

public:
    AFeatherFighterView();

    void Present(const FVector& Position, const FVector& Velocity, float Balance, const FColor& Team, float Delta);
    void Notify(const FFeatherPresentationEvent& Event);

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Feather|Rig") TObjectPtr<USkeletalMeshComponent> Rig;
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Feather|Rig") TObjectPtr<USceneComponent> RacketAnchor;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Feather|Rig") FName RacketSocket = TEXT("hand_r_socket");
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Feather|Rig") bool bUsePrimitiveBody = true;
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Feather|Rig") bool bUsePrimitiveRacket = true;

    UFUNCTION(BlueprintImplementableEvent, Category="Feather|Rig")
    void OnAthleteFrame(FVector Velocity, float Balance);

    UFUNCTION(BlueprintImplementableEvent, Category="Feather|Rig")
    void OnFeatherCue(const FFeatherPresentationEvent& Event);

protected:
    virtual void BeginPlay() override;

private:
    UPROPERTY(VisibleAnywhere, Category="Feather|Graybox") TObjectPtr<USceneComponent> BodyRoot;
    UPROPERTY(VisibleAnywhere, Category="Feather|Graybox") TObjectPtr<UStaticMeshComponent> Body;
    UPROPERTY(VisibleAnywhere, Category="Feather|Graybox") TObjectPtr<UStaticMeshComponent> Head;
    UPROPERTY(VisibleAnywhere, Category="Feather|Graybox") TObjectPtr<UStaticMeshComponent> Racket;
    UPROPERTY(VisibleAnywhere, Category="Feather|Graybox") TObjectPtr<UStaticMeshComponent> Handle;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> BodyColor;
    float SwingAge = 0.f;
    FVector FreeAnchor = FVector(34, 39, 108);
};

UCLASS(Blueprintable)
class FEATHER_API AFeatherShuttleView : public AActor
{
    GENERATED_BODY()

public:
    AFeatherShuttleView();

    void Present(const FVector& Position, const FVector& Velocity);

    UFUNCTION(BlueprintImplementableEvent, Category="Feather|Shuttle")
    void OnFeatherCue(const FFeatherPresentationEvent& Event);

private:
    UPROPERTY(VisibleAnywhere, Category="Feather|Shuttle") TObjectPtr<UStaticMeshComponent> Skirt;
    UPROPERTY(VisibleAnywhere, Category="Feather|Shuttle") TObjectPtr<UStaticMeshComponent> Cork;
};

UCLASS(Blueprintable)
class FEATHER_API AFeatherCourtView : public AActor
{
    GENERATED_BODY()

public:
    AFeatherCourtView();
    void Build(const feather::Rules& Rules);
    void PresentMarkers(bool bAim, const FVector& Aim, bool bLanding, const FVector& Landing, bool bGood);
    virtual void OnConstruction(const FTransform& Transform) override;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Feather|Court") bool bUsePrimitiveCourt = true;

private:
    void Box(const FVector& Centre, const FVector& Size, const FLinearColor& Color);

    UPROPERTY() TObjectPtr<UStaticMesh> Cube;
    UPROPERTY() TObjectPtr<UMaterialInterface> Surface;
    UPROPERTY(Transient) TArray<TObjectPtr<UStaticMeshComponent>> CourtPieces;
    UPROPERTY(VisibleAnywhere, Category="Feather|Court") TObjectPtr<UStaticMeshComponent> AimMarker;
    UPROPERTY(VisibleAnywhere, Category="Feather|Court") TObjectPtr<UStaticMeshComponent> LandingMarker;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> LandingColor;
};
