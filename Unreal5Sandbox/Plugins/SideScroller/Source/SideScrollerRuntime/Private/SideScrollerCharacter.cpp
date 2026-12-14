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

USideScrollerObjectComponent* ASideScrollerCharacter::GetObjectComponent_Implementation() const
{
    return ObjectComponent;
}

USideScrollerMeshControlComponent* ASideScrollerCharacter::GetSideScrollerMeshControlComponent_Implementation() const
{
    return ISideScrollerObject::GetSideScrollerMeshControlComponent_Implementation();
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