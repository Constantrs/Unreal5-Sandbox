#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SideScrollerCharaDataAsset.h"
#include "SSPrimaryDataAsset_Enemy.generated.h"

class USSDataAsset_CharaAsset;

UCLASS(BlueprintType, ClassGroup = (SideScroller))
class SIDESCROLLERRUNTIME_API USSPrimaryDataAsset_Enemy : public UPrimaryDataAsset
{
	GENERATED_BODY()
public:
	static const FPrimaryAssetType PrimaryAssetType;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (AssetBundles = "BPClass"))
	TSoftClassPtr<AActor> EnemyClass;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FSideScrollerMeshData MeshData;
	
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};