#include "SideScrollerActor.h"

#include "SideScrollerObjectComponent.h"

ASideScrollerActor::ASideScrollerActor()
{
	PrimaryActorTick.bCanEverTick = false;
	ObjectComponent = CreateDefaultSubobject<USideScrollerObjectComponent>(TEXT("ObjectComponent"));
}

ESideScrollerCategory ASideScrollerActor::GetCategory_Implementation() const
{
	return ObjectComponent->GetCategory();
}

int32 ASideScrollerActor::GetID_Implementation() const
{
	return ObjectComponent->GetID();
}

int32 ASideScrollerActor::GetType_Implementation() const
{
	return ObjectComponent->GetType();
}

FTransform ASideScrollerActor::GetDefaultTransform_Implementation() const
{
	return ObjectComponent->GetDefaultTransform();
}

void ASideScrollerActor::SetSerializeInfo_Implementation(const FSideScrollerObjectSpawnRow& SpawnRow)
{
	ObjectComponent->SetSerializeInfo(SpawnRow);
}

USideScrollerObjectComponent* ASideScrollerActor::GetObjectComponent_Implementation() const
{
	return ObjectComponent;
}

USideScrollerMeshControlComponent* ASideScrollerActor::GetSideScrollerMeshControlComponent_Implementation() const
{
	return nullptr;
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
