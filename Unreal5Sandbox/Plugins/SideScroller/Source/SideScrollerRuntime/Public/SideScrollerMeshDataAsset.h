#pragma once

#include "CoreMinimal.h"
#include "SideScrollerMeshDataAsset.generated.h"

class USkeletalMesh;
class UStaticMesh;

USTRUCT(BlueprintType)
struct SIDESCROLLERRUNTIME_API FSkeletalMeshEntry
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName AssetName = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(AssetBundles="MeshAsset"))
	TSoftObjectPtr<USkeletalMesh> MeshAsset;
};

USTRUCT(BlueprintType)
struct SIDESCROLLERRUNTIME_API FStaticMeshEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName AssetName = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(AssetBundles="MeshAsset"))
	TSoftObjectPtr<UStaticMesh> MeshAsset;
};

USTRUCT(BlueprintType)
struct SIDESCROLLERRUNTIME_API FSideScrollerMeshData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mesh")
	TArray<FSkeletalMeshEntry> SkeletalMeshes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mesh")
	TArray<FStaticMeshEntry> StaticMeshes;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mesh")
	FVector RelativeLocation = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Mesh")
	FRotator RelativeRotation = FRotator::ZeroRotator;
	
	bool Validate(bool bSkeletal, FString& OutError) const;
};