#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SideScrollerObjectTypes.h"
#include "SideScrollerObjectComponent.generated.h"

class ASideScrollerGameState;
struct FSideScrollerObjectSpawnRow;

UCLASS(ClassGroup = (SideScroller), meta = (BlueprintSpawnableComponent))
class SIDESCROLLERRUNTIME_API USideScrollerObjectComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    USideScrollerObjectComponent();

    UFUNCTION(BlueprintPure, Category = "SideScroller|Object")
    ESideScrollerCategory GetCategory() const { return Info.Category; }

    UFUNCTION(BlueprintCallable, Category = "SideScroller|Object")
    void SetCategory(ESideScrollerCategory InCategory);
    
    int32 GetID() const { return Info.Id; }
    
    int32 GetType() const { return Param.Type; }
    
    const FTransform& GetDefaultTransform() const { return DefaultTransform; }
    
    void SetSerializeInfo(const FSideScrollerObjectSpawnRow& SpawnRow);
    
    UFUNCTION(BlueprintPure, Category = "SideScroller|Object")
    FSideScrollerObjectParam GetObjectParam() const { return Param; }
    
    UFUNCTION(BlueprintCallable, Category = "SideScroller|Object")
    void SetObjectParam(const FSideScrollerObjectParam& InParam) { Param = InParam; }
    
    UFUNCTION(BlueprintPure, Category = "SideScroller|Object")
    ESideScrollerHorizontalDirection GetHorizontalDirection() const { return HorizontalDirection; }

    UFUNCTION(BlueprintCallable, Category = "SideScroller|Object")
    void SetHorizontalDirection(ESideScrollerHorizontalDirection InDirection) { HorizontalDirection = InDirection; }

    UFUNCTION(BlueprintPure, Category = "SideScroller|Object")
    float GetHorizontalDirectionValue() const;

    /** Allows explicit retry if a custom flow creates GameState after this component. */
    UFUNCTION(BlueprintCallable, Category = "SideScroller|Object")
    bool RegisterWithGameState();
    
protected:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SideScroller|Object", meta = (AllowPrivateAccess = "true"))
    FSideScrollerObjectInfo Info;
    
    UPROPERTY(Transient, VisibleInstanceOnly, BlueprintReadOnly, Category = "SideScroller|Object")
    FSideScrollerObjectParam Param;

    /** Original authored transform, independent of spawn collision adjustments and movement. */
    UPROPERTY(Transient, VisibleInstanceOnly, Category = "SideScroller|Spawn")
    FTransform DefaultTransform = FTransform::Identity;
    
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SideScroller|Object")
    ESideScrollerHorizontalDirection HorizontalDirection = ESideScrollerHorizontalDirection::Right;
    
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
    UPROPERTY(Transient)
    TWeakObjectPtr<ASideScrollerGameState> RegisteredGameState;
};
