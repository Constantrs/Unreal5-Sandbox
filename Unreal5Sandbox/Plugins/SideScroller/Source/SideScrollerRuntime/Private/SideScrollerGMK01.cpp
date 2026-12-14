#include "SideScrollerGMK01.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "SideScrollerObjectComponent.h"

ASideScrollerGMK01::ASideScrollerGMK01()
{
	CapsuleComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	ObjectComponent->SetCategory(ESideScrollerCategory::GMK);
	
	ObstacleCollision = CreateDefaultSubobject<UBoxComponent>(TEXT("ObstacleCollision"));
	ObstacleCollision->SetupAttachment(CapsuleComponent);
	ObstacleCollision->SetBoxExtent(FVector(50));
	ObstacleCollision->SetCollisionProfileName(TEXT("BlockAll"));
}

