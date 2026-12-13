// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "PlayerProgressionComponent.h"
#include "HordeShooterHUDWidget.generated.h"

class UTextBlock;
class UWidget;
class UProgressBar;
class UButton;
class UCanvasPanel;
class UImage;
class UHordeSettingsWidget;
class UHordeArsenalWidget;
class UWidgetAnimation;
class UHordeRadialProgressBar;

UCLASS()
class HORDESHOOTER_API UHordeShooterHUDWidget : public UUserWidget
{
	GENERATED_BODY()


protected:

	// meta=(BindWidget) forces UE to link this C++ variable to the UI element with exact same name
	UPROPERTY(meta = (BindWidget))
	UTextBlock* AmmoInMagazine;

	UPROPERTY(meta = (BindWidget))
	UTextBlock* TotalAmmo;

	UPROPERTY(meta = (BindWidget))
	UTextBlock* CurrentLifeCores;

	UPROPERTY(meta = (BindWidget))
	UTextBlock* MaxLifeCores;

	UPROPERTY(meta = (BindWidget))
	UProgressBar* StyleKillBar;

	UPROPERTY(meta = (BindWidget))
	UWidget* CrossHair;

	UPROPERTY(meta = (BindWidget))
	UProgressBar* HealthBar;

	UPROPERTY(meta = (BindWidget))
	UWidget* GameOverPanel; //a border/canvas containing "Game Over" text and the button

	UPROPERTY(meta = (BindWidget))
	UButton* RestartButton;

	UPROPERTY(meta = (BindWidget))
	UProgressBar* DashBar1; //left Bar

	UPROPERTY(meta = (BindWidget))
	UProgressBar* DashBar2; //right Bar

	UPROPERTY(meta = (BindWidget))
	UHordeRadialProgressBar* AltFireRadialProgressBar;

	UPROPERTY(meta = (BindWidget))
	UCanvasPanel* IndicatorCanvas;

	//bp class for sub widget that shows damage direction indicator
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UUserWidget> DamageIndicatorClass;

	UPROPERTY(meta = (BindWidget))
	UWidget* UpgradePanel;

	UPROPERTY(meta = (BindWidget))
	UButton* Btn_UpgradeDamage;

	UPROPERTY(meta = (BindWidget))
	UButton* Btn_UpgradeHealth;

	UPROPERTY(meta = (BindWidget))
	UButton* Btn_UpgradeAmmo;

	UPROPERTY(meta = (BindWidget))
	UImage* SurgeOverlay;

	UPROPERTY(meta = (BindWidget))
	UImage* InvulnerabilityOverlay;

	UPROPERTY(meta = (BindWidget))
	UImage* HazardOverlay;

	UPROPERTY(Transient, meta = (BindWidgetAnim))
	UWidgetAnimation* GameOverFadeAnim;

	UPROPERTY(Transient, meta = (BindWidgetAnim))
	UWidgetAnimation* SurgeFadeAnim;

	UPROPERTY(Transient, meta = (BindWidgetAnim))
	UWidgetAnimation* InvulFadeAnim;

	UPROPERTY(Transient, meta = (BindWidgetAnim))
	UWidgetAnimation* HazardFadeAnim;

	// --- PAUSE MENU BINDINGS ---
	UPROPERTY(meta = (BindWidget)) UWidget* PausePanel;
	UPROPERTY(meta = (BindWidget)) UButton* Btn_Resume;
	UPROPERTY(meta = (BindWidget)) UButton* Btn_PauseSettings;
	UPROPERTY(meta = (BindWidget)) UButton* Btn_PauseIntel;
	UPROPERTY(meta = (BindWidget)) UButton* Btn_Restart;
	UPROPERTY(meta = (BindWidget)) UButton* Btn_ExitToMainMenu;

	//reusable embedded subwidgets
	UPROPERTY(meta = (BindWidget)) UHordeSettingsWidget* SubWidget_Settings;
	UPROPERTY(meta = (BindWidget)) UHordeArsenalWidget* SubWidget_Arsenal;

	// --- START GAME PROMPT ---
	UPROPERTY(meta = (BindWidget)) UWidget* StartPromptPanel;
	UPROPERTY(Transient, meta = (BindWidgetAnim)) UWidgetAnimation* Anim_PulsingPrompt;

	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

public:

	UFUNCTION()
	void UpdateAmmo(int32 CurrentAmmo, int32 TotalAmmoReserve);

	UFUNCTION()
	void UpdateLifeCoresAmount(int32 CurrentAmount, int32 MaxAmmount);

	void UpdateStyleMeter(float Progress);

	UFUNCTION()
	void UpdateHealth(float CurrentHealth, float MaxHealth);

	UFUNCTION()
	void UpdateDashBars(int32 AvailableDashes, float TimeRemaining, float TotalCooldown, bool bCanDash);
	
	void ToggleCrosshair(bool bShow);
	void ShowGameOver();

	void ShowDamageIndicator(float Angle);

	void ShowUpgradeScreen();

	void ToggleSurgeOverlay(bool bIsActive);

	void ToggleInvulnerabilityEffect(bool bIsActive);

	void ShowPauseMenu();
	void HidePauseMenu();
	bool IsPauseMenuVisible() const;

	void HideStartPrompt();

	void ToggleAltFireCooldown(bool bShow);
	void UpdateAltFireCooldown(float Progress, bool bIsReady);

private:

	UFUNCTION()
	void OnRestartClicked();

	UFUNCTION()
	void OnDamageUpgradeClicked();

	UFUNCTION()
	void OnHealthUpgradeClicked();

	UFUNCTION()
	void OnAmmoUpgradeClicked();

	UFUNCTION()
	void HandleHazardOverlapChanged(bool bIsInHazard);

	void ExecuteUpgrade(EPlayerUpgradeType UpgradeType);

	UFUNCTION() void HandleResumeClicked();
	UFUNCTION() void HandlePauseSettingsClicked();
	UFUNCTION() void HandlePauseIntelClicked();
	UFUNCTION() void HandleRestartClicked();
	UFUNCTION() void HandleExitToMainMenuClicked();

	UFUNCTION() void OnSubSettingsClosed();
	UFUNCTION() void OnSubArsenalClosed();

	void HideSubOverlays();

};
