#pragma once

#include "CoreMinimal.h"
#include "SideScrollerPlayerBase.h"
#include "SideScrollerDebugPlayer.generated.h"

UCLASS(Blueprintable, ClassGroup = (SideScroller))
class SIDESCROLLERRUNTIME_API ASideScrollerDebugPlayer : public ASideScrollerPlayerBase
{
	GENERATED_BODY()
public:
	ASideScrollerDebugPlayer();
	virtual void Move_Implementation(const FVector2D& Input) override;
	virtual void TeleportSucceeded(bool bIsATest) override;

protected:
	virtual void PostInitializeComponents() override;
};
