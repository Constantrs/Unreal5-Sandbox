#include "SSPrimaryDataAsset_Player.h"

const FPrimaryAssetType USSPrimaryDataAsset_Player::PrimaryAssetType = FPrimaryAssetType(TEXT("SSPrimaryDataAsset_Player"));

FPrimaryAssetId USSPrimaryDataAsset_Player::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(PrimaryAssetType, GetFName());
}
