#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SideScrollerMeshDataAsset.h"
#include "SSDataAsset_EnemyCatalog.h"
#include "SSDataAsset_GimmickCatalog.h"
#include "SSDataAsset_TriggerCatalog.h"
#include "SideScrollerObjectSpawnTable.h"
#include "SideScrollerStageConfigAsset.h"
#include "SideScrollerAssetLoadSubsystem.generated.h"

struct FStreamableHandle;
class USSPrimaryDataAsset_Enemy;
class USSPrimaryDataAsset_Gimmick;
class USSPrimaryDataAsset_Trigger;

UENUM(BlueprintType)
enum class ESideScrollerAssetLoadState : uint8
{
	Unknown = 0,
	Queued,
	LoadingStageConfig,
	LoadingDefinitions,
	LoadingMeshes,
	Ready,
	Failed,
	Cancelled
};

USTRUCT(BlueprintType)
struct SIDESCROLLERRUNTIME_API FSideScrollerLoadedEnemy
{
	GENERATED_BODY()
	
	UPROPERTY(Transient, BlueprintReadOnly)
	FSideScrollerEnemyAssetInfo Info;

	UPROPERTY(Transient, BlueprintReadOnly)
	TObjectPtr<UClass> Class;

	UPROPERTY(Transient, BlueprintReadOnly)
	TObjectPtr<USSPrimaryDataAsset_Enemy> Definition;

	UPROPERTY(Transient, BlueprintReadOnly)
	FSideScrollerMeshData MeshData;
};

USTRUCT(BlueprintType)
struct SIDESCROLLERRUNTIME_API FSideScrollerLoadedGimmick
{
	GENERATED_BODY()
	
	UPROPERTY(Transient, BlueprintReadOnly)
	FSideScrollerGimmickAssetInfo Info;

	UPROPERTY(Transient, BlueprintReadOnly)
	TObjectPtr<UClass> Class;

	UPROPERTY(Transient, BlueprintReadOnly)
	TObjectPtr<USSPrimaryDataAsset_Gimmick> Definition;

	UPROPERTY(Transient, BlueprintReadOnly)
	FSideScrollerMeshData MeshData;
};

USTRUCT(BlueprintType)
struct SIDESCROLLERRUNTIME_API FSideScrollerLoadedTrigger
{
	GENERATED_BODY()
	
	UPROPERTY(Transient, BlueprintReadOnly)
	FSideScrollerTriggerAssetInfo Info;

	UPROPERTY(Transient, BlueprintReadOnly)
	TObjectPtr<UClass> Class;

	UPROPERTY(Transient, BlueprintReadOnly)
	TObjectPtr<USSPrimaryDataAsset_Trigger> Definition;
};

USTRUCT(BlueprintType)
struct SIDESCROLLERRUNTIME_API FSideScrollerStageLoadResult
{
	GENERATED_BODY()
	UPROPERTY(Transient, BlueprintReadOnly)
	FName StageId;

	UPROPERTY(Transient, BlueprintReadOnly)
	TObjectPtr<USSDataAsset_EnemyCatalog> EnemyAssets;

	UPROPERTY(Transient, BlueprintReadOnly)
	TObjectPtr<USSDataAsset_GimmickCatalog> GimmickAssets;
	
	UPROPERTY(Transient, BlueprintReadOnly)
	TObjectPtr<USSDataAsset_TriggerCatalog> TriggerAssets;

	UPROPERTY(Transient, BlueprintReadOnly)
	TObjectPtr<UDataTable> ObjectSpawnTable;

	UPROPERTY(Transient, BlueprintReadOnly)
	TArray<FSideScrollerObjectSpawnRow> SpawnRows;

	UPROPERTY(Transient, BlueprintReadOnly)
	TMap<int32, FSideScrollerLoadedEnemy> Enemies;

	UPROPERTY(Transient, BlueprintReadOnly)
	TMap<int32, FSideScrollerLoadedGimmick> Gimmicks;

	UPROPERTY(Transient, BlueprintReadOnly)
	TMap<int32, FSideScrollerLoadedTrigger> Triggers;
};

USTRUCT()
struct FSideScrollerAssetLoadBatch
{
	GENERATED_BODY()
	UPROPERTY(Transient)
	TObjectPtr<USideScrollerStageConfigAsset> Configs;

	UPROPERTY(Transient)
	FSideScrollerStageConfig PendingConfig;

	UPROPERTY(Transient)
	FSideScrollerStageLoadResult Result;

	ESideScrollerAssetLoadState State = ESideScrollerAssetLoadState::Queued;
	FString Error;
	
	TSharedPtr<FStreamableHandle> ConfigHandle;
	TSharedPtr<FStreamableHandle> CatalogsHandle;
	TSharedPtr<FStreamableHandle> EnemyHandle;
	TSharedPtr<FStreamableHandle> GimmickHandle;
	TSharedPtr<FStreamableHandle> TriggerHandle;

	TArray<FPrimaryAssetId> EnemyPrimaryIds;
	TArray<FPrimaryAssetId> GimmickPrimaryIds;
	TArray<FPrimaryAssetId> TriggerPrimaryIds;
	TArray<FPrimaryAssetId> OwnedPrimaryIds;

