#include "SideScrollerGameMode.h"

#include "Components/SkeletalMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "LoadingScreenSubsystem.h"
#include "SideScrollerGameState.h"
#include "SideScrollerAreaLoadSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogSideScrollerGameMode, Log, All);

ASideScrollerGameMode::ASideScrollerGameMode()
{
    GameStateClass = ASideScrollerGameState::StaticClass();
}

void ASideScrollerGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    Super::InitGame(MapName, Options, ErrorMessage);
    USideScrollerStageConfigAsset::ParseStageOptions(Options, StageOptions, StageOptionError);
    StageId = StageOptions.StageId;
    UE_LOG(LogSideScrollerGameMode, Display, TEXT("StageId=%s PlayerCharaID=%d AreaIndex=%d"),
        *StageId.ToString(),
        StageOptions.PlayerCharaID,
        StageOptions.AreaIndex);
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
    if (!Loader)
    {
        return LoadState;
    }
    switch (Loader->GetLoadState(AssetLoadRequestId))
    {
        case ESideScrollerAssetLoadState::Queued:
        case ESideScrollerAssetLoadState::LoadingStageConfig:
            return ESideScrollerLoadState::LoadingStageConfig;
        case ESideScrollerAssetLoadState::LoadingDefinitions:
            return ESideScrollerLoadState::LoadingDefinitions;
        case ESideScrollerAssetLoadState::LoadingMeshes:
            return ESideScrollerLoadState::LoadingMeshes;
        default:
            return LoadState;
    }
}

