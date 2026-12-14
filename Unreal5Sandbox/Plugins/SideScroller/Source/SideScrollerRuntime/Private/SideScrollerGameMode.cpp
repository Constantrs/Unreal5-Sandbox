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
        if (!Areas)
        {
            FailObjectLoading(TEXT("Area streaming subsystem is unavailable.")); return;
        }
        Areas->OnCurrentAreaChanged.AddUniqueDynamic(this, &ASideScrollerGameMode::HandleAreaActivated);
        Areas->OnAreaFailed.AddUniqueDynamic(this, &ASideScrollerGameMode::HandleAreaFailed);
        Areas->OnStreamingStopped.AddUniqueDynamic(this, &ASideScrollerGameMode::HandleAreaStreamingStopped);
        LoadState = ESideScrollerLoadState::LoadingStageConfig;
        if (!Areas->StartStreaming(Config.AreaConfig, Config,Error))
        {
            FailObjectLoading(Error); return;
        }
        bUsingAreaStreaming = true;
        GetWorldTimerManager().SetTimer(LoadProgressTimer, this, &ASideScrollerGameMode::UpdateLoadingProgress, 0.02f, true);
        return;
    }
    
    USideScrollerAssetLoadSubsystem* Loader = BindAssetLoader();
    AssetLoadRequestId = Loader ? Loader->LoadStageAssets(StageConfigs, StageId) : 0;
    if (!AssetLoadRequestId)
    {
        FailObjectLoading(TEXT("Cannot start stage resource request."));
        return;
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
    FSideScrollerStageConfig Config;
    Config.EnemyAssets = EnemyCatalog;
    Config.TriggerAssets = TriggerCatalog;
    Config.ObjectSpawnTable = Table;
    AssetLoadRequestId = 0;
    if (Loader)
    {
        // Select a category entry by the rows, not by missing catalogs: mixed rows must
        // still fail if their required catalog is absent rather than being filtered out.
        bool bHasEnemies = false, bHasTriggers = false, bHasGimmicks = false;
        if (Table && Table->GetRowStruct() == FSideScrollerObjectSpawnRow::StaticStruct())
        {
            for (FName Name : Table->GetRowNames())
            {
                const auto* Row = Table->FindRow<FSideScrollerObjectSpawnRow>(Name, TEXT("Object loading"));
                if (!Row)
                {
                    continue;
                }
                bHasEnemies |= Row->ObjectInfo.Category == ESideScrollerCategory::EM;
                bHasTriggers |= Row->ObjectInfo.Category == ESideScrollerCategory::TGR;
                bHasGimmicks |= Row->ObjectInfo.Category == ESideScrollerCategory::GMK;
            }
        }
        if (!bHasTriggers && !bHasGimmicks)
        {
            AssetLoadRequestId = Loader->LoadEnemyObjectAssets(EnemyCatalog, Table);
        }
        else if (!bHasEnemies && !bHasGimmicks)
        {
            AssetLoadRequestId = Loader->LoadTriggerObjectAssets(TriggerCatalog, Table);
        }
        else
        {
            AssetLoadRequestId = Loader->LoadConfiguredObjectAssets(Config);
        }
    }
    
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
        if (!Loading || !Loading->StartLoading(PC))
        {
            FailObjectLoading(TEXT("Cannot create the loading screen."));
            return;
        }
        StartStageConfigLoading();
        return;
    }
}

void ASideScrollerGameMode::SpawnStageObjects()
{
    LoadState = ESideScrollerLoadState::Spawning;
    for (const FSideScrollerObjectSpawnRow& Row : SpawnData.SpawnRows)
    {
        ASideScrollerGameState* State = GetGameState<ASideScrollerGameState>();
        FString Error;
        AActor* Actor = State ? State->SpawnObject(Row, SpawnData, Error) : nullptr;
        if (!Actor)
        {
            FailObjectLoading(State ? Error : TEXT("SideScrollerGameState is required.")); return;
        }
        if (bEndingPlay)
        {
            Actor->Destroy(); return;
        }
        SpawnedObjects.Add(Actor);
    }
    LoadState = ESideScrollerLoadState::Ready;
    GetWorldTimerManager().ClearTimer(LoadProgressTimer);
    UE_LOG(LogSideScrollerGameMode, Display, TEXT("Stage object initialization complete: %d instances, %d Enemy types, %d Trigger types."),
        SpawnedObjects.Num(), SpawnData.Enemies.Num(), SpawnData.Triggers.Num());
    SpawnData = FSideScrollerStageLoadResult(); // Loader retains the batch; GameMode drops its temporary copy.
    OnObjectsReady();
    if (!bEndingPlay)
    {
        if (ULoadingScreenSubsystem* Loading = GetWorld()->GetSubsystem<ULoadingScreenSubsystem>())
        {
            Loading->CompleteLoading();   
        }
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
        if (auto* Areas = GetWorld()->GetSubsystem<USideScrollerAreaLoadSubsystem>())
        {
            Areas->StopStreaming();
        }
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
    if (USideScrollerAssetLoadSubsystem* Loader = GetWorld()->GetSubsystem<USideScrollerAssetLoadSubsystem>())
    {
        Loader->ReleaseBatch(Id);
    }
    EnemyRefAssets.Reset();
    TriggerRefAssets.Reset();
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
    SpawnStageObjects();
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
    {
        if (auto* Loading = GetWorld()->GetSubsystem<ULoadingScreenSubsystem>())
        {
            Loading->CompleteLoading();   
        }
    }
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
            if (Areas->GetCurrentAreaIndex() == INDEX_NONE) LoadState = ESideScrollerLoadState::Failed;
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
