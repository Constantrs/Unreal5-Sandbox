#include "SSDataAsset_GimmickCatalog.h"

bool USSDataAsset_GimmickCatalog::ValidateCatalog(FString& OutError) const
{
	OutError.Reset();
	TSet<int32> Ids;
	for (const FSideScrollerGimmickAssetInfo& Entry : GimmicksInfo)
	{
		if (Ids.Contains(Entry.Id) || !Entry.PrimaryAssetId.IsValid())
		{
			OutError = FString::Printf(TEXT("Gimmick Id=%d: duplicate Id or invalid PrimaryAssetId."), Entry.Id);
			return false;
		}
		Ids.Add(Entry.Id);
	}
	return true;
}

const FSideScrollerGimmickAssetInfo* USSDataAsset_GimmickCatalog::FindGimmick(int32 Id) const
{
	return GimmicksInfo.FindByPredicate([Id](const FSideScrollerGimmickAssetInfo& Entry)
	{
		return Entry.Id == Id;
	});
}
