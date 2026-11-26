// Fill out your copyright notice in the Description page of Project Settings.


#include "HordeMainMenuWidget.h"
#include "HordeKeybindRowWidget.h"
#include "HordeGameInstance.h"
#include "Components/Button.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/WidgetSwitcher.h"
#include "Components/CanvasPanel.h"
#include "Animation/WidgetAnimation.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "GameFramework/GameUserSettings.h"
#include "EnhancedInputSubsystems.h"
#include "UserSettings/EnhancedInputUserSettings.h"
#include "EnhancedActionKeyMapping.h"
#include "GameplayTagContainer.h"

void UHordeMainMenuWidget::NativeConstruct()
{
    Super::NativeConstruct();

    //1. cache the 3d stage enemy
    TArray<AActor*> FoundActors;
    UGameplayStatics::GetAllActorsWithInterface(GetWorld(), UMenuStageReactionInterface::StaticClass(), FoundActors);
    if(FoundActors.Num() > 0) CachedStageEnemy = FoundActors[0];

    //2. hide all overlays
    HideAllOverlays();

    //3. navigation stack bindings
    if(Btn_Play)
    {
        Btn_Play->OnClicked.AddDynamic(this, &UHordeMainMenuWidget::HandlePlayClicked);
        Btn_Play->OnHovered.AddDynamic(this, &UHordeMainMenuWidget::OnPlayHovered);
        Btn_Play->OnUnhovered.AddDynamic(this, &UHordeMainMenuWidget::OnPlayUnhovered);
    }
    if(Btn_Arsenal) Btn_Arsenal->OnClicked.AddDynamic(this, &UHordeMainMenuWidget::HandleArsenalClicked);
	if(Btn_Settings) Btn_Settings->OnClicked.AddDynamic(this, &UHordeMainMenuWidget::HandleSettingsClicked);
    if(Btn_Credits)
    {
        Btn_Credits->OnClicked.AddDynamic(this, &UHordeMainMenuWidget::HandleCreditsClicked);
        Btn_Credits->OnHovered.AddDynamic(this, &UHordeMainMenuWidget::OnCreditsHovered);
        Btn_Credits->OnUnhovered.AddDynamic(this, &UHordeMainMenuWidget::OnCreditsUnhovered);
    }
    if(Btn_Exit)
    {
        Btn_Exit->OnClicked.AddDynamic(this, &UHordeMainMenuWidget::HandleExitClicked);
		Btn_Exit->OnHovered.AddDynamic(this, &UHordeMainMenuWidget::OnExitHovered);
		Btn_Exit->OnUnhovered.AddDynamic(this, &UHordeMainMenuWidget::OnExitUnhovered);
    }

    // 4. modal close bindings
	if(Btn_CloseArsenal) Btn_CloseArsenal->OnClicked.AddDynamic(this, &UHordeMainMenuWidget::HandleCloseModalsClicked);
	if(Btn_CloseSettings) Btn_CloseSettings->OnClicked.AddDynamic(this, &UHordeMainMenuWidget::HandleCloseModalsClicked);
	if(Btn_CloseCredits) Btn_CloseCredits->OnClicked.AddDynamic(this, &UHordeMainMenuWidget::HandleCloseModalsClicked);

    //5. arsenal tab switcher bindings
	if(Btn_TabWeapons) Btn_TabWeapons->OnClicked.AddDynamic(this, &UHordeMainMenuWidget::SelectTabWeapons);
	if(Btn_TabEnemies) Btn_TabEnemies->OnClicked.AddDynamic(this, &UHordeMainMenuWidget::SelectTabEnemies);
	if(Btn_TabEnergies) Btn_TabEnergies->OnClicked.AddDynamic(this, &UHordeMainMenuWidget::SelectTabEnergies);

    //6. settings panel bindings
    if(Btn_QualityLow) Btn_QualityLow->OnClicked.AddDynamic(this, &UHordeMainMenuWidget::SetQualityLow);
	if(Btn_QualityMedium) Btn_QualityMedium->OnClicked.AddDynamic(this, &UHordeMainMenuWidget::SetQualityMedium);
	if(Btn_QualityHigh) Btn_QualityHigh->OnClicked.AddDynamic(this, &UHordeMainMenuWidget::SetQualityHigh);
	if(Btn_QualityEpic) Btn_QualityEpic->OnClicked.AddDynamic(this, &UHordeMainMenuWidget::SetQualityEpic);
    if(Slider_Sensitivity) Slider_Sensitivity->OnValueChanged.AddDynamic(this, &UHordeMainMenuWidget::HandleSensitivityChanged);
	if(Btn_ResetKeybinds)Btn_ResetKeybinds->OnClicked.AddDynamic(this, &UHordeMainMenuWidget::HandleResetKeybinds);

    //7. check SaveGame for Intel notif badge and sensitivity
    if(UHordeGameInstance* GI = Cast<UHordeGameInstance>(GetGameInstance()))
    {
        if(GI->HasViewedArsenal())
        {
            if(Badge_ArsenalNotification) Badge_ArsenalNotification->SetVisibility(ESlateVisibility::Collapsed);
        }
        else
        {
            if(Badge_ArsenalNotification) Badge_ArsenalNotification->SetVisibility(ESlateVisibility::HitTestInvisible);
            if(Anim_PulsingBadge) PlayAnimation(Anim_PulsingBadge, 0.0f, 0, EUMGSequencePlayMode::Forward, 1.0f); // 0 loops = infinite
        }

        //initialize mouse sensitivity slider
        float SavedSens = GI->GetMouseSensitivity();
        if(Slider_Sensitivity) Slider_Sensitivity->SetValue(SavedSens);
        if(Text_SensitivityValue) Text_SensitivityValue->SetText(FText::FromString(FString::Printf(TEXT("%.2f"), SavedSens)));
    }

    //8. Sync Current Scalability Level with Buttons
    if(GEngine)
    {
        if(UGameUserSettings* UserSettings = GEngine->GetGameUserSettings())
        {
            UpdateQualityButtonsState(UserSettings->GetOverallScalabilityLevel());
        }
    }

    PopulateKeybinds();
}

