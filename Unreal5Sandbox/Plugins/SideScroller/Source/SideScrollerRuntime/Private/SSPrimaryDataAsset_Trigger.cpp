#include "SSPrimaryDataAsset_Trigger.h"

const FPrimaryAssetType USSPrimaryDataAsset_Trigger::PrimaryAssetType = FPrimaryAssetType(TEXT("SSPrimaryDataAsset_Trigger"));

FPrimaryAssetId USSPrimaryDataAsset_Trigger::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(PrimaryAssetType, GetFName());
}
