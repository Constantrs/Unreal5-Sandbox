#include "SSDataAsset_EnemyCatalog.h"

bool USSDataAsset_EnemyCatalog::ValidateCatalog(FString& OutError) const
{
	OutError.Reset();
	TSet<int32> Ids;
	for (const FSideScrollerEnemyAssetInfo& AssetInfo : EnemiesInfo)
	{
		if (Ids.Contains(AssetInfo.Id) || !AssetInfo.PrimaryAssetId.IsValid())
		{
			OutError = FString::Printf(TEXT("Enemy Id=%d: duplicate Id or invalid PrimaryAssetId."), AssetInfo.Id);
			return false;
		}
		Ids.Add(AssetInfo.Id);
	}
	return true;
}

const FSideScrollerEnemyAssetInfo* USSDataAsset_EnemyCatalog::FindEnemy(int32 Id) const
{
	return EnemiesInfo.FindByPredicate([Id](const FSideScrollerEnemyAssetInfo& AssetInfo) { return AssetInfo.Id == Id; });
}