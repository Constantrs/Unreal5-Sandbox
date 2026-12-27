#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameState.h"
#include "SideScrollerObjectTypes.h"
#include "SideScrollerAssetLoadSubsystem.h"
#include "SideScrollerGameState.generated.h"

class ASideScrollerCheckpoint;

USTRUCT()
struct FSideScrollerObjectList
{
    GENERATED_BODY()

    UPROPERTY(Transient)
    TArray<TWeakObjectPtr<AActor>> Objects;
};

USTRUCT()
struct FSideScrollerAreaSpawnList
{
    GENERATED_BODY()
    
    UPROPERTY(Transient)
    TArray<FSideScrollerObjectSpawnRow> Rows;
};

/** Local world registry. This map is not replicated. */
UCLASS(Blueprintable, ClassGroup = (SideScroller), meta = (PrioritizeCategories = "SideScroller"))
class SIDESCROLLERRUNTIME_API ASideScrollerGameState : public AGameState
{
    GENERATED_BODY()

public:
    bool RegisterCheckpoint(ASideScrollerCheckpoint* Point);
    void UnregisterCheckpoint(ASideScrollerCheckpoint* Point);

    UFUNCTION(BlueprintPure, Category = "SideScroller|Checkpoint")
    ASideScrollerCheckpoint* FindCheckpoint(int32 AreaIndex, int32 CheckpointId) const;

    UFUNCTION(BlueprintPure, Category = "SideScroller|Checkpoint")
    bool GetCheckpointTransform(int32 AreaIndex, int32 CheckpointId, FTransform& OutTransform) const;

    UFUNCTION(BlueprintCallable, Category = "SideScroller|Checkpoint")
    bool SetCurrentCheckpoint(int32 AreaIndex, int32 CheckpointId);

    /** X = area, Y = checkpoint. Remains valid when the sublevel unloads. */
    UFUNCTION(BlueprintPure, Category = "SideScroller|Checkpoint")
    FIntPoint GetCurrentCheckpoint() const { return CurrentCheckpoint; }
    
    bool InitializeStageObjects(FSideScrollerStageLoadResult&& Assets, const class USideScrollerAreaConfigDataAsset& Config, FString& OutError);
    bool ActivateArea(int32 AreaIndex, FString& OutError);
    void DeactivateArea();
    void ClearStageObjects();
    
    /** Loaded resources only. On failure the partial Actor is destroyed and OutError explains why. */
    UFUNCTION(BlueprintCallable, Category = "SideScroller|Objects")
    AActor* SpawnObject(const FSideScrollerObjectSpawnRow& Row, const FSideScrollerStageLoadResult& Assets, FString& OutError);

    UFUNCTION(BlueprintCallable, Category = "SideScroller|Areas")
    void DestroyAreaObjects(int32 AreaIndex);

    UFUNCTION(BlueprintCallable, Category = "SideScroller|Areas")
    TArray<AActor*> GetObjectsInArea(int32 AreaIndex);

    UFUNCTION(BlueprintPure, Category = "SideScroller|Areas")
    int32 GetCurrentAreaIndex() const { return CurrentAreaIndex; }

    UFUNCTION(BlueprintCallable, Category = "SideScroller|Objects")
    bool RegisterObject(AActor* Object);

    UFUNCTION(BlueprintCallable, Category = "SideScroller|Objects")
    void UnregisterObject(AActor* Object);

    /** Returns a snapshot; does not expose the registry's mutable storage. */
    UFUNCTION(BlueprintCallable, Category = "SideScroller|Objects")
    TArray<AActor*> GetObjectsByCategory(ESideScrollerCategory Category);

    UFUNCTION(BlueprintCallable, Category = "SideScroller|Objects")
    void PruneInvalidObjects();

private:
    UPROPERTY(Transient)
    TMap<int32, FSideScrollerAreaSpawnList> SpawnIndex;

    UPROPERTY(Transient)
    FSideScrollerStageLoadResult StageAssets;

    TMap<FIntPoint, TWeakObjectPtr<ASideScrollerCheckpoint>> Checkpoints;
    FIntPoint CurrentCheckpoint{INDEX_NONE, INDEX_NONE};
    
    bool bSwitchingAreas = false;
    bool bClearRequested = false;

    UPROPERTY(Transient, VisibleInstanceOnly, BlueprintReadOnly, Category = "SideScroller|Areas", meta = (AllowPrivateAccess = "true"))
    int32 CurrentAreaIndex = INDEX_NONE;

    // Only objects created through SpawnObject, separate from the general scene registry.
    UPROPERTY(Transient)
    TMap<int32, FSideScrollerObjectList> SpawnedObjectsByArea;
    
    UPROPERTY(Transient)
    TMap<ESideScrollerCategory, FSideScrollerObjectList> ObjectsByCategory;
};
