#include "SideScrollerAreaLoadSubsystem.h"

#include "Engine/LevelStreaming.h"
#include "Engine/World.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Kismet/GameplayStatics.h"
#include "SideScrollerGameState.h"

bool USideScrollerAreaLoadSubsystem::DoesSupportWorldType(EWorldType::Type Type) const
{
    return Type == EWorldType::Game || Type == EWorldType::PIE;
}

void USideScrollerAreaLoadSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Collection.InitializeDependency<USideScrollerAssetLoadSubsystem>();
}

bool USideScrollerAreaLoadSubsystem::StartStreaming(USideScrollerAreaConfigDataAsset* Config,
    const FSideScrollerStageConfig& Stage, FString& OutError)
{
    OutError.Reset();
    if (bRunning || bUpdating || bEndingPlay || !Config || !GetWorld() || !GetWorld()->GetGameState<ASideScrollerGameState>())
    {
        OutError = TEXT("Area streaming requires a live World, SideScrollerGameState and config, with no active session.");
        return false;
    }
    if (!Config->Validate(OutError))
    {
        return false;
    }
    TMap<int32, FSideScrollerAreaRuntime> NewAreas;
    for (const auto& Entry : Config->Areas)
    {
        ULevelStreaming* Streaming = UGameplayStatics::GetStreamingLevel(this, FName(*Entry.Level.ToSoftObjectPath().GetLongPackageName()));
        if (!Streaming || Streaming->ShouldBeAlwaysLoaded() || Streaming->ShouldBeLoaded() || Streaming->GetShouldBeVisibleFlag() ||
            Streaming->IsLevelLoaded())
        {
            OutError = FString::Printf(TEXT("Area %d requires an existing, initially unloaded Blueprint sublevel: %s"),
                Entry.AreaIndex, *Entry.Level.ToString());
            return false;
        }
        auto& Runtime = NewAreas.Add(Entry.AreaIndex);
        Runtime.Config = Entry;
        Runtime.Streaming = Streaming;
    }
    Configuration = Config;
    SharedStageConfig = Stage;
    const int32 Version = ++SessionVersion;
    bSpawnIndexReady = Stage.ObjectSpawnTable.IsNull();
    Areas = MoveTemp(NewAreas);
    bRunning = true;
    bStopRequested = false;
    PendingAreaIndex = Config->InitialAreaIndex;
    SetCurrentArea(INDEX_NONE);
    if (!bSpawnIndexReady)
    {
        StageTableHandle = UAssetManager::Get().GetStreamableManager().RequestAsyncLoad(Stage.ObjectSpawnTable.ToSoftObjectPath(),
            FStreamableDelegate::CreateWeakLambda(this, [this, Version] { BuildSpawnIndex(Version); }));
        if (!StageTableHandle)
        {
            OutError = TEXT("Cannot request the shared stage spawn table.");
            StopStreaming();
            return false;
        }
    }
    GetWorld()->GetTimerManager().SetTimer(UpdateTimer, this, &USideScrollerAreaLoadSubsystem::UpdateStreaming, 0.05f, true);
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
    if (CurrentAreaIndex != INDEX_NONE && !Areas[CurrentAreaIndex].Config.AdjacentAreas.Contains(AreaIndex))
    {
        return false;
    }
    if (Areas[AreaIndex].State == ESideScrollerAreaState::Failed)
    {
        return false;
    }
    PendingAreaIndex = AreaIndex;
    return true;
}

void USideScrollerAreaLoadSubsystem::BeginAreaLoad(FSideScrollerAreaRuntime& Area)
{
    Area.State = ESideScrollerAreaState::Loading;
    Area.StartedAt = FPlatformTime::Seconds();
    Area.Streaming->bShouldBlockOnLoad = false;
    Area.Streaming->SetShouldBeVisible(false);
    Area.Streaming->SetShouldBeLoaded(true);
    const auto* Entries = SpawnIndex.Find(Area.Config.AreaIndex);
    if (Entries && !Entries->Rows.IsEmpty())
    {
        Area.AssetRequestId = GetWorld()->GetSubsystem<USideScrollerAssetLoadSubsystem>()->LoadAreaObjectAssets(SharedStageConfig, Entries->Rows);
        if (!Area.AssetRequestId)
        {
            FailArea(Area, TEXT("Could not request area object resources."));
        }
    }
}

