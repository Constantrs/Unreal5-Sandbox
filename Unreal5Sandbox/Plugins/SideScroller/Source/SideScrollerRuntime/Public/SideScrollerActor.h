#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SideScrollerObject.h"
#include "SideScrollerActor.generated.h"
class USideScrollerObjectComponent;

UCLASS(Blueprintable, ClassGroup = (SideScroller))
class SIDESCROLLERRUNTIME_API ASideScrollerActor : public AActor, public ISideScrollerObject
{
	GENERATED_BODY()
	
public:
	ASideScrollerActor();

	virtual USideScrollerObjectComponent* GetObjectComponent_Implementation() const override;
	virtual ESideScrollerCategory GetCategory_Implementation() const override;
	virtual ESideScrollerHorizontalDirection GetHorizontalDirection_Implementation() const override;
	virtual float GetHorizontalDirectionValue_Implementation() const override;
	virtual void SetRootSkeletalMeshComponent_Implementation(USkeletalMeshComponent* Component) override;
	virtual USkeletalMeshComponent* GetRootSkeletalMeshComponent_Implementation() const override;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SideScroller|Components")
	TObjectPtr<USideScrollerObjectComponent> ObjectComponent;
};
