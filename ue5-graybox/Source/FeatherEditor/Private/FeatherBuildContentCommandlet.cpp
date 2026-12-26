#include "FeatherBuildContentCommandlet.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/World.h"
#include "FeatherMatchMode.h"
#include "FeatherViews.h"
#include "FileHelpers.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/FileManager.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/UObjectGlobals.h"

DEFINE_LOG_CATEGORY_STATIC(LogFeatherContent, Log, All);

namespace
{
constexpr TCHAR MapName[] = TEXT("/Game/Maps/Graybox");

bool SaveBlueprint(UBlueprint* Blueprint)
{
    if (!Blueprint) return false;
    UPackage* Package = Blueprint->GetOutermost();
    const FString Filename = FPackageName::LongPackageNameToFilename(Package->GetName(),
        FPackageName::GetAssetPackageExtension());
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);
    Blueprint->MarkPackageDirty();
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    return UPackage::SavePackage(Package, Blueprint, *Filename, Args);
}

UBlueprint* BlueprintFor(const TCHAR* Name, UClass* Base, bool& bCreated)
{
    const FString PackageName = FString(TEXT("/Game/Graybox/")) + Name;
    bCreated = !FPackageName::DoesPackageExist(PackageName);
    UBlueprint* Blueprint;
    if (bCreated)
    {
        UPackage* Package = CreatePackage(*PackageName);
        Blueprint = FKismetEditorUtilities::CreateBlueprint(Base, Package, FName(Name), BPTYPE_Normal,
            UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass(), NAME_None);
        if (Blueprint)
        {
            FAssetRegistryModule::AssetCreated(Blueprint);
            FKismetEditorUtilities::CompileBlueprint(Blueprint);
        }
    }
    else
    {
        Blueprint = LoadObject<UBlueprint>(nullptr, *(PackageName + TEXT(".") + Name));
    }
    if (!Blueprint || !Blueprint->GeneratedClass || !Blueprint->GeneratedClass->IsChildOf(Base) ||
        Blueprint->Status == BS_Error)
    {
        UE_LOG(LogFeatherContent, Error, TEXT("Invalid blueprint: %s"), *PackageName);
        return nullptr;
    }
    return Blueprint;
}

UBlueprint* SaveView(const TCHAR* Name, UClass* Base)
{
    bool bCreated;
    UBlueprint* Blueprint = BlueprintFor(Name, Base, bCreated);
    return (!bCreated || SaveBlueprint(Blueprint)) ? Blueprint : nullptr;
}
}

UFeatherBuildContentCommandlet::UFeatherBuildContentCommandlet()
{
    IsClient = false;
    IsServer = false;
    IsEditor = true;
    LogToConsole = true;
    ShowErrorCount = true;
}

int32 UFeatherBuildContentCommandlet::Main(const FString&)
{
    UBlueprint* Player = SaveView(TEXT("BP_PlayerView"), AFeatherFighterView::StaticClass());
    UBlueprint* Opponent = SaveView(TEXT("BP_OpponentView"), AFeatherFighterView::StaticClass());
    UBlueprint* Shuttle = SaveView(TEXT("BP_ShuttleView"), AFeatherShuttleView::StaticClass());
    UBlueprint* Court = SaveView(TEXT("BP_Court"), AFeatherCourtView::StaticClass());
    if (!Player || !Opponent || !Shuttle || !Court) return 1;

    bool bCreated;
    UBlueprint* Match = BlueprintFor(TEXT("BP_GrayboxMatch"), AFeatherMatchMode::StaticClass(), bCreated);
    if (!Match) return 2;
    if (bCreated)
    {
        auto* Defaults = CastChecked<AFeatherMatchMode>(Match->GeneratedClass->GetDefaultObject());
        Defaults->PlayerViewClass = static_cast<UClass*>(Player->GeneratedClass);
        Defaults->OpponentViewClass = static_cast<UClass*>(Opponent->GeneratedClass);
        Defaults->ShuttleClass = static_cast<UClass*>(Shuttle->GeneratedClass);
        Defaults->CourtClass = static_cast<UClass*>(Court->GeneratedClass);
        if (!SaveBlueprint(Match)) return 3;
    }

    if (FPackageName::DoesPackageExist(MapName))
    {
        UPackage* Existing = LoadPackage(nullptr, MapName, LOAD_None);
        if (!Existing || !UWorld::FindWorldInPackage(Existing)) return 4;
        UE_LOG(LogFeatherContent, Display, TEXT("Graybox assets ready: %s"), MapName);
        return 0;
    }

    UWorld* World = UEditorLoadingAndSavingUtils::NewBlankMap(false);
    if (!World) return 4;
    World->GetWorldSettings()->DefaultGameMode = static_cast<UClass*>(Match->GeneratedClass);
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    UClass* VenueClass = Court->GeneratedClass;
    auto* Venue = World->SpawnActor<AFeatherCourtView>(VenueClass, FVector::ZeroVector,
        FRotator::ZeroRotator, Spawn);
    auto* Start = World->SpawnActor<APlayerStart>(APlayerStart::StaticClass(), FVector(-790, 0, 450),
        FRotator(-21, 0, 0), Spawn);
    if (!Venue || !Start || !UEditorLoadingAndSavingUtils::SaveMap(World, MapName))
    {
        UE_LOG(LogFeatherContent, Error, TEXT("Could not save %s"), MapName);
        return 5;
    }
    UE_LOG(LogFeatherContent, Display, TEXT("Graybox assets created: %s"), MapName);
    return 0;
}
