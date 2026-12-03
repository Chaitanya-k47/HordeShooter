// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "HordeSettingsWidget.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnSettingsClosedSignature);

class UButton;
class USlider;
class UTextBlock;
class UScrollBox;
class UHordeKeybindRowWidget;

USTRUCT(BlueprintType)
struct FMenuKeybindActionDef
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly)
	FName MappingName = NAME_None;

	UPROPERTY(EditDefaultsOnly)
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly)
	FKey DefaultKey;	
};

/**
 * 
 */
UCLASS()
class HORDESHOOTER_API UHordeSettingsWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	UPROPERTY(BlueprintAssignable, Category = "Events")
	FOnSettingsClosedSignature OnSettingsClosed;

	UFUNCTION(BlueprintCallable, Category = "Settings")
	void RefreshSettings();

protected:
	virtual void NativeConstruct() override;

	UPROPERTY(meta = (BindWidget)) UButton* Btn_CloseSettings;
	UPROPERTY(meta = (BindWidget)) UButton* Btn_QualityLow;
	UPROPERTY(meta = (BindWidget)) UButton* Btn_QualityMedium;
	UPROPERTY(meta = (BindWidget)) UButton* Btn_QualityHigh;
	UPROPERTY(meta = (BindWidget)) UButton* Btn_QualityEpic;
	UPROPERTY(meta = (BindWidget)) USlider* Slider_Sensitivity;
	UPROPERTY(meta = (BindWidget)) UTextBlock* Text_SensitivityValue;
	UPROPERTY(meta = (BindWidget)) UScrollBox* ScrollBox_Keybinds;
	UPROPERTY(meta = (BindWidget)) UButton* Btn_ResetKeybinds;

	/*
		this class and the remappable actions array will be use to dynamically create the keybind row widgets in the settings panel
	*/
	//template class for the keybind row widgets
	UPROPERTY(EditDefaultsOnly, Category = "Settings|Keybinds")
	TSubclassOf<UHordeKeybindRowWidget> KeybindRowClass;
	//array of remappable actions to display in the keybinds scrollbox
	UPROPERTY(EditDefaultsOnly, Category = "Settings|Keybinds")
	TArray<FMenuKeybindActionDef> RemappableActions;

private:
	UFUNCTION() void HandleCloseClicked();
	UFUNCTION() void SetQualityLow() { ApplyGraphicsPreset(0); }
	UFUNCTION() void SetQualityMedium() { ApplyGraphicsPreset(1); }
	UFUNCTION() void SetQualityHigh() { ApplyGraphicsPreset(2); }
	UFUNCTION() void SetQualityEpic() { ApplyGraphicsPreset(3); }
	UFUNCTION() void HandleSensitivityChanged(float Value);
	UFUNCTION() void HandleResetKeybinds();
	UFUNCTION() void OnRowKeybindCommitted() { PopulateKeybinds(); }

	void ApplyGraphicsPreset(int32 Level);
	void UpdateQualityButtonsState(int32 ActiveLevel);
	void PopulateKeybinds();
	
};
