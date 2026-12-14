#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SideScrollerMeshDataAsset.h"
#include "SSPrimaryDataAsset_Gimmick.generated.h"

/**
 * 
 */
UCLASS(BlueprintType, ClassGroup = (SideScroller))
class SIDESCROLLERRUNTIME_API USSPrimaryDataAsset_Gimmick : public UPrimaryDataAsset
{
	GENERATED_BODY()
public:
	static const FPrimaryAssetType PrimaryAssetType;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (AssetBundles = "BPClass"))
	TSoftClassPtr<AActor> GimmickClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FSideScrollerMeshData MeshData;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};