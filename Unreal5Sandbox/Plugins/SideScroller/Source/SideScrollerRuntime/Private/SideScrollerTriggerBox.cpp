#include "SideScrollerTriggerBox.h"

#include "Engine/World.h"
#include "SideScrollerGameMode.h"
#include "SideScrollerObjectComponent.h"

ASideScrollerTriggerBox::ASideScrollerTriggerBox(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = false;
	ObjectComponent = CreateDefaultSubobject<USideScrollerObjectComponent>(TEXT("ObjectComponent"));
	ObjectComponent->SetCategory(ESideScrollerCategory::TGR);
}

ESideScrollerCategory ASideScrollerTriggerBox::GetCategory_Implementation() const
{
	return ObjectComponent->GetCategory();
}

USideScrollerObjectComponent* ASideScrollerTriggerBox::GetObjectComponent_Implementation() const
{
	return ObjectComponent;
}

USideScrollerMeshControlComponent* ASideScrollerTriggerBox::GetSideScrollerMeshControlComponent_Implementation() const
{
	return nullptr;
}

ESideScrollerHorizontalDirection ASideScrollerTriggerBox::GetHorizontalDirection_Implementation() const
{
	return ObjectComponent->GetHorizontalDirection();
}

float ASideScrollerTriggerBox::GetHorizontalDirectionValue_Implementation() const
{
	return ObjectComponent->GetHorizontalDirectionValue();
}

UMeshComponent* ASideScrollerTriggerBox::GetRootMeshComponent_Implementation() const
{
	return nullptr;
}

bool ASideScrollerTriggerBox::IsStageReady() const
{
	const ASideScrollerGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ASideScrollerGameMode>() : nullptr;
	return Mode && Mode->IsStageReady();
}