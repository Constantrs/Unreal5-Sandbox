#pragma once

#include "CoreMinimal.h"
#include "Engine/TriggerBox.h"
#include "SideScrollerObject.h"
#include "SideScrollerSpawnable.h"
#include "SideScrollerTriggerBox.generated.h"

class USideScrollerObjectComponent;

/** Box overlap Actor that participates in the shared object registry without requiring a mesh. */
UCLASS(Blueprintable, ClassGroup = (SideScroller))
class SIDESCROLLERRUNTIME_API ASideScrollerTriggerBox : public ATriggerBox, public ISideScrollerSpawnable, public ISideScrollerObject
{
	GENERATED_BODY()

public:
	ASideScrollerTriggerBox(const FObjectInitializer& ObjectInitializer);

	virtual ESideScrollerCategory GetCategory_Implementation() const override;
	virtual int32 GetID_Implementation() const override;
	virtual int32 GetType_Implementation() const override;
	virtual FTransform GetDefaultTransform_Implementation() const override;
	virtual void SetSerializeInfo_Implementation(const FSideScrollerObjectSpawnRow& SpawnRow) override;
	
	virtual USideScrollerObjectComponent* GetObjectComponent_Implementation() const override;
	virtual USideScrollerMeshControlComponent* GetSideScrollerMeshControlComponent_Implementation() const override;
	virtual ESideScrollerHorizontalDirection GetHorizontalDirection_Implementation() const override;
	virtual float GetHorizontalDirectionValue_Implementation() const override;
	virtual UMeshComponent* GetRootMeshComponent_Implementation() const override;

	/** Use as a guard in overlap gameplay logic. It does not defer/replay overlap events. */
	UFUNCTION(BlueprintPure, Category = "SideScroller|Trigger")
	bool IsStageReady() const;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SideScroller|Components")
	TObjectPtr<USideScrollerObjectComponent> ObjectComponent;
};