#include "SideScrollerGameState.h"

#include "SideScrollerAreaConfigDataAsset.h"
#include "SideScrollerObject.h"
#include "SideScrollerSpawnable.h"
#include "SideScrollerObjectComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "SideScrollerMeshControlComponent.h"
#include "SideScrollerCheckpoint.h"
#include "SideScrollerAreaLoadSubsystem.h"

bool ASideScrollerGameState::RegisterCheckpoint(ASideScrollerCheckpoint* Point)
{
    if (!IsValid(Point) || Point->GetWorld() != GetWorld() || Point->AreaIndex < 0 || Point->CheckpointId < 0)
    {
        return false;
    }
    auto& Slot = Checkpoints.FindOrAdd(FIntPoint(Point->AreaIndex, Point->CheckpointId));
    if (Slot.IsValid() && Slot.Get() != Point)
    {
        return false;
    }
    Slot = Point;
    return true;
}

void ASideScrollerGameState::UnregisterCheckpoint(ASideScrollerCheckpoint* Point)
{
    if (Point)
    {
        const FIntPoint Key(Point->AreaIndex, Point->CheckpointId);
        const auto* Slot = Checkpoints.Find(Key);
        if (Slot && Slot->Get(true) == Point)
        {
            Checkpoints.Remove(Key);
        }
    }
}

ASideScrollerCheckpoint* ASideScrollerGameState::FindCheckpoint(int32 AreaIndex, int32 CheckpointId) const
{
    return Checkpoints.FindRef(FIntPoint(AreaIndex, CheckpointId)).Get();
}

bool ASideScrollerGameState::GetCheckpointTransform(int32 AreaIndex, int32 CheckpointId, FTransform& OutTransform) const
{
    const auto* Point = FindCheckpoint(AreaIndex, CheckpointId);
    if (!Point)
    {
        return false;
    }
    OutTransform = FTransform(FRotator(0, Point->GetActorRotation().Yaw, 0), Point->GetActorLocation());
    return true;
}

bool ASideScrollerGameState::SetCurrentCheckpoint(int32 AreaIndex, int32 CheckpointId)
{
    const auto* Areas = GetWorld()->GetSubsystem<USideScrollerAreaLoadSubsystem>();
    const auto* Config = Areas ? Areas->GetConfiguration() : nullptr;
    const auto* Area = Config ? Config->FindArea(AreaIndex) : nullptr;
    if (!Area || Area->FindCheckpointIndex(CheckpointId) == INDEX_NONE || !FindCheckpoint(AreaIndex, CheckpointId))
    {
        return false;
    }
    CurrentCheckpoint = FIntPoint(AreaIndex, CheckpointId);
    return true;
}

bool ASideScrollerGameState::InitializeStageObjects(FSideScrollerStageLoadResult&& Assets, const USideScrollerAreaConfigDataAsset& Config, FString& OutError)
{
    OutError.Reset();
    TMap<int32, FSideScrollerAreaSpawnList> Index;
    for (const auto& Area : Config.Areas)
    {
        Index.Add(Area.AreaIndex);
    }
    for (const auto& Row : Assets.SpawnRows)
    {
        auto* List = Index.Find(Row.ObjectParam.AreaIndex);
        if (!List || !Row.Transform.IsValid())
        {
            OutError = FString::Printf(TEXT("Object %d in area %d has an unknown AreaIndex or invalid Transform."), Row.ObjectInfo.Id, Row.ObjectParam.AreaIndex);
            return false;
        }
        List->Rows.Add(Row);
    }
    Assets.SpawnRows.Empty();
    StageAssets = MoveTemp(Assets);
    SpawnIndex = MoveTemp(Index);
    return true;
}

bool ASideScrollerGameState::ActivateArea(int32 AreaIndex, FString& OutError)
{
    OutError.Reset();
    const auto* List = SpawnIndex.Find(AreaIndex);
    if (!List || bSwitchingAreas)
    {
        OutError = TEXT("Invalid or reentrant area activation.");
        return false;
    }
    if (CurrentAreaIndex == AreaIndex)
    {
        return true;
    }
    bSwitchingAreas = true;
    bool bSuccess = true;
    for (const auto& Row : List->Rows)
    {
        if (!SpawnObject(Row, StageAssets, OutError) || bClearRequested)
        {
            DestroyAreaObjects(AreaIndex);
            bSuccess = false;
            break;
        }
    }
    if (bSuccess)
    {
        DeactivateArea();
        CurrentAreaIndex = AreaIndex;
    }
    bSwitchingAreas = false;
    if (bClearRequested)
    {
        ClearStageObjects();
        return false;
    }
    return bSuccess;
}

