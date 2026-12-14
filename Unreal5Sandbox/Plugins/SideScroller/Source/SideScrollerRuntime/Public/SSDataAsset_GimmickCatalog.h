#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SSDataAsset_GimmickCatalog.generated.h"

USTRUCT(BlueprintType)
struct SIDESCROLLERRUNTIME_API FSideScrollerGimmickAssetInfo
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 Id = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (AllowedTypes = "SSPrimaryDataAsset_Gimmick"))
	FPrimaryAssetId PrimaryAssetId;
};

/**
 * 
 */
UCLASS()
class SIDESCROLLERRUNTIME_API USSDataAsset_GimmickCatalog : public UDataAsset
{
	GENERATED_BODY()
	
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gimmick")
	TArray<FSideScrollerGimmickAssetInfo> GimmicksInfo;

	bool ValidateCatalog(FString& OutError) const;
	const FSideScrollerGimmickAssetInfo* FindGimmick(int32 Id) const;
};
