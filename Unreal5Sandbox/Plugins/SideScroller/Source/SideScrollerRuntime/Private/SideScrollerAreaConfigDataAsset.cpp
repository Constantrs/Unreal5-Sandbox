#include "SideScrollerAreaConfigDataAsset.h"

const FSideScrollerAreaConfig* USideScrollerAreaConfigDataAsset::FindArea(int32 AreaIndex) const
{
    return Areas.FindByPredicate([AreaIndex](const FSideScrollerAreaConfig& Area) { return Area.AreaIndex == AreaIndex; });
}

TArray<int32> USideScrollerAreaConfigDataAsset::GetRequiredAreas(int32 AreaIndex) const
{
    TArray<int32> Result;
    if (const FSideScrollerAreaConfig* Area = FindArea(AreaIndex))
    {
        Result.Add(AreaIndex);
        for (int32 Neighbor : Area->AdjacentAreas) Result.AddUnique(Neighbor);
    }
    return Result;
}

bool USideScrollerAreaConfigDataAsset::Validate(FString& OutError) const
{
    OutError.Reset();
    TSet<int32> Ids;
    TSet<FString> Maps;
    for (const auto& Area : Areas)
    {
        const FString Map = Area.Level.ToSoftObjectPath().GetLongPackageName();
        if (Area.AreaIndex < 0 || Ids.Contains(Area.AreaIndex) || Map.IsEmpty() || Maps.Contains(Map))
        {
            OutError = TEXT("Areas require unique nonnegative AreaIndex and unique, assigned sublevel maps.");
            return false;
        }
        Ids.Add(Area.AreaIndex);
        Maps.Add(Map);
    }
    if (!Ids.Contains(InitialAreaIndex) || !FMath::IsFinite(UnloadDelay) || UnloadDelay < 0 ||
        !FMath::IsFinite(LoadTimeout) || LoadTimeout <= 0)
    {
        OutError = TEXT("InitialAreaIndex must exist, UnloadDelay must be nonnegative and LoadTimeout must be positive.");
        return false;
    }
    for (const auto& Area : Areas)
    {
        TSet<int32> Neighbors;
        for (int32 Neighbor : Area.AdjacentAreas)
        {
            const auto* Other = FindArea(Neighbor);
            if (Neighbor == Area.AreaIndex || Neighbors.Contains(Neighbor) || !Other || !Other->AdjacentAreas.Contains(Area.AreaIndex))
            {
                OutError = FString::Printf(TEXT("Area %d connections must be unique, valid and symmetric."), Area.AreaIndex);
                return false;
            }
            Neighbors.Add(Neighbor);
        }
    }
    // Reject unreachable regions rather than silently never loading a configuration entry.
    TArray<int32> Open{ InitialAreaIndex };
    TSet<int32> Visited;
    while (!Open.IsEmpty())
    {
        const int32 Id = Open.Pop();
        if (Visited.Contains(Id)) continue;
        Visited.Add(Id);
        Open.Append(FindArea(Id)->AdjacentAreas);
    }
    if (Visited.Num() != Areas.Num()) { OutError = TEXT("Area graph contains unreachable regions."); return false; }
    return true;
}