void USideScrollerAreaLoadSubsystem::BeginAreaUnload(FSideScrollerAreaRuntime& Area)
{
    Area.State = ESideScrollerAreaState::Unloading;
    if (auto* State = GetWorld()->GetGameState<ASideScrollerGameState>())
    {
        State->DestroyAreaObjects(Area.Config.AreaIndex);
    }
    Area.Streaming->SetShouldBeVisible(false);
    Area.Streaming->bShouldBlockOnUnload = false;
    Area.Streaming->SetShouldBeLoaded(false);
}

void USideScrollerAreaLoadSubsystem::FinishAreaUnload(FSideScrollerAreaRuntime& Area)
{
    if (auto* Loader = GetWorld()->GetSubsystem<USideScrollerAssetLoadSubsystem>()) Loader->ReleaseBatch(Area.AssetRequestId);
    Area.AssetRequestId = 0;
    Area.State = Area.Error.IsEmpty() ? ESideScrollerAreaState::Unloaded : ESideScrollerAreaState::Failed;
}

bool USideScrollerAreaLoadSubsystem::SpawnAreaObjects(FSideScrollerAreaRuntime& Area, FString& OutError)
{
    OutError.Reset();
    if (!Area.AssetRequestId) return true;
    auto* Loader = GetWorld()->GetSubsystem<USideScrollerAssetLoadSubsystem>();
    if (!Loader || !Loader->CopyLoadedResult(Area.AssetRequestId, SpawningAssets))
    {
        OutError = TEXT("Area assets were released before activation.");
        return false;
    }
    auto* State = GetWorld()->GetGameState<ASideScrollerGameState>();
    if (!State) { SpawningAssets = {}; OutError = TEXT("SideScrollerGameState is required."); return false; }
    for (auto Row : SpawningAssets.SpawnRows)
    {
        Row.ObjectParam.AreaIndex = Area.Config.AreaIndex;
        if (!State->SpawnObject(Row, SpawningAssets, OutError) || bStopRequested || bEndingPlay)
        {
            State->DestroyAreaObjects(Area.Config.AreaIndex);
            SpawningAssets = {};
            return false;
        }
    }
    SpawningAssets = {};
    return true;
}

void USideScrollerAreaLoadSubsystem::SetCurrentArea(int32 AreaIndex)
{
    CurrentAreaIndex = AreaIndex;
    if (auto* State = GetWorld()->GetGameState<ASideScrollerGameState>())
    {
        State->CurrentAreaIndex = AreaIndex;
    }
}

void USideScrollerAreaLoadSubsystem::FailArea(FSideScrollerAreaRuntime& Area, const FString& Reason)
{
    const FString Error = Reason;
    const int32 Id = Area.Config.AreaIndex;
    Area.Error = Error;
    if (PendingAreaIndex == Id)
    {
        PendingAreaIndex = INDEX_NONE;
    }
    if (CurrentAreaIndex == Id)
    {
        SetCurrentArea(INDEX_NONE);
    }
    BeginAreaUnload(Area);
    OnAreaFailed.Broadcast(Id, Error);
}