bool ASideScrollerGameMode::ReleaseStageAssets()
{
    if (bUsingAreaStreaming)
    {
        bUsingAreaStreaming = false;
        if (auto* Areas = GetWorld()->GetSubsystem<USideScrollerAreaLoadSubsystem>())
        {
            Areas->StopStreaming();
        }
        ClearAssetRequest();
        LoadState = ESideScrollerLoadState::Cancelled;
        ObjectLoadError = TEXT("Area streaming was stopped.");
        GetWorldTimerManager().ClearTimer(LoadProgressTimer);
        if (auto* Loading = GetWorld()->GetSubsystem<ULoadingScreenSubsystem>())
        {
            Loading->CancelLoading();
        }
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
    StageOptions.StageId = StageId;
    FSideScrollerGameModeEntry SelectedMode;
    if (!Config.ResolveGameMode(StageOptions.GameModeID, SelectedMode, Error))
    {
        FailObjectLoading(Error);
        return;
    }
    StageOptions.GameModeID = SelectedMode.GameModeID;
    UE_LOG(LogSideScrollerGameMode, Display, TEXT("Stage %s GameMode=%d SpawnTable=%s"),
        *StageId.ToString(), StageOptions.GameModeID, *SelectedMode.ObjectSpawnTable.ToString());
    if (Config.AreaConfig.IsNull() && StageOptions.AreaIndex != INDEX_NONE)
    {
        FailObjectLoading(TEXT("AreaIndex requires an AreaConfig."));
        return;
    }
    if (!Config.AreaConfig.IsNull())
    {
        auto* Areas = GetWorld()->GetSubsystem<USideScrollerAreaLoadSubsystem>();
        if (!Areas)
        {
            FailObjectLoading(TEXT("Area streaming subsystem is unavailable."));
            return;
        }
        Areas->OnCurrentAreaChanged.AddUniqueDynamic(this, &ASideScrollerGameMode::HandleAreaActivated);
        Areas->OnAreaFailed.AddUniqueDynamic(this, &ASideScrollerGameMode::HandleAreaFailed);
        Areas->OnStreamingStopped.AddUniqueDynamic(this, &ASideScrollerGameMode::HandleAreaStreamingStopped);
        LoadState = ESideScrollerLoadState::LoadingStageConfig;
        if (!Areas->StartStreaming(Config.AreaConfig, StageOptions.AreaIndex,Error))
        {
            FailObjectLoading(Error);
            return;
        }
        bUsingAreaStreaming = true;
        Areas->SetActivationEnabled(false);
        Areas->OnConfigurationReady.BindUObject(this, &ASideScrollerGameMode::TryInitializeAreaObjects);
    }
    
    USideScrollerAssetLoadSubsystem* Loader = BindAssetLoader();
    AssetLoadRequestId = Loader ? Loader->LoadStageAssets(StageConfigs, StageId) : 0;
    if (!AssetLoadRequestId)
    {
        FailObjectLoading(TEXT("Cannot start stage resource request."));
        return;
    }
    LoadState = ESideScrollerLoadState::LoadingStageConfig;
    GetWorldTimerManager().SetTimer(LoadProgressTimer, this, &ASideScrollerGameMode::UpdateLoadingProgress, 0.05f, true);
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
        if (bUsingAreaStreaming)
        {
            Areas->StopStreaming();
        }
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
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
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
    UE_LOG(LogSideScrollerGameMode, Display, TEXT("Loading skipped: no local player with a viewport at BeginPlay."));
}

void ASideScrollerGameMode::TryInitializeAreaObjects()
{
    if (!bUsingAreaStreaming || bEndingPlay || !AssetLoadRequestId)
    {
        return;
    }
    auto* Areas = GetWorld()->GetSubsystem<USideScrollerAreaLoadSubsystem>();
    auto* Loader = GetWorld()->GetSubsystem<USideScrollerAssetLoadSubsystem>();
    if (!Areas->GetConfiguration() || Loader->GetLoadState(AssetLoadRequestId) != ESideScrollerAssetLoadState::Ready)
    {
        return;
    }
    auto* State = GetGameState<ASideScrollerGameState>();
    FString Error;
    FSideScrollerStageLoadResult Assets;
    if (!State || !Loader->CopyLoadedResult(AssetLoadRequestId, Assets) ||
        !State->InitializeStageObjects(MoveTemp(Assets), *Areas->GetConfiguration(), Error))
    {
        FailObjectLoading(Error.IsEmpty() ? TEXT("Cannot initialize stage objects.") : Error);
        return;
    }
    Areas->ActivateObjects.BindUObject(State, &ASideScrollerGameState::ActivateArea);
    Areas->SetActivationEnabled(true);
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
            FailObjectLoading(State ? Error : TEXT("SideScrollerGameState is required."));
            return;
        }
        if (bEndingPlay)
        {
            Actor->Destroy();
            return;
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
    USideScrollerAssetLoadSubsystem* Loader = GetWorld()->GetSubsystem<USideScrollerAssetLoadSubsystem>();
    if (!Loader || Loader->GetLoadState(AssetLoadRequestId) == ESideScrollerAssetLoadState::Unknown)
    {
        FailObjectLoading(TEXT("Asset request was released before completion."));
        return;
    }
    if (ULoadingScreenSubsystem* Loading = GetWorld()->GetSubsystem<ULoadingScreenSubsystem>())
    {
        const float Assets = Loader->GetLoadProgress(AssetLoadRequestId);
        const float Maps = bUsingAreaStreaming ? GetWorld()->GetSubsystem<USideScrollerAreaLoadSubsystem>()->GetInitialLoadProgress() : Assets;
        Loading->SetLoadingProgress(FMath::Max(Loading->GetProgress(), 0.45f * (Assets + Maps))); 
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
    for (const TWeakObjectPtr<AActor>& Actor : SpawnedObjects)
    {
        if (Actor.IsValid())
        {
            Actor->Destroy();
        }
    }
    SpawnedObjects.Reset();
    SpawnData = FSideScrollerStageLoadResult();
    ClearAssetRequest();
    if (ULoadingScreenSubsystem* Loading = GetWorld()->GetSubsystem<ULoadingScreenSubsystem>())
    {
        Loading->CancelLoading();
    }
    UE_LOG(LogSideScrollerGameMode, Error, TEXT("Object loading failed: %s"), *ObjectLoadError);
    if (!bEndingPlay)
    {
        OnObjectsLoadFailed(ObjectLoadError);
    }
}

void ASideScrollerGameMode::ClearAssetRequest()
{
    if (auto* State = GetGameState<ASideScrollerGameState>())
    {
        State->ClearStageObjects();
    }
    const int32 Id = AssetLoadRequestId;
    AssetLoadRequestId = 0;
    if (USideScrollerAssetLoadSubsystem* Loader = GetWorld()->GetSubsystem<USideScrollerAssetLoadSubsystem>())
    {
        Loader->ReleaseBatch(Id);
    }
}

void ASideScrollerGameMode::HandleAssetsReady(int32 RequestId)
{
    if (bEndingPlay || RequestId != AssetLoadRequestId)
    {
        return;
    }
    
    USideScrollerAssetLoadSubsystem* Loader = GetWorld()->GetSubsystem<USideScrollerAssetLoadSubsystem>();
    if (bUsingAreaStreaming)
    {
        TryInitializeAreaObjects();
        return;
    }
    if (!Loader || !Loader->CopyLoadedResult(RequestId, SpawnData))
    {
        FailObjectLoading(TEXT("Loaded result was released before spawning."));
        return;
    }
    
    StageId = SpawnData.StageId.IsNone() ? StageId : SpawnData.StageId;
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
    if (bUsingAreaStreaming)
    {
        bUsingAreaStreaming = false;
        GetWorld()->GetSubsystem<USideScrollerAreaLoadSubsystem>()->StopStreaming();
    }
    ObjectLoadError = TEXT("Asset load request was cancelled.");
    GetWorldTimerManager().ClearTimer(LoadProgressTimer);
    ClearAssetRequest();
    if (ULoadingScreenSubsystem* Loading = GetWorld()->GetSubsystem<ULoadingScreenSubsystem>())
    {
        Loading->CancelLoading();
    }
    if (!bEndingPlay)
    {
        OnObjectsLoadFailed(ObjectLoadError);
    }
}

void ASideScrollerGameMode::HandleAreaActivated(int32 AreaIndex)
{
    if (bEndingPlay || !bUsingAreaStreaming || LoadState == ESideScrollerLoadState::Ready)
    {
        return;
    }
    StageOptions.AreaIndex = AreaIndex;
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
    if (bEndingPlay || !bUsingAreaStreaming)
    {
        return;
    }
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
        {
            if (Areas->GetCurrentAreaIndex() == INDEX_NONE)
            {
                LoadState = ESideScrollerLoadState::Failed;
            }
        }
        OnObjectsLoadFailed(Reason);
    }
}

void ASideScrollerGameMode::HandleAreaStreamingStopped()
{
    if (bEndingPlay || !bUsingAreaStreaming)
    {
        return;
    }
    bUsingAreaStreaming = false;
    ClearAssetRequest();
    LoadState = ESideScrollerLoadState::Cancelled;
    ObjectLoadError = TEXT("Area streaming was stopped.");
    GetWorldTimerManager().ClearTimer(LoadProgressTimer);
    if (auto* Loading = GetWorld()->GetSubsystem<ULoadingScreenSubsystem>())
    {
        Loading->CancelLoading();
    }
    OnObjectsLoadFailed(ObjectLoadError); 
}
