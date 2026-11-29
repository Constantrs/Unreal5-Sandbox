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

void ASideScrollerActor::SetRootSkeletalMeshComponent_Implementation(USkeletalMeshComponent* Component)
{
	ObjectComponent->SetRootSkeletalMeshComponent(Component);
}

USkeletalMeshComponent* ASideScrollerActor::GetRootSkeletalMeshComponent_Implementation() const
{
	return ObjectComponent->GetRootSkeletalMeshComponent();
}