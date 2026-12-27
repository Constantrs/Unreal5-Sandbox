#include "SideScrollerAssetLoadSubsystem.h"

#include "Engine/AssetManager.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "SideScrollerObject.h"
#include "SideScrollerSpawnable.h"
#include "SSPrimaryDataAsset_Player.h"
#include "SSPrimaryDataAsset_Enemy.h"
#include "SSPrimaryDataAsset_Gimmick.h"
#include "SSPrimaryDataAsset_Trigger.h"
#include "SideScrollerMeshControlComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "SideScrollerPlayerBase.h"

FSideScrollerPrimaryGroup* FSideScrollerAssetLoadBatch::GetGroup(ESideScrollerCategory Category)
{
    switch (Category)
    {
    case ESideScrollerCategory::PL: return &PlayerGroup;
    case ESideScrollerCategory::EM: return &EnemyGroup;
    case ESideScrollerCategory::GMK: return &GimmickGroup;
    case ESideScrollerCategory::TGR: return &TriggerGroup;
    default: return nullptr;
    }
}


int32 USideScrollerAssetLoadSubsystem::LoadStageAssets(USideScrollerStageConfigAsset* Configs, FName StageId)
{
    const int32 Id = CreateBatch();
    if (!Id)
    {
        return 0;
    }
    Batches[Id].Configs = Configs;
    Batches[Id].Result.StageId = StageId;
    GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, Id]
        { BeginStageLoad(Id); }));
    return Id;
}

int32 USideScrollerAssetLoadSubsystem::LoadConfiguredObjectAssets(const FSideScrollerCommonConfig& CommonConfig, const FSideScrollerGameModeEntry& Mode, FName StageId, int32 PlayerCharaID)
{
    const int32 Id = CreateBatch();
    if (!Id)
    {
        return 0;
    }
    Batches[Id].PendingCommonConfig = CommonConfig;
    Batches[Id].Result.StageId = StageId;
    Batches[Id].PendingMode = Mode;
    Batches[Id].PlayerCharaID = PlayerCharaID;
    GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, Id]
                                                                                       { BeginConfiguredLoad(Id); }));
    return Id;
}

int32 USideScrollerAssetLoadSubsystem::LoadEnemyObjectAssets(USSDataAsset_EnemyCatalog* Catalog,
    UDataTable* SpawnTable)
{
    const int32 Id = CreateBatch();
    if (!Id)
    {
        return 0;
    }
    Batches[Id].RequestedCategory = ESideScrollerCategory::EM;
    Batches[Id].Result.EnemyAssets = Catalog;
    Batches[Id].Result.ObjectSpawnTable = SpawnTable;
    GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, Id]
        { BeginObjectLoad(Id); }));
    return Id;
}

int32 USideScrollerAssetLoadSubsystem::LoadGimmickObjectAssets(USSDataAsset_GimmickCatalog* Catalog,
    UDataTable* SpawnTable)
{
    const int32 Id = CreateBatch();
    if (!Id)
    {
        return 0;
    }
    Batches[Id].RequestedCategory = ESideScrollerCategory::GMK;
    Batches[Id].Result.GimmickAssets = Catalog;
    Batches[Id].Result.ObjectSpawnTable = SpawnTable;
    GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, Id]
        { BeginObjectLoad(Id); }));
    return Id;
}

int32 USideScrollerAssetLoadSubsystem::LoadTriggerObjectAssets(USSDataAsset_TriggerCatalog* Catalog,
                                                               UDataTable* SpawnTable)
{
    const int32 Id = CreateBatch();
    if (!Id)
    {
        return 0;
    }
    Batches[Id].RequestedCategory = ESideScrollerCategory::TGR;
    Batches[Id].Result.TriggerAssets = Catalog;
    Batches[Id].Result.ObjectSpawnTable = SpawnTable;
    GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, Id]
        { BeginObjectLoad(Id); }));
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
    if (!Batch)
    {
        return 0.0f;
    }
    switch (Batch->State)
    {
    case ESideScrollerAssetLoadState::LoadingStageConfig:
        return Batch->CatalogsHandle ? 0.05f + 0.1f * Batch->CatalogsHandle->GetProgress() :
        0.05f * (Batch->ConfigHandle ? Batch->ConfigHandle->GetProgress() : 0.0f);
    case ESideScrollerAssetLoadState::LoadingDefinitions:
        {
            float Completed = 0.f;
            int32 Total = 0;
            for (const auto* Group : {&Batch->PlayerGroup, &Batch->EnemyGroup, &Batch->TriggerGroup, &Batch->GimmickGroup})
            {
                const int32 Count = Group->Ids.Num();
                Total += Count;
                Completed += Count * (Group->bReady ? 1.f : (Group->Handle ? Group->Handle->GetProgress() : 0.f));
            }
            return 0.15f + 0.85f * Completed / FMath::Max(1, Total);
        }
    case ESideScrollerAssetLoadState::Ready:
        return 1.0f;
    default:
        return 0.0f;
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
    if (bShuttingDown || !GetWorld() || LastRequestId == MAX_int32)
    {
        return 0;
    }
    const int32 Id = ++LastRequestId;
    Batches.Add(Id);
    return Id;
}