void UHordeMainMenuWidget::HandlePlayClicked()
{
    if(UHordeGameInstance* GI = Cast<UHordeGameInstance>(GetGameInstance()))
    {
        if(APlayerController* PC = GetOwningPlayer())
        {
            PC->SetInputMode(FInputModeGameOnly());
            PC->bShowMouseCursor = false;
        }

        UGameplayStatics::OpenLevel(this, GI->ArenaLevelName);
    }
}

void UHordeMainMenuWidget::HandleArsenalClicked()
{
    HideMainMenuPanel();
    OpenArsenalOverlay();
}

void UHordeMainMenuWidget::OpenArsenalOverlay()
{
    HideAllOverlays();

    if(Overlay_Arsenal) Overlay_Arsenal->SetVisibility(ESlateVisibility::Visible);

    //mark HasViewedArsenal in SaveGame and stop the pulsing animation
    if(UHordeGameInstance* GI = Cast<UHordeGameInstance>(GetGameInstance()))
    {
        GI->MarkArsenalViewed();
    }
    if(Anim_PulsingBadge) StopAnimation(Anim_PulsingBadge);
    if(Badge_ArsenalNotification) Badge_ArsenalNotification->SetVisibility(ESlateVisibility::Collapsed);

    //open the first tab by default
    SelectTabWeapons();
}

void UHordeMainMenuWidget::HandleSettingsClicked()
{
    HideAllOverlays();
    HideMainMenuPanel();
	if(Overlay_Settings) Overlay_Settings->SetVisibility(ESlateVisibility::Visible);
}

void UHordeMainMenuWidget::HandleCreditsClicked()
{
    HideAllOverlays();
    HideMainMenuPanel();
	if(Overlay_Credits) Overlay_Credits->SetVisibility(ESlateVisibility::Visible);
}

