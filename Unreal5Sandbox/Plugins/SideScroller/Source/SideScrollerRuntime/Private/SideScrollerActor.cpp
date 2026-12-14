#include "SideScrollerActor.h"

#include "SideScrollerObjectComponent.h"

ASideScrollerActor::ASideScrollerActor()
{
	PrimaryActorTick.bCanEverTick = false;
	ObjectComponent = CreateDefaultSubobject<USideScrollerObjectComponent>(TEXT("ObjectComponent"));
}

USideScrollerObjectComponent* ASideScrollerActor::GetObjectComponent_Implementation() const
{
	return ObjectComponent;
}

USideScrollerMeshControlComponent* ASideScrollerActor::GetSideScrollerMeshControlComponent_Implementation() const
{
	return nullptr;
}

ESideScrollerCategory ASideScrollerActor::GetCategory_Implementation() const
{
	return ObjectComponent->GetCategory();
}

ESideScrollerHorizontalDirection ASideScrollerActor::GetHorizontalDirection_Implementation() const
{
	return ObjectComponent->GetHorizontalDirection();
}

float ASideScrollerActor::GetHorizontalDirectionValue_Implementation() const
{
	return ObjectComponent->GetHorizontalDirectionValue();
}

UMeshComponent* ASideScrollerActor::GetRootMeshComponent_Implementation() const
{
	return nullptr;
}
