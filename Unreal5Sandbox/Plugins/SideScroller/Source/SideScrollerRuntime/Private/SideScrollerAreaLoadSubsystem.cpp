#include "SideScrollerAreaLoadSubsystem.h"

#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/LevelStreaming.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

bool USideScrollerAreaLoadSubsystem::StartStreaming(TSoftObjectPtr<USideScrollerAreaConfigDataAsset> Config, int32 StartAreaIndex, FString& OutError)
{
    OutError.Reset();
    if (bRunning || bUpdating || bEndingPlay || Config.IsNull()  || !GetWorld())
    {
        OutError = TEXT("Area streaming requires a live World and config, with no active session.");
        return false;
    }
    const uint64 Session = ++SessionId;
    InitialAreaOverride = StartAreaIndex;
    bRunning = true;
    bStopRequested = false;
    AreaConfigHandle = UAssetManager::Get().GetStreamableManager().RequestAsyncLoad(
        Config.ToSoftObjectPath(), FStreamableDelegate::CreateUObject(this,
            &USideScrollerAreaLoadSubsystem::OnConfigurationLoaded, Session, Config));
    if (!AreaConfigHandle)
    {
        bRunning = false;
        OutError = FString::Printf(TEXT("Cannot request AreaConfig %s."), *Config.ToString());
        return false;
    }
    return true;
}

bool USideScrollerAreaLoadSubsystem::RequestEnterArea(int32 AreaIndex)
{
    if (!bRunning || bUpdating || bEndingPlay || !Areas.Contains(AreaIndex) ||
        (PendingAreaIndex != INDEX_NONE && PendingAreaIndex != AreaIndex))
    {
        return false;
    }
    if (AreaIndex == CurrentAreaIndex)
    {
        return true;
    }
    if (Areas[AreaIndex].State == ESideScrollerAreaState::Failed)
    {
        return false;
    }
    PendingAreaIndex = AreaIndex;
    return true;
}

void USideScrollerAreaLoadSubsystem::StopStreaming()
{
    if (bUpdating)
    {
        bStopRequested = true;
        return;
    }
    if (!bRunning)
    {
        return;
    }
    bRunning = false;
    ++SessionId;
    OnConfigurationReady.Unbind();
    if (AreaConfigHandle)
    {
        if (!AreaConfigHandle->HasLoadCompleted())
        {
            AreaConfigHandle->CancelHandle();
        }
        else
        {
            AreaConfigHandle->ReleaseHandle();
        }
        AreaConfigHandle.Reset();
    }
    GetWorld()->GetTimerManager().ClearTimer(UpdateTimer);
    for (auto& Pair : Areas)
    {
        BeginAreaUnload(Pair.Value);
    }
    Areas.Reset();
    Configuration = nullptr;
    InitialAreaOverride = INDEX_NONE;
    CurrentAreaIndex = PendingAreaIndex = INDEX_NONE;
    ActivateObjects.Unbind();
    bActivationEnabled = true;
    OnStreamingStopped.Broadcast();
}

ESideScrollerAreaState USideScrollerAreaLoadSubsystem::GetAreaState(int32 Id) const
{
    const auto* Area = Areas.Find(Id);
    return Area ? Area->State : ESideScrollerAreaState::Unloaded;
}

FString USideScrollerAreaLoadSubsystem::GetAreaError(int32 Id) const
{
    const auto* Area = Areas.Find(Id);
    return Area ? Area->Error : TEXT("Unknown area.");
}

float USideScrollerAreaLoadSubsystem::GetInitialLoadProgress() const
{
    if (!Configuration)
    {
        return 0;
    }
    if (CurrentAreaIndex != INDEX_NONE)
    {
        return 1;
    }
    float Progress = 0;
    int32 Count = 0;
    for (int32 Id : Configuration->GetRequiredAreas(Configuration->InitialAreaIndex))
    {
        for (const auto& Level : Areas.FindChecked(Id).Levels)
        {
            ++Count;
            Progress += Level->IsLevelVisible() ? 1.f : (Level->IsLevelLoaded() ? .8f : 0.f);
        }
    }
    return Progress / FMath::Max(1, Count);
}

void USideScrollerAreaLoadSubsystem::OnWorldEndPlay(UWorld& InWorld)
{
    bEndingPlay = true;
    StopStreaming();
    Super::OnWorldEndPlay(InWorld);
}