void USideScrollerAssetLoadSubsystem::BeginStageLoad(int32 Id)
{
    FSideScrollerAssetLoadBatch* Batch = Batches.Find(Id);
    if (bShuttingDown || !Batch || Batch->State != ESideScrollerAssetLoadState::Queued)
    {
        return;
    }
    FString Error;
    FName ResolvedId;
    if (!Batch->Configs || !Batch->Configs->ResolveStage(Batch->Result.StageId, GetWorld()->GetOutermost()->GetName(),
        ResolvedId, Batch->PendingConfig, Error))
    {
        FailBatch(Id, Batch->Configs ? Error : TEXT("Assign the shared StageConfigs asset in the GameMode Blueprint."));
        return;
    }
    Batch->Result.StageId = ResolvedId;
    if (!Batch->PendingConfig.ResolveGameMode(INDEX_NONE, Batch->PendingMode, Error))
    {
        FailBatch(Id, Error);
        return;
    }
    BeginConfiguredLoad(Id);
}

void USideScrollerAssetLoadSubsystem::BeginConfiguredLoad(int32 Id)
{
    FSideScrollerAssetLoadBatch* Batch = Batches.Find(Id);
    if (bShuttingDown || !Batch || Batch->State != ESideScrollerAssetLoadState::Queued)
    {
        return;
    }
    if (Batch->PendingConfig.GameModes.IsEmpty())
    {
        FailBatch(Id, FString::Printf(TEXT("Stage %s: GameModes is empty. Configure at least one game mode."), *Batch->PendingConfig.StageId.ToString()));
        return;
    }
    if (Batch->PendingMode.ObjectSpawnTable.IsNull())
    {
        FailBatch(Id, TEXT("Object Spawn Table is not assigned."));
        return;
    }
    Batch->State = ESideScrollerAssetLoadState::LoadingStageConfig;
    TArray<FSoftObjectPath> Paths;
    Paths.AddUnique(Batch->PendingMode.ObjectSpawnTable.ToSoftObjectPath());
    Batch->ConfigHandle = UAssetManager::Get().GetStreamableManager().RequestAsyncLoad(Paths,
        FStreamableDelegate::CreateWeakLambda(this, [this, Id] { OnConfigLoaded(Id); }));
    if (!Batch->ConfigHandle)
    {
        FailBatch(Id, TEXT("Could not request stage catalog/spawn table."));
    }
}

