#include "SideScrollerPlayerBase.h"

#include "SideScrollerObjectComponent.h"

ASideScrollerPlayerBase::ASideScrollerPlayerBase()
{
	ObjectComponent->SetCategory(ESideScrollerCategory::PL);
	
	AutoPossessPlayer = EAutoReceiveInput::Disabled;
	AutoPossessAI = EAutoPossessAI::Disabled;
}

void ASideScrollerPlayerBase::Move_Implementation(const FVector2D& Input)
{
	// Movement is defined by the selected player class.
}

