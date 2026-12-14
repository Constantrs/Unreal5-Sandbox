#include "SSPrimaryDataAsset_Gimmick.h"

const FPrimaryAssetType USSPrimaryDataAsset_Gimmick::PrimaryAssetType = FPrimaryAssetType(TEXT("SSPrimaryDataAsset_Gimmick"));

FPrimaryAssetId USSPrimaryDataAsset_Gimmick::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(PrimaryAssetType, GetFName());
}