#include "SSPrimaryDataAsset_Enemy.h"

const FPrimaryAssetType USSPrimaryDataAsset_Enemy::PrimaryAssetType = FPrimaryAssetType(TEXT("SSPrimaryDataAsset_Enemy"));

FPrimaryAssetId USSPrimaryDataAsset_Enemy::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(PrimaryAssetType, GetFName());
}