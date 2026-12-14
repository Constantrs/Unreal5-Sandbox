#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TimerManager.h"
#include "SideScrollerAreaConfigDataAsset.h"
#include "SideScrollerAssetLoadSubsystem.h"
#include "SideScrollerAreaLoadSubsystem.generated.h"

class ULevelStreaming;

UENUM(BlueprintType)
enum class ESideScrollerAreaState : uint8
{
	Unloaded,
	Loading,
	Preloaded,
	Activating,
	Active,
	Unloading,
	Failed
};

USTRUCT()
struct FSideScrollerAreaRuntime
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	FSideScrollerAreaConfig Config;

	UPROPERTY(Transient)
	TObjectPtr<ULevelStreaming> Streaming;

	ESideScrollerAreaState State = ESideScrollerAreaState::Unloaded;
	int32 AssetRequestId = 0;
	double StartedAt = 0;
	double UnwantedSince = -1;
	FString Error;
};

USTRUCT()
struct FSideScrollerAreaSpawnList
{
	GENERATED_BODY()
	UPROPERTY(Transient) TArray<FSideScrollerObjectSpawnRow> Rows;
};


DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSideScrollerAreaEvent, int32, AreaIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FSideScrollerAreaFailedEvent, int32, AreaIndex, const FString&, Reason);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FSideScrollerAreaStoppedEvent);

/**
 * 
 */
UCLASS()
class SIDESCROLLERRUNTIME_API USideScrollerAreaLoadSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()
public:
    /** All maps must already be configured as initially unloaded Blueprint sublevels. */
    UFUNCTION(BlueprintCallable, Category = "SideScroller|Areas")
    bool StartStreaming(USideScrollerAreaConfigDataAsset* Config, const FSideScrollerStageConfig& Stage, FString& OutError);

    /** Request before crossing the boundary; current area changes only after activation succeeds. */
    UFUNCTION(BlueprintCallable, Category = "SideScroller|Areas")
    bool RequestEnterArea(int32 AreaIndex);

    /** Destroys area-owned dynamic objects, requests sublevel unload and releases asset batches. */
    UFUNCTION(BlueprintCallable, Category = "SideScroller|Areas")
    void StopStreaming();

    UFUNCTION(BlueprintPure, Category = "SideScroller|Areas")
    bool IsRunning() const { return bRunning; }

    UFUNCTION(BlueprintPure, Category = "SideScroller|Areas")
    int32 GetCurrentAreaIndex() const { return CurrentAreaIndex; }

    UFUNCTION(BlueprintPure, Category = "SideScroller|Areas")
    ESideScrollerAreaState GetAreaState(int32 AreaIndex) const;

    UFUNCTION(BlueprintPure, Category = "SideScroller|Areas")
    FString GetAreaError(int32 AreaIndex) const;

    UFUNCTION(BlueprintPure, Category = "SideScroller|Areas")
    int32 GetAreaAssetRequestId(int32 AreaIndex) const;

    UFUNCTION(BlueprintPure, Category = "SideScroller|Areas")
    bool IsAreaActive(int32 AreaIndex) const { return GetAreaState(AreaIndex) == ESideScrollerAreaState::Active; }

    UFUNCTION(BlueprintPure, Category = "SideScroller|Areas")
    float GetInitialLoadProgress() const;

    UPROPERTY(BlueprintAssignable, Category = "SideScroller|Areas")
	FSideScrollerAreaEvent OnCurrentAreaChanged;

	UPROPERTY(BlueprintAssignable, Category = "SideScroller|Areas")
	FSideScrollerAreaFailedEvent OnAreaFailed;

	UPROPERTY(BlueprintAssignable, Category = "SideScroller|Areas")
	FSideScrollerAreaStoppedEvent OnStreamingStopped;

    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void OnWorldEndPlay(UWorld& InWorld) override;
    virtual void Deinitialize() override;
protected:
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
private:
    void UpdateStreaming();
	void BuildSpawnIndex(int32 Version);
    void BeginAreaLoad(FSideScrollerAreaRuntime& Area);
    void BeginAreaUnload(FSideScrollerAreaRuntime& Area);
    void FinishAreaUnload(FSideScrollerAreaRuntime& Area);
    bool SpawnAreaObjects(FSideScrollerAreaRuntime& Area, FString& OutError);
    void FailArea(FSideScrollerAreaRuntime& Area, const FString& Reason);
    void SetCurrentArea(int32 AreaIndex);

    UPROPERTY(Transient)
	TObjectPtr<USideScrollerAreaConfigDataAsset> Configuration;

	UPROPERTY(Transient)
	TMap<int32, FSideScrollerAreaRuntime> Areas;

	// Temporary GC-visible result while Blueprint construction / BeginPlay executes.
    UPROPERTY(Transient)
	FSideScrollerStageLoadResult SpawningAssets;

	UPROPERTY(Transient)
	FSideScrollerStageConfig SharedStageConfig;

	UPROPERTY(Transient)
	TObjectPtr<UDataTable> StageSpawnTable;

	UPROPERTY(Transient)
	TMap<int32, FSideScrollerAreaSpawnList> SpawnIndex;

	TSharedPtr<FStreamableHandle> StageTableHandle;
	bool bSpawnIndexReady = false;
	int32 SessionVersion = 0;
	
    FTimerHandle UpdateTimer;
    int32 CurrentAreaIndex = INDEX_NONE;
    int32 PendingAreaIndex = INDEX_NONE;
    bool bRunning = false;
    bool bUpdating = false;
    bool bStopRequested = false;
    bool bEndingPlay = false;
};
