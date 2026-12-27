#include "SSDataAsset_PlayerCatalog.h"

bool USSDataAsset_PlayerCatalog::ValidateCatalog(FString& OutError) const
{
	OutError.Reset();
	TSet<int32> Ids;
	for (const FSideScrollerPlayerAssetInfo& AssetInfo : PlayersInfo)
	{
		if (Ids.Contains(AssetInfo.Id) || !AssetInfo.PrimaryAssetId.IsValid())
		{
			OutError = FString::Printf(TEXT("Player Id=%d: duplicate Id or invalid PrimaryAssetId."), AssetInfo.Id);
			return false;
		}
		Ids.Add(AssetInfo.Id);
	}
	return true;
}

const FSideScrollerPlayerAssetInfo* USSDataAsset_PlayerCatalog::FindPlayer(int32 Id) const
{
	return PlayersInfo.FindByPredicate([Id](const FSideScrollerPlayerAssetInfo& AssetInfo) { return AssetInfo.Id == Id; });
}