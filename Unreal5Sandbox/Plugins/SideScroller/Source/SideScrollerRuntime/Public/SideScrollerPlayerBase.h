// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "SideScrollerCharacter.h"
#include "SideScrollerPlayerBase.generated.h"

UCLASS(Blueprintable, ClassGroup = (SideScroller))
class SIDESCROLLERRUNTIME_API ASideScrollerPlayerBase : public ASideScrollerCharacter
{
	GENERATED_BODY()

public:
	// Sets default values for this character's properties
	ASideScrollerPlayerBase();

	/** X = right, Y = up. Each player class decides how to interpret the axes. */
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "SideScroller|Input")
	void Move(const FVector2D& Input);
	
	virtual void Move_Implementation(const FVector2D& Input);
};
