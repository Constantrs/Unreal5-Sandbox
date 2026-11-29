#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SSDataAsset_TriggerCatalog.generated.h"

USTRUCT(BlueprintType)
struct SIDESCROLLERRUNTIME_API FSideScrollerTriggerAssetInfo
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 Id = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (AllowedTypes = "SSPrimaryDataAsset_Trigger"))
	FPrimaryAssetId PrimaryAssetId;
};


UCLASS()
class SIDESCROLLERRUNTIME_API USSDataAsset_TriggerCatalog : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FSideScrollerTriggerAssetInfo> TriggersInfo;

	bool ValidateCatalog(FString& OutError) const;
	const FSideScrollerTriggerAssetInfo* FindTrigger(int32 Id) const;
};
