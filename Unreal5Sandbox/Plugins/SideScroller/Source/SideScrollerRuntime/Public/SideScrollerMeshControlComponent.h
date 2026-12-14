#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SideScrollerMeshDataAsset.h"
#include "SideScrollerMeshControlComponent.generated.h"

class USkeletalMeshComponent;
class UStaticMeshComponent;

UCLASS(ClassGroup = (SideScroller), meta=(BlueprintSpawnableComponent))
class SIDESCROLLERRUNTIME_API USideScrollerMeshControlComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USideScrollerMeshControlComponent();
	
	void SetPrimaryMesh(UMeshComponent* Component);
	bool SetMeshData(const FSideScrollerMeshData& Data, FString& OutError);
	
	virtual void InitializeComponent() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override;

	UFUNCTION(BlueprintPure, Category="SideScroller|Mesh")
	UMeshComponent* GetRootMeshComponent() const;

	UFUNCTION(BlueprintPure, Category="SideScroller|Mesh")
	USkeletalMeshComponent* GetRootSkeletalMeshComponent() const;

	UFUNCTION(BlueprintPure, Category="SideScroller|Mesh")
	UStaticMeshComponent* GetRootStaticMeshComponent() const;

	UFUNCTION(BlueprintPure, Category="SideScroller|Mesh")
	TArray<UMeshComponent*> GetMeshComponents() const;

	UFUNCTION(BlueprintPure, Category="SideScroller|Mesh")
	UMeshComponent* FindMesh(FName AssetName) const;

	UFUNCTION(BlueprintPure, Category="SideScroller|Mesh")
	bool IsMeshInitialized() const { return bInitialized; }

	UFUNCTION(BlueprintPure, Category="SideScroller|Mesh")
	FString GetInitializationError() const { return InitializationError; }
private:
	bool BuildMeshes(FString& OutError);
	void ClearGeneratedMeshes();
	
	UPROPERTY(Transient)
	TObjectPtr<UMeshComponent> PrimaryMesh;

	UPROPERTY(Transient)
	FSideScrollerMeshData MeshData;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMeshComponent>> GeneratedMeshes;

	UPROPERTY(Transient)
	TMap<FName,TObjectPtr<UMeshComponent>> NamedMeshes;

	bool bHasData = false;
	bool bInitialized = false;
	FString InitializationError;
};
