#include "SideScrollerGameMode.h"

#include "Components/SkeletalMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PawnMovementComponent.h"
#include "SideScrollerAreaConfigDataAsset.h"
#include "LoadingScreenSubsystem.h"
#include "SideScrollerGameState.h"
#include "SideScrollerObject.h"
#include "SideScrollerPlayerBase.h"
#include "SideScrollerPlayerController.h"
#include "SideScrollerMeshControlComponent.h"
#include "SideScrollerObjectComponent.h"
#include "SideScrollerAreaLoadSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogSideScrollerGameMode, Log, All);

ASideScrollerGameMode::ASideScrollerGameMode()
{
    GameStateClass = ASideScrollerGameState::StaticClass();
    PlayerControllerClass = ASideScrollerPlayerController::StaticClass();
}

void ASideScrollerGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    Super::InitGame(MapName, Options, ErrorMessage);
    USideScrollerStageConfigAsset::ParseStageOptions(Options, StageOptions, StageOptionError);
}

bool ASideScrollerGameMode::UpdatePlayerStartSpot(AController* Player, const FString& Portal, FString& OutErrorMessage)
{
    // Defer start selection until the selected character class and level collision are ready.
    if (GetNetMode() == NM_DedicatedServer || !Cast<APlayerController>(Player))
    {
        return Super::UpdatePlayerStartSpot(Player, Portal, OutErrorMessage);
    }
    OutErrorMessage.Reset();
    return true;
}

void ASideScrollerGameMode::RestartPlayer(AController* NewPlayer)
{
    if (GetNetMode() == NM_DedicatedServer || !Cast<APlayerController>(NewPlayer))
    {
        Super::RestartPlayer(NewPlayer);
        return;
    }
    if (!IsStageReady() || !LoadedPlayer.Class || PendingRestart.IsValid())
    {
        return;
    }
    if (!bUsingAreaStreaming)
    {
        Super::RestartPlayer(NewPlayer);
        return;
    }
    const auto* State = GetGameState<ASideScrollerGameState>();
    auto* Areas = GetWorld()->GetSubsystem<USideScrollerAreaLoadSubsystem>();
    if (!State || !Areas)
    {
        return;
    }
    const FIntPoint Key = State->GetCurrentCheckpoint();
    if (Areas->GetCurrentAreaIndex() == Key.X)
    {
        if (!PlacePlayer(NewPlayer, Key))
        {
            HandleAreaFailed(Key.X, TEXT("Cannot restart player at current checkpoint."));
        }
        return;
    }
    RestartKey = Key;
    PendingRestart = NewPlayer;
    if (!Areas->RequestEnterArea(Key.X))
    {
        PendingRestart.Reset();
        HandleAreaFailed(Key.X, TEXT("Cannot enter the respawn area."));
    }
}

UClass* ASideScrollerGameMode::GetDefaultPawnClassForController_Implementation(AController* InController)
{
    if (GetNetMode() == NM_DedicatedServer || !Cast<APlayerController>(InController))
    {
        return Super::GetDefaultPawnClassForController_Implementation(InController);
    }
    return LoadedPlayer.Class.Get();
}

APawn* ASideScrollerGameMode::SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& SpawnTransform)
{
    if (GetNetMode() == NM_DedicatedServer || !Cast<APlayerController>(NewPlayer))
    {
        return Super::SpawnDefaultPawnAtTransform_Implementation(NewPlayer, SpawnTransform);
    }
    if (!LoadedPlayer.Class || bEndingPlay || !AssetLoadRequestId)
    {
        return nullptr;
    }
    auto* Pawn = GetWorld()->SpawnActorDeferred<ASideScrollerPlayerBase>(LoadedPlayer.Class, SpawnTransform,
        nullptr, GetInstigator(), ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding);
    if (!Pawn)
    {
        return nullptr;
    }
    Pawn->SetFlags(RF_Transient);
    FSideScrollerObjectSpawnRow Row;
    Row.ObjectInfo.Category = ESideScrollerCategory::PL;
    Row.ObjectInfo.Id = LoadedPlayer.Info.Id;
    Row.Transform = SpawnTransform;
    if (const auto* State = GetGameState<ASideScrollerGameState>())
    {
        Row.ObjectParam.AreaIndex = State->GetCurrentAreaIndex();
    }
    ISideScrollerSpawnable::Execute_SetSerializeInfo(Pawn, Row);
    if (!IsValid(Pawn) || Pawn->IsActorBeingDestroyed())
    {
        return nullptr;
    }
    auto* Object = ISideScrollerObject::Execute_GetObjectComponent(Pawn);
    auto* Meshes = ISideScrollerObject::Execute_GetSideScrollerMeshControlComponent(Pawn);
    FString Error;
    if (IsValid(Object) && Object->GetOwner() == Pawn && IsValid(Meshes) && Meshes->GetOwner() == Pawn &&
        Object->GetID() == Row.ObjectInfo.Id &&
        Object->GetCategory() == ESideScrollerCategory::PL &&
        Object->GetObjectParam().AreaIndex == Row.ObjectParam.AreaIndex &&
        Object->GetDefaultTransform().Equals(SpawnTransform) &&
        Meshes->SetMeshData(LoadedPlayer.MeshData, Error))
    {
        Pawn->FinishSpawning(SpawnTransform);
        if (IsValid(Pawn) && !Pawn->IsActorBeingDestroyed() && !bEndingPlay && AssetLoadRequestId &&
            IsValid(Meshes) && Meshes == ISideScrollerObject::Execute_GetSideScrollerMeshControlComponent(Pawn) && Meshes->IsMeshInitialized() &&
            ISideScrollerSpawnable::Execute_GetCategory(Pawn) == ESideScrollerCategory::PL &&
            ISideScrollerSpawnable::Execute_GetID(Pawn) == Row.ObjectInfo.Id &&
            IsValid(Object) && Object == ISideScrollerObject::Execute_GetObjectComponent(Pawn) && Object->RegisterWithGameState())
        {
            return Pawn;
        }
    }
    if (IsValid(Pawn))
    {
        Pawn->Destroy();
    }
    UE_LOG(LogSideScrollerGameMode, Error, TEXT("Failed to initialize PlayerCharaID=%d. %s"), Row.ObjectInfo.Id, *Error);
    return nullptr;
}

