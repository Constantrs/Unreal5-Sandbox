// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/TriggerBox.h"
#include "SideScrollerAreaTransTrigger.generated.h"

/**
 * 
 */
UCLASS(Blueprintable, ClassGroup = (SideScroller))
class SIDESCROLLERRUNTIME_API ASideScrollerAreaTransTrigger : public ATriggerBox
{
	GENERATED_BODY()
public:
	ASideScrollerAreaTransTrigger();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SideScroller|Areas", meta = (ClampMin = "0"))
	int32 TargetAreaIndex = 0;
private:
	UFUNCTION()
	void HandleOverlap(AActor* OverlappedActor, AActor* OtherActor);
};
