#pragma once

#include "CoreMinimal.h"
#include "SideScrollerStaticPawn.h"
#include "SideScrollerGMK01.generated.h"

class UBoxComponent;

/**
 * 
 */
UCLASS(Blueprintable, ClassGroup = (SideScroller))
class SIDESCROLLERRUNTIME_API ASideScrollerGMK01 : public ASideScrollerStaticPawn
{
	GENERATED_BODY()
public:
	ASideScrollerGMK01();
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SideScroller|Components")
	TObjectPtr<UBoxComponent> ObstacleCollision;
};
