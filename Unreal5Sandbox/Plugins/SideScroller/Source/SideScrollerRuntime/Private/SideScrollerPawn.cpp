#include "SideScrollerPawn.h"

#include "Components/CapsuleComponent.h"
#include "Components/MeshComponent.h"
#include "SideScrollerMeshControlComponent.h"
#include "SideScrollerObjectComponent.h"

ASideScrollerPawn::ASideScrollerPawn()
{
    PrimaryActorTick.bCanEverTick = false;
    CapsuleComponent = CreateDefaultSubobject<UCapsuleComponent>(TEXT("CapsuleComponent"));
    CapsuleComponent->InitCapsuleSize(42.0f, 96.0f);
    CapsuleComponent->SetCollisionProfileName(TEXT("Pawn"));
    SetRootComponent(CapsuleComponent);

    MeshControlComponent = CreateDefaultSubobject<USideScrollerMeshControlComponent>(TEXT("MeshControlComponent"));
    ObjectComponent = CreateDefaultSubobject<USideScrollerObjectComponent>(TEXT("ObjectComponent"));
}

ESideScrollerCategory ASideScrollerPawn::GetCategory_Implementation() const
{
    return ObjectComponent->GetCategory();
}

int32 ASideScrollerPawn::GetID_Implementation() const
{
    return ObjectComponent->GetID();
}

int32 ASideScrollerPawn::GetType_Implementation() const
{
    return ObjectComponent->GetType();
}

FTransform ASideScrollerPawn::GetDefaultTransform_Implementation() const
{
    return ObjectComponent->GetDefaultTransform();
}

void ASideScrollerPawn::SetSerializeInfo_Implementation(const FSideScrollerObjectSpawnRow& SpawnRow)
{
    ObjectComponent->SetSerializeInfo(SpawnRow);
}

USideScrollerObjectComponent* ASideScrollerPawn::GetObjectComponent_Implementation() const
{
    return ObjectComponent;
}

USideScrollerMeshControlComponent* ASideScrollerPawn::GetSideScrollerMeshControlComponent_Implementation() const
{
    return MeshControlComponent;
}

ESideScrollerHorizontalDirection ASideScrollerPawn::GetHorizontalDirection_Implementation() const
{
    return ObjectComponent->GetHorizontalDirection();
}

float ASideScrollerPawn::GetHorizontalDirectionValue_Implementation() const
{
    return ObjectComponent->GetHorizontalDirectionValue();
}

UMeshComponent* ASideScrollerPawn::GetRootMeshComponent_Implementation() const
{
    return nullptr;
}

void ASideScrollerPawn::PostInitializeComponents()
{
    Super::PostInitializeComponents();
}