ESideScrollerLoadState ASideScrollerGameMode::GetLoadState() const
{
    if (LoadState != ESideScrollerLoadState::LoadingStageConfig &&
    LoadState != ESideScrollerLoadState::LoadingDefinitions)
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
            OnStageObjectsLoadFailed(ObjectLoadError);
        }
    }
    return true;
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
    if (!StageConfigs || !StageConfigs->ResolveStage(StageOptions.StageId, GetWorld()->GetOutermost()->GetName(), ResolvedId, Config, Error))
    {
        FailObjectLoading(StageConfigs ? Error : TEXT("Assign the shared StageConfigs asset in the GameMode Blueprint."));
        return;
    }
    StageOptions.StageId = ResolvedId;
    if (StageOptions.PlayerCharaID == INDEX_NONE)
    {
        StageOptions.PlayerCharaID = Config.DefaultPlayerCharaID;
    }
    FSideScrollerGameModeEntry SelectedMode;
    if (!Config.ResolveGameMode(StageOptions.GameModeID, SelectedMode, Error))
    {
        FailObjectLoading(Error);
        return;
    }
    StageOptions.GameModeID = SelectedMode.GameModeID;
    UE_LOG(LogSideScrollerGameMode, Display, TEXT("Stage %s PlayerCharaID=%d GameMode=%d SpawnTable=%s"),
        *ResolvedId.ToString(), StageOptions.PlayerCharaID, StageOptions.GameModeID, *SelectedMode.ObjectSpawnTable.ToString());
    if (Config.AreaConfig.IsNull() && (StageOptions.AreaIndex != INDEX_NONE || StageOptions.CheckpointId != INDEX_NONE))
    {
        FailObjectLoading(TEXT("AreaIndex and CheckpointId require an AreaConfig."));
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
    AssetLoadRequestId = Loader ? Loader->LoadConfiguredObjectAssets(StageConfigs->CommonConfig, SelectedMode, ResolvedId, StageOptions.PlayerCharaID) : 0;
    if (!AssetLoadRequestId)
    {
        FailObjectLoading(TEXT("Cannot start stage resource request."));
        return;
    }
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
    if (!Areas->GetConfiguration()|| !LoadedPlayer.Class || Loader->GetLoadState(AssetLoadRequestId) != ESideScrollerAssetLoadState::Ready)
    {
        return;
    }
    auto* State = GetGameState<ASideScrollerGameState>();
    FString Error;
    const auto* Config = Areas->GetConfiguration();
    const int32 StartArea = StageOptions.AreaIndex == INDEX_NONE ? Config->InitialAreaIndex : StageOptions.AreaIndex;
    const auto* Area = Config->FindArea(StartArea);
    if (!Area)
    {
        FailObjectLoading(FString::Printf(TEXT("Unknown start AreaIndex=%d."), StartArea));
        return;
    }
    if (StageOptions.CheckpointId == INDEX_NONE)
    {
        StageOptions.CheckpointId = Area->InitialCheckpointId;
    }
    if (Area->FindCheckpointIndex(StageOptions.CheckpointId) == INDEX_NONE)
    {
        FailObjectLoading(FString::Printf(TEXT("Unknown CheckpointId=%d for AreaIndex=%d."), StageOptions.CheckpointId, StartArea));
        return;
    }
    if (!State || !State->InitializeStageObjects(MoveTemp(SpawnData), *Config, Error))
    {
        FailObjectLoading(Error.IsEmpty() ? TEXT("Cannot initialize stage objects.") : Error);
        return;
    }
    Areas->ActivateObjects.BindUObject(State, &ASideScrollerGameState::ActivateArea);
    Areas->SetActivationEnabled(true);
}

