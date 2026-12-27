#include "SideScrollerCharacter.h"

#include "SideScrollerMeshControlComponent.h"
#include "SideScrollerObjectComponent.h"
#include "Components/SkeletalMeshComponent.h"

ASideScrollerCharacter::ASideScrollerCharacter()
{
    MeshControlComponent = CreateDefaultSubobject<USideScrollerMeshControlComponent>(TEXT("MeshControlComponent"));
    MeshControlComponent->SetPrimaryMesh(GetMesh());
    ObjectComponent = CreateDefaultSubobject<USideScrollerObjectComponent>(TEXT("ObjectComponent"));
}

ESideScrollerCategory ASideScrollerCharacter::GetCategory_Implementation() const
{
    return ObjectComponent->GetCategory();
}

int32 ASideScrollerCharacter::GetID_Implementation() const
{
    return ObjectComponent->GetID();
}

int32 ASideScrollerCharacter::GetType_Implementation() const
{
    return ObjectComponent->GetType();
}

FTransform ASideScrollerCharacter::GetDefaultTransform_Implementation() const
{
    return ObjectComponent->GetDefaultTransform();
}

void ASideScrollerCharacter::SetSerializeInfo_Implementation(const FSideScrollerObjectSpawnRow& SpawnRow)
{
    ObjectComponent->SetSerializeInfo(SpawnRow);
}

USideScrollerObjectComponent* ASideScrollerCharacter::GetObjectComponent_Implementation() const
{
    return ObjectComponent;
}

USideScrollerMeshControlComponent* ASideScrollerCharacter::GetSideScrollerMeshControlComponent_Implementation() const
{
    return MeshControlComponent;
}

ESideScrollerHorizontalDirection ASideScrollerCharacter::GetHorizontalDirection_Implementation() const
{
    return ObjectComponent->GetHorizontalDirection();
}

float ASideScrollerCharacter::GetHorizontalDirectionValue_Implementation() const
{
    return ObjectComponent->GetHorizontalDirectionValue();
}

UMeshComponent* ASideScrollerCharacter::GetRootMeshComponent_Implementation() const
{
    return GetMesh();
}