void UHordeMainMenuWidget::HandleExitClicked()
{
    UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

void UHordeMainMenuWidget::HandleCloseModalsClicked()
{
    HideAllOverlays();
    ShowMainMenuPanel();
}

void UHordeMainMenuWidget::HideMainMenuPanel()
{
    if(Panel_LeftMenu) Panel_LeftMenu->SetVisibility(ESlateVisibility::Collapsed);
}

void UHordeMainMenuWidget::ShowMainMenuPanel()
{
    if(Panel_LeftMenu) Panel_LeftMenu->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
}

void UHordeMainMenuWidget::HideAllOverlays()
{
	if(Overlay_Arsenal)  Overlay_Arsenal->SetVisibility(ESlateVisibility::Hidden);
	if(Overlay_Settings) Overlay_Settings->SetVisibility(ESlateVisibility::Hidden);
	if(Overlay_Credits)  Overlay_Credits->SetVisibility(ESlateVisibility::Hidden);
}

void UHordeMainMenuWidget::SelectTabWeapons()
{
    if(Switcher_ArsenalTabs) Switcher_ArsenalTabs->SetActiveWidgetIndex(0);
}

void UHordeMainMenuWidget::SelectTabEnemies()
{
    if(Switcher_ArsenalTabs) Switcher_ArsenalTabs->SetActiveWidgetIndex(1);
}

void UHordeMainMenuWidget::SelectTabEnergies()
{
    if(Switcher_ArsenalTabs) Switcher_ArsenalTabs->SetActiveWidgetIndex(2); 
}

void UHordeMainMenuWidget::ApplyGraphicsPreset(int32 Level)
{
    if(GEngine)
    {
        if(UGameUserSettings* UserSettings = GEngine->GetGameUserSettings())
        {
            UserSettings->SetOverallScalabilityLevel(Level);
            UserSettings->ApplySettings(false); //(ApplySettings with bCheckForCommandLineOverrides set to false)
            UpdateQualityButtonsState(Level);
        }
    }
}

void UHordeMainMenuWidget::UpdateQualityButtonsState(int32 ActiveLevel)
{
    auto SetBtnStyle = [](UButton* Btn, bool bActive)
    {
        if(!Btn) return;

        FLinearColor Color = bActive ? FLinearColor(1.0f, 0.08f, 0.12f, 1.0f) : FLinearColor(0.06f, 0.06f, 0.08f, 0.9f);
        Btn->SetBackgroundColor(Color);
    };

    SetBtnStyle(Btn_QualityLow, (ActiveLevel == 0));
    SetBtnStyle(Btn_QualityMedium, (ActiveLevel == 1));
    SetBtnStyle(Btn_QualityHigh, (ActiveLevel == 2));
    SetBtnStyle(Btn_QualityEpic, (ActiveLevel == 3));
}

void UHordeMainMenuWidget::HandleSensitivityChanged(float Value)
{
    if(Text_SensitivityValue) Text_SensitivityValue->SetText(FText::FromString(FString::Printf(TEXT("%.2f"), Value)));
    if(UHordeGameInstance* GI = Cast<UHordeGameInstance>(GetGameInstance())) GI->SetMouseSensitivity(Value);
}

void UHordeMainMenuWidget::PopulateKeybinds()
{
    if(!ScrollBox_Keybinds || !KeybindRowClass) return;

    ScrollBox_Keybinds->ClearChildren();

    APlayerController* PC = GetOwningPlayer();
    if(!PC) return;

    ULocalPlayer* LP = PC->GetLocalPlayer();
    if(!LP) return;

    UEnhancedInputLocalPlayerSubsystem* Subsystem = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();
    if(!Subsystem) return;

    UEnhancedInputUserSettings* UserSettings = Subsystem->GetUserSettings();
    
    for(const FMenuKeybindActionDef& Def : RemappableActions)
    {
        FKey BoundKey = Def.DefaultKey;

        //query current profile remapping if available
        if(UserSettings)
        {
            if(const UEnhancedPlayerMappableKeyProfile* Profile = UserSettings->GetActiveKeyProfile())
            {
                if(const FKeyMappingRow* Row = Profile->GetPlayerMappingRows().Find(Def.MappingName))
                {
                    for(const FPlayerKeyMapping& Mapping : Row->Mappings)
                    {
                        //override the BoundKey Var with current key.
                        BoundKey = Mapping.GetCurrentKey();
                        break;
                    }
                }
            }
        }

        //if current key profile is not available then populate with defaults.
        UHordeKeybindRowWidget* RowWidget = CreateWidget<UHordeKeybindRowWidget>(this, KeybindRowClass);
        if(RowWidget)
        {
            RowWidget->InitRow(Def.MappingName, Def.DisplayName, BoundKey);
            UScrollBoxSlot* BoxSlot = Cast<UScrollBoxSlot>(ScrollBox_Keybinds->AddChild(RowWidget));
            if(BoxSlot)
            { 
                BoxSlot->SetPadding(FMargin(0.f, 4.f, 0.f, 4.f));
                BoxSlot->SetHorizontalAlignment(HAlign_Fill);
            }
        }
    }
}

void UHordeMainMenuWidget::HandleResetKeybinds()
{
	APlayerController* PC = GetOwningPlayer();
	if(!PC) return;

	ULocalPlayer* LP = PC->GetLocalPlayer();
	if(!LP) return;

	UEnhancedInputLocalPlayerSubsystem* Subsystem = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();
	if(!Subsystem) return;

	if(UEnhancedInputUserSettings* UserSettings = Subsystem->GetUserSettings())
	{
		FGameplayTagContainer FailureReason;
		UserSettings->ResetKeyProfileToDefault(UserSettings->GetCurrentKeyProfileIdentifier(), FailureReason);
		UserSettings->ApplySettings();
		UserSettings->AsyncSaveSettings();

		PopulateKeybinds();
	}
}

void UHordeMainMenuWidget::BroadcastEnemyReaction(EMenuEnemyReaction Reaction)
{
    if(CachedStageEnemy)
	{
		IMenuStageReactionInterface::Execute_SetMenuReaction(CachedStageEnemy.GetObject(), Reaction);
	}
}