void USideScrollerAssetLoadSubsystem::OnConfigLoaded(int32 Id)
{
    FSideScrollerAssetLoadBatch* Batch = Batches.Find(Id);
    if (bShuttingDown || !Batch || Batch->State != ESideScrollerAssetLoadState::LoadingStageConfig)
    {
        return;
    }
    Batch->Result.ObjectSpawnTable = Batch->PendingMode.ObjectSpawnTable.Get();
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
        Batch->State != ESideScrollerAssetLoadState::LoadingStageConfig))
    {
        return;
    }
    
    {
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
            if (const auto* Row = Table->FindRow<FSideScrollerObjectSpawnRow>(Name, TEXT("Object loading")))
            {
                Batch->Result.SpawnRows.Add(*Row);
            }
        }
    }
    const ESideScrollerCategory RequestedCategory = Batch->RequestedCategory;
    Batch->Result.SpawnRows.RemoveAll([RequestedCategory](const auto& Row)
    {
        const auto Category = Row.ObjectInfo.Category;
        return (Category != ESideScrollerCategory::EM && Category != ESideScrollerCategory::TGR && Category != ESideScrollerCategory::GMK) ||
            (RequestedCategory != ESideScrollerCategory::Undefined && Category != RequestedCategory);
    });

    for (const auto& Row : Batch->Result.SpawnRows)
    {
        if (!Row.Transform.IsValid())
        {
            FailBatch(Id, TEXT("Invalid transform in object spawn row."));
            return;
        }
        if (Row.ObjectInfo.Category == ESideScrollerCategory::EM)
        {
            Batch->EnemyIds.Add(Row.ObjectInfo.Id);
        }
        else if (Row.ObjectInfo.Category == ESideScrollerCategory::GMK)
        {
           Batch->GimmickIds.Add(Row.ObjectInfo.Id);
        }
        else if (Row.ObjectInfo.Category == ESideScrollerCategory::TGR)
        {
            Batch->TriggerIds.Add(Row.ObjectInfo.Id);
        }

    }
    if (Batch->Result.SpawnRows.IsEmpty())
    {
        CompleteBatch(Id);
        return;
    }
    const bool bStageRequest = RequestedCategory == ESideScrollerCategory::Undefined;
    if (Batch->Result.SpawnRows.IsEmpty() && !bStageRequest)
    {
        CompleteBatch(Id);
        return;
    }
    if (bStageRequest)
    {
        Batch->State = ESideScrollerAssetLoadState::LoadingStageConfig;
        TArray<FSoftObjectPath> Paths;
        if (!Batch->EnemyIds.IsEmpty())
        {
            if (Batch->PendingCommonConfig.EnemyCatalog.IsNull())
            {
                FailBatch(Id, TEXT("Enemy rows require EnemyAssets."));
                return;
            }
            Paths.AddUnique(Batch->PendingCommonConfig.EnemyCatalog.ToSoftObjectPath());
        }
        if (!Batch->GimmickIds.IsEmpty())
        {
            if (Batch->PendingCommonConfig.EnemyCatalog.IsNull())
            {
                FailBatch(Id, TEXT("Gimmick rows require GimmickAssets."));
                return;
            }
            Paths.AddUnique(Batch->PendingCommonConfig.EnemyCatalog.ToSoftObjectPath());
        }
        if (!Batch->TriggerIds.IsEmpty())
        {
            if (Batch->PendingCommonConfig.TriggerCatalog.IsNull())
            {
                FailBatch(Id, TEXT("Trigger rows require TriggerAssets."));
                return;
            }
            Paths.AddUnique(Batch->PendingCommonConfig.TriggerCatalog.ToSoftObjectPath());
        }
        Batch->CatalogsHandle = UAssetManager::Get().GetStreamableManager().RequestAsyncLoad(Paths,
            FStreamableDelegate::CreateWeakLambda(this, [this, Id] { OnCatalogsLoaded(Id); }));
        if (!Batch->CatalogsHandle)
        {
            FailBatch(Id, TEXT("Could not request object catalogs."));
        }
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
    const auto* Players = Batch->PendingCommonConfig.PlayerCatalog.Get();
    FString Error;
    if (!Players || !Players->ValidateCatalog(Error))
    {
        FailBatch(Id, Players ? Error : TEXT("Cannot load StageConfigs.CommonConfig.PlayerAssets."));
        return;
    }
    const auto* Entry = Players->FindPlayer(Batch->PlayerCharaID);
    if (!Entry || !UAssetManager::Get().GetPrimaryAssetPath(Entry->PrimaryAssetId).IsValid())
    {
        FailBatch(Id, FString::Printf(TEXT("PlayerCharaID=%d missing or unregistered in AssetManager."), Batch->PlayerCharaID));
        return;
    }
    Batch->Result.Player.Info = *Entry;
    Batch->PlayerGroup.Ids.Add(Entry->PrimaryAssetId);
    
    if (!Batch->EnemyIds.IsEmpty())
    {
        Batch->Result.EnemyAssets = Batch->PendingCommonConfig.EnemyCatalog.Get();
    }
    if (!Batch->GimmickIds.IsEmpty())
    {
        Batch->Result.GimmickAssets = Batch->PendingCommonConfig.GimmickCatalog.Get();
    }
    if (!Batch->TriggerIds.IsEmpty())
    {
        Batch->Result.TriggerAssets = Batch->PendingCommonConfig.TriggerCatalog.Get();
    }
    BeginDefinitionsLoad(Id);
}