	bool bEnemiesReady = false;
	bool bTriggersReady = false;
	bool bGimmicksReady = false;
	bool bRowsProvided = false;
	bool bLoadCatalogsFromConfig = false;
	// Undefined means all supported categories (stage/area request).
	ESideScrollerCategory RequestedCategory = ESideScrollerCategory::Undefined;
	TSet<int32> EnemyIds;
	TSet<int32> GimmickIds;
	TSet<int32> TriggerIds;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSideScrollerAssetBatchEvent, int32, RequestId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FSideScrollerAssetBatchFailedEvent, int32, RequestId, const FString&, Reason);

/** Owns world-local load batches. Never spawns Actors or manipulates loading UI. */
UCLASS(ClassGroup = (SideScroller))
class SIDESCROLLERRUNTIME_API USideScrollerAssetLoadSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()
	
public:
    /** Returns an independent batch ID. Work/events start no earlier than the next world tick. */
    UFUNCTION(BlueprintCallable, Category = "SideScroller|Assets")
    int32 LoadStageAssets(USideScrollerStageConfigAsset* Configs, FName StageId);

	/** Loads table/catalog soft references from a configuration; does not load its map or area graph. */
	int32 LoadConfiguredObjectAssets(const FSideScrollerStageConfig& Config);
	
	/** Optional entry point when small catalogs/table resources are already loaded. */
	UFUNCTION(BlueprintCallable, Category = "SideScroller|Assets")
	int32 LoadAreaObjectAssets(const FSideScrollerStageConfig& Config, const TArray<FSideScrollerObjectSpawnRow>& Rows);

	/** Category requests only read matching rows. Each returns an independent batch ID. */
	UFUNCTION(BlueprintCallable, Category = "SideScroller|Assets")
	int32 LoadEnemyObjectAssets(USSDataAsset_EnemyCatalog* EnemyCatalog, UDataTable* SpawnTable);

	UFUNCTION(BlueprintCallable, Category = "SideScroller|Assets")
	int32 LoadGimmickObjectAssets(USSDataAsset_GimmickCatalog* GimmickCatalog, UDataTable* SpawnTable);
	
	UFUNCTION(BlueprintCallable, Category = "SideScroller|Assets")
	int32 LoadTriggerObjectAssets(USSDataAsset_TriggerCatalog* TriggerCatalog, UDataTable* SpawnTable);
	
    UFUNCTION(BlueprintPure, Category = "SideScroller|Assets")
    ESideScrollerAssetLoadState GetLoadState(int32 RequestId) const;

    UFUNCTION(BlueprintPure, Category = "SideScroller|Assets")
    float GetLoadProgress(int32 RequestId) const;

    UFUNCTION(BlueprintPure, Category = "SideScroller|Assets")
    FString GetLoadError(int32 RequestId) const;

    UFUNCTION(BlueprintCallable, Category = "SideScroller|Assets")
    bool CopyLoadedResult(int32 RequestId, FSideScrollerStageLoadResult& OutResult) const;

    /** Cancels queued/in-progress work. Retains a Cancelled status until ReleaseBatch. */
    UFUNCTION(BlueprintCallable, Category = "SideScroller|Assets")
    bool CancelBatch(int32 RequestId);

	/** Releases this batch; the last local user calls UnloadPrimaryAsset. Never destroys Actors. */
    UFUNCTION(BlueprintCallable, Category = "SideScroller|Assets")
    bool ReleaseBatch(int32 RequestId);

    UPROPERTY(BlueprintAssignable, Category = "SideScroller|Assets")
	FSideScrollerAssetBatchEvent OnBatchReady;

	UPROPERTY(BlueprintAssignable, Category = "SideScroller|Assets")
	FSideScrollerAssetBatchFailedEvent OnBatchFailed;

	UPROPERTY(BlueprintAssignable, Category = "SideScroller|Assets")
	FSideScrollerAssetBatchEvent OnBatchCancelled;

    virtual void OnWorldEndPlay(UWorld& InWorld) override;
    virtual void Deinitialize() override;

protected:
    virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;

private:
    int32 CreateBatch();
	void ClearBatchResources(FSideScrollerAssetLoadBatch& Batch);
	void CompleteBatch(int32 Id);
	void FailBatch(int32 Id, const FString& Reason);
	
	void BeginStageLoad(int32 Id);
	void BeginConfiguredLoad(int32 Id);
	void OnConfigLoaded(int32 Id);
	
	void BeginObjectLoad(int32 Id);
	void OnCatalogsLoaded(int32 Id);
	
	void BeginDefinitionsLoad(int32 Id);
	void RequestPrimaryGroup(int32 Id, ESideScrollerCategory Group);
	void OnPrimaryGroupLoaded(int32 Id, ESideScrollerCategory Group);
	void TryCompletePrimaryGroups(int32 Id);
	
    void ShutdownBatches();

    UPROPERTY(Transient)
	TMap<int32, FSideScrollerAssetLoadBatch> Batches;
	
	// Coordinate this subsystem's consumers before clearing AssetManager's global load state.
	TMap<FPrimaryAssetId, int32> PrimaryAssetUsers;
	int32 LastRequestId = 0;
    bool bShuttingDown = false;
};
