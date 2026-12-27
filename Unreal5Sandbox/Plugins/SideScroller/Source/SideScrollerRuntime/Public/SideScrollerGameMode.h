#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameMode.h"
#include "TimerManager.h"
#include "SideScrollerAssetLoadSubsystem.h"
#include "SideScrollerGameMode.generated.h"


UENUM(BlueprintType)
enum class ESideScrollerLoadState : uint8
{
    Uninitialized,
    LoadingStageConfig,
    LoadingDefinitions,
    Spawning,
    Ready,
    Failed,
    Cancelled
};

/** Orchestrates UI and object spawning; resource ownership belongs to AssetLoadSubsystem. */
UCLASS(Blueprintable, ClassGroup = (SideScroller), meta = (PrioritizeCategories = "SideScroller"))
class SIDESCROLLERRUNTIME_API ASideScrollerGameMode : public AGameMode
{
    GENERATED_BODY()

public:
    ASideScrollerGameMode();
    virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;

    virtual bool UpdatePlayerStartSpot(AController* Player, const FString& Portal, FString& OutErrorMessage) override;
    virtual void RestartPlayer(AController* NewPlayer) override;
    virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;
    virtual APawn* SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& SpawnTransform) override;
    
    UFUNCTION(BlueprintPure, Category = "SideScroller")
    ESideScrollerLoadState GetLoadState() const;

    UFUNCTION(BlueprintPure, Category = "SideScroller|Stage")
    bool IsStageReady() const { return !bEndingPlay && LoadState == ESideScrollerLoadState::Ready; }
    
    UFUNCTION(BlueprintPure, Category = "SideScroller|Objects")
    FString GetObjectLoadError() const { return ObjectLoadError; }
    
    UFUNCTION(BlueprintPure, Category = "SideScroller|Assets")
    int32 GetAssetLoadRequestId() const { return AssetLoadRequestId; }

    /** Legacy mode: release resources only. Area mode: stop streaming and destroy all area-owned objects. */
    UFUNCTION(BlueprintCallable, Category = "Stage|Assets")
    bool ReleaseStageAssets();

protected:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "SideScroller|Stage")
    TObjectPtr<USideScrollerStageConfigAsset> StageConfigs;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "SideScroller|Stage")
    FName StageId;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "SideScroller|Stage")
    FSideScrollerStageOptions StageOptions;

    /** All supported scene objects are initialized. */
    UFUNCTION(BlueprintImplementableEvent, Category = "Stage|Objects")
    void OnStageObjectsReady();

    UFUNCTION(BlueprintImplementableEvent, Category = "Stage|Objects")
    void OnStageObjectsLoadFailed(const FString& Reason);
    
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    void StartStageConfigLoading();
private:
    USideScrollerAssetLoadSubsystem* BindAssetLoader();
    
    void TryStartLoading();
    void TryInitializeAreaObjects();
    bool PlacePlayer(AController* Player, FIntPoint Key);
    void SpawnStageObjects();
    void UpdateLoadingProgress();
    void FailObjectLoading(const FString& Reason);
    void ClearAssetRequest();
    
    UFUNCTION()
    void HandleAssetsReady(int32 RequestId);

    UFUNCTION()
    void HandleAssetsFailed(int32 RequestId, const FString& Reason);

    UFUNCTION()
    void HandleAssetsCancelled(int32 RequestId);
    
    UFUNCTION()
    void HandleAreaActivated(int32 AreaIndex);

    UFUNCTION()
    void HandleAreaFailed(int32 AreaIndex, const FString& Reason);

    UFUNCTION()
    void HandleAreaStreamingStopped();

    UPROPERTY(Transient)
    FSideScrollerStageLoadResult SpawnData;
    
    UPROPERTY(Transient)
    TArray<TWeakObjectPtr<AActor>> SpawnedObjects;
    
    UPROPERTY(Transient)
    FSideScrollerLoadedPlayer LoadedPlayer;

    TWeakObjectPtr<AController> PendingRestart;
    FIntPoint RestartKey{INDEX_NONE, INDEX_NONE};

    ESideScrollerLoadState LoadState = ESideScrollerLoadState::Uninitialized;

    FString ObjectLoadError;
    FString StageOptionError;
    
    FTimerHandle LoadProgressTimer;
    int32 AssetLoadRequestId = 0;
    bool bEndingPlay = false;
    bool bUsingAreaStreaming = false;
};