void USideScrollerAssetLoadSubsystem::BeginDefinitionsLoad(int32 Id)
{
    FSideScrollerAssetLoadBatch* Batch = Batches.Find(Id);
    if (bShuttingDown || !Batch || (Batch->State != ESideScrollerAssetLoadState::Queued &&
        Batch->State != ESideScrollerAssetLoadState::LoadingStageConfig))
    {
        return;
    }
    FString Error;
    USSDataAsset_EnemyCatalog* EnemyCatalog = Batch->Result.EnemyAssets;
    if (!Batch->EnemyIds.IsEmpty() && (!EnemyCatalog || !EnemyCatalog->ValidateCatalog(Error)))
    {
        FailBatch(Id, EnemyCatalog ? Error : TEXT("Assign EnemyAssets catalog."));
        return;
    }
    USSDataAsset_GimmickCatalog* GimmickCatalog = Batch->Result.GimmickAssets;
    if (!Batch->GimmickIds.IsEmpty() && (!GimmickCatalog || !GimmickCatalog->ValidateCatalog(Error)))
    {
        FailBatch(Id, GimmickCatalog ? Error : TEXT("Assign GimmickAssets catalog."));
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
        const FSideScrollerEnemyAssetInfo* AssetInfo = EnemyCatalog->FindEnemy(EnemyId);
        if (!AssetInfo)
        {
            FailBatch(Id, FString::Printf(TEXT("Enemy Id=%d was not found."), EnemyId));
            return;
        }
        if (!Manager.GetPrimaryAssetPath(AssetInfo->PrimaryAssetId).IsValid())
        {
            FailBatch(Id, FString::Printf(TEXT("Unknown PrimaryAssetId %s; check AssetManager registration."), *AssetInfo->PrimaryAssetId.ToString()));
            return;
        }
        Batch->Result.Enemies.Add(EnemyId).Info = *AssetInfo;
        Batch->EnemyGroup.Ids.AddUnique(AssetInfo->PrimaryAssetId);
    }

    for (int32 GimmickId : Batch->GimmickIds)
    {
        const FSideScrollerGimmickAssetInfo* AssetInfo = GimmickCatalog->FindGimmick(GimmickId);
        if (!AssetInfo)
        {
            FailBatch(Id, FString::Printf(TEXT("Gimmick Id=%d was not found."), GimmickId));
            return;
        }
        if (!Manager.GetPrimaryAssetPath(AssetInfo->PrimaryAssetId).IsValid())
        {
            FailBatch(Id, FString::Printf(TEXT("Unknown PrimaryAssetId %s; check AssetManager registration."), *AssetInfo->PrimaryAssetId.ToString()));
            return;
        }
        Batch->Result.Gimmicks.Add(GimmickId).Info = *AssetInfo;
        Batch->GimmickGroup.Ids.AddUnique(AssetInfo->PrimaryAssetId);
    }
    
    for (int32 TriggerId : Batch->TriggerIds)
    {
        const FSideScrollerTriggerAssetInfo* AssetInfo = TriggerCatalog->FindTrigger(TriggerId);
        if (!AssetInfo)
        {
            FailBatch(Id, FString::Printf(TEXT("Trigger Id=%d was not found."), TriggerId));
            return;
        }
        if (!Manager.GetPrimaryAssetPath(AssetInfo->PrimaryAssetId).IsValid())
        {
            FailBatch(Id, FString::Printf(TEXT("Unknown PrimaryAssetId %s; check AssetManager registration."), *AssetInfo->PrimaryAssetId.ToString()));
            return;
        }
        Batch->Result.Triggers.Add(TriggerId).Info = *AssetInfo;
        Batch->TriggerGroup.Ids.AddUnique(AssetInfo->PrimaryAssetId);
    }
    for (const FPrimaryAssetId& AssetId : Batch->OwnedPrimaryIds)
    {
        ++PrimaryAssetUsers.FindOrAdd(AssetId);
    }
    RequestPrimaryGroup(Id, ESideScrollerCategory::PL);
    RequestPrimaryGroup(Id, ESideScrollerCategory::EM);
    RequestPrimaryGroup(Id, ESideScrollerCategory::GMK);
    RequestPrimaryGroup(Id, ESideScrollerCategory::TGR);
    TryCompletePrimaryGroups(Id);
}

