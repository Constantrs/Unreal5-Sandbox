#include "SideScrollerMeshControlComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"

USideScrollerMeshControlComponent::USideScrollerMeshControlComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	bWantsInitializeComponent = true;
}

void USideScrollerMeshControlComponent::SetPrimaryMesh(UMeshComponent* Component)
{
	if (!IsValid(Component) || Component->GetOwner() != GetOwner() || bInitialized)
	{
		return;
	}
	PrimaryMesh = Component;
}

bool USideScrollerMeshControlComponent::SetMeshData(const FSideScrollerMeshData& Data, FString& OutError)
{
	OutError.Reset();
	if (!IsValid(PrimaryMesh))
	{
		OutError = TEXT("Assign a primary Mesh component before MeshData.");
		return false;
	}
	
	if (!Data.Validate(PrimaryMesh->IsA<USkeletalMeshComponent>(), OutError))
	{
		return false;
	}
	MeshData = Data;
	bHasData = true;
	return !HasBeenInitialized() || BuildMeshes(OutError);
}

void USideScrollerMeshControlComponent::InitializeComponent()
{
	Super::InitializeComponent();
	if (bHasData)
	{
		BuildMeshes(InitializationError);
	}
}

void USideScrollerMeshControlComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	ClearGeneratedMeshes();
	Super::EndPlay(Reason);
}

void USideScrollerMeshControlComponent::OnComponentDestroyed(bool bDestroyingHierarchy)
{
	ClearGeneratedMeshes();
	Super::OnComponentDestroyed(bDestroyingHierarchy);
}

UMeshComponent* USideScrollerMeshControlComponent::GetRootMeshComponent() const
{
	return IsValid(PrimaryMesh) ? PrimaryMesh.Get() : nullptr;
}

USkeletalMeshComponent* USideScrollerMeshControlComponent::GetRootSkeletalMeshComponent() const
{
	return Cast<USkeletalMeshComponent>(GetRootMeshComponent());
}

UStaticMeshComponent* USideScrollerMeshControlComponent::GetRootStaticMeshComponent() const
{
	return Cast<UStaticMeshComponent>(GetRootMeshComponent());
}

TArray<UMeshComponent*> USideScrollerMeshControlComponent::GetMeshComponents() const
{
	TArray<UMeshComponent*> Result;
	if (IsValid(PrimaryMesh))
	{
		Result.Add(PrimaryMesh);
	}
	for (const auto& Mesh : GeneratedMeshes)
	{
		if (IsValid(Mesh))
		{
			Result.Add(Mesh);
		}
	}
	return Result;
}

UMeshComponent* USideScrollerMeshControlComponent::FindMesh(FName AssetName) const
{
	const auto* Found = NamedMeshes.Find(AssetName);
	return Found && IsValid(*Found) ? Found->Get() : nullptr;
}

bool USideScrollerMeshControlComponent::BuildMeshes(FString& OutError)
{
	OutError.Reset();
    if (!IsValid(PrimaryMesh) || !PrimaryMesh->IsRegistered() || !MeshData.Validate(PrimaryMesh->IsA<USkeletalMeshComponent>(), OutError))
    {
	    InitializationError = OutError.IsEmpty() ? TEXT("A registered primary mesh is required.") : OutError; OutError = InitializationError; return false;
    }
    const bool bSkeletal = PrimaryMesh->IsA<USkeletalMeshComponent>();
    const int32 Count = bSkeletal ? MeshData.SkeletalMeshes.Num() : MeshData.StaticMeshes.Num();
    // Keep existing meshes intact if a requested part name collides with another owned object.
    for (int32 Index=1; Index<Count; ++Index)
    {
        FName Name = bSkeletal ? MeshData.SkeletalMeshes[Index].AssetName : MeshData.StaticMeshes[Index].AssetName;
        UObject* Existing = StaticFindObjectFast(UObject::StaticClass(), GetOwner(), Name);
        if (IsValid(Existing) && !GeneratedMeshes.ContainsByPredicate([Existing](const auto& Mesh)
        {
	        return Mesh.Get() == Existing;
        }))
        {
	        OutError = TEXT("A generated mesh name is already used on the owning Actor.");
        	InitializationError = OutError; return false;
        }
    }
    ClearGeneratedMeshes();
    if (bSkeletal)
    {
    	CastChecked<USkeletalMeshComponent>(PrimaryMesh)->SetSkeletalMeshAsset(MeshData.SkeletalMeshes[0].MeshAsset.Get());
    }
    else
    {
    	CastChecked<UStaticMeshComponent>(PrimaryMesh)->SetStaticMesh(MeshData.StaticMeshes[0].MeshAsset.Get());
    }
    PrimaryMesh->SetRelativeLocationAndRotation(MeshData.RelativeLocation, MeshData.RelativeRotation);
    NamedMeshes.Add(bSkeletal ? MeshData.SkeletalMeshes[0].AssetName : MeshData.StaticMeshes[0].AssetName, PrimaryMesh);
	
    if (Count > 1)
    {
    	if (auto* Leader = Cast<USkeletalMeshComponent>(PrimaryMesh))
    	{
    		Leader->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;	
    	}
    }
	
    for (int32 Index = 1; Index<Count; ++Index)
    {
        const FName LogicalName = bSkeletal ? MeshData.SkeletalMeshes[Index].AssetName : MeshData.StaticMeshes[Index].AssetName;
        // Destroyed objects can remain alive until GC; names used for lookup stay stable via NamedMeshes.
        const FName ObjectName = MakeUniqueObjectName(GetOwner(), bSkeletal ? USkeletalMeshComponent::StaticClass() : UStaticMeshComponent::StaticClass(), LogicalName);
        UMeshComponent* Part;
        if (bSkeletal)
        {
            auto* Skeletal = NewObject<USkeletalMeshComponent>(GetOwner(), ObjectName, RF_Transient);
            Skeletal->SetSkeletalMeshAsset(MeshData.SkeletalMeshes[Index].MeshAsset.Get());
            Skeletal->SetLeaderPoseComponent(CastChecked<USkeletalMeshComponent>(PrimaryMesh), true, false);
            Part = Skeletal;
        }
        else
        {
            auto* Static = NewObject<UStaticMeshComponent>(GetOwner(), ObjectName, RF_Transient);
            Static->SetStaticMesh(MeshData.StaticMeshes[Index].MeshAsset.Get());
            Part = Static;
        }
        GetOwner()->AddInstanceComponent(Part);
        GeneratedMeshes.Add(Part);
        NamedMeshes.Add(LogicalName, Part);
        Part->ComponentTags.Add(LogicalName);
        Part->SetupAttachment(PrimaryMesh);
        Part->SetRelativeTransform(FTransform::Identity);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        Part->RegisterComponent();
        if (!Part->IsRegistered())
        {
	        OutError = TEXT("Failed to register a generated mesh."); ClearGeneratedMeshes(); InitializationError = OutError;
        	return false;
        }
    }
    bInitialized = true;
    InitializationError.Reset();
    return true;
}

void USideScrollerMeshControlComponent::ClearGeneratedMeshes()
{
	for (auto& Mesh : GeneratedMeshes) if (IsValid(Mesh))
	{
		if (auto* Skeletal = Cast<USkeletalMeshComponent>(Mesh)) Skeletal->SetLeaderPoseComponent(nullptr);
		GetOwner()->RemoveInstanceComponent(Mesh);
		Mesh->DestroyComponent();
	}
	GeneratedMeshes.Reset(); NamedMeshes.Reset(); bInitialized = false;
}