void USideScrollerAreaLoadSubsystem::UpdateStreaming()
{
    if (!bRunning || bUpdating || bEndingPlay)
    {
        return;
    }
    bUpdating = true;
    const double Now = FPlatformTime::Seconds();
    TSet<int32> Required;
    auto AddRequired = [this, &Required](int32 Id)
    {
        if (const auto* Area = Areas.Find(Id))
        {
            Required.Add(Id);
            for (int32 Neighbor : Area->Config.AdjacentAreas)
            {
                Required.Add(Neighbor);
            }
        }
    };
    // Keep the old safe neighborhood until a transition actually succeeds.
    AddRequired(CurrentAreaIndex);
    AddRequired(PendingAreaIndex);
    auto* Loader = GetWorld()->GetSubsystem<USideScrollerAssetLoadSubsystem>();
    for (auto& Pair : Areas)
    {
        if (bStopRequested)
        {
            break;
        }
        auto& Area = Pair.Value;
        if (Required.Contains(Pair.Key))
        {
            Area.UnwantedSince = -1;
            if (Area.State == ESideScrollerAreaState::Unloaded)
            {
                BeginAreaLoad(Area);
            }
        }
        else if (Area.State != ESideScrollerAreaState::Unloaded && Area.State != ESideScrollerAreaState::Unloading &&
            Area.State != ESideScrollerAreaState::Failed)
        {
            if (Area.UnwantedSince < 0)
            {
                Area.UnwantedSince = Now;
            }
            if (Now - Area.UnwantedSince >= Configuration->UnloadDelay)
            {
                BeginAreaUnload(Area);
            }
        }
        if (bStopRequested)
        {
            break;
        }
        const ELevelStreamingState StreamState = Area.Streaming->GetLevelStreamingState();
        if (Area.State == ESideScrollerAreaState::Unloading)
        {
            if (StreamState == ELevelStreamingState::Unloaded || StreamState == ELevelStreamingState::Removed ||
                StreamState == ELevelStreamingState::FailedToLoad)
            {
                FinishAreaUnload(Area);
            }
            continue;
        }
        if (Area.State == ESideScrollerAreaState::Unloaded || Area.State == ESideScrollerAreaState::Failed)
        {
            continue;
        }
        
        if (StreamState == ELevelStreamingState::FailedToLoad)
        {
            FailArea(Area, TEXT("Sublevel failed to load."));
            continue;
        }
        const auto AssetState = Area.AssetRequestId ? (Loader ? Loader->GetLoadState(Area.AssetRequestId) : ESideScrollerAssetLoadState::Unknown)
            : ESideScrollerAssetLoadState::Ready;
        if (AssetState == ESideScrollerAssetLoadState::Failed || AssetState == ESideScrollerAssetLoadState::Cancelled ||
            AssetState == ESideScrollerAssetLoadState::Unknown)
        {
            FailArea(Area, Loader ? Loader->GetLoadError(Area.AssetRequestId) : TEXT("Asset loader is unavailable."));
            continue;
        }
        const bool bAssetsReady = AssetState == ESideScrollerAssetLoadState::Ready;
        if (Area.State == ESideScrollerAreaState::Loading && Area.Streaming->IsLevelLoaded() && bAssetsReady)
        {
            Area.State = ESideScrollerAreaState::Preloaded;   
        }
        if (Pair.Key == PendingAreaIndex && Area.State == ESideScrollerAreaState::Preloaded)
        {
            Area.State = ESideScrollerAreaState::Activating;
            Area.StartedAt = Now;
            Area.Streaming->SetShouldBeVisible(true);
        }
        if (Area.State == ESideScrollerAreaState::Activating && Area.Streaming->IsLevelVisible() && bAssetsReady)
        {
            FString Error;
            if (!SpawnAreaObjects(Area, Error))
            {
                if (!bStopRequested && !bEndingPlay)
                {
                    FailArea(Area, Error);
                }
            }
            else if (!bStopRequested)
            {
                Area.State = ESideScrollerAreaState::Active;
                SetCurrentArea(Pair.Key);
                PendingAreaIndex = INDEX_NONE;
                OnCurrentAreaChanged.Broadcast(Pair.Key);
            }
        }
        // Returning to an already-active adjacent area does not respawn its objects.
        else if (Pair.Key == PendingAreaIndex && Area.State == ESideScrollerAreaState::Active)
        {
            SetCurrentArea(Pair.Key);
            PendingAreaIndex = INDEX_NONE;
            OnCurrentAreaChanged.Broadcast(Pair.Key);
        }
        if ((Area.State == ESideScrollerAreaState::Loading || Area.State == ESideScrollerAreaState::Activating) &&
            Now - Area.StartedAt > Configuration->LoadTimeout)
        {
            FailArea(Area, TEXT("Area loading/activation timed out."));
        }
        if (bStopRequested)
        {
            break;
        }
    }
    bUpdating = false;
    if (bStopRequested)
    {
        StopStreaming();
    }
}

