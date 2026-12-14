#pragma once

#include "CoreMinimal.h"
#include "SideScrollerPawn.h"
#include "SideScrollerStaticPawn.generated.h"

class UStaticMeshComponent;
/**
 * 
 */
UCLASS(Blueprintable, ClassGroup = (SideScroller))
class SIDESCROLLERRUNTIME_API ASideScrollerStaticPawn : public ASideScrollerPawn
{
	GENERATED_BODY()
public:
	ASideScrollerStaticPawn();
	virtual UMeshComponent* GetRootMeshComponent_Implementation() const override;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="SideScroller|Components")
	TObjectPtr<UStaticMeshComponent> RootMeshComponent;
};
