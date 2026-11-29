#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SSDataAsset_EnemyCatalog.generated.h"

USTRUCT(BlueprintType)
struct SIDESCROLLERRUNTIME_API FSideScrollerEnemyAssetInfo
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 Id = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (AllowedTypes = "SSPrimaryDataAsset_Enemy"))
	FPrimaryAssetId PrimaryAssetId;
};


UCLASS(BlueprintType, ClassGroup = (SideScroller))
class SIDESCROLLERRUNTIME_API USSDataAsset_EnemyCatalog : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FSideScrollerEnemyAssetInfo> EnemiesInfo;

	bool ValidateCatalog(FString& OutError) const;
	const FSideScrollerEnemyAssetInfo* FindEnemy(int32 Id) const;
};