void USideScrollerAreaLoadSubsystem::BuildSpawnIndex(int32 Version)
{
    if (!bRunning || bEndingPlay || Version != SessionVersion)
    {
        return;
    }
    StageSpawnTable = SharedStageConfig.ObjectSpawnTable.Get();
    auto Fail = [this](const FString& Reason)
    {
        bUpdating = true;
        FailArea(Areas[Configuration->InitialAreaIndex], Reason);
        bUpdating = false;
        StopStreaming();
    };
    if (!StageSpawnTable || StageSpawnTable->GetRowStruct() != FSideScrollerObjectSpawnRow::StaticStruct())
    {
        Fail(TEXT("Shared ObjectSpawnTable must use SideScrollerObjectSpawnRow."));
        return;
    }
    auto Names = StageSpawnTable->GetRowNames();
    Names.Sort(FNameLexicalLess());
    for (const FName Name : Names)
    {
        const auto* Row = StageSpawnTable->FindRow<FSideScrollerObjectSpawnRow>(Name, TEXT("Stage area index"));
        if (!Row || (Row->ObjectInfo.Category != ESideScrollerCategory::EM && Row->ObjectInfo.Category != ESideScrollerCategory::GMK && Row->ObjectInfo.Category != ESideScrollerCategory::TGR))
        {
            continue;
        }
        if (!Areas.Contains(Row->ObjectParam.AreaIndex) || !Row->Transform.IsValid())
        {
            Fail(FString::Printf(TEXT("Spawn row %s has an unknown AreaIndex or invalid Transform."), *Name.ToString()));
            return;
        }
        SpawnIndex.FindOrAdd(Row->ObjectParam.AreaIndex).Rows.Add(*Row);
    }
    bSpawnIndexReady = true;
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

int32 USideScrollerAreaLoadSubsystem::GetAreaAssetRequestId(int32 Id) const
{
    const auto* Area = Areas.Find(Id);
    return Area ? Area->AssetRequestId : 0;
}

float USideScrollerAreaLoadSubsystem::GetInitialLoadProgress() const
{
    if (!bRunning || !Configuration)
    {
        return 0;
    }
    if (CurrentAreaIndex != INDEX_NONE)
    {
        return 1;
    }
    if (!bSpawnIndexReady)
    {
        return StageTableHandle ? 0.1f * StageTableHandle->GetProgress() : 0;
    }
    const auto* Area = Areas.Find(Configuration->InitialAreaIndex);
    if (!Area)
    {
        return 0;
    }
    const auto* Loader = GetWorld()->GetSubsystem<USideScrollerAssetLoadSubsystem>();
    const float Assets = Area->AssetRequestId ? (Loader ? Loader->GetLoadProgress(Area->AssetRequestId) : 0) : 1;
    const float Map = Area->Streaming->IsLevelVisible() ? 1 : (Area->Streaming->IsLevelLoaded() ? 0.8f : 0);
    return FMath::Clamp(0.5f * Assets + 0.5f * Map, 0.0f, 0.99f);
}

void USideScrollerAreaLoadSubsystem::StopStreaming()
{
    if (bUpdating)
    {
        bStopRequested = true;
        return;
    }
    const bool bWasRunning = bRunning;
    bUpdating = true;
    bRunning = false;
    if (GetWorld())
    {
        GetWorld()->GetTimerManager().ClearTimer(UpdateTimer);
        for (auto& Pair : Areas)
        {
            BeginAreaUnload(Pair.Value);
            FinishAreaUnload(Pair.Value);
        }
        SetCurrentArea(INDEX_NONE);
    }
    ++SessionVersion;
    if (StageTableHandle)
    {
        if (!StageTableHandle->HasLoadCompleted())
        {
            StageTableHandle->CancelHandle();
        }
        else
        {
            StageTableHandle->ReleaseHandle();
        }
        StageTableHandle.Reset();
    }
    StageSpawnTable = nullptr;
    SpawnIndex.Reset();
    SharedStageConfig = {};
    bSpawnIndexReady = false;
    Areas.Reset();
    Configuration = nullptr;
    SpawningAssets = {};
    PendingAreaIndex = INDEX_NONE;
    bRunning = false;
    bStopRequested = false;
    bUpdating = false;
    if (bWasRunning && !bEndingPlay)
    {
        OnStreamingStopped.Broadcast();
    }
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