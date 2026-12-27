#include "SideScrollerObjectComponent.h"

#include "Engine/World.h"
#include "SideScrollerGameState.h"
#include "SideScrollerObjectSpawnTable.h"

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
    Info.Category = InCategory;
    if (HasBegunPlay())
    {
        RegisterWithGameState();
    }
}

void USideScrollerObjectComponent::SetSerializeInfo(const FSideScrollerObjectSpawnRow& SpawnRow)
{
    const bool bCategoryChanged = Info.Category != SpawnRow.ObjectInfo.Category;
    Info = SpawnRow.ObjectInfo;
    Param = SpawnRow.ObjectParam;
    DefaultTransform = SpawnRow.Transform;
    if (bCategoryChanged && HasBegunPlay())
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
    Super::EndPlay(EndPlayReason);
}
