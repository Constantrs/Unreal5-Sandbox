#include "SideScrollerAreaConfigDataAsset.h"

const FSideScrollerAreaConfig* USideScrollerAreaConfigDataAsset::FindArea(int32 AreaIndex) const
{
    return Areas.FindByPredicate([AreaIndex](const FSideScrollerAreaConfig& Area)
        { return Area.AreaIndex == AreaIndex; });
}

TArray<int32> USideScrollerAreaConfigDataAsset::GetRequiredAreas(int32 AreaIndex) const
{
    TArray<int32> Result;
    if (const FSideScrollerAreaConfig* Area = FindArea(AreaIndex))
    {
        Result.Add(AreaIndex);
        for (int32 Resident : Area->ResidentAreas)
        {
            Result.AddUnique(Resident);
        }
    }
    return Result;
}

bool USideScrollerAreaConfigDataAsset::Validate(FString& OutError) const
{
    OutError.Reset();
    TSet<int32> Ids;
    TSet<FName> Maps;
    for (const auto& Area : Areas)
    {
        if (Area.AreaIndex < 0 || Ids.Contains(Area.AreaIndex))
        {
            OutError = TEXT("AreaIndex must be unique and nonnegative.");
            return false;
        }
        Ids.Add(Area.AreaIndex);
        TSet<int32> CheckpointIds;
        for (const auto& Point : Area.Checkpoints)
        {
            if (Point.CheckpointId < 0 || Point.CheckpointName.IsNone() || CheckpointIds.Contains(Point.CheckpointId))
            {
                OutError = FString::Printf(TEXT("Area %d: checkpoint %d requires a name and unique nonnegative ID."), Area.AreaIndex, Point.CheckpointId);
                return false;
            }
            CheckpointIds.Add(Point.CheckpointId);
        }
        if (!CheckpointIds.Contains(Area.InitialCheckpointId))
        {
            OutError = FString::Printf(TEXT("Area %d: InitialCheckpointId=%d is missing from Checkpoints."), Area.AreaIndex, Area.InitialCheckpointId);
            return false;
        }
        auto Levels = Area.GroupSubLevels;
        Levels.Add(Area.PrimaryLevel);
        for (const auto& Level : Levels)
        {
            const FName Package(*Level.ToSoftObjectPath().GetLongPackageName());
            if (Package.IsNone() || Maps.Contains(Package))
            {
                OutError = FString::Printf(TEXT("Area %d requires assigned, globally unique sublevels: %s"), Area.AreaIndex, *Level.ToString());
                return false;
            }
            Maps.Add(Package);
        }
    }
    if (!Ids.Contains(InitialAreaIndex) || !FMath::IsFinite(UnloadDelay) || UnloadDelay < 0 ||
        !FMath::IsFinite(LoadTimeout) || LoadTimeout <= 0)
    {
        OutError = TEXT("InitialAreaIndex must exist, UnloadDelay must be nonnegative and LoadTimeout must be positive.");
        return false;
    }
        for (const auto& Area : Areas)
        {
            TSet<int32> Residents;
            for (int32 Resident : Area.ResidentAreas)
            {
                const auto* Other = FindArea(Resident);
                if (Resident == Area.AreaIndex || Residents.Contains(Resident) || !Other)
                {
                    OutError = FString::Printf(TEXT("Area %d ResidentAreas must be unique, valid and exclude self."), Area.AreaIndex);
                    return false;
                }
                Residents.Add(Resident);
            }
        }
    return true;
}