#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TimerManager.h"
#include "SideScrollerAreaConfigDataAsset.h"
#include "SideScrollerAreaLoadSubsystem.generated.h"

struct FStreamableHandle;
class ULevelStreaming;

UENUM(BlueprintType)
enum class ESideScrollerAreaState : uint8
{
	Unloaded = 0,
	Loading,
	Loaded,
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
	TArray<TObjectPtr<ULevelStreaming>> Levels;

	ESideScrollerAreaState State = ESideScrollerAreaState::Unloaded;
	double StartedAt = 0;
	double UnwantedSince = -1;
	FString Error;
};

DECLARE_DELEGATE_RetVal_TwoParams(bool, FSideScrollerActivateArea, int32, FString&);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FSideScrollerAreaEvent, int32, AreaIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FSideScrollerAreaFailedEvent, int32, AreaIndex, const FString&, Reason);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FSideScrollerAreaStoppedEvent);

/** Streams the current area and its explicitly configured resident levels. */
UCLASS()
class SIDESCROLLERRUNTIME_API USideScrollerAreaLoadSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()
public:
    /** All maps must already be configured as initially unloaded Blueprint sublevels. */
    UFUNCTION(BlueprintCallable, Category = "SideScroller|Areas")
    bool StartStreaming(TSoftObjectPtr<USideScrollerAreaConfigDataAsset> Config, int32 StartAreaIndex, FString& OutError);

    /** Request before crossing the boundary; current area changes only after activation succeeds. */
    UFUNCTION(BlueprintCallable, Category = "SideScroller|Areas")
    bool RequestEnterArea(int32 AreaIndex);

	/** Request unload of all managed maps and notify the stage owner. */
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
    bool IsAreaActive(int32 AreaIndex) const { return GetAreaState(AreaIndex) == ESideScrollerAreaState::Active; }

    UFUNCTION(BlueprintPure, Category = "SideScroller|Areas")
    float GetInitialLoadProgress() const;

    UPROPERTY(BlueprintAssignable, Category = "SideScroller|Areas")
	FSideScrollerAreaEvent OnCurrentAreaChanged;

	UPROPERTY(BlueprintAssignable, Category = "SideScroller|Areas")
	FSideScrollerAreaFailedEvent OnAreaFailed;

	UPROPERTY(BlueprintAssignable, Category = "SideScroller|Areas")
	FSideScrollerAreaStoppedEvent OnStreamingStopped;

	// GameMode holds the initial activation until the stage resources are ready.
	FSimpleDelegate OnConfigurationReady;
	FSideScrollerActivateArea ActivateObjects;
	void SetActivationEnabled(bool bEnabled) { bActivationEnabled = bEnabled; }
	const USideScrollerAreaConfigDataAsset* GetConfiguration() const { return Configuration; }
	
    virtual void OnWorldEndPlay(UWorld& InWorld) override;
    virtual void Deinitialize() override;
protected:
    virtual bool DoesSupportWorldType(EWorldType::Type Type) const override;
private:
	void OnConfigurationLoaded(uint64 Session, TSoftObjectPtr<USideScrollerAreaConfigDataAsset> Config);
	bool StartConfiguredLevels(USideScrollerAreaConfigDataAsset* Config, FString& OutError);
    void UpdateStreaming();
    void BeginAreaLoad(FSideScrollerAreaRuntime& Area);
    void BeginAreaUnload(FSideScrollerAreaRuntime& Area);
    void FailArea(FSideScrollerAreaRuntime& Area, const FString& Reason);

	TSharedPtr<FStreamableHandle> AreaConfigHandle;
	uint64 SessionId = 0;
	
    UPROPERTY(Transient)
	TObjectPtr<USideScrollerAreaConfigDataAsset> Configuration;

	UPROPERTY(Transient)
	TMap<int32, FSideScrollerAreaRuntime> Areas;
	
	bool bActivationEnabled = true;
    FTimerHandle UpdateTimer;
	int32 InitialAreaOverride = INDEX_NONE;
    int32 CurrentAreaIndex = INDEX_NONE;
    int32 PendingAreaIndex = INDEX_NONE;
    bool bRunning = false;
    bool bUpdating = false;
    bool bStopRequested = false;
    bool bEndingPlay = false;
};
