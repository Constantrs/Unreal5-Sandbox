#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SSPrimaryDataAsset_Trigger.generated.h"

UCLASS(BlueprintType, ClassGroup = (SideScroller))
class SIDESCROLLERRUNTIME_API USSPrimaryDataAsset_Trigger : public UPrimaryDataAsset
{
	GENERATED_BODY()
public:
	static const FPrimaryAssetType PrimaryAssetType;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (AssetBundles = "BPClass"))
	TSoftClassPtr<AActor> TriggerClass;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};
