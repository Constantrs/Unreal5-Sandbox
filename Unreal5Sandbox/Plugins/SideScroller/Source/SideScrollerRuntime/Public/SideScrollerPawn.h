#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "SideScrollerObject.h"
#include "SideScrollerSpawnable.h"
#include "SideScrollerPawn.generated.h"

class UCapsuleComponent;
class UMeshComponent;
class USideScrollerMeshControlComponent;
class USideScrollerObjectComponent;

UCLASS(Blueprintable, ClassGroup = (SideScroller))
class SIDESCROLLERRUNTIME_API ASideScrollerPawn : public APawn, public ISideScrollerSpawnable, public ISideScrollerObject
{
    GENERATED_BODY()

public:
    ASideScrollerPawn();
    
    virtual ESideScrollerCategory GetCategory_Implementation() const override;
    virtual int32 GetID_Implementation() const override;
    virtual int32 GetType_Implementation() const override;
    virtual FTransform GetDefaultTransform_Implementation() const override;
    virtual void SetSerializeInfo_Implementation(const FSideScrollerObjectSpawnRow& SpawnRow) override;
    
    virtual USideScrollerObjectComponent* GetObjectComponent_Implementation() const override;
    virtual USideScrollerMeshControlComponent* GetSideScrollerMeshControlComponent_Implementation() const override;
    virtual ESideScrollerHorizontalDirection GetHorizontalDirection_Implementation() const override;
    virtual float GetHorizontalDirectionValue_Implementation() const override;

    virtual UMeshComponent* GetRootMeshComponent_Implementation() const override;
    
    virtual void PostInitializeComponents() override;

protected:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SideScroller|Components")
    TObjectPtr<UCapsuleComponent> CapsuleComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SideScroller|Components")
    TObjectPtr<USideScrollerMeshControlComponent> MeshControlComponent;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "SideScroller|Components")
    TObjectPtr<USideScrollerObjectComponent> ObjectComponent;
};
