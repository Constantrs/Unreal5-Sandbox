// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SideScrollerCharaDataAsset.generated.h"

class USkeletalMesh;

USTRUCT(BlueprintType)
struct SIDESCROLLERRUNTIME_API FSideScrollerMeshData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mesh", meta = (AssetBundles = "Mesh"))
	TSoftObjectPtr<USkeletalMesh> SkeletalMesh;

	/** Applied to the main mesh relative to its attachment parent, in centimeters. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mesh")
	FVector RelativeLocation = FVector::ZeroVector;

	/** Applied to the main mesh relative to its attachment parent, in degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mesh")
	FRotator RelativeRotation = FRotator::ZeroRotator;
};