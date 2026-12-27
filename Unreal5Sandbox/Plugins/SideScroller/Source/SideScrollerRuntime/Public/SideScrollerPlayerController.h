// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "SideScrollerPlayerController.generated.h"

class ASideScrollerFollowCamera;
class UEnhancedInputLocalPlayerSubsystem;
class UInputAction;
class UInputMappingContext;
struct FInputActionValue;

UCLASS(Blueprintable, ClassGroup = (SideScroller))
class SIDESCROLLERRUNTIME_API ASideScrollerPlayerController : public APlayerController
{
	GENERATED_BODY()
public:
	ASideScrollerPlayerController();

	UFUNCTION(BlueprintPure, Category = "SideScroller|Camera")
	ASideScrollerFollowCamera* GetFollowCamera() const { return FollowCamera; }

	UFUNCTION(BlueprintCallable, Category = "SideScroller|Camera")
	void ReturnToFollowCamera(float BlendTime = 0.f);

	UFUNCTION(BlueprintCallable, Category = "SideScroller|Camera")
	void ResetFollowCamera();

protected:
	virtual void SetupInputComponent() override;
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "SideScroller|Camera")
	TSubclassOf<ASideScrollerFollowCamera> FollowCameraClass;

	/** Leave both input properties unset to use the native keyboard and gamepad mappings. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "SideScroller|Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "SideScroller|Input")
	TObjectPtr<UInputAction> MoveAction;

private:
	void CreateDefaultMappings();
	void AddMovementContext();
	void RemoveMovementContext();
	void HandleMove(const FInputActionValue& Value);

	UPROPERTY(Transient)
	TObjectPtr<ASideScrollerFollowCamera> FollowCamera;

	TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> AddedContextOwner;
};
