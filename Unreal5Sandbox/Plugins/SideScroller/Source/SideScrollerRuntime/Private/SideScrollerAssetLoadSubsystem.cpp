#include "SideScrollerAssetLoadSubsystem.h"

#include "Engine/AssetManager.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "SideScrollerObject.h"
#include "SSPrimaryDataAsset_Enemy.h"
#include "SSPrimaryDataAsset_Trigger.h"
#include "TimerManager.h"

int32 USideScrollerAssetLoadSubsystem::LoadStageAssets(USideScrollerStageConfigAsset* Configs, FName StageId)
{
    const int32 Id = CreateBatch();
    if (!Id) return 0;
    Batches[Id].Configs = Configs;
    Batches[Id].Result.StageId = StageId;
    GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, Id] { BeginStageLoad(Id); }));
    return Id;
}

int32 USideScrollerAssetLoadSubsystem::LoadConfiguredObjectAssets(const FSideScrollerStageConfig& Config)
{
    const int32 Id = CreateBatch();
    if (!Id) return 0;
    Batches[Id].PendingConfig = Config;
    Batches[Id].PendingConfig.AreaConfig = nullptr;
    Batches[Id].bLoadCatalogsFromConfig = true;
    GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, Id] { BeginConfiguredLoad(Id); }));
    return Id;
}

int32 USideScrollerAssetLoadSubsystem::LoadObjectAssets(USSDataAsset_EnemyCatalog* EnemyCatalog,
                                                        USSDataAsset_TriggerCatalog* TriggerCatalog, UDataTable* SpawnTable)
{
    const int32 Id = CreateBatch();
    if (!Id) return 0;
    Batches[Id].Result.EnemyAssets = EnemyCatalog;
    Batches[Id].Result.TriggerAssets = TriggerCatalog;
    Batches[Id].Result.ObjectSpawnTable = SpawnTable;
    GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, Id] { BeginObjectLoad(Id); }));
    return Id;
}

ESideScrollerAssetLoadState USideScrollerAssetLoadSubsystem::GetLoadState(int32 Id) const
{
    const FSideScrollerAssetLoadBatch* Batch = Batches.Find(Id);
    return Batch ? Batch->State : ESideScrollerAssetLoadState::Unknown;
}

float USideScrollerAssetLoadSubsystem::GetLoadProgress(int32 Id) const
{
    const FSideScrollerAssetLoadBatch* Batch = Batches.Find(Id);
    if (!Batch) return 0.0f;
    switch (Batch->State)
    {
    case ESideScrollerAssetLoadState::LoadingStageConfig:
        return Batch->CatalogsHandle ? 0.05f + 0.1f * Batch->CatalogsHandle->GetProgress() :
        0.05f * (Batch->ConfigHandle ? Batch->ConfigHandle->GetProgress() : 0.0f);
    case ESideScrollerAssetLoadState::LoadingDefinitions:
        {
            const float EnemyProgress = Batch->bEnemiesReady ? 1.0f : (Batch->EnemyHandle ? Batch->EnemyHandle->GetProgress() : 0.0f);
            const float TriggerProgress = Batch->bTriggersReady ? 1.0f : (Batch->TriggerHandle ? Batch->TriggerHandle->GetProgress() : 0.0f);
            const int32 EnemyCount = Batch->EnemyPrimaryIds.Num();
            const int32 TriggerCount = Batch->TriggerPrimaryIds.Num();
            return 0.15f + 0.85f * (EnemyProgress * EnemyCount + TriggerProgress * TriggerCount) / FMath::Max(1, EnemyCount + TriggerCount);
        }
    case ESideScrollerAssetLoadState::Ready: return 1.0f;
    default: return 0.0f;
    }
}

FString USideScrollerAssetLoadSubsystem::GetLoadError(int32 Id) const
{
    const FSideScrollerAssetLoadBatch* Batch = Batches.Find(Id);
    return Batch ? Batch->Error : TEXT("Unknown or released load request.");
}

