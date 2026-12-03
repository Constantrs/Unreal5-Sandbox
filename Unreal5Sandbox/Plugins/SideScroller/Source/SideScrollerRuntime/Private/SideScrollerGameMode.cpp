#include "SideScrollerGameMode.h"

#include "Components/SkeletalMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "LoadingScreenSubsystem.h"
#include "SideScrollerGameState.h"
#include "SideScrollerObject.h"
#include "SideScrollerObjectComponent.h"
#include "SideScrollerAreaLoadSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogSideScrollerGameMode, Log, All);

ASideScrollerGameMode::ASideScrollerGameMode()
{
    GameStateClass = ASideScrollerGameState::StaticClass();
}

void ASideScrollerGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    Super::InitGame(MapName, Options, ErrorMessage);
    USideScrollerStageConfigAsset::ParseStageOptions(Options, StageId, StageOptionError);
    UE_LOG(LogSideScrollerGameMode, Display, TEXT("StageId=%s"), *StageId.ToString());
}

ESideScrollerLoadState ASideScrollerGameMode::GetLoadState() const
{
    if (LoadState != ESideScrollerLoadState::LoadingStageConfig &&
    LoadState != ESideScrollerLoadState::LoadingDefinitions &&
    LoadState != ESideScrollerLoadState::LoadingMeshes)
    {
        return LoadState;
    }
    
    const USideScrollerAssetLoadSubsystem* Loader = GetWorld() ? GetWorld()->GetSubsystem<USideScrollerAssetLoadSubsystem>() : nullptr;
    if (!Loader) return LoadState;
    switch (Loader->GetLoadState(AssetLoadRequestId))
    {
        case ESideScrollerAssetLoadState::Queued:
        case ESideScrollerAssetLoadState::LoadingStageConfig: return ESideScrollerLoadState::LoadingStageConfig;
        case ESideScrollerAssetLoadState::LoadingDefinitions: return ESideScrollerLoadState::LoadingDefinitions;
        case ESideScrollerAssetLoadState::LoadingMeshes: return ESideScrollerLoadState::LoadingMeshes;
        default: return LoadState;
    }
}

bool ASideScrollerGameMode::ReleaseStageAssets()
{
    if (bUsingAreaStreaming)
    {
        bUsingAreaStreaming = false;
        if (auto* Areas = GetWorld()->GetSubsystem<USideScrollerAreaLoadSubsystem>()) Areas->StopStreaming();
        LoadState = ESideScrollerLoadState::Cancelled;
        ObjectLoadError = TEXT("Area streaming was stopped.");
        GetWorldTimerManager().ClearTimer(LoadProgressTimer);
        if (auto* Loading = GetWorld()->GetSubsystem<ULoadingScreenSubsystem>()) Loading->CancelLoading();
        return true;
    }
    if (!AssetLoadRequestId || LoadState == ESideScrollerLoadState::Spawning)
    {
        return false;
    }
    const bool bWasLoading = LoadState != ESideScrollerLoadState::Ready &&
        LoadState != ESideScrollerLoadState::Failed && LoadState != ESideScrollerLoadState::Cancelled;
    
    ClearAssetRequest();
    GetWorldTimerManager().ClearTimer(LoadProgressTimer);
    if (bWasLoading)
    {
        LoadState = ESideScrollerLoadState::Cancelled;
        ObjectLoadError = TEXT("Stage assets were released before completion.");
        if (ULoadingScreenSubsystem* Loading = GetWorld()->GetSubsystem<ULoadingScreenSubsystem>())
        {
            Loading->CancelLoading();
        }
        if (!bEndingPlay)
        {
            OnObjectsLoadFailed(ObjectLoadError);
        }
    }
    return true;
}


void ASideScrollerGameMode::OnObjectsReady()
{
    
}

void ASideScrollerGameMode::OnObjectsLoadFailed(const FString& Reason)
{
    
}

