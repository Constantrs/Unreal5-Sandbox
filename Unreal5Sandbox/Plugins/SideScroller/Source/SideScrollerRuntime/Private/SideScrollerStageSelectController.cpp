#include "SideScrollerStageSelectController.h"

#include "Components/InputComponent.h"
#include "Engine/Engine.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "SideScrollerAreaConfigDataAsset.h"
#include "SSDataAsset_PlayerCatalog.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/PackageName.h"
#include "SideScrollerStageSelectWidget.h"
#include "SideScrollerStageConfigAsset.h"

using EMenuState = ESideScrollerStageSelectState;

DEFINE_LOG_CATEGORY_STATIC(LogSideScrollerStageSelect, Log, All);

ASideScrollerStageSelectController::ASideScrollerStageSelectController()
{
    StageSelectWidgetClass = USideScrollerStageSelectWidget::StaticClass();
}

void ASideScrollerStageSelectController::BeginPlay()
{
    Super::BeginPlay();
    if (!IsLocalController()) return;
    if (GEngine)
        TravelFailureHandle = GEngine->OnTravelFailure().AddUObject(this, &ASideScrollerStageSelectController::HandleTravelFailure);

    StageSelectWidget = CreateWidget<USideScrollerStageSelectWidget>(this, StageSelectWidgetClass);
    if (!StageSelectWidget)
    {
        UE_LOG(LogSideScrollerStageSelect, Error, TEXT("Cannot create StageSelectWidget. Set its class in the Controller Blueprint."));
        return;
    }
    StageSelectWidget->SetStageConfigs(StageConfigs);
    StageSelectWidget->AddToViewport();
    // Keyboard input is handled exclusively by this Controller, not UMG focus/navigation.
    SetInputMode(FInputModeGameOnly());
    bShowMouseCursor = false;
}

void ASideScrollerStageSelectController::SetupInputComponent()
{
    Super::SetupInputComponent();
    if (!InputComponent) return;
    InputComponent->BindKey(EKeys::Up, IE_Pressed, this, &ASideScrollerStageSelectController::SelectPrevious);
    InputComponent->BindKey(EKeys::Down, IE_Pressed, this, &ASideScrollerStageSelectController::SelectNext);
    InputComponent->BindKey(EKeys::Up, IE_Repeat, this, &ASideScrollerStageSelectController::SelectPrevious);
    InputComponent->BindKey(EKeys::Down, IE_Repeat, this, &ASideScrollerStageSelectController::SelectNext);
    for (const auto Event : {IE_Pressed, IE_Repeat})
    {
        InputComponent->BindKey(EKeys::Left, Event, this, &ASideScrollerStageSelectController::PreviousValue);
        InputComponent->BindKey(EKeys::Right, Event, this, &ASideScrollerStageSelectController::NextValue);
    }
    InputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &ASideScrollerStageSelectController::ConfirmStage);
    InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ASideScrollerStageSelectController::ExitGame);
}

void ASideScrollerStageSelectController::SelectPrevious()
{
    MoveCursor(-1);
}

void ASideScrollerStageSelectController::SelectNext()
{
    MoveCursor(1);
}

void ASideScrollerStageSelectController::MoveCursor(int32 Direction)
{
    if (!StageSelectWidget)
    {
        return;
    }
    if (MenuState == EMenuState::StageSelect)
    {
        StageSelectWidget->MoveSelection(Direction);
    }
    else
    {
        TArray<EMenuState, TInlineAllocator<3>> Rows{EMenuState::PlayerSelect};
        if (!AvailableModes.IsEmpty())
        {
            Rows.Add(EMenuState::GameModeSelect);
        }
        if (!AvailableAreaIndices.IsEmpty())
        {
            Rows.Add(EMenuState::AreaSelect);
            Rows.Add(EMenuState::CheckpointSelect);
        }
        const int32 Current = Rows.IndexOfByKey(MenuState);
        if (Current == INDEX_NONE)
        {
            return;
        }
        MenuState = Rows[(Current + Direction + Rows.Num()) % Rows.Num()];
        RefreshOptions();
    }
}

void ASideScrollerStageSelectController::PreviousValue()
{
    ChangeValue(-1);
}

void ASideScrollerStageSelectController::NextValue()
{
    ChangeValue(1);
}

void ASideScrollerStageSelectController::ChangeValue(int32 Direction)
{
    if (MenuState == EMenuState::PlayerSelect && !MenuPlayers->PlayersInfo.IsEmpty())
    {
        PlayerIndex = (PlayerIndex + Direction + MenuPlayers->PlayersInfo.Num()) % MenuPlayers->PlayersInfo.Num();
    }
    else if (MenuState == EMenuState::GameModeSelect && !AvailableModes.IsEmpty())
    {
        ModeCursor = (ModeCursor + Direction + AvailableModes.Num()) % AvailableModes.Num();
    }
    else if (MenuState == EMenuState::AreaSelect && !AvailableAreaIndices.IsEmpty())
    {
        AreaCursor = (AreaCursor + Direction + AvailableAreaIndices.Num()) % AvailableAreaIndices.Num();
        ResetCheckpoint();
    }
    else if (MenuState == EMenuState::CheckpointSelect && SelectedArea())
    {
        const int32 Count = SelectedArea()->Checkpoints.Num();
        if (Count == 0)
        {
            return;
        }
        CheckpointCursor = (CheckpointCursor + Direction + Count) % Count;
    }
    else
    {
        return;
    }
    RefreshOptions();
}