void USideScrollerAreaLoadSubsystem::Deinitialize()
{
    bEndingPlay = true;
    StopStreaming();
    OnCurrentAreaChanged.Clear();
    OnAreaFailed.Clear();
    OnStreamingStopped.Clear();
    Super::Deinitialize();
}

bool USideScrollerAreaLoadSubsystem::DoesSupportWorldType(EWorldType::Type Type) const
{
    return Type == EWorldType::Game || Type == EWorldType::PIE;
}

void USideScrollerAreaLoadSubsystem::OnConfigurationLoaded(uint64 Session,
    TSoftObjectPtr<USideScrollerAreaConfigDataAsset> Config)
{
    if (!bRunning || bEndingPlay || Session != SessionId)
    {
        return;
    }
    FString Error;
    if (!Config.IsValid() || !StartConfiguredLevels(Config.Get(), Error))
    {
        const FString Reason = FString::Printf(TEXT("AreaConfig %s: %s"), *Config.ToString(),
            Error.IsEmpty() ? TEXT("Asset did not load.") : *Error);
        OnAreaFailed.Broadcast(INDEX_NONE, Reason);
        if (Session == SessionId)
        {
            StopStreaming();
        }
        return;
    }
    OnConfigurationReady.ExecuteIfBound();
}

bool USideScrollerAreaLoadSubsystem::StartConfiguredLevels(USideScrollerAreaConfigDataAsset* Config, FString& OutError)
{
    if (!Config->Validate(OutError))
    {
        return false;
    }
    const int32 StartIndex = InitialAreaOverride == INDEX_NONE ? Config->InitialAreaIndex : InitialAreaOverride;
    if (!Config->FindArea(StartIndex))
    {
        OutError = FString::Printf(TEXT("Unknown start AreaIndex=%d."), StartIndex);
        return false;
    }
    TMap<int32, FSideScrollerAreaRuntime> NewAreas;
    for (const auto& Entry : Config->Areas)
    {
        auto& Runtime = NewAreas.Add(Entry.AreaIndex);
        Runtime.Config = Entry;
        auto Maps = Entry.GroupSubLevels;
        Maps.Insert(Entry.PrimaryLevel, 0);
        for (const auto& Map : Maps)
        {
            auto* Level = UGameplayStatics::GetStreamingLevel(this, FName(*Map.ToSoftObjectPath().GetLongPackageName()));
            if (!Level || Level->ShouldBeAlwaysLoaded() || Level->ShouldBeLoaded() || Level->GetShouldBeVisibleFlag() || Level->IsLevelLoaded())
            {
                OutError = FString::Printf(TEXT("Area %d requires an existing, initially unloaded Blueprint sublevel: %s"), Entry.AreaIndex, *Map.ToString());
                return false;
            }
            Runtime.Levels.Add(Level);
        }
    }
    Configuration = Config;
    Areas = MoveTemp(NewAreas);
    PendingAreaIndex = StartIndex;
    for (int32 Index : Config->GetRequiredAreas(PendingAreaIndex))
    {
        BeginAreaLoad(Areas[Index]);
    }
    GetWorld()->GetTimerManager().SetTimer(UpdateTimer, this, &USideScrollerAreaLoadSubsystem::UpdateStreaming, 0.05f, true);
    return true;
}

