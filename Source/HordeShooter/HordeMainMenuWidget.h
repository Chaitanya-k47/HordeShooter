// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MenuStageReactionInterface.h"
#include "HordeMainMenuWidget.generated.h"

class UButton;
class UWidgetAnimation;
class UCanvasPanel;
class UHordeArsenalWidget;
class UHordeSettingsWidget;
class UProgressBar;
class UTextBlock;

/**
 * 
 */
UCLASS()
class HORDESHOOTER_API UHordeMainMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:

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

	//MODULAR REUSABLE OVERLAYS
	UPROPERTY(meta = (BindWidget)) UHordeArsenalWidget* SubWidget_Arsenal;
	UPROPERTY(meta = (BindWidget)) UHordeSettingsWidget* SubWidget_Settings;

	//CREDITS MODAL
	UPROPERTY(meta = (BindWidget)) UWidget* Overlay_Credits;
	UPROPERTY(meta = (BindWidget)) UButton* Btn_CloseCredits;

	//PRE_WARM SHADER OVERLAY
	UPROPERTY(meta = (BindWidget))
	UWidget* Overlay_ShaderPrewarm;

	UPROPERTY(meta = (BindWidget))
	UProgressBar* ProgressBar_ShaderPrewarm;

	UPROPERTY(meta = (BindWidget))
	UTextBlock* Text_ShaderPrewarmStatus;

private:
	//button click handlers
	UFUNCTION() void HandlePlayClicked();
	UFUNCTION() void HandleArsenalClicked();
	UFUNCTION() void HandleSettingsClicked();
	UFUNCTION() void HandleCreditsClicked();
	UFUNCTION() void HandleExitClicked();
	UFUNCTION() void HandleCloseCreditsClicked();

	//sub-widget Delegate Callbacks
	UFUNCTION() void HandleArsenalClosed();
	UFUNCTION() void HandleSettingsClosed();

	//left Menu Visibility Helpers
	UFUNCTION() void HideMainMenuPanel();
	UFUNCTION() void ShowMainMenuPanel();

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
	void BroadcastEnemyReaction(EMenuEnemyReaction Reaction);

	//internal helpers
	void HideAllOverlays();

	UPROPERTY()
	TScriptInterface<IMenuStageReactionInterface> CachedStageEnemy;

	//shader compilation:
	FTimerHandle ShaderPrewarmTimerHandle;
	int32 TotalInitialShadersToCompile = 0;
	void CheckShaderCompilationStatus();
};