void ASideScrollerGameMode::StartStageConfigLoading()
{
    if (LoadState != ESideScrollerLoadState::Uninitialized || bEndingPlay)
    {
        return;
    }
    if (!StageOptionError.IsEmpty())
    {
        FailObjectLoading(StageOptionError);
        return;
    }

    FName ResolvedId;
    FSideScrollerStageConfig Config;
    FString Error;
    if (!StageConfigs || !StageConfigs->ResolveStage(StageId, GetWorld()->GetOutermost()->GetName(), ResolvedId, Config, Error))
    {
        FailObjectLoading(StageConfigs ? Error : TEXT("Assign the shared StageConfigs asset in the GameMode Blueprint."));
        return;
    }
    StageId = ResolvedId;
    if (Config.AreaConfig)
    {
        auto* Areas = GetWorld()->GetSubsystem<USideScrollerAreaLoadSubsystem>();
        if (!Areas) { FailObjectLoading(TEXT("Area streaming subsystem is unavailable.")); return; }
        Areas->OnCurrentAreaChanged.AddUniqueDynamic(this, &ASideScrollerGameMode::HandleAreaActivated);
        Areas->OnAreaFailed.AddUniqueDynamic(this, &ASideScrollerGameMode::HandleAreaFailed);
        Areas->OnStreamingStopped.AddUniqueDynamic(this, &ASideScrollerGameMode::HandleAreaStreamingStopped);
        LoadState = ESideScrollerLoadState::LoadingStageConfig;
        if (!Areas->StartStreaming(Config.AreaConfig, Error)) { FailObjectLoading(Error); return; }
        bUsingAreaStreaming = true;
        GetWorldTimerManager().SetTimer(LoadProgressTimer, this, &ASideScrollerGameMode::UpdateLoadingProgress, 0.05f, true);
        return;
    }
    
    USideScrollerAssetLoadSubsystem* Loader = BindAssetLoader();
    AssetLoadRequestId = Loader ? Loader->LoadStageAssets(StageConfigs, StageId) : 0;
    if (!AssetLoadRequestId)
    {
        FailObjectLoading(TEXT("Cannot start stage resource request.")); return;
    }
    LoadState = ESideScrollerLoadState::LoadingStageConfig;
    GetWorldTimerManager().SetTimer(LoadProgressTimer, this, &ASideScrollerGameMode::UpdateLoadingProgress, 0.02f, true);
}

void ASideScrollerGameMode::StartObjectLoading(USSDataAsset_EnemyCatalog* EnemyCatalog,
    USSDataAsset_TriggerCatalog* TriggerCatalog, UDataTable* Table)
{
    if (LoadState != ESideScrollerLoadState::Uninitialized || bEndingPlay)
    {
        return;
    }
    USideScrollerAssetLoadSubsystem* Loader = BindAssetLoader();
    AssetLoadRequestId = Loader ? Loader->LoadObjectAssets(EnemyCatalog, TriggerCatalog, Table) : 0;
    if (!AssetLoadRequestId)
    {
        FailObjectLoading(TEXT("Cannot start object resource request.")); return;
    }
    LoadState = ESideScrollerLoadState::LoadingDefinitions;
    GetWorldTimerManager().SetTimer(LoadProgressTimer, this, &ASideScrollerGameMode::UpdateLoadingProgress, 0.02f, true);
}

void ASideScrollerGameMode::BeginPlay()
{
    Super::BeginPlay();
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    TryStartLoading();
}

void ASideScrollerGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    bEndingPlay = true;
    GetWorldTimerManager().ClearTimer(LoadProgressTimer);
    if (auto* Areas = GetWorld()->GetSubsystem<USideScrollerAreaLoadSubsystem>())
    {
        Areas->OnCurrentAreaChanged.RemoveDynamic(this, &ASideScrollerGameMode::HandleAreaActivated);
        Areas->OnAreaFailed.RemoveDynamic(this, &ASideScrollerGameMode::HandleAreaFailed);
        Areas->OnStreamingStopped.RemoveDynamic(this, &ASideScrollerGameMode::HandleAreaStreamingStopped);
        if (bUsingAreaStreaming) Areas->StopStreaming();
    }
    if (USideScrollerAssetLoadSubsystem* Loader = GetWorld()->GetSubsystem<USideScrollerAssetLoadSubsystem>())
    {
        Loader->OnBatchReady.RemoveDynamic(this, &ASideScrollerGameMode::HandleAssetsReady);
        Loader->OnBatchFailed.RemoveDynamic(this, &ASideScrollerGameMode::HandleAssetsFailed);
        Loader->OnBatchCancelled.RemoveDynamic(this, &ASideScrollerGameMode::HandleAssetsCancelled);
    }
    ClearAssetRequest();
    SpawnData = FSideScrollerStageLoadResult();
    SpawnedObjects.Reset();
    Super::EndPlay(EndPlayReason);
}

