// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MenuStageReactionInterface.h"
#include "HordeMainMenuWidget.generated.h"

class UButton;
class USlider;
class UTextBlock;
class UScrollBox;
class UWidgetSwitcher;
class UWidgetAnimation;
class UHordeKeybindRowWidget;
class UCanvasPanel;

USTRUCT()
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
class HORDESHOOTER_API UHordeMainMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	//public so the 3d enemy and speech bubble can open it direclty on click
	UFUNCTION(BlueprintCallable, Category = "Menu Navigation")
	void OpenArsenalOverlay();
	

protected:
	virtual void NativeConstruct() override;

	//LEFT NAVIGATION PANEL
	UPROPERTY(meta = (BindWidget)) UCanvasPanel* Panel_LeftMenu;
	UPROPERTY(meta = (BindWidget)) UButton* Btn_Play;
	UPROPERTY(meta = (BindWidget)) UButton* Btn_Arsenal;
	UPROPERTY(meta = (BindWidget)) UButton* Btn_Settings;
	UPROPERTY(meta = (BindWidget)) UButton* Btn_Credits;
	UPROPERTY(meta = (BindWidget)) UButton* Btn_Exit;
	UPROPERTY(meta = (BindWidget)) UWidget* Badge_ArsenalNotification;
	UPROPERTY(Transient, meta = (BindWidgetAnim)) UWidgetAnimation* Anim_PulsingBadge;

	//MODAL OVERLAYS
	UPROPERTY(meta = (BindWidget)) UWidget* Overlay_Arsenal;
	UPROPERTY(meta = (BindWidget)) UWidget* Overlay_Settings;
	UPROPERTY(meta = (BindWidget)) UWidget* Overlay_Credits;
	UPROPERTY(meta = (BindWidget)) UButton* Btn_CloseArsenal;
	UPROPERTY(meta = (BindWidget)) UButton* Btn_CloseSettings;
	UPROPERTY(meta = (BindWidget)) UButton* Btn_CloseCredits;

	//INTEL AND ARSENAL PANEL
	UPROPERTY(meta = (BindWidget)) UButton* Btn_TabWeapons;
	UPROPERTY(meta = (BindWidget)) UButton* Btn_TabEnemies;
	UPROPERTY(meta = (BindWidget)) UButton* Btn_TabEnergies;
	UPROPERTY(meta = (BindWidget)) UWidgetSwitcher* Switcher_ArsenalTabs;

	//SETTINGS PANEL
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
	//button click handlers
	UFUNCTION() void HandlePlayClicked();
	UFUNCTION() void HandleArsenalClicked();
	UFUNCTION() void HandleSettingsClicked();
	UFUNCTION() void HandleCreditsClicked();
	UFUNCTION() void HandleExitClicked();
	UFUNCTION() void HandleCloseModalsClicked();
	UFUNCTION() void HideMainMenuPanel();
	UFUNCTION() void ShowMainMenuPanel();

	//arsenal tab click handlers
	UFUNCTION() void SelectTabWeapons();
	UFUNCTION() void SelectTabEnemies();
	UFUNCTION() void SelectTabEnergies();

	//settings panel handlers
	UFUNCTION() void SetQualityLow() { ApplyGraphicsPreset(0); }
	UFUNCTION() void SetQualityMedium() { ApplyGraphicsPreset(1); }
	UFUNCTION() void SetQualityHigh() { ApplyGraphicsPreset(2); }
	UFUNCTION() void SetQualityEpic() { ApplyGraphicsPreset(3); }
	UFUNCTION() void HandleSensitivityChanged(float Value);
	UFUNCTION() void HandleResetKeybinds();

	//button hover handlers to drive 3d stage enemy reactions
	UFUNCTION() void OnPlayHovered() { SetHoverReaction(EMenuEnemyReaction::Panic); }
	UFUNCTION() void OnPlayUnhovered() { SetHoverReaction(EMenuEnemyReaction::Idle); }
	UFUNCTION() void OnExitHovered() { SetHoverReaction(EMenuEnemyReaction::CrossArms); }
	UFUNCTION() void OnExitUnhovered() { SetHoverReaction(EMenuEnemyReaction::Idle); }
	UFUNCTION() void OnCreditsHovered() { SetHoverReaction(EMenuEnemyReaction::Clap); }
	UFUNCTION() void OnCreditsUnhovered() { SetHoverReaction(EMenuEnemyReaction::Idle); }
	UFUNCTION() void OnArsenalHovered() { SetHoverReaction(EMenuEnemyReaction::Flex); }
	UFUNCTION() void OnArsenalUnhovered() { SetHoverReaction(EMenuEnemyReaction::Idle); }
	UFUNCTION() void OnSettingsHovered() { SetHoverReaction(EMenuEnemyReaction::Confused); }
	UFUNCTION() void OnSettingsUnhovered(){ SetHoverReaction(EMenuEnemyReaction::Idle); }

	EMenuEnemyReaction ActiveOverlayReaction = EMenuEnemyReaction::Idle;
	void SetHoverReaction(EMenuEnemyReaction HoverReaction);

	//internal helpers
	void HideAllOverlays();
	void ApplyGraphicsPreset(int32 Level);
	void UpdateQualityButtonsState(int32 ActiveLevel);
	void PopulateKeybinds();
	void BroadcastEnemyReaction(EMenuEnemyReaction Reaction);

	UPROPERTY()
	TScriptInterface<IMenuStageReactionInterface> CachedStageEnemy;
};
