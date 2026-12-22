#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "GameFramework/PlayerController.h"
#include "SideScrollerStageSelectController.generated.h"

struct FStreamableHandle;
class USideScrollerAreaConfigDataAsset;
class USideScrollerStageConfigAsset;
class USideScrollerStageSelectWidget;

USTRUCT(BlueprintType)
struct SIDESCROLLERRUNTIME_API FSideScrollerPlayerOption
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player")
    FName PlayerName = NAME_None;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player", meta = (ClampMin = "0"))
    int32 PlayerCharaID = 0;
};

enum class ESideScrollerStageSelectState : uint8
{
    StageSelect,
    LoadingOptions,
    PlayerSelect,
    AreaSelect,
    OpeningLevel
};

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

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stage Select", meta = (TitleProperty = "PlayerName"))
    TArray<FSideScrollerPlayerOption> PlayerOptions;
private:
    void SelectPrevious();
    void SelectNext();
    void MoveCursor(int32 Direction);
    void PreviousValue();
    void NextValue();
    void ChangeValue(int32 Direction);
    void RefreshOptions();
    void BeginOptions(TSoftObjectPtr<USideScrollerAreaConfigDataAsset> Config);
    void FinishOptions(uint64 Version, TSoftObjectPtr<USideScrollerAreaConfigDataAsset> Config);
    void ReturnToStages();
    void ConfirmStage();
    void ExitGame();
    void HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& Error);

    UPROPERTY(Transient)
    TObjectPtr<USideScrollerStageSelectWidget> StageSelectWidget;

    ESideScrollerStageSelectState MenuState = ESideScrollerStageSelectState::StageSelect;
    TSharedPtr<FStreamableHandle> AreaConfigHandle;
    uint64 OptionsVersion = 0;
    int32 PlayerIndex = 0;
    int32 AreaCursor = INDEX_NONE;
    TArray<int32> AvailableAreaIndices;
    FDelegateHandle TravelFailureHandle;
};