void ASideScrollerGameState::DeactivateArea()
{
    if (CurrentAreaIndex != INDEX_NONE)
    {
        const int32 OldArea = CurrentAreaIndex;
        CurrentAreaIndex = INDEX_NONE;
        DestroyAreaObjects(OldArea);
    }
}

void ASideScrollerGameState::ClearStageObjects()
{
    if (bSwitchingAreas)
    {
        bClearRequested = true;
        return;
    }
    bClearRequested = false;
    DeactivateArea();
    CurrentCheckpoint = FIntPoint(INDEX_NONE, INDEX_NONE);
    SpawnIndex.Reset();
    StageAssets = FSideScrollerStageLoadResult();
}


AActor* ASideScrollerGameState::SpawnObject(const FSideScrollerObjectSpawnRow& Row,
    const FSideScrollerStageLoadResult& Assets, FString& OutError)
{
    OutError.Reset();
    if (!HasAuthority() || !GetWorld() || GetWorld()->bIsTearingDown)
    {
        OutError = TEXT("Object spawning requires an authoritative, live World.");
        return nullptr;
    }
    AActor* PartialActor = nullptr;
    auto Fail = [&OutError, &PartialActor](const FString& Reason)
    {
        OutError = Reason;
        if (IsValid(PartialActor))
        {
            PartialActor->Destroy();
        }
    };
    UClass* SpawnClass = nullptr;
    const FSideScrollerMeshData* MeshData = nullptr;
    if (Row.ObjectInfo.Category == ESideScrollerCategory::EM)
    {
        if (const FSideScrollerLoadedEnemy* Loaded = Assets.Enemies.Find(Row.ObjectInfo.Id))
        {
            SpawnClass = Loaded->Class;
            MeshData = &Loaded->MeshData;
        }
    }
    else if (Row.ObjectInfo.Category == ESideScrollerCategory::GMK)
    {
        if (const FSideScrollerLoadedGimmick* Loaded = Assets.Gimmicks.Find(Row.ObjectInfo.Id))
        {
            SpawnClass = Loaded->Class;
            MeshData = &Loaded->MeshData;
        }
    }
    else if (Row.ObjectInfo.Category == ESideScrollerCategory::TGR)
    {
        if (const FSideScrollerLoadedTrigger* Loaded = Assets.Triggers.Find(Row.ObjectInfo.Id))
        {
            SpawnClass = Loaded->Class;
        }
    }
    const bool bTrigger = Row.ObjectInfo.Category == ESideScrollerCategory::TGR;
    if (!IsValid(SpawnClass) || !SpawnClass->IsChildOf(AActor::StaticClass()) ||
         SpawnClass->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists) ||
         !SpawnClass->ImplementsInterface(USideScrollerObject::StaticClass()) ||
         !SpawnClass->ImplementsInterface(USideScrollerSpawnable::StaticClass()) ||
         !Row.Transform.IsValid() || (!bTrigger && !MeshData))
    {
        Fail(TEXT("Spawn row has no loaded object configuration."));
        return nullptr;
    }
    AActor* Actor = GetWorld()->SpawnActorDeferred<AActor>(SpawnClass, Row.Transform, nullptr, nullptr,
        bTrigger ? ESpawnActorCollisionHandlingMethod::AlwaysSpawn : ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding);
    if (!Actor)
    {
        Fail(FString::Printf(TEXT("Cannot spawn Category=%d Id=%d (check spawn collision)."), static_cast<int32>(Row.ObjectInfo.Category), Row.ObjectInfo.Id));
        return nullptr;
    }
    PartialActor = Actor;
    USideScrollerObjectComponent* Object = Actor->FindComponentByClass<USideScrollerObjectComponent>();
    if (!Object)
    {
        Fail(TEXT("Spawned object requires SideScrollerObjectComponent."));
        return nullptr;
    }
    ISideScrollerSpawnable::Execute_SetSerializeInfo(Actor, Row);
    if (!IsValid(Actor) || Actor->IsActorBeingDestroyed() || !IsValid(Object) ||
        Object->GetCategory() != Row.ObjectInfo.Category || Object->GetID() != Row.ObjectInfo.Id ||
        Object->GetType() != Row.ObjectParam.Type || !Object->GetDefaultTransform().Equals(Row.Transform))
    {
        Fail(TEXT("SetSerializeInfo must initialize the native ObjectComponent before FinishSpawning."));
        return nullptr;
    }
    if (MeshData)
    {
        auto* Meshes = ISideScrollerObject::Execute_GetSideScrollerMeshControlComponent(Actor);
        FString Error;
        if (!Meshes || Meshes->GetRootMeshComponent() != ISideScrollerObject::Execute_GetRootMeshComponent(Actor))
        {
            Fail(TEXT("Object requires MeshControlComponent with the same primary mesh as GetRootMeshComponent."));
            return nullptr;
        }
        if (!Meshes->SetMeshData(*MeshData, Error))
        {
            Fail(Error);
            return nullptr;
        }
    }
    Actor->FinishSpawning(Row.Transform);
    Object = Actor->FindComponentByClass<USideScrollerObjectComponent>();
    if (!IsValid(Actor) || Actor->IsActorBeingDestroyed() || !Object ||
        ISideScrollerSpawnable::Execute_GetCategory(Actor) != Row.ObjectInfo.Category)
    {
        Fail(TEXT("Object initialization failed: verify category and ObjectComponent."));
        return nullptr;
    }
    if (!bTrigger)
    {
        const auto* Meshes = ISideScrollerObject::Execute_GetSideScrollerMeshControlComponent(Actor);
        if (!Meshes || !Meshes->IsMeshInitialized())
        {
            Fail(Meshes ? Meshes->GetInitializationError() : TEXT("Object mesh initialization failed."));
            return nullptr;
        }
    }
    if (!Object->RegisterWithGameState())
    {
        Fail(TEXT("Object registration failed: verify GameState."));
        return nullptr;
    }
    SpawnedObjectsByArea.FindOrAdd(Row.ObjectParam.AreaIndex).Objects.Add(Actor);
    return Actor;
}

