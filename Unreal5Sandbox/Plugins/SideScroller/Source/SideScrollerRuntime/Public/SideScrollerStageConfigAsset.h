#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SideScrollerStageConfigAsset.generated.h"

class UDataTable;
class USSDataAsset_PlayerCatalog;
class USSDataAsset_EnemyCatalog;
class USSDataAsset_GimmickCatalog;
class USSDataAsset_TriggerCatalog;
class USideScrollerAreaConfigDataAsset;

USTRUCT(BlueprintType)
struct SIDESCROLLERRUNTIME_API FSideScrollerStageOptions
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	FName StageId = NAME_None;

	UPROPERTY(BlueprintReadOnly)
	int32 PlayerCharaID = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly)
	int32 GameModeID = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly)
	int32 AreaIndex = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly)
	int32 CheckpointId = INDEX_NONE;
};

USTRUCT(BlueprintType)
struct SIDESCROLLERRUNTIME_API FSideScrollerGameModeEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName GameModeName = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0"))
	int32 GameModeID = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (RequiredAssetDataTags = "RowStructure=/Script/SideScrollerRuntime.SideScrollerObjectSpawnRow"))
	TSoftObjectPtr<UDataTable> ObjectSpawnTable;
};

USTRUCT(BlueprintType)
struct SIDESCROLLERRUNTIME_API FSideScrollerCommonConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stage")
	TSoftObjectPtr<USSDataAsset_PlayerCatalog> PlayerCatalog;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stage")
	TSoftObjectPtr<USSDataAsset_EnemyCatalog> EnemyCatalog;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stage")
	TSoftObjectPtr<USSDataAsset_GimmickCatalog> GimmickCatalog;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stage")
	TSoftObjectPtr<USSDataAsset_TriggerCatalog> TriggerCatalog;
};

USTRUCT(BlueprintType)
struct SIDESCROLLERRUNTIME_API FSideScrollerStageConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName StageId = NAME_None;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stage", meta = (ClampMin = "0"))
	int32 DefaultPlayerCharaID = 0;

	/** Area graph; object rows and catalogs are shared by the entire stage. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSoftObjectPtr<USideScrollerAreaConfigDataAsset> AreaConfig;
	
	/** First entry is the default. IDs remain stable across reordering. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (TitleProperty = "GameModeName"))
	TArray<FSideScrollerGameModeEntry> GameModes;
	
	/** Menu destination and direct PIE lookup. Reading this reference does not load the map. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSoftObjectPtr<UWorld> Level;

	bool ResolveGameMode(int32 RequestedId, FSideScrollerGameModeEntry& OutMode, FString& OutError) const;
};

/** Shared menu/Gameplay configuration. Array order is the menu order. */
UCLASS(BlueprintType, ClassGroup = (SideScroller))
class SIDESCROLLERRUNTIME_API USideScrollerStageConfigAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stage")
	FSideScrollerCommonConfig CommonConfig;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stage", meta = (TitleProperty = "StageId"))
	TArray<FSideScrollerStageConfig> Stages;

	static FString BuildStageOptions(const FSideScrollerStageOptions& Options);
	static bool ParseStageOptions(const FString& Options, FSideScrollerStageOptions& OutOptions, FString& OutError);
	
	static FString BuildStageOptions(FName Id);
	static bool ParseStageOptions(const FString& Options, FName& OutId, FString& OutError);
	
	bool ValidateStageIds(FString& OutError) const;
	bool ResolveStage(FName RequestedId, const FString& MapPackageName, FName& OutId,
		FSideScrollerStageConfig& OutConfig, FString& OutError) const;
};