bool USideScrollerAssetLoadSubsystem::CopyLoadedResult(int32 Id, FSideScrollerStageLoadResult& OutResult) const
{
    OutResult = FSideScrollerStageLoadResult();
    const FSideScrollerAssetLoadBatch* Batch = Batches.Find(Id);
    if (!Batch || Batch->State != ESideScrollerAssetLoadState::Ready)
    {
        return false;
    }
    OutResult = Batch->Result;
    return true;
}

bool USideScrollerAssetLoadSubsystem::CancelBatch(int32 Id)
{
    FSideScrollerAssetLoadBatch* Batch = Batches.Find(Id);
    if (!Batch || bShuttingDown || Batch->State == ESideScrollerAssetLoadState::Ready ||
        Batch->State == ESideScrollerAssetLoadState::Failed || Batch->State == ESideScrollerAssetLoadState::Cancelled)
    {
        return false;
    }
    Batch->State = ESideScrollerAssetLoadState::Cancelled;
    ClearBatchResources(*Batch);
    OnBatchCancelled.Broadcast(Id);
    return true;
}

bool USideScrollerAssetLoadSubsystem::ReleaseBatch(int32 Id)
{
    FSideScrollerAssetLoadBatch* Batch = Batches.Find(Id);
    if (!Batch)
    {
        return false;
    }
    // Invalidate state before cancelling callbacks; IDs are never reused in this world.
    Batch->State = ESideScrollerAssetLoadState::Cancelled;
    ClearBatchResources(*Batch);
    Batches.Remove(Id);
    return true;
}

void USideScrollerAssetLoadSubsystem::OnWorldEndPlay(UWorld& InWorld)
{
    ShutdownBatches();
    Super::OnWorldEndPlay(InWorld);
}

void USideScrollerAssetLoadSubsystem::Deinitialize()
{
    ShutdownBatches();
    OnBatchReady.Clear();
    OnBatchFailed.Clear();
    OnBatchCancelled.Clear();
    Super::Deinitialize();
}