const struct FSideScrollerAreaConfig* ASideScrollerStageSelectController::SelectedArea() const
{
    return MenuAreaConfig && AvailableAreaIndices.IsValidIndex(AreaCursor)
    ? MenuAreaConfig->FindArea(AvailableAreaIndices[AreaCursor]) : nullptr;
}

void ASideScrollerStageSelectController::ResetCheckpoint()
{
    const auto* Area = SelectedArea();
    CheckpointCursor = Area ? Area->FindCheckpointIndex(Area->InitialCheckpointId) : INDEX_NONE;
}

void ASideScrollerStageSelectController::RefreshOptions()
{
    const auto* Area = SelectedArea();
    const FName PointName = Area && Area->Checkpoints.IsValidIndex(CheckpointCursor)
        ? Area->Checkpoints[CheckpointCursor].CheckpointName : NAME_None;
    StageSelectWidget->ShowOptions(MenuPlayers->PlayersInfo[PlayerIndex].PlayerName,
        AvailableModes.IsValidIndex(ModeCursor) ? AvailableModes[ModeCursor].GameModeName : NAME_None,
        AvailableAreaIndices.IsValidIndex(AreaCursor) ? AvailableAreaIndices[AreaCursor] : INDEX_NONE,
        MenuState, PointName);
}

void ASideScrollerStageSelectController::BeginOptions(FSideScrollerStageConfig& Stage)
{
    if (!StageConfigs || StageConfigs->CommonConfig.PlayerCatalog.IsNull())
    {
        StageSelectWidget->SetStatusMessage(FText::FromString(TEXT("StageConfigs.CommonConfig.PlayerAssetsを設定してください")));
        return;
    }
    MenuState = EMenuState::LoadingOptions;
    const uint64 Version = ++OptionsVersion;
    TArray<FSoftObjectPath> Paths{StageConfigs->CommonConfig.PlayerCatalog.ToSoftObjectPath()};
    const auto Config = Stage.AreaConfig;
    if (!Config.IsNull())
    {
        Paths.AddUnique(Config.ToSoftObjectPath());
    }
    StageSelectWidget->SetStatusMessage(FText::FromString(TEXT("エリア情報を取得中...，Esc 終了")));
    OptionsHandle = UAssetManager::Get().GetStreamableManager().RequestAsyncLoad(
        Paths, FStreamableDelegate::CreateUObject(this,
            &ASideScrollerStageSelectController::FinishOptions, Version, Config,  Stage.DefaultPlayerCharaID));
    if (!OptionsHandle)
    {
        ReturnToStages();
        StageSelectWidget->SetStatusMessage(FText::FromString(TEXT("エリア配置情報の取得が失敗.")));
    }
}

void ASideScrollerStageSelectController::FinishOptions(uint64 Version,
    TSoftObjectPtr<USideScrollerAreaConfigDataAsset> Config, int32 DefaultPlayerCharaID)
{
    if (Version != OptionsVersion || MenuState != EMenuState::LoadingOptions || !StageSelectWidget) { return; }
    MenuPlayers = StageConfigs->CommonConfig.PlayerCatalog.Get();
    FString CatalogError;
    if (!MenuPlayers || !MenuPlayers->ValidateCatalog(CatalogError))
    {
        ReturnToStages();
        StageSelectWidget->SetStatusMessage(FText::FromString(CatalogError.IsEmpty() ? TEXT("プレイヤーカタログロード失敗") : CatalogError));
        return;
    }
    PlayerIndex = MenuPlayers->PlayersInfo.IndexOfByPredicate([DefaultPlayerCharaID](const auto& Entry)
    {
        return Entry.Id == DefaultPlayerCharaID;
    });
    if (PlayerIndex == INDEX_NONE)
    {
        ReturnToStages();
        StageSelectWidget->SetStatusMessage(FText::FromString(TEXT("DefaultPlayerCharaID プレイヤーカタログに存在しません。")));
        return;
    }
    AvailableAreaIndices.Reset();
    AreaCursor = INDEX_NONE;
    if (!Config.IsNull())
    {
        FString Error;
        if (!Config.IsValid() || !Config->Validate(Error))
        {
            ReturnToStages();
            StageSelectWidget->SetStatusMessage(FText::FromString(Error.IsEmpty() ? TEXT("エリアコンフィグロード失敗") : Error));
            return;
        }
        for (const auto& Area : Config->Areas) { AvailableAreaIndices.Add(Area.AreaIndex); }
        AvailableAreaIndices.Sort();
        AreaCursor = AvailableAreaIndices.IndexOfByKey(Config->InitialAreaIndex);
    }
    MenuAreaConfig = Config.Get();
    ResetCheckpoint();
    OptionsHandle.Reset();
    MenuState = EMenuState::PlayerSelect;
    StageSelectWidget->SetStatusMessage(FText::GetEmpty());
    RefreshOptions();
}

