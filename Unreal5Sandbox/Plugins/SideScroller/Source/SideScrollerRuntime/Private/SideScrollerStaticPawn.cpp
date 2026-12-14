#include "SideScrollerStaticPawn.h"

#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "SideScrollerMeshControlComponent.h"

ASideScrollerStaticPawn::ASideScrollerStaticPawn()
{
	RootMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	RootMeshComponent->SetupAttachment(CapsuleComponent);
	RootMeshComponent->SetCollisionProfileName(TEXT("NoCollision"));

	MeshControlComponent->SetPrimaryMesh(RootMeshComponent);
}

UMeshComponent* ASideScrollerStaticPawn::GetRootMeshComponent_Implementation() const
{
	return RootMeshComponent;
}
