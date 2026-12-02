#include "FeatherViews.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "FeatherRulesFile.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
void Place(UStaticMeshComponent* Mesh, UStaticMesh* Asset, USceneComponent* Parent,
           const FVector& Location, const FVector& Size)
{
    Mesh->SetupAttachment(Parent);
    Mesh->SetStaticMesh(Asset);
    Mesh->SetRelativeLocation(Location);
    Mesh->SetRelativeScale3D(Size / 100.);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

UMaterialInstanceDynamic* Tint(UStaticMeshComponent* Mesh, const FLinearColor& Color)
{
    UMaterialInstanceDynamic* Material = Mesh->CreateDynamicMaterialInstance(0);
    if (Material)
    {
        Material->SetVectorParameterValue(TEXT("Color"), Color);
    }
    return Material;
}
}

AFeatherFighterView::AFeatherFighterView()
{
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Feet"));
    BodyRoot = CreateDefaultSubobject<USceneComponent>(TEXT("BodyRoot"));
    BodyRoot->SetupAttachment(RootComponent);
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

    Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GrayboxBody"));
    Place(Body, Cylinder.Object, BodyRoot, FVector(0, 0, 68), FVector(52, 48, 128));
    Head = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GrayboxHead"));
    Place(Head, Sphere.Object, BodyRoot, FVector(0, 0, 147), FVector(38, 37, 39));

    Rig = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Rig"));
    Rig->SetupAttachment(BodyRoot);
    Rig->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    RacketAnchor = CreateDefaultSubobject<USceneComponent>(TEXT("RacketAnchor"));
    RacketAnchor->SetupAttachment(BodyRoot);
    RacketAnchor->SetRelativeLocation(FreeAnchor);

    Handle = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RacketHandle"));
    Place(Handle, Cylinder.Object, RacketAnchor, FVector(0, 0, 12), FVector(5, 5, 41));
    Racket = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RacketHead"));
    Place(Racket, Sphere.Object, RacketAnchor, FVector(0, 0, 44), FVector(7, 28, 39));
}

void AFeatherFighterView::BeginPlay()
{
    Super::BeginPlay();
    Body->SetVisibility(bUsePrimitiveBody);
    Head->SetVisibility(bUsePrimitiveBody);
    Handle->SetVisibility(bUsePrimitiveRacket);
    Racket->SetVisibility(bUsePrimitiveRacket);
    BodyColor = Tint(Body, FLinearColor::White);
    Tint(Head, FLinearColor(.79f, .75f, .66f));
    Tint(Racket, FLinearColor(.89f, .97f, .95f));
    Tint(Handle, FLinearColor(.055f, .08f, .09f));
    if (Rig->DoesSocketExist(RacketSocket))
    {
        RacketAnchor->AttachToComponent(Rig, FAttachmentTransformRules::SnapToTargetNotIncludingScale, RacketSocket);
    }
}

void AFeatherFighterView::Notify(const FFeatherPresentationEvent& Event)
{
    switch (Event.Cue)
    {
        case EFeatherCue::Serve:
        case EFeatherCue::Hit:
        case EFeatherCue::Perfect:
        case EFeatherCue::Rescue:
        case EFeatherCue::DashRescue:
        case EFeatherCue::Skill:
        case EFeatherCue::Windup:
            SwingAge = .23f;
            break;
        default:
            break;
    }
    OnFeatherCue(Event);
}

void AFeatherFighterView::Present(const FVector& Position, const FVector& Velocity, float Balance, const FColor& Team, float Delta)
{
    SetActorLocation(Position);
    if (BodyColor)
    {
        const FLinearColor Color = FMath::Lerp(FLinearColor(.37f, .28f, .24f), FLinearColor(Team), Balance / 100.f);
        BodyColor->SetVectorParameterValue(TEXT("Color"), Color);
    }
    SwingAge = FMath::Max(0.f, SwingAge - Delta);
    if (RacketAnchor->GetAttachParent() == BodyRoot)
    {
        const float Sweep = static_cast<float>(FMath::Sin(SwingAge / .23f * PI));
        RacketAnchor->SetRelativeRotation(FRotator(62.f * Sweep - 10.f, -64.f * Sweep, -22.f));
    }
    OnAthleteFrame(Velocity, Balance);
}

