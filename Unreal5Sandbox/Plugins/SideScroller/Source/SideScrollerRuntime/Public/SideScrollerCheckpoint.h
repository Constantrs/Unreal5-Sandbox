#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SideScrollerCheckpoint.generated.h"

UCLASS(Blueprintable, ClassGroup = (SideScroller))
class SIDESCROLLERRUNTIME_API ASideScrollerCheckpoint : public AActor
{
	GENERATED_BODY()

public:
	ASideScrollerCheckpoint();

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Checkpoint", meta = (ClampMin = "0"))
	int32 AreaIndex = 0;

	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Checkpoint", meta = (ClampMin = "0"))
	int32 CheckpointId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Checkpoint")
	bool bEnableRespawnTrigger = true;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Checkpoint")
	TObjectPtr<class UBoxComponent> Trigger;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void NotifyActorBeginOverlap(AActor* OtherActor) override;

private:
#if WITH_EDITORONLY_DATA
	UPROPERTY() TObjectPtr<class UTextRenderComponent> Label;
	UPROPERTY() TObjectPtr<class UArrowComponent> Arrow;
#endif
};
