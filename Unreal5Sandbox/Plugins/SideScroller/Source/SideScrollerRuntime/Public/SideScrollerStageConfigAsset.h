#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SideScrollerStageConfigAsset.generated.h"

class UDataTable;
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
	int32 AreaIndex = INDEX_NONE;
};

USTRUCT(BlueprintType)
struct SIDESCROLLERRUNTIME_API FSideScrollerStageConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName StageId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName StageName = NAME_None;

	/** Area graph; object rows and catalogs are shared by the entire stage. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSoftObjectPtr<USideScrollerAreaConfigDataAsset> AreaConfig;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSoftObjectPtr<USSDataAsset_EnemyCatalog> EnemyAssets;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSoftObjectPtr<USSDataAsset_GimmickCatalog> GimmickAssets;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSoftObjectPtr<USSDataAsset_TriggerCatalog> TriggerAssets;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSoftObjectPtr<UDataTable> ObjectSpawnTable;
	
	/** Menu destination and direct PIE lookup. Reading this reference does not load the map. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSoftObjectPtr<UWorld> Level;
};

/** Shared menu/Gameplay configuration. Array order is the menu order. */
UCLASS(BlueprintType, ClassGroup = (SideScroller))
class SIDESCROLLERRUNTIME_API USideScrollerStageConfigAsset : public UDataAsset
{
	GENERATED_BODY()

public:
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
