#include "SideScrollerAreaTransTrigger.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "SideScrollerAreaLoadSubsystem.h"

ASideScrollerAreaTransTrigger::ASideScrollerAreaTransTrigger()
{
	OnActorBeginOverlap.AddDynamic(this, &ASideScrollerAreaTransTrigger::HandleOverlap);
}

void ASideScrollerAreaTransTrigger::HandleOverlap(AActor* OverlappedActor, AActor* OtherActor)
{
	const APawn* Pawn = Cast<APawn>(OtherActor);
	if (!Pawn || !Pawn->IsPlayerControlled() || !HasAuthority()) return;
	if (auto* Areas = GetWorld()->GetSubsystem<USideScrollerAreaLoadSubsystem>())
	{
		Areas->RequestEnterArea(TargetAreaIndex);
	}
}