USideScrollerAssetLoadSubsystem* ASideScrollerGameMode::BindAssetLoader()
{
    USideScrollerAssetLoadSubsystem* Loader = GetWorld()->GetSubsystem<USideScrollerAssetLoadSubsystem>();
    if (Loader)
    {
        Loader->OnBatchReady.AddUniqueDynamic(this, &ASideScrollerGameMode::HandleAssetsReady);
        Loader->OnBatchFailed.AddUniqueDynamic(this, &ASideScrollerGameMode::HandleAssetsFailed);
        Loader->OnBatchCancelled.AddUniqueDynamic(this, &ASideScrollerGameMode::HandleAssetsCancelled);
    }
    return Loader;
}

void ASideScrollerGameMode::TryStartLoading()
{
    UWorld* World = GetWorld();
    for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
    {
        APlayerController* PC = It->Get();
        if (!IsValid(PC) || !PC->IsLocalController())
        {
            continue;
        }
        const ULocalPlayer* Player = PC->GetLocalPlayer();
        if (!Player || !Player->ViewportClient)
        {
            continue;
        }
        
        ULoadingScreenSubsystem* Loading = GetWorld()->GetSubsystem<ULoadingScreenSubsystem>();
        if (!Loading || !(bUseDebugLoading ? Loading->StartDebugLoading(PC) : Loading->StartLoading(PC)))
        {
            FailObjectLoading(TEXT("Cannot create the loading screen."));
            return;
        }
        if (!bUseDebugLoading)
        {
            StartStageConfigLoading();
        }
        return;
    }
}

void ASideScrollerGameMode::SpawnObjects()
{
    LoadState = ESideScrollerLoadState::Spawning;
    for (const FSideScrollerObjectSpawnRow& Row : SpawnData.SpawnRows)
    {
        const bool bTrigger = Row.ObjectInfo.Category == ESideScrollerCategory::TGR;
        UClass* SpawnClass = nullptr;
        USkeletalMesh* ExpectedMesh = nullptr;
        FVector MeshRelativeLocation = FVector::ZeroVector;
        FRotator MeshRelativeRotation = FRotator::ZeroRotator;
        if (bTrigger)
        {
            if (const FSideScrollerLoadedTrigger* Loaded = SpawnData.Triggers.Find(Row.ObjectInfo.Id)) SpawnClass = Loaded->Class;
        }
        else if (Row.ObjectInfo.Category == ESideScrollerCategory::EM)
        {
            if (const FSideScrollerLoadedEnemy* Loaded = SpawnData.Enemies.Find(Row.ObjectInfo.Id))
            {
                SpawnClass = Loaded->Class;
                ExpectedMesh = Loaded->MeshData.SkeletalMesh.Get();
                MeshRelativeLocation = Loaded->MeshData.RelativeLocation;
                MeshRelativeRotation = Loaded->MeshData.RelativeRotation;
            }
        }
        if (!SpawnClass || (!bTrigger && !ExpectedMesh))
        {
            FailObjectLoading(TEXT("Spawn row has no loaded object configuration."));
            return;
        }
        AActor* Actor = GetWorld()->SpawnActorDeferred<AActor>(SpawnClass, Row.Transform, nullptr, nullptr,
            bTrigger ? ESpawnActorCollisionHandlingMethod::AlwaysSpawn : ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding);
        if (!Actor)
        {
            FailObjectLoading(FString::Printf(TEXT("Cannot spawn Category=%d Id=%d (check spawn collision)."), static_cast<int32>(Row.ObjectInfo.Category), Row.ObjectInfo.Id));
            return;
        }
        SpawnedObjects.Add(Actor);
        USideScrollerObjectComponent* Object = Actor->FindComponentByClass<USideScrollerObjectComponent>();
        if (!Object)
        {
            FailObjectLoading(TEXT("Spawned object requires SideScrollerObjectComponent.")); return;
        }
        Object->SetCategory(Row.ObjectInfo.Category);
        Object->SetObjectParam(Row.ObjectParam);
        if (!bTrigger)
        {
            Object->SetRootMeshAsset(ExpectedMesh, MeshRelativeLocation, MeshRelativeRotation);
        }
        
        Actor->FinishSpawning(Row.Transform);
        if (bEndingPlay)
        {
            return;
        }
        Object = Actor->FindComponentByClass<USideScrollerObjectComponent>();
        if (!IsValid(Actor) || Actor->IsActorBeingDestroyed() || !Object ||
            ISideScrollerObject::Execute_GetCategory(Actor) != Row.ObjectInfo.Category)
        {
            FailObjectLoading(TEXT("Object initialization failed: verify category and ObjectComponent."));
            return;
        }
        if (!bTrigger)
        {
            USkeletalMeshComponent* Mesh = ISideScrollerObject::Execute_GetRootSkeletalMeshComponent(Actor);
            if (!Mesh || Mesh->GetOwner() != Actor || Mesh->GetSkeletalMeshAsset() != ExpectedMesh)
            {
                FailObjectLoading(TEXT("Enemy initialization failed: verify root mesh."));
                return;
            }
        }
        if (!Object->RegisterWithGameState())
        {
            FailObjectLoading(TEXT("Object registration failed: verify GameState.")); return;
        }
    }
    LoadState = ESideScrollerLoadState::Ready;
    GetWorldTimerManager().ClearTimer(LoadProgressTimer);
    UE_LOG(LogSideScrollerGameMode, Display, TEXT("Stage object initialization complete: %d instances, %d Enemy types, %d Trigger types."),
        SpawnedObjects.Num(), SpawnData.Enemies.Num(), SpawnData.Triggers.Num());
    SpawnData = FSideScrollerStageLoadResult(); // Loader retains the batch; GameMode drops its temporary copy.
    OnObjectsReady();
    if (!bEndingPlay)
    {
        if (ULoadingScreenSubsystem* Loading = GetWorld()->GetSubsystem<ULoadingScreenSubsystem>()) Loading->CompleteLoading();   
    }
}