void USideScrollerAssetLoadSubsystem::RequestPrimaryGroup(int32 Id, ESideScrollerCategory Group)
{
    FSideScrollerAssetLoadBatch* Batch = Batches.Find(Id);
    if (bShuttingDown || !Batch || Batch->State != ESideScrollerAssetLoadState::LoadingDefinitions)
    {
        return;
    }
    const auto* Request = Batch->GetGroup(Group);
    if (!Request || Request->Ids.IsEmpty())
    {
        return;
    }
    const auto AssetIds = Request->Ids;
    // Completion may run immediately, and listeners may release this batch.
    TSharedPtr<FStreamableHandle> Handle = UAssetManager::Get().LoadPrimaryAssets(AssetIds,
                                                                                  {FName(TEXT("Gameplay"))}, FStreamableDelegate::CreateWeakLambda(this, [this, Id, Group]
                                                                                                                                                   { OnPrimaryGroupLoaded(Id, Group); }));
    Batch = Batches.Find(Id);
    if (Batch && (Batch->State == ESideScrollerAssetLoadState::LoadingDefinitions || Batch->State == ESideScrollerAssetLoadState::Ready))
    {
        Batch->GetGroup(Group)->Handle = MoveTemp(Handle);
    }
}

void USideScrollerAssetLoadSubsystem::OnPrimaryGroupLoaded(int32 Id, ESideScrollerCategory Group)
{
    FSideScrollerAssetLoadBatch* Batch = Batches.Find(Id);
    if (bShuttingDown || !Batch || Batch->State != ESideScrollerAssetLoadState::LoadingDefinitions)
    {
        return;
    }
    auto IsValidObjectClass = [](UClass* Class)
    {
        return Class && Class->IsChildOf(AActor::StaticClass()) &&
            !Class->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists) &&
                Class->ImplementsInterface(USideScrollerObject::StaticClass())&&
                   Class->ImplementsInterface(USideScrollerSpawnable::StaticClass());
    };
    if (Group == ESideScrollerCategory::PL)
    {
        auto& Loaded = Batch->Result.Player;
        Loaded.Definition = Cast<USSPrimaryDataAsset_Player>(
            UAssetManager::Get().GetPrimaryAssetObject(Loaded.Info.PrimaryAssetId));
        UClass* Class = Loaded.Definition ? Loaded.Definition->PlayerClass.Get() : nullptr;
        if (!IsValidObjectClass(Class) || !Class->IsChildOf(ASideScrollerPlayerBase::StaticClass()))
        {
            FailBatch(Id, FString::Printf(TEXT("Player Id=%d: invalid definition or PlayerClass in Gameplay bundle."), Loaded.Info.Id));
            return;
        }
        Loaded.Class = Class;
        Loaded.MeshData = Loaded.Definition->MeshData;
        FString Error;
        if (!Loaded.MeshData.Validate(true, Error))
        {
            FailBatch(Id, FString::Printf(TEXT("Player Id=%d: %s"), Loaded.Info.Id, *Error));
            return;
        }
        Batch->PlayerGroup.bReady = true;
    }
    else if(Group == ESideScrollerCategory::EM)
    {
        for (auto& Pair : Batch->Result.Enemies)
        {
            FSideScrollerLoadedEnemy& Loaded = Pair.Value;
            Loaded.Definition = Cast<USSPrimaryDataAsset_Enemy>(UAssetManager::Get().GetPrimaryAssetObject(Loaded.Info.PrimaryAssetId));
            Loaded.Class = Loaded.Definition ? Loaded.Definition->EnemyClass.Get() : nullptr;
            Loaded.MeshData = Loaded.Definition ? Loaded.Definition->MeshData : FSideScrollerMeshData();
            const auto* Manager = IsValidObjectClass(Loaded.Class) ? ISideScrollerObject::Execute_GetSideScrollerMeshControlComponent(Loaded.Class->GetDefaultObject<AActor>()) : nullptr;
            FString Error;
            if (!IsValidObjectClass(Loaded.Class) || !Manager || !Manager->GetRootMeshComponent() ||
                !Loaded.MeshData.Validate(Manager->GetRootMeshComponent()->IsA<USkeletalMeshComponent>(), Error))
            {
                FailBatch(Id, FString::Printf(TEXT("Enemy Id=%d: invalid definition, class, interface or mesh; check Gameplay bundle."), Pair.Key));
                return;
            }
        }
        Batch->EnemyGroup.bReady = true;
    }
    else if (Group == ESideScrollerCategory::GMK)
    {
        for (auto& Pair : Batch->Result.Gimmicks)
        {
            FSideScrollerLoadedGimmick& Loaded = Pair.Value;
            Loaded.Definition = Cast<USSPrimaryDataAsset_Gimmick>(UAssetManager::Get().GetPrimaryAssetObject(Loaded.Info.PrimaryAssetId));
            Loaded.Class = Loaded.Definition ? Loaded.Definition->GimmickClass.Get() : nullptr;
            Loaded.MeshData = Loaded.Definition ? Loaded.Definition->MeshData : FSideScrollerMeshData();
            const auto* Manager = IsValidObjectClass(Loaded.Class) ? ISideScrollerObject::Execute_GetSideScrollerMeshControlComponent(Loaded.Class->GetDefaultObject<AActor>()) : nullptr;
            FString Error;
            if (!IsValidObjectClass(Loaded.Class) || !Manager || !Manager->GetRootMeshComponent() ||
                !Loaded.MeshData.Validate(Manager->GetRootMeshComponent()->IsA<USkeletalMeshComponent>(), Error))
            {
                FailBatch(Id, FString::Printf(TEXT("Gimmick Id=%d: invalid definition, class, interface or mesh; check Gameplay bundle."), Pair.Key));
                return;
            }
        }
        Batch->GimmickGroup.bReady = true;
    }
    else if (Group == ESideScrollerCategory::TGR)
    {
        for (auto& Pair : Batch->Result.Triggers)
        {
            FSideScrollerLoadedTrigger& Loaded = Pair.Value; 
            Loaded.Definition = Cast<USSPrimaryDataAsset_Trigger>(UAssetManager::Get().GetPrimaryAssetObject(Loaded.Info.PrimaryAssetId));
            Loaded.Class = Loaded.Definition ? Loaded.Definition->TriggerClass.Get() : nullptr;
            if (!IsValidObjectClass(Loaded.Class))
            {
                FailBatch(Id, FString::Printf(TEXT("Trigger Id=%d: invalid definition, class or missing SideScrollerObject interface; check Gameplay bundle."), Pair.Key));
                return;
            }
        }
        Batch->TriggerGroup.bReady = true;
    }
    TryCompletePrimaryGroups(Id);
}

