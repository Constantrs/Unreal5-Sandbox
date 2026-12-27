#include "SideScrollerCheckpoint.h"

#include "Components/ArrowComponent.h"
#include "Components/BoxComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "SideScrollerGameState.h"

ASideScrollerCheckpoint::ASideScrollerCheckpoint()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
    Trigger = CreateDefaultSubobject<UBoxComponent>(TEXT("Trigger"));
    Trigger->SetupAttachment(RootComponent);
    Trigger->InitBoxExtent(FVector(45, 120, 100));
    Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
    Trigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
    Trigger->SetGenerateOverlapEvents(true);
#if WITH_EDITORONLY_DATA
    Arrow = CreateEditorOnlyDefaultSubobject<UArrowComponent>(TEXT("Direction"));
    if (Arrow)
    {
        Arrow->SetupAttachment(RootComponent);
        Arrow->SetHiddenInGame(true);
    }
    Label = CreateEditorOnlyDefaultSubobject<UTextRenderComponent>(TEXT("CheckpointLabel"));
    if (Label)
    {
        Label->SetupAttachment(RootComponent);
        Label->SetRelativeLocation(FVector(0, 0, 120));
        Label->SetHorizontalAlignment(EHTA_Center);
        Label->SetHiddenInGame(true);
        Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
#endif
}

void ASideScrollerCheckpoint::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
#if WITH_EDITORONLY_DATA
    if (Label)
    {
        Label->SetText(FText::FromString(FString::Printf(TEXT("Area %d | CP %d"), AreaIndex, CheckpointId)));
    }
#endif
}

void ASideScrollerCheckpoint::BeginPlay()
{
    Super::BeginPlay();
    auto* State = GetWorld()->GetGameState<ASideScrollerGameState>();
    if (!State || !State->RegisterCheckpoint(this))
    {
        UE_LOG(LogTemp, Error, TEXT("Cannot register %s: check GameState and duplicate/invalid checkpoint (%d, %d)."),
            *GetPathName(), AreaIndex, CheckpointId);
    }
    if (!bEnableRespawnTrigger)
    {
        Trigger->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    }
}

void ASideScrollerCheckpoint::EndPlay(const EEndPlayReason::Type Reason)
{
    if (auto* State = GetWorld()->GetGameState<ASideScrollerGameState>())
    {
        State->UnregisterCheckpoint(this);
    }
    Super::EndPlay(Reason);
}

void ASideScrollerCheckpoint::NotifyActorBeginOverlap(AActor* OtherActor)
{
    Super::NotifyActorBeginOverlap(OtherActor);
    const APawn* Pawn = Cast<APawn>(OtherActor);
    if (bEnableRespawnTrigger && Pawn && Pawn->IsPlayerControlled())
    {
        auto* State = GetWorld()->GetGameState<ASideScrollerGameState>();
        if (State && State->GetCurrentAreaIndex() == AreaIndex && State->FindCheckpoint(AreaIndex, CheckpointId) == this)
        {
            State->SetCurrentCheckpoint(AreaIndex, CheckpointId);
        }
    }
}
