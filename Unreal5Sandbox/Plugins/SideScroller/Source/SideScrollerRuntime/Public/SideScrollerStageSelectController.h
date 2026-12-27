#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "GameFramework/PlayerController.h"
#include "SideScrollerStageSelectWidget.h"
#include "SideScrollerStageSelectController.generated.h"

struct FStreamableHandle;
class USideScrollerAreaConfigDataAsset;
class USideScrollerStageConfigAsset;
class USSDataAsset_PlayerCatalog;

UCLASS(BlueprintType, Blueprintable)
class SIDESCROLLERRUNTIME_API ASideScrollerStageSelectController : public APlayerController
{
    GENERATED_BODY()

public:
    ASideScrollerStageSelectController();

protected:
    virtual void BeginPlay() override;
    virtual void SetupInputComponent() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stage Select")
    TObjectPtr<USideScrollerStageConfigAsset> StageConfigs;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stage Select")
    TSubclassOf<USideScrollerStageSelectWidget> StageSelectWidgetClass;
    
private:
    void SelectPrevious();
    void SelectNext();
    void MoveCursor(int32 Direction);
    void PreviousValue();
    void NextValue();
    void ChangeValue(int32 Direction);
    const struct FSideScrollerAreaConfig* SelectedArea() const;
    void ResetCheckpoint();
    void RefreshOptions();
    void BeginOptions(FSideScrollerStageConfig& Stage);
    void FinishOptions(uint64 Version, TSoftObjectPtr<USideScrollerAreaConfigDataAsset> Config, int32 DefaultPlayerCharaID);
    void ReturnToStages();
    void ConfirmStage();
    void ExitGame();
    void HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& Error);

    UPROPERTY(Transient)
    TObjectPtr<USideScrollerStageSelectWidget> StageSelectWidget;

    UPROPERTY(Transient)
    TObjectPtr<USideScrollerAreaConfigDataAsset> MenuAreaConfig;
    
    UPROPERTY(Transient)
    TObjectPtr<USSDataAsset_PlayerCatalog> MenuPlayers;

    ESideScrollerStageSelectState MenuState = ESideScrollerStageSelectState::StageSelect;
    TSharedPtr<FStreamableHandle> OptionsHandle;
    uint64 OptionsVersion = 0;
    int32 PlayerIndex = 0;
    int32 ModeCursor = INDEX_NONE;
    TArray<FSideScrollerGameModeEntry> AvailableModes;
    int32 CheckpointCursor = INDEX_NONE;
    int32 AreaCursor = INDEX_NONE;
    TArray<int32> AvailableAreaIndices;
    FDelegateHandle TravelFailureHandle;
    
};
