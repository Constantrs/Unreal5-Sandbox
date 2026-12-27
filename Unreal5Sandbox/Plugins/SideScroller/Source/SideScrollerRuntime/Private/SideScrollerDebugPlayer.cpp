#include "SideScrollerDebugPlayer.h"

#include "GameFramework/CharacterMovementComponent.h"

ASideScrollerDebugPlayer::ASideScrollerDebugPlayer()
{
	bUseControllerRotationYaw = false;
	auto* Movement = GetCharacterMovement();
	Movement->DefaultLandMovementMode = MOVE_Flying;
	Movement->GravityScale = 0.f;
	Movement->MaxFlySpeed = 1200.f;
	Movement->MaxAcceleration = 8000.f;
	Movement->BrakingDecelerationFlying = 8000.f;
	Movement->bOrientRotationToMovement = false;
	Movement->SetPlaneConstraintNormal(FVector::RightVector);
	Movement->SetPlaneConstraintEnabled(true);
}

void ASideScrollerDebugPlayer::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	auto* Movement = GetCharacterMovement();
	Movement->SetPlaneConstraintOrigin(GetActorLocation());
	Movement->SetMovementMode(MOVE_Flying);
}

void ASideScrollerDebugPlayer::Move_Implementation(const FVector2D& Input)
{
	const FVector Direction = FVector(Input.X, 0.0, Input.Y).GetClampedToMaxSize(1.0);
	AddMovementInput(FVector::ForwardVector, Direction.X);
	AddMovementInput(FVector::UpVector, Direction.Z);
}

void ASideScrollerDebugPlayer::TeleportSucceeded(bool bIsATest)
{
	Super::TeleportSucceeded(bIsATest);
	if (!bIsATest)
	{
		GetCharacterMovement()->SetPlaneConstraintOrigin(GetActorLocation());
	}
}
