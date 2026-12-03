#include "HordeSettingsWidget.h"
#include "HordeKeybindRowWidget.h"
#include "HordeGameInstance.h"
#include "Components/Button.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"   
#include "GameFramework/GameUserSettings.h"
#include "EnhancedInputSubsystems.h"
#include "UserSettings/EnhancedInputUserSettings.h"
#include "EnhancedActionKeyMapping.h"
#include "GameplayTagContainer.h"

void UHordeSettingsWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if(Btn_CloseSettings)
	{
		Btn_CloseSettings->OnClicked.RemoveDynamic(this, &UHordeSettingsWidget::HandleCloseClicked);
		Btn_CloseSettings->OnClicked.AddDynamic(this, &UHordeSettingsWidget::HandleCloseClicked);
	}

	if(Btn_QualityLow) Btn_QualityLow->OnClicked.AddDynamic(this, &UHordeSettingsWidget::SetQualityLow);
	if(Btn_QualityMedium) Btn_QualityMedium->OnClicked.AddDynamic(this, &UHordeSettingsWidget::SetQualityMedium);
	if(Btn_QualityHigh) Btn_QualityHigh->OnClicked.AddDynamic(this, &UHordeSettingsWidget::SetQualityHigh);
	if(Btn_QualityEpic) Btn_QualityEpic->OnClicked.AddDynamic(this, &UHordeSettingsWidget::SetQualityEpic);

	if(Slider_Sensitivity)
	{
		Slider_Sensitivity->OnValueChanged.RemoveDynamic(this, &UHordeSettingsWidget::HandleSensitivityChanged);
		Slider_Sensitivity->OnValueChanged.AddDynamic(this, &UHordeSettingsWidget::HandleSensitivityChanged);
	}
	if(Btn_ResetKeybinds)
	{
		Btn_ResetKeybinds->OnClicked.RemoveDynamic(this, &UHordeSettingsWidget::HandleResetKeybinds);
		Btn_ResetKeybinds->OnClicked.AddDynamic(this, &UHordeSettingsWidget::HandleResetKeybinds);
	}

	RefreshSettings();
}

void UHordeSettingsWidget::RefreshSettings()
{
	//sensi sync
	if(UHordeGameInstance* GI = Cast<UHordeGameInstance>(GetGameInstance()))
	{
		float SavedSens = GI->GetMouseSensitivity();
		if(Slider_Sensitivity) Slider_Sensitivity->SetValue(SavedSens);
		if(Text_SensitivityValue) Text_SensitivityValue->SetText(FText::FromString(FString::Printf(TEXT("%.2f"), SavedSens)));
	}

	//graphics preset sync
	if(GEngine)
	{
		if(UGameUserSettings* UserSettings = GEngine->GetGameUserSettings())
		{
			UpdateQualityButtonsState(UserSettings->GetOverallScalabilityLevel());
		}
	}

	//Populate Keybinds
	PopulateKeybinds();
}

void UHordeSettingsWidget::HandleCloseClicked()
{
	OnSettingsClosed.Broadcast();
}

void UHordeSettingsWidget::ApplyGraphicsPreset(int32 Level)
{
	if(GEngine)
	{
		if(UGameUserSettings* UserSettings = GEngine->GetGameUserSettings())
		{
			UserSettings->SetOverallScalabilityLevel(Level);
            UserSettings->SetResolutionScaleNormalized(1.0f); //override resolution scale to 100% when changing presets
            UserSettings->ApplySettings(false); //(ApplySettings with bCheckForCommandLineOverrides set to false)
            UpdateQualityButtonsState(Level);
		}
	}
}

void UHordeSettingsWidget::UpdateQualityButtonsState(int32 ActiveLevel)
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

void UHordeSettingsWidget::HandleSensitivityChanged(float Value)
{
    if(Text_SensitivityValue) Text_SensitivityValue->SetText(FText::FromString(FString::Printf(TEXT("%.2f"), Value)));
    if(UHordeGameInstance* GI = Cast<UHordeGameInstance>(GetGameInstance())) GI->SetMouseSensitivity(Value);
}

void UHordeSettingsWidget::PopulateKeybinds()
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

void UHordeSettingsWidget::HandleResetKeybinds()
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