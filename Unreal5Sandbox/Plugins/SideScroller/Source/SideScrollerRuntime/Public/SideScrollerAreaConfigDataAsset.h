#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SideScrollerAreaConfigDataAsset.generated.h"

class UWorld;
class UDataTable;
class USSDataAsset_EnemyCatalog;
class USSDataAsset_TriggerCatalog;

USTRUCT(BlueprintType)
struct SIDESCROLLERRUNTIME_API FSideScrollerAreaConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Area", meta = (ClampMin = "0"))
	int32 AreaIndex = 0;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Area")
	TSoftObjectPtr<UWorld> Level;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Area")
	TArray<int32> AdjacentAreas;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Area|Objects")
	TSoftObjectPtr<USSDataAsset_EnemyCatalog> EnemyAssets;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Area|Objects")
	TSoftObjectPtr<USSDataAsset_TriggerCatalog> TriggerAssets;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Area|Objects", meta = (RequiredAssetDataTags = "RowStructure=/Script/SideScrollerRuntime.SideScrollerObjectSpawnRow"))
	TSoftObjectPtr<UDataTable> ObjectSpawnTable;
};

UCLASS(BlueprintType)
class SIDESCROLLERRUNTIME_API USideScrollerAreaConfigDataAsset : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Area")
	int32 InitialAreaIndex = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Area", meta = (ClampMin = "0.0", Units = "s"))
	float UnloadDelay = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Area", meta = (ClampMin = "1.0", Units = "s"))
	float LoadTimeout = 60.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Area", meta = (TitleProperty = "AreaIndex"))
	TArray<FSideScrollerAreaConfig> Areas;

	bool Validate(FString& OutError) const;
	const FSideScrollerAreaConfig* FindArea(int32 AreaIndex) const;
	TArray<int32> GetRequiredAreas(int32 AreaIndex) const;
};