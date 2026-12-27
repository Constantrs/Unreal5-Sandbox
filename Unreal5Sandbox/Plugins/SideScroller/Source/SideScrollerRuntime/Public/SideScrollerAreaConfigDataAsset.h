#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SideScrollerAreaConfigDataAsset.generated.h"

class UWorld;

USTRUCT(BlueprintType)
struct SIDESCROLLERRUNTIME_API FSideScrollerCheckpointInfo
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Checkpoint", meta = (ClampMin = "0"))
	int32 CheckpointId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Checkpoint")
	FName CheckpointName = NAME_None;
};

USTRUCT(BlueprintType)
struct SIDESCROLLERRUNTIME_API FSideScrollerAreaConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Area", meta = (ClampMin = "0"))
	int32 AreaIndex = 0;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Area")
	TSoftObjectPtr<UWorld> PrimaryLevel;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Area")
	TArray<TSoftObjectPtr<UWorld>> GroupSubLevels;

	/** Additional visible areas. Direct entries only, no symmetry or recursion. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Area")
	TArray<int32> ResidentAreas;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Area", meta = (ClampMin = "0"))
	int32 InitialCheckpointId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Area", meta = (TitleProperty = "CheckpointName"))
	TArray<FSideScrollerCheckpointInfo> Checkpoints;

	int32 FindCheckpointIndex(int32 Id) const
	{
		return Checkpoints.IndexOfByPredicate([Id](const auto& Point) { return Point.CheckpointId == Id; });
	}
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