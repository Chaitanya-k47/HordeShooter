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

    const FKey NewKey = SelectedKey.Key;

    if(NewKey.IsValid() && NewKey != EKeys::Escape)
    {
        if(const UEnhancedPlayerMappableKeyProfile* Profile = UserSettings->GetActiveKeyProfile())
        {
            for(const auto& Pair : Profile->GetPlayerMappingRows())
            {
                const FName OtherMappingName = Pair.Key;
                if(OtherMappingName == ActionMappingName) continue; //skip this row (self)

                for(const FPlayerKeyMapping& Mapping : Pair.Value.Mappings)
                {
                    if(Mapping.GetCurrentKey() == NewKey)
                    {
                        //unbind the conflicting action
                        FMapPlayerKeyArgs UnbindArgs;
                        UnbindArgs.MappingName = OtherMappingName;
                        UnbindArgs.Slot = EPlayerMappableKeySlot::First;
                        UnbindArgs.NewKey = EKeys::Invalid;

                        FGameplayTagContainer UnbindFailure;
                        UserSettings->MapPlayerKey(UnbindArgs, UnbindFailure);
                        break;
                    }
                }
            }
        }
    }

    //commit new key
    FMapPlayerKeyArgs Args;
	Args.MappingName = ActionMappingName;
	Args.Slot = EPlayerMappableKeySlot::First; //primary slot for now, we can add a secondary slot later if we want(alternate keybind for same action)
	Args.NewKey = NewKey;

    FGameplayTagContainer FailureReason;
    UserSettings->MapPlayerKey(Args, FailureReason);
    UserSettings->ApplySettings();
    UserSettings->AsyncSaveSettings();

    //broadcast the key change to parent settings panel
    OnKeybindCommitted.Broadcast();
}