bool USideScrollerAssetLoadSubsystem::DoesSupportWorldType(EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

int32 USideScrollerAssetLoadSubsystem::CreateBatch()
{
    if (bShuttingDown || !GetWorld() || LastRequestId == MAX_int32) return 0;
    const int32 Id = ++LastRequestId;
    Batches.Add(Id);
    return Id;
}

void USideScrollerAssetLoadSubsystem::ClearBatchResources(FSideScrollerAssetLoadBatch& Batch)
{
    for (TSharedPtr<FStreamableHandle>* Handle : { &Batch.ConfigHandle, &Batch.CatalogsHandle })
    {
        if (Handle->IsValid())
        {
            if (!(*Handle)->HasLoadCompleted()) (*Handle)->CancelHandle();
            else (*Handle)->ReleaseHandle();
            Handle->Reset();
        }
    }
    // AssetManager owns primary handles; another batch may share the same request.
    Batch.EnemyHandle.Reset();
    Batch.TriggerHandle.Reset();
    for (const FPrimaryAssetId& AssetId : Batch.OwnedPrimaryIds)
    {
        int32* Users = PrimaryAssetUsers.Find(AssetId);
        if (Users && --(*Users) == 0)
        {
            PrimaryAssetUsers.Remove(AssetId);
            UAssetManager::Get().UnloadPrimaryAsset(AssetId);
        }
    }
    Batch.OwnedPrimaryIds.Reset();
    Batch.EnemyPrimaryIds.Reset();
    Batch.TriggerPrimaryIds.Reset();
    Batch.Result = FSideScrollerStageLoadResult();
    Batch.PendingConfig = FSideScrollerStageConfig();
    Batch.Configs = nullptr;
    Batch.EnemyIds.Reset();
    Batch.TriggerIds.Reset();
}

void USideScrollerAssetLoadSubsystem::CompleteBatch(int32 Id)
{
    FSideScrollerAssetLoadBatch* Batch = Batches.Find(Id);
    if (!Batch || bShuttingDown)
    {
        return;
    }
    Batch->State = ESideScrollerAssetLoadState::Ready;
    // All handles stay active until the owner explicitly releases this batch.
    OnBatchReady.Broadcast(Id);
}

void USideScrollerAssetLoadSubsystem::FailBatch(int32 Id, const FString& Reason)
{
    FSideScrollerAssetLoadBatch* Batch = Batches.Find(Id);
    if (!Batch || bShuttingDown)
    {
        return;
    }
    const FString Error = Reason; // Caller may pass data owned by this batch.
    Batch->State = ESideScrollerAssetLoadState::Failed;
    Batch->Error = Error;
    ClearBatchResources(*Batch);
    OnBatchFailed.Broadcast(Id, Error);
}

void USideScrollerAssetLoadSubsystem::BeginStageLoad(int32 Id)
{
    FSideScrollerAssetLoadBatch* Batch = Batches.Find(Id);
    if (bShuttingDown || !Batch || Batch->State != ESideScrollerAssetLoadState::Queued) return;
    FString Error;
    FName ResolvedId;
    if (!Batch->Configs || !Batch->Configs->ResolveStage(Batch->Result.StageId, GetWorld()->GetOutermost()->GetName(),
        ResolvedId, Batch->PendingConfig, Error))
    {
        FailBatch(Id, Batch->Configs ? Error : TEXT("Assign the shared StageConfigs asset in the GameMode Blueprint."));
        return;
    }
    Batch->Result.StageId = ResolvedId;
    Batch->bLoadCatalogsFromConfig = true;
    BeginConfiguredLoad(Id);
}

void USideScrollerAssetLoadSubsystem::BeginConfiguredLoad(int32 Id)
{
    FSideScrollerAssetLoadBatch* Batch = Batches.Find(Id);
    if (bShuttingDown || !Batch || Batch->State != ESideScrollerAssetLoadState::Queued) return;
    if (Batch->PendingConfig.ObjectSpawnTable.IsNull()) { FailBatch(Id, TEXT("Object Spawn Table is not assigned.")); return; }
    Batch->State = ESideScrollerAssetLoadState::LoadingStageConfig;
    TArray<FSoftObjectPath> Paths;
    Paths.AddUnique(Batch->PendingConfig.ObjectSpawnTable.ToSoftObjectPath());
    Batch->ConfigHandle = UAssetManager::Get().GetStreamableManager().RequestAsyncLoad(Paths,
        FStreamableDelegate::CreateWeakLambda(this, [this, Id] { OnConfigLoaded(Id); }));
    if (!Batch->ConfigHandle) FailBatch(Id, TEXT("Could not request stage catalog/spawn table."));
}

void USideScrollerAssetLoadSubsystem::OnConfigLoaded(int32 Id)
{
    FSideScrollerAssetLoadBatch* Batch = Batches.Find(Id);
    if (bShuttingDown || !Batch || Batch->State != ESideScrollerAssetLoadState::LoadingStageConfig)
    {
        return;
    }
    Batch->Result.ObjectSpawnTable = Batch->PendingConfig.ObjectSpawnTable.Get();
    if (!Batch->Result.ObjectSpawnTable)
    {
        FailBatch(Id, TEXT("Object Spawn Table failed to load."));
        return;
    }
    BeginObjectLoad(Id);
}

void USideScrollerAssetLoadSubsystem::BeginObjectLoad(int32 Id)
{
    FSideScrollerAssetLoadBatch* Batch = Batches.Find(Id);
    if (bShuttingDown || !Batch || (Batch->State != ESideScrollerAssetLoadState::Queued &&
        Batch->State != ESideScrollerAssetLoadState::LoadingStageConfig)) return;
    UDataTable* Table = Batch->Result.ObjectSpawnTable;
    if (!Table || Table->GetRowStruct() != FSideScrollerObjectSpawnRow::StaticStruct())
    {
        FailBatch(Id, TEXT("Assign ObjectSpawnTable with SideScrollerObjectSpawnRow rows."));
        return;
    }
    TArray<FName> Names = Table->GetRowNames();
    Names.Sort(FNameLexicalLess());
    for (FName Name : Names)
    {
        const FSideScrollerObjectSpawnRow* Row = Table->FindRow<FSideScrollerObjectSpawnRow>(Name, TEXT("Enemy loading"));
        if (!Row || (Row->ObjectInfo.Category != ESideScrollerCategory::EM && Row->ObjectInfo.Category != ESideScrollerCategory::TGR))
        {
            continue;
        }
        
        if (!Row->Transform.IsValid())
        {
            FailBatch(Id, FString::Printf(TEXT("Invalid transform in spawn row %s."), *Name.ToString()));
            return;
        }
        Batch->Result.SpawnRows.Add(*Row);
        if (Row->ObjectInfo.Category == ESideScrollerCategory::EM)
        {
            Batch->EnemyIds.Add(Row->ObjectInfo.Id);
        }
        else
        {
            Batch->TriggerIds.Add(Row->ObjectInfo.Id);
        }
    }
    if (Batch->Result.SpawnRows.IsEmpty())
    {
        CompleteBatch(Id); return;
    }
    
    // Only catalogs actually required by this table are loaded. Unused catalogs may be absent.
    if (Batch->Configs)
    {
        TArray<FSoftObjectPath> Paths;
        if (!Batch->EnemyIds.IsEmpty())
        {
            if (Batch->PendingConfig.EnemyAssets.IsNull()) { FailBatch(Id, TEXT("Enemy rows require EnemyAssets.")); return; }
            Paths.AddUnique(Batch->PendingConfig.EnemyAssets.ToSoftObjectPath());
        }
        if (!Batch->TriggerIds.IsEmpty())
        {
            if (Batch->PendingConfig.TriggerAssets.IsNull()) { FailBatch(Id, TEXT("Trigger rows require TriggerAssets.")); return; }
            Paths.AddUnique(Batch->PendingConfig.TriggerAssets.ToSoftObjectPath());
        }
        Batch->CatalogsHandle = UAssetManager::Get().GetStreamableManager().RequestAsyncLoad(Paths,
            FStreamableDelegate::CreateWeakLambda(this, [this, Id] { OnCatalogsLoaded(Id); }));
        if (!Batch->CatalogsHandle) FailBatch(Id, TEXT("Could not request object catalogs."));
        return;
    }
    BeginDefinitionsLoad(Id);
}

void USideScrollerAssetLoadSubsystem::OnCatalogsLoaded(int32 Id)
{
    FSideScrollerAssetLoadBatch* Batch = Batches.Find(Id);
    if (bShuttingDown || !Batch || Batch->State != ESideScrollerAssetLoadState::LoadingStageConfig)
    {
        return;
    }
    if (!Batch->EnemyIds.IsEmpty())
    {
        Batch->Result.EnemyAssets = Batch->PendingConfig.EnemyAssets.Get();
    }
    if (!Batch->TriggerIds.IsEmpty())
    {
        Batch->Result.TriggerAssets = Batch->PendingConfig.TriggerAssets.Get();
    }
    BeginDefinitionsLoad(Id);
}

void USideScrollerAssetLoadSubsystem::BeginDefinitionsLoad(int32 Id)
{
    FSideScrollerAssetLoadBatch* Batch = Batches.Find(Id);
    if (bShuttingDown || !Batch || (Batch->State != ESideScrollerAssetLoadState::Queued &&
        Batch->State != ESideScrollerAssetLoadState::LoadingStageConfig)) return;
    FString Error;
    USSDataAsset_EnemyCatalog* Catalog = Batch->Result.EnemyAssets;
    if (!Batch->EnemyIds.IsEmpty() && (!Catalog || !Catalog->ValidateCatalog(Error)))
    {
        FailBatch(Id, Catalog ? Error : TEXT("Assign EnemyAssets catalog."));
        return;
    }
    USSDataAsset_TriggerCatalog* TriggerCatalog = Batch->Result.TriggerAssets;
    if (!Batch->TriggerIds.IsEmpty() && (!TriggerCatalog || !TriggerCatalog->ValidateCatalog(Error)))
    {
        FailBatch(Id, TriggerCatalog ? Error : TEXT("Assign TriggerAssets catalog."));
        return;
    }
    Batch->State = ESideScrollerAssetLoadState::LoadingDefinitions;
    UAssetManager& Manager = UAssetManager::Get();
    for (int32 EnemyId : Batch->EnemyIds)
    {
        const FSideScrollerEnemyAssetInfo* AssetInfo = Catalog->FindEnemy(EnemyId);
        if (!AssetInfo)
        {
            FailBatch(Id, FString::Printf(TEXT("Enemy Id=%d was not found."), EnemyId)); return;
        }
        if (!Manager.GetPrimaryAssetPath(AssetInfo->PrimaryAssetId).IsValid())
        {
            FailBatch(Id, FString::Printf(TEXT("Unknown PrimaryAssetId %s; check AssetManager registration."), *AssetInfo->PrimaryAssetId.ToString()));
            return;
        }
        Batch->Result.Enemies.Add(EnemyId).AssetInfo = *AssetInfo;
        Batch->EnemyPrimaryIds.AddUnique(AssetInfo->PrimaryAssetId);
    }
    for (int32 TriggerId : Batch->TriggerIds)
    {
        const FSideScrollerTriggerAssetInfo* AssetInfo = TriggerCatalog->FindTrigger(TriggerId);
        if (!AssetInfo)
        {
            FailBatch(Id, FString::Printf(TEXT("Trigger Id=%d was not found."), TriggerId)); return;
        }
        if (!Manager.GetPrimaryAssetPath(AssetInfo->PrimaryAssetId).IsValid())
        {
            FailBatch(Id, FString::Printf(TEXT("Unknown PrimaryAssetId %s; check AssetManager registration."), *AssetInfo->PrimaryAssetId.ToString()));
            return;
        }
        Batch->Result.Triggers.Add(TriggerId).AssetInfo = *AssetInfo;
        Batch->TriggerPrimaryIds.AddUnique(AssetInfo->PrimaryAssetId);
    }
    Batch->OwnedPrimaryIds = Batch->EnemyPrimaryIds;
    for (const FPrimaryAssetId& AssetId : Batch->TriggerPrimaryIds) Batch->OwnedPrimaryIds.AddUnique(AssetId);
    for (const FPrimaryAssetId& AssetId : Batch->OwnedPrimaryIds) ++PrimaryAssetUsers.FindOrAdd(AssetId);
    Batch->bEnemiesReady = Batch->EnemyPrimaryIds.IsEmpty();
    Batch->bTriggersReady = Batch->TriggerPrimaryIds.IsEmpty();
    RequestPrimaryGroup(Id, true);
    RequestPrimaryGroup(Id, false);
    TryCompletePrimaryGroups(Id);
}

void USideScrollerAssetLoadSubsystem::RequestPrimaryGroup(int32 Id, bool bEnemyGroup)
{
    FSideScrollerAssetLoadBatch* Batch = Batches.Find(Id);
    if (bShuttingDown || !Batch || Batch->State != ESideScrollerAssetLoadState::LoadingDefinitions) return;
    const TArray<FPrimaryAssetId> AssetIds = bEnemyGroup ? Batch->EnemyPrimaryIds : Batch->TriggerPrimaryIds;
    if (AssetIds.IsEmpty()) return;
    // Completion may run immediately, and listeners may release this batch.
    TArray<FName> LoadBundles = { FName(TEXT("BPClass")), FName(TEXT("Mesh")) };
    TSharedPtr<FStreamableHandle> Handle = UAssetManager::Get().LoadPrimaryAssets(AssetIds,
        LoadBundles,
        FStreamableDelegate::CreateWeakLambda(this,
            [this, Id, bEnemyGroup] { OnPrimaryGroupLoaded(Id, bEnemyGroup); }));
    Batch = Batches.Find(Id);
    if (Batch && (Batch->State == ESideScrollerAssetLoadState::LoadingDefinitions || Batch->State == ESideScrollerAssetLoadState::Ready))
        (bEnemyGroup ? Batch->EnemyHandle : Batch->TriggerHandle) = MoveTemp(Handle);
}

void USideScrollerAssetLoadSubsystem::OnPrimaryGroupLoaded(int32 Id, bool bEnemyGroup)
{
     FSideScrollerAssetLoadBatch* Batch = Batches.Find(Id);
    if (bShuttingDown || !Batch || Batch->State != ESideScrollerAssetLoadState::LoadingDefinitions) return;
    auto IsValidObjectClass = [](UClass* Class)
    {
        return Class && Class->IsChildOf(AActor::StaticClass()) &&
            !Class->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists) &&
            Class->ImplementsInterface(USideScrollerObject::StaticClass());
    };
    if (bEnemyGroup)
    {
        for (auto& Pair : Batch->Result.Enemies)
        {
            FSideScrollerLoadedEnemy& Loaded = Pair.Value;
            Loaded.Definition = Cast<USSPrimaryDataAsset_Enemy>(UAssetManager::Get().GetPrimaryAssetObject(Loaded.AssetInfo.PrimaryAssetId));
            Loaded.Class = Loaded.Definition ? Loaded.Definition->EnemyClass.Get() : nullptr;
            Loaded.MeshData = Loaded.Definition ? Loaded.Definition->MeshData : FSideScrollerMeshData();
            if (!IsValidObjectClass(Loaded.Class) || !Loaded.MeshData.SkeletalMesh.Get())
            {
                FailBatch(Id, FString::Printf(TEXT("Enemy Id=%d: invalid definition, class, interface or mesh; check Gameplay bundle."), Pair.Key));
                return;
            }
        }
        Batch->bEnemiesReady = true;
    }
    else
    {
        for (auto& Pair : Batch->Result.Triggers)
        {
            FSideScrollerLoadedTrigger& Loaded = Pair.Value;
            Loaded.Definition = Cast<USSPrimaryDataAsset_Trigger>(UAssetManager::Get().GetPrimaryAssetObject(Loaded.AssetInfo.PrimaryAssetId));
            Loaded.Class = Loaded.Definition ? Loaded.Definition->TriggerClass.Get() : nullptr;
            if (!IsValidObjectClass(Loaded.Class))
            {
                FailBatch(Id, FString::Printf(TEXT("Trigger Id=%d: invalid definition, class or missing SideScrollerObject interface; check Gameplay bundle."), Pair.Key));
                return;
            }
        }
        Batch->bTriggersReady = true;
    }
    TryCompletePrimaryGroups(Id);
}

void USideScrollerAssetLoadSubsystem::TryCompletePrimaryGroups(int32 Id)
{
    const FSideScrollerAssetLoadBatch* Batch = Batches.Find(Id);
    if (!bShuttingDown && Batch && Batch->State == ESideScrollerAssetLoadState::LoadingDefinitions &&
        Batch->bEnemiesReady && Batch->bTriggersReady)
    {
        CompleteBatch(Id);
    }
}

void USideScrollerAssetLoadSubsystem::ShutdownBatches()
{
    bShuttingDown = true;
    for (auto& Pair : Batches) ClearBatchResources(Pair.Value);
    Batches.Reset();
}