AFeatherShuttleView::AFeatherShuttleView()
{
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("ShuttleOrigin"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
    Cork = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Cork"));
    Place(Cork, Sphere.Object, RootComponent, FVector::ZeroVector, FVector(6.6, 6.6, 6.6));
    Skirt = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Skirt"));
    Place(Skirt, Cone.Object, RootComponent, FVector(0, 0, -5), FVector(9, 9, 9));
}

void AFeatherShuttleView::Present(const FVector& Position, const FVector& Velocity)
{
    SetActorLocation(Position);
    if (!Velocity.IsNearlyZero())
    {
        SetActorRotation(FQuat::FindBetweenNormals(FVector::UpVector, Velocity.GetSafeNormal()));
    }
}

AFeatherCourtView::AFeatherCourtView()
{
    RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("CourtOrigin"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeAsset(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> SurfaceAsset(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    Cube = CubeAsset.Object;
    Surface = SurfaceAsset.Object;

    AimMarker = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AimMarker"));
    Place(AimMarker, Cylinder.Object, RootComponent, FVector::ZeroVector, FVector(24, 24, 1));
    AimMarker->SetVisibility(false);
    AimMarker->SetCastShadow(false);
    LandingMarker = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LandingMarker"));
    Place(LandingMarker, Cylinder.Object, RootComponent, FVector::ZeroVector, FVector(48, 48, 1));
    LandingMarker->SetVisibility(false);
    LandingMarker->SetCastShadow(false);

    auto* Key = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("GrayboxKey"));
    Key->SetupAttachment(RootComponent);
    Key->SetRelativeRotation(FRotator(-48, -42, 0));
    Key->SetIntensity(3.6f);
    Key->SetMobility(EComponentMobility::Movable);
    auto* Fill = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("GrayboxFill"));
    Fill->SetupAttachment(RootComponent);
    Fill->SetRelativeRotation(FRotator(-35, 137, 0));
    Fill->SetIntensity(1.2f);
    Fill->SetCastShadows(false);
    Fill->SetMobility(EComponentMobility::Movable);
}

void AFeatherCourtView::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    feather::Rules Rules;
    FString Error;
    if (LoadFeatherRules(Rules, Error))
    {
        Build(Rules);
    }
}

void AFeatherCourtView::Box(const FVector& Centre, const FVector& Size, const FLinearColor& Color)
{
    auto* Mesh = NewObject<UStaticMeshComponent>(this, NAME_None, RF_Transient);
    Place(Mesh, Cube, RootComponent, Centre, Size);
    Mesh->SetMaterial(0, Surface);
    Mesh->RegisterComponent();
    Tint(Mesh, Color);
    CourtPieces.Add(Mesh);
}

void AFeatherCourtView::Build(const feather::Rules& Rules)
{
    for (UStaticMeshComponent* Mesh : CourtPieces)
    {
        if (IsValid(Mesh)) Mesh->DestroyComponent();
    }
    CourtPieces.Reset();
    AimMarker->SetMaterial(0, Surface);
    LandingMarker->SetMaterial(0, Surface);
    Tint(AimMarker, FLinearColor(.15f, .72f, .95f));
    LandingColor = Tint(LandingMarker, FLinearColor(1.f, .76f, .13f));

    if (!bUsePrimitiveCourt) return;
    const double L = Rules.halfLength * 100;
    const double W = Rules.halfWidth * 100;
    const double N = Rules.netWidth * 100;
    const double Service = Rules.serviceLine * 100;
    const FLinearColor Line(.86f, .88f, .78f);
    const FLinearColor Net(.34f, .39f, .41f);
    const FLinearColor Tape(.89f, .89f, .83f);
    constexpr double LineWidth = 4;

    Box(FVector(0, 0, -48), FVector(2*L + 700, 2*W + 440, 78), FLinearColor(.10f, .14f, .17f));
    Box(FVector(-L/2, 0, -4), FVector(L, 2*W, 8), FLinearColor(.08f, .25f, .26f));
    Box(FVector( L/2, 0, -4), FVector(L, 2*W, 8), FLinearColor(.12f, .30f, .29f));
    for (double Sign : {-1., 1.})
    {
        Box(FVector(Sign*L, 0, .6), FVector(LineWidth, 2*W, 1.2), Line);
        Box(FVector(Sign*Service, 0, .6), FVector(LineWidth, 2*W, 1.2), Line);
        Box(FVector(0, Sign*W, .6), FVector(2*L, LineWidth, 1.2), Line);
        Box(FVector(Sign*(Service+L)/2, 0, .6), FVector(L-Service, LineWidth, 1.2), Line);
        Box(FVector(0, Sign*N, Rules.netPost*50), FVector(10, 10, Rules.netPost*100), Net);
    }

    // Place the drawn tape at the same sloping height used by shuttle collision.
    for (int32 Index = -10; Index <= 10; ++Index)
    {
        const double Y = N*Index/10;
        const double Top = feather::netHeight(Rules, Y/100)*100;
        Box(FVector(0, Y, Top-37), FVector(1.6, 1.4, 72), Net);
    }
    for (int32 Seg = -10; Seg < 10; ++Seg)
    {
        const double Y = N*(Seg+.5)/10;
        const double Top = feather::netHeight(Rules, Y/100)*100;
        Box(FVector(0, Y, Top-1), FVector(3, N/10+.1, 2), Tape);
    }
    for (int32 Row = 1; Row <= 4; ++Row)
    {
        Box(FVector(0, 0, Rules.netCentre*100-Row*17), FVector(1.4, 2*N, 1.4), Net);
    }
}

void AFeatherCourtView::PresentMarkers(bool bAim, const FVector& Aim, bool bLanding, const FVector& Landing, bool bGood)
{
    AimMarker->SetVisibility(bAim);
    LandingMarker->SetVisibility(bLanding);
    if (bAim) AimMarker->SetWorldLocation(FVector(Aim.X, Aim.Y, 1.6));
    if (bLanding)
    {
        LandingMarker->SetWorldLocation(FVector(Landing.X, Landing.Y, 1.9));
        if (LandingColor)
        {
            LandingColor->SetVectorParameterValue(TEXT("Color"),
                bGood ? FLinearColor(1.f, .76f, .13f) : FLinearColor(.99f, .28f, .19f));
        }
    }
}
