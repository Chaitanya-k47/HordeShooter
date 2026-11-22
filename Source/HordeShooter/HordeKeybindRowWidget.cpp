// Fill out your copyright notice in the Description page of Project Settings.


#include "HordeKeybindRowWidget.h"
#include "Components/TextBlock.h"
#include "Components/InputKeySelector.h"
#include "EnhancedInputSubsystems.h"
#include "UserSettings/EnhancedInputUserSettings.h"
#include "EnhancedActionKeyMapping.h"
#include "GameplayTagContainer.h"

void UHordeKeybindRowWidget::NativeConstruct()
{
    Super::NativeConstruct();

    if(KeySelector_Action)
    {
        KeySelector_Action->OnKeySelected.RemoveDynamic(this, &UHordeKeybindRowWidget::HandleKeySelected);
        KeySelector_Action->OnKeySelected.AddDynamic(this, &UHordeKeybindRowWidget::HandleKeySelected);
    }
}

void UHordeKeybindRowWidget::InitRow(FName InMappingName, const FText &InDisplayName, const FKey &CurrentKey)
{
    ActionMappingName = InMappingName;

    if(Text_ActionName) Text_ActionName->SetText(InDisplayName);
    if(KeySelector_Action) KeySelector_Action->SetSelectedKey(FInputChord(CurrentKey));

}

void UHordeKeybindRowWidget::HandleKeySelected(FInputChord SelectedKey)
{
    //this row wasnt initialized with a valid mapping name so return
    if(ActionMappingName.IsNone()) return;

    APlayerController* PC = GetOwningPlayer();
	if(!PC) return;

    ULocalPlayer* LP = PC->GetLocalPlayer();
	if(!LP) return;

    UEnhancedInputLocalPlayerSubsystem* Subsystem = LP->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();
	if(!Subsystem) return;

    UEnhancedInputUserSettings* UserSettings = Subsystem->GetUserSettings();
	if(!UserSettings) return;

    FMapPlayerKeyArgs Args;
	Args.MappingName = ActionMappingName;
	Args.Slot = EPlayerMappableKeySlot::First; //primary slot for now, we can add a secondary slot later if we want(alternate keybind for same action)
	Args.NewKey = SelectedKey.Key;

    FGameplayTagContainer FailureReason;
    UserSettings->MapPlayerKey(Args, FailureReason);
    UserSettings->ApplySettings();
    UserSettings->AsyncSaveSettings();
}
