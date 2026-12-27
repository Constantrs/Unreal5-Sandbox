// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "SSDataAsset_PlayerCatalog.generated.h"

USTRUCT(BlueprintType)
struct SIDESCROLLERRUNTIME_API FSideScrollerPlayerAssetInfo
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	int32 Id = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player")
	FName PlayerName = NAME_None;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (AllowedTypes = "SSPrimaryDataAsset_Player"))
	FPrimaryAssetId PrimaryAssetId;
};

UCLASS()
class SIDESCROLLERRUNTIME_API USSDataAsset_PlayerCatalog : public UDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FSideScrollerPlayerAssetInfo> PlayersInfo;

	bool ValidateCatalog(FString& OutError) const;
	const FSideScrollerPlayerAssetInfo* FindPlayer(int32 Id) const;
};
