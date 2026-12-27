#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraActor.h"
#include "SideScrollerFollowCamera.generated.h"

UCLASS(Blueprintable, ClassGroup = (SideScroller))
class SIDESCROLLERRUNTIME_API ASideScrollerFollowCamera : public ACameraActor
{
	GENERATED_BODY()
    
public:
    ASideScrollerFollowCamera(const FObjectInitializer& ObjectInitializer);

    virtual void Tick(float DeltaSeconds) override;

    UFUNCTION(BlueprintCallable, Category = "SideScroller|Camera")
    void SetFollowTarget(AActor* Target);

    UFUNCTION(BlueprintPure, Category = "SideScroller|Camera")
    AActor* GetFollowTarget() const { return FollowTarget.Get(); }

    UFUNCTION(BlueprintCallable, Category = "SideScroller|Camera")
    void ResetCameraPosition();

    UFUNCTION(BlueprintCallable, Category = "SideScroller|Camera")
    void SetCameraOffset(FVector Offset);

    UFUNCTION(BlueprintCallable, Category = "SideScroller|Camera")
    void SetCameraBounds(FVector Minimum, FVector Maximum);

    UFUNCTION(BlueprintCallable, Category = "SideScroller|Camera")
    void ClearCameraBounds() { bUseCameraBounds = false; }

protected:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Follow")
    FVector CameraOffset = FVector(0, 1200, 100);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Follow")
    FRotator CameraRotation = FRotator(0, -90, 0);

    /** Interpolation rates in 1/s. Zero follows instantly. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Follow", meta = (ClampMin = "0"))
    float HorizontalFollowSpeed = 10.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Follow", meta = (ClampMin = "0"))
    float VerticalFollowSpeed = 8.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Follow")
    bool bFollowVertical = true;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Bounds")
    bool bUseCameraBounds = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Bounds", meta = (EditCondition = "bUseCameraBounds"))
    FVector MinCameraLocation = FVector(-10000, 0, -10000);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera|Bounds", meta = (EditCondition = "bUseCameraBounds"))
    FVector MaxCameraLocation = FVector(10000, 0, 10000);

private:
    void UpdateCameraPosition(float DeltaSeconds, bool bSnap);
    TWeakObjectPtr<AActor> FollowTarget;
};
