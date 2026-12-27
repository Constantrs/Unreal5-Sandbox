#include "SideScrollerFollowCamera.h"

ASideScrollerFollowCamera::ASideScrollerFollowCamera(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = true;
    PrimaryActorTick.TickGroup = TG_PostPhysics;
}

void ASideScrollerFollowCamera::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    UpdateCameraPosition(DeltaSeconds, false);
}

void ASideScrollerFollowCamera::SetFollowTarget(AActor* Target)
{
    FollowTarget = Target;
    SetActorTickEnabled(IsValid(Target));
    ResetCameraPosition();
}

void ASideScrollerFollowCamera::ResetCameraPosition()
{
    UpdateCameraPosition(0.f, true);
}

void ASideScrollerFollowCamera::SetCameraOffset(FVector Offset)
{
    CameraOffset = Offset;
    ResetCameraPosition();
}

void ASideScrollerFollowCamera::SetCameraBounds(FVector Minimum, FVector Maximum)
{
    MinCameraLocation = Minimum.ComponentMin(Maximum);
    MaxCameraLocation = Minimum.ComponentMax(Maximum);
    bUseCameraBounds = true;
    UpdateCameraPosition(0.f, false);
}

void ASideScrollerFollowCamera::UpdateCameraPosition(float DeltaSeconds, bool bSnap)
{
    const AActor* Target = FollowTarget.Get();
    if (!Target)
    {
        return;
    }

    const FVector Current = GetActorLocation();
    FVector Next = Target->GetActorLocation() + CameraOffset;
    if (!bSnap)
    {
        // Exponential smoothing keeps the response consistent across frame rates.
        auto Follow = [DeltaSeconds](double From, double To, float Rate)
        {
            return Rate <= 0.f ? To : To + (From - To) * FMath::Exp(-Rate * DeltaSeconds);
        };
        Next.X = Follow(Current.X, Next.X, HorizontalFollowSpeed);
        Next.Z = bFollowVertical ? Follow(Current.Z, Next.Z, VerticalFollowSpeed) : Current.Z;
    }
    if (bUseCameraBounds)
    {
        Next.X = FMath::Clamp(Next.X, MinCameraLocation.X, MaxCameraLocation.X);
        Next.Z = FMath::Clamp(Next.Z, MinCameraLocation.Z, MaxCameraLocation.Z);
    }
    SetActorLocationAndRotation(Next, CameraRotation);
}
