#include "SideScrollerSkeletalPawn.h"

#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "SideScrollerMeshControlComponent.h"

ASideScrollerSkeletalPawn::ASideScrollerSkeletalPawn()
{
	RootMeshComponent = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("MeshComponent"));
	RootMeshComponent->SetupAttachment(CapsuleComponent);
	RootMeshComponent->SetCollisionProfileName(TEXT("NoCollision"));

	MeshControlComponent->SetPrimaryMesh(RootMeshComponent);
}

UMeshComponent* ASideScrollerSkeletalPawn::GetRootMeshComponent_Implementation() const
{
	return RootMeshComponent;
}