void USideScrollerAssetLoadSubsystem::TryCompletePrimaryGroups(int32 Id)
{
    const FSideScrollerAssetLoadBatch* Batch = Batches.Find(Id);
    if (!bShuttingDown && Batch && Batch->State == ESideScrollerAssetLoadState::LoadingDefinitions &&
         Batch->PlayerGroup.bReady && Batch->EnemyGroup.bReady && Batch->TriggerGroup.bReady && Batch->GimmickGroup.bReady)
    {
        CompleteBatch(Id);
    }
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

void USideScrollerAssetLoadSubsystem::ClearBatchResources(FSideScrollerAssetLoadBatch& Batch)
{
    for (TSharedPtr<FStreamableHandle>* Handle : { &Batch.ConfigHandle, &Batch.CatalogsHandle })
    {
        if (Handle->IsValid())
        {
            if (!(*Handle)->HasLoadCompleted())
            {
                (*Handle)->CancelHandle();
            }
            else
            {
                (*Handle)->ReleaseHandle();
            }
            Handle->Reset();
        }
    }
    // AssetManager owns primary handles; another batch may share the same request.
    Batch.PlayerGroup = {};
    Batch.EnemyGroup = {};
    Batch.TriggerGroup = {};
    Batch.GimmickGroup = {};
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
    Batch.Result = FSideScrollerStageLoadResult();
    Batch.PendingConfig = FSideScrollerStageConfig();
    Batch.PendingCommonConfig = FSideScrollerCommonConfig();
    Batch.PendingMode = FSideScrollerGameModeEntry();
    Batch.Configs = nullptr;
    Batch.EnemyIds.Reset();
    Batch.GimmickIds.Reset();
    Batch.TriggerIds.Reset();
}


void USideScrollerAssetLoadSubsystem::ShutdownBatches()
{
    bShuttingDown = true;
    for (auto& Pair : Batches)
    {
        ClearBatchResources(Pair.Value);
    }
    Batches.Reset();
}