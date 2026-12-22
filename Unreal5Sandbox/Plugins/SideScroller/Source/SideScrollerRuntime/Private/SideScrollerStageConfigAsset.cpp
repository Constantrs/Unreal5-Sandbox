#include "SideScrollerStageConfigAsset.h"

#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

FString USideScrollerStageConfigAsset::BuildStageOptions(const FSideScrollerStageOptions& Options)
{
    FString Result = BuildStageOptions(Options.StageId);
    if (Options.PlayerCharaID != INDEX_NONE)
    {
        Result += FString::Printf(TEXT("?PlayerCharaID=%d"), Options.PlayerCharaID);
    }
    if (Options.AreaIndex != INDEX_NONE)
    {
        Result += FString::Printf(TEXT("?AreaIndex=%d"), Options.AreaIndex);
    }
    return Result;
}

bool USideScrollerStageConfigAsset::ParseStageOptions(const FString& Options, FSideScrollerStageOptions& OutOptions,
    FString& OutError)
{
    OutOptions = FSideScrollerStageOptions();
    auto ReadIndex = [&](const TCHAR* Key, int32& Value)
    {
        if (!UGameplayStatics::HasOption(Options, Key))
        {
            return true;
        }
        const FString Text = UGameplayStatics::ParseOption(Options, Key);
        int64 Parsed = 0;
        for (TCHAR Digit : Text)
        {
            if (Digit < '0' || Digit > '9' || (Parsed = Parsed * 10 + (Digit - '0')) > MAX_int32)
            {
                OutError = FString::Printf(TEXT("Invalid %s option: %s"), Key, *Text);
                return false;
            }
        }
        if (Text.IsEmpty())
        {
            OutError = FString::Printf(TEXT("Empty %s option."), Key);
            return false;
        }
        Value = static_cast<int32>(Parsed);
        return true;
    };
    return ParseStageOptions(Options, OutOptions.StageId, OutError) &&
           ReadIndex(TEXT("PlayerCharaID"), OutOptions.PlayerCharaID) &&
           ReadIndex(TEXT("AreaIndex"), OutOptions.AreaIndex);
}

FString USideScrollerStageConfigAsset::BuildStageOptions(FName Id)
{
    return TEXT("StageId=") + Id.ToString();
}

bool USideScrollerStageConfigAsset::ParseStageOptions(const FString& Options, FName& OutId, FString& OutError)
{
    OutId = NAME_None;
    OutError.Reset();
    if (!UGameplayStatics::HasOption(Options, TEXT("StageId")))
    {
        return true;
    }
    const FString Text = UGameplayStatics::ParseOption(Options, TEXT("StageId"));
    if (Text.IsEmpty() || Text.Len() >= NAME_SIZE || FName(*Text).IsNone())
    {
        OutError = TEXT("StageId option is empty or invalid.");
        return false;
    }
    OutId = FName(*Text);
    return true;
}

bool USideScrollerStageConfigAsset::ValidateStageIds(FString& OutError) const
{
    OutError.Reset();
    TSet<FName> Ids;
    for (int32 Index = 0; Index < Stages.Num(); ++Index)
    {
        const FName Id = Stages[Index].StageId;
        if (Id.IsNone() || Ids.Contains(Id))
        {
            OutError = FString::Printf(TEXT("Stages[%d]: StageId is empty or duplicated (%s)."), Index, *Id.ToString());
            return false;
        }
        Ids.Add(Id);
    }
    return true;
}

bool USideScrollerStageConfigAsset::ResolveStage(FName RequestedId, const FString& MapPackageName, FName& OutId,
                                                 FSideScrollerStageConfig& OutConfig, FString& OutError) const
{
    OutId = NAME_None;
    OutConfig = FSideScrollerStageConfig();
    OutError.Reset();
    if (!ValidateStageIds(OutError)) return false;
    const FSideScrollerStageConfig* Config = nullptr;
    if (!RequestedId.IsNone())
    {
        Config = Stages.FindByPredicate([RequestedId](const FSideScrollerStageConfig& Stage) { return Stage.StageId == RequestedId; });
        OutId = RequestedId;
        if (!Config)
        {
            OutError = FString::Printf(TEXT("StageId %s is not in StageConfigs."), *RequestedId.ToString());
            return false;
        }
    }
    else
    {
        
        OutError = TEXT("No StageId was supplied and no StageConfigs Level matches this map.");
        return false;
    }
    
    if (!Config->AreaConfig.IsNull() && Config->ObjectSpawnTable.IsNull())
    {
        OutError = FString::Printf(TEXT("No StageId was supplied and no StageConfigs Level matches this map."));
        return false;
    }
    OutConfig = *Config;
    return true;
}