void ASideScrollerGameMode::UpdateLoadingProgress()
{
    if (bUsingAreaStreaming)
    {
        if (auto* Areas = GetWorld()->GetSubsystem<USideScrollerAreaLoadSubsystem>())
            if (auto* Loading = GetWorld()->GetSubsystem<ULoadingScreenSubsystem>())
                Loading->SetLoadingProgress(FMath::Max(Loading->GetProgress(), 0.9f * Areas->GetInitialLoadProgress()));
        return;
    }
    USideScrollerAssetLoadSubsystem* Loader = GetWorld()->GetSubsystem<USideScrollerAssetLoadSubsystem>();
    if (!Loader || Loader->GetLoadState(AssetLoadRequestId) == ESideScrollerAssetLoadState::Unknown)
    {
        FailObjectLoading(TEXT("Asset request was released before completion."));
        return;
    }
    if (ULoadingScreenSubsystem* Loading = GetWorld()->GetSubsystem<ULoadingScreenSubsystem>())
    {
        Loading->SetLoadingProgress(FMath::Max(Loading->GetProgress(), 0.9f * Loader->GetLoadProgress(AssetLoadRequestId)));   
    }
}

void ASideScrollerGameMode::FailObjectLoading(const FString& Reason)
{
    LoadState = ESideScrollerLoadState::Failed;
    ObjectLoadError = Reason;
    GetWorldTimerManager().ClearTimer(LoadProgressTimer);
    if (bUsingAreaStreaming)
    {
        bUsingAreaStreaming = false;
        if (auto* Areas = GetWorld()->GetSubsystem<USideScrollerAreaLoadSubsystem>()) Areas->StopStreaming();
    }
    for (const TWeakObjectPtr<AActor>& Actor : SpawnedObjects) if (Actor.IsValid()) Actor->Destroy();
    SpawnedObjects.Reset();
    SpawnData = FSideScrollerStageLoadResult();
    ClearAssetRequest();
    if (ULoadingScreenSubsystem* Loading = GetWorld()->GetSubsystem<ULoadingScreenSubsystem>())
    {
        Loading->CancelLoading();
    }
    UE_LOG(LogSideScrollerGameMode, Error, TEXT("Enemy loading failed: %s"), *ObjectLoadError);
    if (!bEndingPlay)
    {
        OnObjectsLoadFailed(ObjectLoadError);
    }
}

