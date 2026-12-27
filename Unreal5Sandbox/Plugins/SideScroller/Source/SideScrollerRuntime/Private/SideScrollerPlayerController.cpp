#include "SideScrollerPlayerController.h"

#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "LoadingScreenSubsystem.h"
#include "SideScrollerFollowCamera.h"
#include "SideScrollerGameMode.h"
#include "SideScrollerPlayerBase.h"

ASideScrollerPlayerController::ASideScrollerPlayerController()
{
    bAutoManageActiveCameraTarget = false;
    FollowCameraClass = ASideScrollerFollowCamera::StaticClass();
}

void ASideScrollerPlayerController::ReturnToFollowCamera(float BlendTime)
{
    if (!IsLocalController() || !GetPawn())
    {
        return;
    }
    if (!IsValid(FollowCamera))
    {
        FActorSpawnParameters Params;
        Params.Owner = this;
        Params.OverrideLevel = GetWorld()->PersistentLevel;
        Params.ObjectFlags |= RF_Transient;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        UClass* CameraClass = FollowCameraClass ? FollowCameraClass.Get() : ASideScrollerFollowCamera::StaticClass();
        FollowCamera = GetWorld()->SpawnActor<ASideScrollerFollowCamera>(CameraClass, Params);
        if (!FollowCamera)
        {
            UE_LOG(LogTemp, Error, TEXT("Could not create follow camera %s."), *GetNameSafe(CameraClass));
            SetViewTarget(GetPawn());
            return;
        }
    }
    if (FollowCamera->GetFollowTarget() != GetPawn())
    {
        FollowCamera->SetFollowTarget(GetPawn());
    }
    SetViewTargetWithBlend(FollowCamera, FMath::Max(0.f, BlendTime));
}

void ASideScrollerPlayerController::ResetFollowCamera()
{
    if (IsValid(FollowCamera))
    {
        FollowCamera->ResetCameraPosition();
    }
}

void ASideScrollerPlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();
    auto* Enhanced = Cast<UEnhancedInputComponent>(InputComponent);
    if (!Enhanced)
    {
        UE_LOG(LogTemp, Error, TEXT("SideScroller requires EnhancedInputComponent in Project Settings > Input."));
        return;
    }
    if (!DefaultMappingContext && !MoveAction)
    {
        CreateDefaultMappings();
    }
    if (!DefaultMappingContext || !MoveAction || MoveAction->ValueType != EInputActionValueType::Axis2D)
    {
        UE_LOG(LogTemp, Error, TEXT("Assign both a mapping context and an Axis2D MoveAction, or leave both unset."));
        return;
    }
    Enhanced->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ASideScrollerPlayerController::HandleMove);
    AddMovementContext();
}

void ASideScrollerPlayerController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);
    if (GetPawn() == InPawn && IsLocalController())
    {
        ReturnToFollowCamera();
        AddMovementContext();
    }
}

void ASideScrollerPlayerController::OnUnPossess()
{
    RemoveMovementContext();
    if (IsValid(FollowCamera))
    {
        FollowCamera->SetFollowTarget(nullptr);
    }
    Super::OnUnPossess();
}

void ASideScrollerPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    RemoveMovementContext();
    if (IsValid(FollowCamera))
    {
        FollowCamera->Destroy();
    }
    FollowCamera = nullptr;
    Super::EndPlay(EndPlayReason);
}

void ASideScrollerPlayerController::CreateDefaultMappings()
{
    MoveAction = NewObject<UInputAction>(this, NAME_None, RF_Transient);
    MoveAction->ValueType = EInputActionValueType::Axis2D;
    MoveAction->AccumulationBehavior = EInputActionAccumulationBehavior::Cumulative;
    DefaultMappingContext = NewObject<UInputMappingContext>(this, NAME_None, RF_Transient);
    auto MapDirection = [this](const FKey& Key, bool bVertical, bool bNegative)
    {
        auto& Mapping = DefaultMappingContext->MapKey(MoveAction, Key);
        if (bNegative)
        {
            Mapping.Modifiers.Add(NewObject<UInputModifierNegate>(DefaultMappingContext));
        }
        if (bVertical)
        {
            Mapping.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(DefaultMappingContext));
        }
    };
    MapDirection(EKeys::D, false, false);
    MapDirection(EKeys::Right, false, false);
    MapDirection(EKeys::A, false, true);
    MapDirection(EKeys::Left, false, true);
    MapDirection(EKeys::W, true, false);
    MapDirection(EKeys::Up, true, false);
    MapDirection(EKeys::S, true, true);
    MapDirection(EKeys::Down, true, true);
    DefaultMappingContext->MapKey(MoveAction, EKeys::Gamepad_Left2D).Modifiers.Add(
        NewObject<UInputModifierDeadZone>(DefaultMappingContext));
}

void ASideScrollerPlayerController::AddMovementContext()
{
    if (!Cast<ASideScrollerPlayerBase>(GetPawn()) || !DefaultMappingContext || !MoveAction || AddedContextOwner.IsValid())
    {
        return;
    }
    auto* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
    if (Input && !Input->HasMappingContext(DefaultMappingContext))
    {
        Input->AddMappingContext(DefaultMappingContext, 0);
        AddedContextOwner = Input;
    }
}

void ASideScrollerPlayerController::RemoveMovementContext()
{
    if (auto* Input = AddedContextOwner.Get())
    {
        Input->RemoveMappingContext(DefaultMappingContext);
    }
    AddedContextOwner.Reset();
}

void ASideScrollerPlayerController::HandleMove(const FInputActionValue& Value)
{
    auto* ControlledPlayer = Cast<ASideScrollerPlayerBase>(GetPawn());
    const auto* Mode = GetWorld()->GetAuthGameMode<ASideScrollerGameMode>();
    const auto* Loading = GetWorld()->GetSubsystem<ULoadingScreenSubsystem>();
    if (ControlledPlayer && Mode && Mode->IsStageReady() && !IsMoveInputIgnored() && (!Loading || !Loading->IsLoading()))
    {
        ControlledPlayer->Move(Value.Get<FVector2D>());
    }
}