void ASideScrollerGameState::DestroyAreaObjects(int32 AreaIndex)
{
    FSideScrollerObjectList List;
    if (!SpawnedObjectsByArea.RemoveAndCopyValue(AreaIndex, List))
    {
        return;
    }
    for (const auto& Entry : List.Objects)
    {
        if (AActor* Actor = Entry.Get())
        {
            Actor->Destroy();
        }
    }
    PruneInvalidObjects();
}

TArray<AActor*> ASideScrollerGameState::GetObjectsInArea(int32 AreaIndex)
{
    TArray<AActor*> Result;
    if (FSideScrollerObjectList* List = SpawnedObjectsByArea.Find(AreaIndex))
    {
        List->Objects.RemoveAll([](const auto& Entry)
        {
            return !Entry.IsValid();
        });
        for (const auto& Entry : List->Objects)
        {
            Result.Add(Entry.Get());
        }
    }
    return Result;
}

bool ASideScrollerGameState::RegisterObject(AActor* Object)
{
    if (!IsValid(Object) || Object->IsActorBeingDestroyed() || Object->GetWorld() != GetWorld() ||
    !Object->GetClass()->ImplementsInterface(USideScrollerObject::StaticClass()) ||
    !Object->GetClass()->ImplementsInterface(USideScrollerSpawnable::StaticClass()))
    {
        return false;
    }

    const ESideScrollerCategory Category = ISideScrollerSpawnable::Execute_GetCategory(Object);
    // Also removes any old category entry when re-registering an object.
    UnregisterObject(Object);
    ObjectsByCategory.FindOrAdd(Category).Objects.Add(Object);
    return true;
}

void ASideScrollerGameState::UnregisterObject(AActor* Object)
{
    for (auto It = ObjectsByCategory.CreateIterator(); It; ++It)
    {
        It.Value().Objects.RemoveAll([Object](const TWeakObjectPtr<AActor>& Entry)
        {
            return !Entry.IsValid() || Entry.Get() == Object;
        });
        if (It.Value().Objects.IsEmpty())
        {
            It.RemoveCurrent();
        }
    }
}

TArray<AActor*> ASideScrollerGameState::GetObjectsByCategory(ESideScrollerCategory Category)
{
    PruneInvalidObjects();
    TArray<AActor*> Result;
    if (const FSideScrollerObjectList* List = ObjectsByCategory.Find(Category))
    {
        for (const TWeakObjectPtr<AActor>& Entry : List->Objects)
        {
            if (AActor* Object = Entry.Get())
            {
                Result.Add(Object);
            }
        }
    }
    return Result;
}

void ASideScrollerGameState::PruneInvalidObjects()
{
    UnregisterObject(nullptr);
}