void USideScrollerAreaLoadSubsystem::UpdateStreaming()
{
    if (!bRunning || bUpdating || bEndingPlay)
    {
        return;
    }
    bUpdating = true;
    const double Now = FPlatformTime::Seconds();
    const bool bInitial = CurrentAreaIndex == INDEX_NONE;
    auto Required = Configuration->GetRequiredAreas(bInitial ? PendingAreaIndex : CurrentAreaIndex);
    // Retain the old resident set until the destination accepts activation.
    if (PendingAreaIndex != INDEX_NONE)
    {
        Required.AddUnique(PendingAreaIndex);
    }
    for (auto& Pair : Areas)
    {
        if (bStopRequested)
        {
            break;
        }
        auto& Area = Pair.Value;
        if (Area.State == ESideScrollerAreaState::Unloading)
        {
            bool bDone = true;
            for (const auto& Level : Area.Levels)
            {
                const auto Status = Level->GetLevelStreamingState();
                bDone &= Status == ELevelStreamingState::Unloaded || Status == ELevelStreamingState::Removed || Status == ELevelStreamingState::FailedToLoad;
            }
            if (bDone)
            {
                Area.State = ESideScrollerAreaState::Unloaded;
            }
            else if (Now - Area.StartedAt > Configuration->LoadTimeout)
            {
                FailArea(Area, TEXT("Sublevel unload timed out."));
            }
            else
            {
                continue;
            }
        }
        if (Area.State == ESideScrollerAreaState::Failed)
        {
            continue;
        }
        if (!Required.Contains(Pair.Key))
        {
            if (Area.State == ESideScrollerAreaState::Unloaded)
            {
                continue;
            }
            if (Area.UnwantedSince < 0)
            {
                Area.UnwantedSince = Now;
            }
            if (Now - Area.UnwantedSince >= Configuration->UnloadDelay)
            {
                BeginAreaUnload(Area);
            }
            continue;
        }
        Area.UnwantedSince = -1;
        if (Area.State == ESideScrollerAreaState::Unloaded)
        {
            BeginAreaLoad(Area);
        }
        if (Area.State != ESideScrollerAreaState::Loading)
        {
            continue;
        }
        bool bVisible = true;
        for (const auto& Level : Area.Levels)
        {
            if (Level->GetLevelStreamingState() == ELevelStreamingState::FailedToLoad)
            {
                FailArea(Area, FString::Printf(TEXT("Sublevel load failed: %s"), *Level->GetWorldAssetPackageName()));
                bVisible = false;
                break;
            }
            bVisible &= Level->IsLevelVisible();
        }
        if (bVisible)
        {
            Area.State = ESideScrollerAreaState::Loaded;
        }
        else if (Area.State == ESideScrollerAreaState::Loading && Now - Area.StartedAt > Configuration->LoadTimeout)
        {
            FailArea(Area, TEXT("Sublevel load timed out."));
        }
    }
    if (!bStopRequested && bActivationEnabled && PendingAreaIndex != INDEX_NONE &&
        Areas[PendingAreaIndex].State == ESideScrollerAreaState::Loaded &&
        (!bInitial || GetInitialLoadProgress() >= 1.f))
    {
        auto& Target = Areas[PendingAreaIndex];
        Target.State = ESideScrollerAreaState::Activating;
        FString Error;
        const bool bAccepted = !ActivateObjects.IsBound() || ActivateObjects.Execute(PendingAreaIndex, Error);
        if (!bStopRequested && !bEndingPlay)
        {
            if (!bAccepted)
            {
                FailArea(Target, Error);
            }
            else
            {
                if (!bInitial)
                {
                    Areas[CurrentAreaIndex].State = ESideScrollerAreaState::Loaded;
                }
                Target.State = ESideScrollerAreaState::Active;
                CurrentAreaIndex = PendingAreaIndex;
                PendingAreaIndex = INDEX_NONE;
                OnCurrentAreaChanged.Broadcast(CurrentAreaIndex);
            }
        }
    }
    bUpdating = false;
    if (bStopRequested)
    {
        StopStreaming();
    }
}

void USideScrollerAreaLoadSubsystem::BeginAreaLoad(FSideScrollerAreaRuntime& Area)
{
    Area.State = ESideScrollerAreaState::Loading;
    Area.StartedAt = FPlatformTime::Seconds();
    for (const auto& Level : Area.Levels)
    {
        Level->bShouldBlockOnLoad = false;
        Level->SetShouldBeLoaded(true);
        Level->SetShouldBeVisible(true);
    }
}

void USideScrollerAreaLoadSubsystem::BeginAreaUnload(FSideScrollerAreaRuntime& Area)
{
    Area.State = ESideScrollerAreaState::Unloading;
    Area.StartedAt = FPlatformTime::Seconds();
    for (const auto& Level : Area.Levels)
    {
        Level->bShouldBlockOnUnload = false;
        Level->SetShouldBeVisible(false);
        Level->SetShouldBeLoaded(false);
    }
}

void USideScrollerAreaLoadSubsystem::FailArea(FSideScrollerAreaRuntime& Area, const FString& Reason)
{
    const int32 Id = Area.Config.AreaIndex;
    if (CurrentAreaIndex == INDEX_NONE)
    {
        bStopRequested = true;
    }
    if (Id == PendingAreaIndex)
    {
        PendingAreaIndex = INDEX_NONE;
    }
    BeginAreaUnload(Area);
    Area.State = ESideScrollerAreaState::Failed;
    Area.Error = Reason;
    OnAreaFailed.Broadcast(Id, Reason);
}