void ASideScrollerGameMode::ClearAssetRequest()
{
    const int32 Id = AssetLoadRequestId;
    AssetLoadRequestId = 0;
    if (USideScrollerAssetLoadSubsystem* Loader = GetWorld()->GetSubsystem<USideScrollerAssetLoadSubsystem>()) Loader->ReleaseBatch(Id);
    EnemyRefAssets.Reset();
    TriggerRefAssets.Reset();
    ObjectSpawnTable.Reset();
}

void ASideScrollerGameMode::HandleAssetsReady(int32 RequestId)
{
    if (bEndingPlay || RequestId != AssetLoadRequestId)
    {
        return;
    }
    
    USideScrollerAssetLoadSubsystem* Loader = GetWorld()->GetSubsystem<USideScrollerAssetLoadSubsystem>();
    if (!Loader || !Loader->CopyLoadedResult(RequestId, SpawnData))
    {
        FailObjectLoading(TEXT("Loaded result was released before spawning."));
        return;
    }
    
    StageId = SpawnData.StageId.IsNone() ? StageId : SpawnData.StageId;
    EnemyRefAssets = SpawnData.EnemyAssets;
    TriggerRefAssets = SpawnData.TriggerAssets;
    ObjectSpawnTable = SpawnData.ObjectSpawnTable;
    SpawnObjects();
}

void ASideScrollerGameMode::HandleAssetsFailed(int32 RequestId, const FString& Reason)
{
     if (!bEndingPlay && RequestId == AssetLoadRequestId)
     {
         FailObjectLoading(Reason);
     }
}

void ASideScrollerGameMode::HandleAssetsCancelled(int32 RequestId)
{
    if (bEndingPlay || RequestId != AssetLoadRequestId)
    {
        return;
    }
    LoadState = ESideScrollerLoadState::Cancelled;
    ObjectLoadError = TEXT("Asset load request was cancelled.");
    GetWorldTimerManager().ClearTimer(LoadProgressTimer);
    ClearAssetRequest();
    if (ULoadingScreenSubsystem* Loading = GetWorld()->GetSubsystem<ULoadingScreenSubsystem>())
    {
        Loading->CancelLoading();
    }
    if (!bEndingPlay) OnObjectsLoadFailed(ObjectLoadError);
}

void ASideScrollerGameMode::HandleAreaActivated(int32 AreaIndex)
{
    if (bEndingPlay || !bUsingAreaStreaming || LoadState == ESideScrollerLoadState::Ready) return;
    LoadState = ESideScrollerLoadState::Ready;
    GetWorldTimerManager().ClearTimer(LoadProgressTimer);
    OnObjectsReady();
    if (!bEndingPlay)
        if (auto* Loading = GetWorld()->GetSubsystem<ULoadingScreenSubsystem>()) Loading->CompleteLoading();
}

void ASideScrollerGameMode::HandleAreaFailed(int32 AreaIndex, const FString& Reason)
{
    if (bEndingPlay || !bUsingAreaStreaming) return;
    // Initial failure uses the existing startup rollback/UI path. Later failures remain inspectable
    // per area, preserving the old safe region and allowing gameplay to display a retry/exit UI.
    if (LoadState != ESideScrollerLoadState::Ready)
    {
        FailObjectLoading(Reason);
    }
    else
    {
        ObjectLoadError = Reason;
        if (auto* Areas = GetWorld()->GetSubsystem<USideScrollerAreaLoadSubsystem>())
            if (Areas->GetCurrentAreaIndex() == INDEX_NONE)
            {
                LoadState = ESideScrollerLoadState::Failed;
            }
        OnObjectsLoadFailed(Reason);
    }
}

void ASideScrollerGameMode::HandleAreaStreamingStopped()
{
    if (bEndingPlay || !bUsingAreaStreaming) return;
    bUsingAreaStreaming = false;
    LoadState = ESideScrollerLoadState::Cancelled;
    ObjectLoadError = TEXT("Area streaming was stopped.");
    GetWorldTimerManager().ClearTimer(LoadProgressTimer);
    if (auto* Loading = GetWorld()->GetSubsystem<ULoadingScreenSubsystem>()) Loading->CancelLoading();
    OnObjectsLoadFailed(ObjectLoadError); 
}
