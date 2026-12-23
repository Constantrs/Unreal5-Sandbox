#include "SideScrollerStageSelectController.h"

#include "Components/InputComponent.h"
#include "Engine/Engine.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "SideScrollerAreaConfigDataAsset.h"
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
    if (MenuState == EMenuState::PlayerSelect && !PlayerOptions.IsEmpty())
    {
        PlayerIndex = (PlayerIndex + Direction + PlayerOptions.Num()) % PlayerOptions.Num();
    }
    else if (MenuState == EMenuState::GameModeSelect && !AvailableModes.IsEmpty())
    {
        ModeCursor = (ModeCursor + Direction + AvailableModes.Num()) % AvailableModes.Num();
    }
    else if (MenuState == EMenuState::AreaSelect && !AvailableAreaIndices.IsEmpty())
    {
        AreaCursor = (AreaCursor + Direction + AvailableAreaIndices.Num()) % AvailableAreaIndices.Num();
    }
    else
    {
        return;
    }
    RefreshOptions();
}

void ASideScrollerStageSelectController::RefreshOptions()
{
    StageSelectWidget->ShowOptions(PlayerOptions[PlayerIndex].PlayerName,
        AvailableModes.IsValidIndex(ModeCursor) ? AvailableModes[ModeCursor].GameModeName : NAME_None,
        AvailableAreaIndices.IsValidIndex(AreaCursor) ? AvailableAreaIndices[AreaCursor] : INDEX_NONE,
        MenuState);
}

void ASideScrollerStageSelectController::BeginOptions(TSoftObjectPtr<USideScrollerAreaConfigDataAsset> Config)
{
    TSet<int32> IDs;
    for (const auto& PlayerOption : PlayerOptions)
    {
        if (PlayerOption.PlayerName.IsNone() || PlayerOption.PlayerCharaID < 0 || IDs.Contains(PlayerOption.PlayerCharaID))
        {
            StageSelectWidget->SetStatusMessage(FText::FromString(TEXT("キャラクター名称入力した上にIDの有効をチェックしてください.")));
            return;
        }
        IDs.Add(PlayerOption.PlayerCharaID);
    }
    if (PlayerOptions.IsEmpty())
    {
        StageSelectWidget->SetStatusMessage(FText::FromString(TEXT("PlayerOptionsにキャラクター情報を追加してください.")));
        return;
    }
    MenuState = EMenuState::LoadingOptions;
    const uint64 Version = ++OptionsVersion;
    if (Config.IsNull())
    {
        FinishOptions(Version, Config);
        return;
    }
    StageSelectWidget->SetStatusMessage(FText::FromString(TEXT("エリア情報を取得中...，Esc 終了")));
    AreaConfigHandle = UAssetManager::Get().GetStreamableManager().RequestAsyncLoad(
        Config.ToSoftObjectPath(), FStreamableDelegate::CreateUObject(this,
            &ASideScrollerStageSelectController::FinishOptions, Version, Config));
    if (!AreaConfigHandle)
    {
        ReturnToStages();
        StageSelectWidget->SetStatusMessage(FText::FromString(TEXT("エリア配置情報の取得が失敗.")));
    }
}

void ASideScrollerStageSelectController::FinishOptions(uint64 Version,
    TSoftObjectPtr<USideScrollerAreaConfigDataAsset> Config)
{
    if (Version != OptionsVersion || MenuState != EMenuState::LoadingOptions || !StageSelectWidget) { return; }
    AvailableAreaIndices.Reset();
    AreaCursor = INDEX_NONE;
    if (!Config.IsNull())
    {
        FString Error;
        if (!Config.IsValid() || !Config->Validate(Error))
        {
            ReturnToStages();
            StageSelectWidget->SetStatusMessage(FText::FromString(Error.IsEmpty() ? TEXT("エリア配置ローディング失敗.") : Error));
            return;
        }
        for (const auto& Area : Config->Areas) { AvailableAreaIndices.Add(Area.AreaIndex); }
        AvailableAreaIndices.Sort();
        AreaCursor = AvailableAreaIndices.IndexOfByKey(Config->InitialAreaIndex);
    }
    AreaConfigHandle.Reset();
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
    if (AreaConfigHandle)
    {
        AreaConfigHandle->CancelHandle();
        AreaConfigHandle.Reset();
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
        BeginOptions(Selected.AreaConfig);
        return;
    }
    MenuState = EMenuState::OpeningLevel;
    UE_LOG(LogSideScrollerStageSelect, Display, TEXT("Opening stage %s: %s"), *Selected.StageName.ToString(), *Level);
    FSideScrollerStageOptions Selection;
    Selection.StageId = Selected.StageId;
    Selection.PlayerCharaID = PlayerOptions[PlayerIndex].PlayerCharaID;
    Selection.GameModeID = AvailableModes.IsValidIndex(ModeCursor) ? AvailableModes[ModeCursor].GameModeID : INDEX_NONE;
    Selection.AreaIndex = AvailableAreaIndices.IsValidIndex(AreaCursor) ? AvailableAreaIndices[AreaCursor] : INDEX_NONE;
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
