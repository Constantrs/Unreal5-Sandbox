#include "SideScrollerObjectComponent.h"

#include "Engine/World.h"
#include "SideScrollerGameState.h"
#include "Components/SkeletalMeshComponent.h"

USideScrollerObjectComponent::USideScrollerObjectComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

float USideScrollerObjectComponent::GetHorizontalDirectionValue() const
{
    switch (HorizontalDirection)
    {
    case ESideScrollerHorizontalDirection::Left: return -1.0f;
    case ESideScrollerHorizontalDirection::Right: return 1.0f;
    case ESideScrollerHorizontalDirection::Spline: return 1.0f; // Future spline direction calculation.
    default: return 1.0f;
    }
}

void USideScrollerObjectComponent::SetCategory(ESideScrollerCategory InCategory)
{
    Category = InCategory;
    if (HasBegunPlay())
    {
        RegisterWithGameState();
    }
}

bool USideScrollerObjectComponent::RegisterWithGameState()
{
    if (ASideScrollerGameState* Previous = RegisteredGameState.Get())
    {
        Previous->UnregisterObject(GetOwner());
    }
    RegisteredGameState.Reset();
    ASideScrollerGameState* State = GetWorld() ? GetWorld()->GetGameState<ASideScrollerGameState>() : nullptr;
    if (!State || !State->RegisterObject(GetOwner()))
    {
        return false;
    }
    RegisteredGameState = State;
    return true;
}

void USideScrollerObjectComponent::SetRootSkeletalMeshComponent(USkeletalMeshComponent* Component)
{
    if (Component && (!IsValid(Component) || Component->GetOwner() != GetOwner()))
    {
        return;
    }
    
    RootSkeletalMeshComponent = Component;
    ApplyInitialMesh();
}

USkeletalMeshComponent* USideScrollerObjectComponent::GetRootSkeletalMeshComponent() const
{
    return IsValid(RootSkeletalMeshComponent) ? RootSkeletalMeshComponent.Get() : nullptr;
}

void USideScrollerObjectComponent::SetRootMeshAsset(USkeletalMesh* Mesh, const FVector& RelativeLocation,
    const FRotator& RelativeRotation)
{
    InitialMesh = Mesh;
    InitialMeshRelativeLocation = RelativeLocation;
    InitialMeshRelativeRotation = RelativeRotation;
    bHasInitialMeshSettings = true;
    ApplyInitialMesh();   
}

void USideScrollerObjectComponent::BeginPlay()
{
    Super::BeginPlay();
    RegisterWithGameState();
}

void USideScrollerObjectComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (ASideScrollerGameState* State = RegisteredGameState.Get())
    {
        State->UnregisterObject(GetOwner());
    }
    RegisteredGameState.Reset();
    InitialMesh = nullptr;
    bHasInitialMeshSettings = false;
    Super::EndPlay(EndPlayReason);
}

void USideScrollerObjectComponent::ApplyInitialMesh()
{
    if (!bHasInitialMeshSettings)
    {
        return;
    }
    if (USkeletalMeshComponent* Component = GetRootSkeletalMeshComponent())
    {
        Component->SetSkeletalMeshAsset(InitialMesh);
        Component->SetRelativeLocationAndRotation(InitialMeshRelativeLocation, InitialMeshRelativeRotation);
    }
}