void ASideScrollerStageSelectController::ReturnToStages()
{
    ++OptionsVersion;
    MenuState = EMenuState::StageSelect;
    ModeCursor = INDEX_NONE;
    AvailableModes.Reset();
    MenuPlayers = nullptr;
    MenuAreaConfig = nullptr;
    CheckpointCursor = INDEX_NONE;
    if (OptionsHandle)
    {
        OptionsHandle->CancelHandle();
        OptionsHandle.Reset();
    }
    AvailableAreaIndices.Reset();
    AreaCursor = INDEX_NONE;
    if (StageSelectWidget)
    {
        StageSelectWidget->ShowOptions(NAME_None, NAME_None, INDEX_NONE, MenuState);
        StageSelectWidget->SetStatusMessage(FText::GetEmpty());
    }
}

void ASideScrollerStageSelectController::ConfirmStage()
{
    if (MenuState == EMenuState::OpeningLevel || MenuState == EMenuState::LoadingOptions || !IsLocalController() || !StageSelectWidget)
    {
        return;
    }
    FSideScrollerStageConfig Selected;
    if (!StageSelectWidget->GetSelectedStage(Selected))
    {
        return;
    }
    const FString Level = Selected.Level.ToSoftObjectPath().GetLongPackageName();
    if (Level.IsEmpty() || (Level.StartsWith(TEXT("/")) && !FPackageName::DoesPackageExist(Level)))
    {
        StageSelectWidget->SetStatusMessage(FText::FromString(FString::Printf(TEXT("ステージ見つかりません：%s，レベルとパッケージ設定を確認してください."), *Level)));
        return;
    }
    if (MenuState == EMenuState::StageSelect)
    {
        FString Error;
        FSideScrollerGameModeEntry DefaultMode;
        if (!Selected.ResolveGameMode(INDEX_NONE, DefaultMode, Error))
        {
            UE_LOG(LogSideScrollerStageSelect, Error, TEXT("%s"), *Error);
            StageSelectWidget->SetStatusMessage(FText::FromString(Error));
            return;
        }
        AvailableModes = Selected.GameModes;
        ModeCursor = 0;
        BeginOptions(Selected);
        return;
    }
    MenuState = EMenuState::OpeningLevel;
    UE_LOG(LogSideScrollerStageSelect, Display, TEXT("Opening stage %s: %s"), *Selected.StageId.ToString(), *Level);
    FSideScrollerStageOptions Selection;
    Selection.StageId = Selected.StageId;
    Selection.PlayerCharaID = MenuPlayers->PlayersInfo[PlayerIndex].Id;
    Selection.GameModeID = AvailableModes.IsValidIndex(ModeCursor) ? AvailableModes[ModeCursor].GameModeID : INDEX_NONE;
    Selection.AreaIndex = AvailableAreaIndices.IsValidIndex(AreaCursor) ? AvailableAreaIndices[AreaCursor] : INDEX_NONE;
    if (const auto* Area = SelectedArea())
    {
        Selection.CheckpointId = Area->Checkpoints[CheckpointCursor].CheckpointId;
    }
    const FString Options = USideScrollerStageConfigAsset::BuildStageOptions(Selection);
    UGameplayStatics::OpenLevel(this, FName(*Level), true, Options);
}

void ASideScrollerStageSelectController::ExitGame()
{
    if (!IsLocalController())
    {
        return;
    }
    if (MenuState == EMenuState::OpeningLevel)
    {
        return;
    }
    if (MenuState != EMenuState::StageSelect)
    {
        ReturnToStages();
        return;
    }
    UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
}

void ASideScrollerStageSelectController::HandleTravelFailure(UWorld* World, ETravelFailure::Type FailureType, const FString& Error)
{
    if (World != GetWorld())
    {
        return;
    }
    ReturnToStages();
    if (StageSelectWidget)
    {
        StageSelectWidget->SetStatusMessage(FText::FromString(Error));
    }
    UE_LOG(LogSideScrollerStageSelect, Error, TEXT("OpenLevel failed: %s"), *Error);
}

void ASideScrollerStageSelectController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    ReturnToStages();
    if (GEngine)
    {
        GEngine->OnTravelFailure().Remove(TravelFailureHandle);
    }
    if (StageSelectWidget)
    {
        StageSelectWidget->RemoveFromParent();
    }
    StageSelectWidget = nullptr;
    Super::EndPlay(EndPlayReason);
}
