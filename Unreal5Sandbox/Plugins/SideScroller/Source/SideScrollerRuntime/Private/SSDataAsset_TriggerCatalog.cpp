#include "SSDataAsset_TriggerCatalog.h"

bool USSDataAsset_TriggerCatalog::ValidateCatalog(FString& OutError) const
{
	OutError.Reset();
	TSet<int32> Ids;
	for (const FSideScrollerTriggerAssetInfo& AssetInfo : TriggersInfo)
	{
		if (Ids.Contains(AssetInfo.Id) || !AssetInfo.PrimaryAssetId.IsValid())
		{
			OutError = FString::Printf(TEXT("Trigger Id=%d: duplicate Id or invalid PrimaryAssetId."), AssetInfo.Id);
			return false;
		}
		Ids.Add(AssetInfo.Id);
	}
	return true;
}

const FSideScrollerTriggerAssetInfo* USSDataAsset_TriggerCatalog::FindTrigger(int32 Id) const
{
	return TriggersInfo.FindByPredicate([Id](const FSideScrollerTriggerAssetInfo& AssetInfo) { return AssetInfo.Id == Id; });
}
