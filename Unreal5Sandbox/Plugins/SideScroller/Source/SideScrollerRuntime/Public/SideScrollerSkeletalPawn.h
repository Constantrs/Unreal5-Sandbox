#pragma once

#include "CoreMinimal.h"
#include "SideScrollerPawn.h"
#include "SideScrollerSkeletalPawn.generated.h"

/**
 * 
 */
UCLASS(Blueprintable, ClassGroup = (SideScroller))
class SIDESCROLLERRUNTIME_API ASideScrollerSkeletalPawn : public ASideScrollerPawn
{
	GENERATED_BODY()
public:
	ASideScrollerSkeletalPawn();

	virtual UMeshComponent* GetRootMeshComponent_Implementation() const override;
	
protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SideScroller|Components")
	TObjectPtr<USkeletalMeshComponent> RootMeshComponent;
};