bool ASideScrollerGameMode::PlacePlayer(AController* Player, FIntPoint Key)
{
    auto* State = GetGameState<ASideScrollerGameState>();
    FTransform Spawn;
    if (!IsValid(Player) || !State || !State->GetCheckpointTransform(Key.X, Key.Y, Spawn))
    {
        return false;
    }
    if (APawn* Pawn = Player->GetPawn())
    {
        if (!Pawn->TeleportTo(Spawn.GetLocation(), Spawn.Rotator()))
        {
            return false;
        }
        if (auto* Movement = Pawn->GetMovementComponent())
        {
            Movement->StopMovementImmediately();
        }
        Player->SetControlRotation(Spawn.Rotator());
        if (auto* PC = Cast<ASideScrollerPlayerController>(Player))
        {
            PC->ResetFollowCamera();
        }
    }
    else
    {
        RestartPlayerAtTransform(Player, Spawn);
    }
    return IsValid(Player->GetPawn()) && Player->GetPawn()->GetController() == Player;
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
    auto* PC = GetWorld()->GetFirstPlayerController();
    if (!PC || PC->GetPawn())
    {
        FailObjectLoading(TEXT("Expected one player controller without an auto-possessed Pawn."));
        return;
    }
    Super::RestartPlayer(PC);
    if (bEndingPlay || LoadState != ESideScrollerLoadState::Spawning)
    {
        return;
    }
    if (!IsValid(PC->GetPawn()) || PC->GetPawn()->GetController() != PC)
    {
        FailObjectLoading(TEXT("Player spawn failed. Check PlayerStart and player definition."));
        return;
    }
    LoadState = ESideScrollerLoadState::Ready;
    GetWorldTimerManager().ClearTimer(LoadProgressTimer);
    UE_LOG(LogSideScrollerGameMode, Display, TEXT("Stage object initialization complete: %d instances, %d Enemy types, %d Trigger types."),
        SpawnedObjects.Num(), SpawnData.Enemies.Num(), SpawnData.Triggers.Num());
    SpawnData = FSideScrollerStageLoadResult(); // Loader retains the batch; GameMode drops its temporary copy.
    OnStageObjectsReady();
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
        OnStageObjectsLoadFailed(ObjectLoadError);
    }
}

void ASideScrollerGameMode::ClearAssetRequest()
{
    if (auto* State = GetGameState<ASideScrollerGameState>())
    {
        State->ClearStageObjects();
    }
    LoadedPlayer = FSideScrollerLoadedPlayer();
    SpawnData = FSideScrollerStageLoadResult();
    PendingRestart.Reset();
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
    LoadedPlayer = MoveTemp(SpawnData.Player);
    if (bUsingAreaStreaming)
    {
        TryInitializeAreaObjects();
        return;
    }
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
        OnStageObjectsLoadFailed(ObjectLoadError);
    }
}

void ASideScrollerGameMode::HandleAreaActivated(int32 AreaIndex)
{
    if (bEndingPlay || !bUsingAreaStreaming || LoadState == ESideScrollerLoadState::Ready)
    {
        return;
    }
    if (IsStageReady())
    {
        if (PendingRestart.IsValid() && RestartKey.X == AreaIndex)
        {
            AController* Player = PendingRestart.Get();
            PendingRestart.Reset();
            if (!PlacePlayer(Player, RestartKey))
            {
                HandleAreaFailed(AreaIndex, TEXT("Cannot place player at the reloaded checkpoint."));
            }
        }
        return;
    }
    StageOptions.AreaIndex = AreaIndex;
    auto* State = GetGameState<ASideScrollerGameState>();
    if (!State || !State->SetCurrentCheckpoint(AreaIndex, StageOptions.CheckpointId))
    {
        FailObjectLoading(FString::Printf(TEXT("Missing checkpoint actor: AreaIndex=%d CheckpointId=%d. Check PrimaryLevel."),
            AreaIndex, StageOptions.CheckpointId));
        return;
    }
    auto* PC = GetWorld()->GetFirstPlayerController();
    if (!PC || PC->GetPawn() || !PlacePlayer(PC, State->GetCurrentCheckpoint()))
    {
        FailObjectLoading(TEXT("Player spawn failed. Check PlayerClass, Auto Possess and checkpoint clearance."));
        return;
    }
    if (bEndingPlay || !bUsingAreaStreaming)
    {
        return;
    }
    LoadState = ESideScrollerLoadState::Ready;
    GetWorldTimerManager().ClearTimer(LoadProgressTimer);
    OnStageObjectsReady();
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
    if (AreaIndex == RestartKey.X || AreaIndex == INDEX_NONE)
    {
        PendingRestart.Reset();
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
        OnStageObjectsLoadFailed(Reason);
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
    OnStageObjectsLoadFailed(ObjectLoadError);
}
