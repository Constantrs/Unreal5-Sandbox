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
