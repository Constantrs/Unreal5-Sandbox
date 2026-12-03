#include "SideScrollerGameState.h"

#include "SideScrollerObject.h"
#include "SideScrollerObjectComponent.h"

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
        if (IsValid(PartialActor)) PartialActor->Destroy();
    };
    const bool bTrigger = Row.ObjectInfo.Category == ESideScrollerCategory::TGR;
    UClass* SpawnClass = nullptr;
    USkeletalMesh* ExpectedMesh = nullptr;
    FVector MeshRelativeLocation = FVector::ZeroVector;
    FRotator MeshRelativeRotation = FRotator::ZeroRotator;
    if (bTrigger)
    {
        if (const FSideScrollerLoadedTrigger* Loaded = Assets.Triggers.Find(Row.ObjectInfo.Id)) SpawnClass = Loaded->Class;
    }
    else if (Row.ObjectInfo.Category == ESideScrollerCategory::EM)
    {
        if (const FSideScrollerLoadedEnemy* Loaded = Assets.Enemies.Find(Row.ObjectInfo.Id))
        {
            SpawnClass = Loaded->Class;
            ExpectedMesh = Loaded->MeshData.SkeletalMesh.Get();
            MeshRelativeLocation = Loaded->MeshData.RelativeLocation;
            MeshRelativeRotation = Loaded->MeshData.RelativeRotation;
        }
    }
    if (!IsValid(SpawnClass) || !SpawnClass->IsChildOf(AActor::StaticClass()) ||
        SpawnClass->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists) ||
        !SpawnClass->ImplementsInterface(USideScrollerObject::StaticClass()) || !Row.Transform.IsValid() || (!bTrigger && !ExpectedMesh))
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
    if (!Object) { Fail(TEXT("Spawned object requires SideScrollerObjectComponent.")); return nullptr; }
    Object->SetCategory(Row.ObjectInfo.Category);
    Object->SetObjectParam(Row.ObjectParam);
    if (!bTrigger) Object->SetRootMeshAsset(ExpectedMesh, MeshRelativeLocation, MeshRelativeRotation);
    Actor->FinishSpawning(Row.Transform);
    Object = Actor->FindComponentByClass<USideScrollerObjectComponent>();
    if (!IsValid(Actor) || Actor->IsActorBeingDestroyed() || !Object ||
        ISideScrollerObject::Execute_GetCategory(Actor) != Row.ObjectInfo.Category)
    {
        Fail(TEXT("Object initialization failed: verify category and ObjectComponent."));
        return nullptr;
    }
    if (!bTrigger)
    {
        USkeletalMeshComponent* Mesh = ISideScrollerObject::Execute_GetRootSkeletalMeshComponent(Actor);
        if (!Mesh || Mesh->GetOwner() != Actor || Mesh->GetSkeletalMeshAsset() != ExpectedMesh)
        {
            Fail(TEXT("Enemy initialization failed: verify root mesh."));
            return nullptr;
        }
    }
    if (!Object->RegisterWithGameState()) { Fail(TEXT("Object registration failed: verify GameState.")); return nullptr; }
    SpawnedObjectsByArea.FindOrAdd(Row.ObjectParam.AreaIndex).Objects.Add(Actor);
    return Actor;
}

void ASideScrollerGameState::DestroyAreaObjects(int32 AreaIndex)
{
    FSideScrollerObjectList List;
    if (!SpawnedObjectsByArea.RemoveAndCopyValue(AreaIndex, List)) return;
    for (const auto& Entry : List.Objects) if (AActor* Actor = Entry.Get()) Actor->Destroy();
    PruneInvalidObjects();
}

TArray<AActor*> ASideScrollerGameState::GetObjectsInArea(int32 AreaIndex)
{
    TArray<AActor*> Result;
    if (FSideScrollerObjectList* List = SpawnedObjectsByArea.Find(AreaIndex))
    {
        List->Objects.RemoveAll([](const auto& Entry) { return !Entry.IsValid(); });
        for (const auto& Entry : List->Objects) Result.Add(Entry.Get());
    }
    return Result;
}

bool ASideScrollerGameState::RegisterObject(AActor* Object)
{
    if (!IsValid(Object) || Object->IsActorBeingDestroyed() || Object->GetWorld() != GetWorld() ||
        !Object->GetClass()->ImplementsInterface(USideScrollerObject::StaticClass())) return false;

    const ESideScrollerCategory Category = ISideScrollerObject::Execute_GetCategory(Object);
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
        if (It.Value().Objects.IsEmpty()) It.RemoveCurrent();
    }
}

void ASideScrollerGameState::PruneInvalidObjects()
{
    UnregisterObject(nullptr);
}

TArray<AActor*> ASideScrollerGameState::GetObjectsByCategory(ESideScrollerCategory Category)
{
    PruneInvalidObjects();
    TArray<AActor*> Result;
    if (const FSideScrollerObjectList* List = ObjectsByCategory.Find(Category))
    {
        for (const TWeakObjectPtr<AActor>& Entry : List->Objects)
        {
            if (AActor* Object = Entry.Get()) Result.Add(Object);
        }
    }
    return Result;
}
