#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "SideScrollerSpawnable.generated.h"

UINTERFACE(BlueprintType, Blueprintable)
class USideScrollerSpawnable : public UInterface
{
	GENERATED_BODY()
};

/**
 * 
 */
class SIDESCROLLERRUNTIME_API ISideScrollerSpawnable
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "SideScroller|Spawn")
	ESideScrollerCategory GetCategory() const;

	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "SideScroller|Spawn")
	int32 GetID() const;

	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "SideScroller|Spawn")
	int32 GetType() const;

	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "SideScroller|Spawn")
	FTransform GetDefaultTransform() const;

	/** Called before FinishSpawning. Overrides must initialize the object component. */
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "SideScroller|Spawn")
	void SetSerializeInfo(const FSideScrollerObjectSpawnRow& SpawnRow);
};
