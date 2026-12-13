// Fill out your copyright notice in the Description page of Project Settings.


#include "HordeShooterHUDWidget.h"

#include "Components/TextBlock.h"
#include "Components/ProgressBar.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Kismet/GameplayStatics.h"
#include "HordeShooterCharacter.h"
#include "HordeShooterPlayerController.h"
#include "HordeSettingsWidget.h"
#include "HordeArsenalWidget.h"
#include "HordeGameInstance.h"
#include "HordeRadialProgressBar.h"

void UHordeShooterHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();

    if(HealthBar) HealthBar->SetVisibility(ESlateVisibility::Visible);
	if(AmmoInMagazine) AmmoInMagazine->SetVisibility(ESlateVisibility::Visible);
	if(TotalAmmo) TotalAmmo->SetVisibility(ESlateVisibility::Visible);
	if(CurrentLifeCores) CurrentLifeCores->SetVisibility(ESlateVisibility::Visible);
	if(MaxLifeCores) MaxLifeCores->SetVisibility(ESlateVisibility::Visible);
	if(GameOverPanel) GameOverPanel->SetVisibility(ESlateVisibility::Hidden);
	if(UpgradePanel) UpgradePanel->SetVisibility(ESlateVisibility::Hidden);
	if(PausePanel) PausePanel->SetVisibility(ESlateVisibility::Hidden);
	HideSubOverlays();

	if(RestartButton) RestartButton->OnClicked.AddDynamic(this, &UHordeShooterHUDWidget::OnRestartClicked);
	if(Btn_UpgradeDamage) Btn_UpgradeDamage->OnClicked.AddDynamic(this, &UHordeShooterHUDWidget::OnDamageUpgradeClicked);
	if(Btn_UpgradeHealth) Btn_UpgradeHealth->OnClicked.AddDynamic(this, &UHordeShooterHUDWidget::OnHealthUpgradeClicked);
	if(Btn_UpgradeAmmo) Btn_UpgradeAmmo->OnClicked.AddDynamic(this, &UHordeShooterHUDWidget::OnAmmoUpgradeClicked);
	if(Btn_Resume) Btn_Resume->OnClicked.AddDynamic(this, &UHordeShooterHUDWidget::HandleResumeClicked);
	if(Btn_PauseSettings) Btn_PauseSettings->OnClicked.AddDynamic(this, &UHordeShooterHUDWidget::HandlePauseSettingsClicked);
	if(Btn_PauseIntel) Btn_PauseIntel->OnClicked.AddDynamic(this, &UHordeShooterHUDWidget::HandlePauseIntelClicked);
	if(Btn_Restart) Btn_Restart->OnClicked.AddDynamic(this, &UHordeShooterHUDWidget::HandleRestartClicked);
	if(Btn_ExitToMainMenu) Btn_ExitToMainMenu->OnClicked.AddDynamic(this, &UHordeShooterHUDWidget::HandleExitToMainMenuClicked);

	if(SurgeOverlay)
	{
		SurgeOverlay->SetVisibility(ESlateVisibility::HitTestInvisible);
		SurgeOverlay->SetRenderOpacity(0.0f);
	}
	if(InvulnerabilityOverlay)
	{
		InvulnerabilityOverlay->SetVisibility(ESlateVisibility::HitTestInvisible);
		InvulnerabilityOverlay->SetRenderOpacity(0.0f);
	}

	if(HazardOverlay)
	{
		HazardOverlay->SetVisibility(ESlateVisibility::HitTestInvisible);
		HazardOverlay->SetRenderOpacity(0.0f);
	}

	if(SubWidget_Settings)
	{
		SubWidget_Settings->OnSettingsClosed.AddDynamic(this, &UHordeShooterHUDWidget::OnSubSettingsClosed);
	}
	if(SubWidget_Arsenal)
	{
		SubWidget_Arsenal->OnArsenalClosed.AddDynamic(this, &UHordeShooterHUDWidget::OnSubArsenalClosed);
	}

	if(StartPromptPanel)
	{
		StartPromptPanel->SetVisibility(ESlateVisibility::HitTestInvisible);
		if(Anim_PulsingPrompt) PlayAnimation(Anim_PulsingPrompt, 0.0f, 0, EUMGSequencePlayMode::Forward, 1.0f);
	}

	if(AHordeShooterCharacter* Player = Cast<AHordeShooterCharacter>(GetOwningPlayerPawn()))
	{
		Player->OnHazardOverlapChanged.AddDynamic(this, &UHordeShooterHUDWidget::HandleHazardOverlapChanged);
	}

	ToggleCrosshair(true);
	ToggleAltFireCooldown(false);
}

void UHordeShooterHUDWidget::NativeDestruct()
{
	if(AHordeShooterCharacter* Player = Cast<AHordeShooterCharacter>(GetOwningPlayerPawn()))
	{
		Player->OnHazardOverlapChanged.RemoveDynamic(this, &UHordeShooterHUDWidget::HandleHazardOverlapChanged);
	}

	Super::NativeDestruct();
}

void UHordeShooterHUDWidget::UpdateAmmo(int32 CurrentAmmo, int32 TotalAmmoReserve)
{
    if(AmmoInMagazine && TotalAmmo)
    {
        AmmoInMagazine->SetText(FText::AsNumber(CurrentAmmo));
        TotalAmmo->SetText(FText::AsNumber(TotalAmmoReserve));
    }
}

void UHordeShooterHUDWidget::UpdateLifeCoresAmount(int32 CurrentAmount, int32 MaxAmmount)
{
	if(CurrentLifeCores && MaxLifeCores)
	{
		CurrentLifeCores->SetText(FText::AsNumber(CurrentAmount));
		MaxLifeCores->SetText(FText::AsNumber(MaxAmmount));
	}
}

void UHordeShooterHUDWidget::UpdateStyleMeter(float Progress)
{
	if (StyleKillBar)
	{
		StyleKillBar->SetPercent(Progress);
	}
}

void UHordeShooterHUDWidget::ToggleCrosshair(bool bShow)
{
    if(CrossHair)
    {
        CrossHair->SetVisibility(bShow ? ESlateVisibility::Visible : ESlateVisibility::Hidden);
    }
}


void UHordeShooterHUDWidget::UpdateHealth(float CurrentHealth, float MaxHealth)
{
    if(HealthBar)
    {
        HealthBar->SetPercent(FMath::Clamp(CurrentHealth/MaxHealth, 0.f, 1.f));
    }   
}

void UHordeShooterHUDWidget::UpdateDashBars(int32 AvailableDashes, float TimeRemaining, float TotalCooldown, bool bCanDash)
{
	if(!DashBar1 || !DashBar2) return;

	//set color based on whether the player can dash or not
	FLinearColor ActiveColor = FLinearColor(0.0f, 0.8f, 1.0f, 1.0f); //Cyan
	FLinearColor LockedColor = FLinearColor(0.3f, 0.3f, 0.3f, 1.0f); //Grey

	FLinearColor CurrentColor = bCanDash ? ActiveColor : LockedColor;
	DashBar1->SetFillColorAndOpacity(CurrentColor);
	DashBar2->SetFillColorAndOpacity(CurrentColor);

	//STATE 3: fully charged
	if(AvailableDashes == 2)
	{
		DashBar1->SetPercent(1.0f);
		DashBar2->SetPercent(1.0f);
		return;
	}

	//calculate overall progress percentage:
	float Progress = 1.f - (TimeRemaining/TotalCooldown);

	//STATE 2: one dash used
	if(AvailableDashes == 1)
	{
		DashBar1->SetPercent(1.0f); // Left bar stays full
		DashBar2->SetPercent(Progress); // Right bar fills up
	}

	//STATE 1: both dases used (long penalty cooldown)
	else if(AvailableDashes == 0)
	{
		//we split the progress into two halves, one for each bar
		if(Progress < 0.5f)
		{
			//DashBar1 fills up first and DashBar2 stays empty
			DashBar1->SetPercent(Progress * 2.0f);
			DashBar2->SetPercent(0.0f);
		}
		else
		{
			DashBar1->SetPercent(1.0f); //left bar stays full
			DashBar2->SetPercent((Progress - 0.5f) * 2.0f); //right bar fills up
		}
	} 
}

void UHordeShooterHUDWidget::ShowGameOver()
{
	if(GameOverPanel)
	{
        ToggleCrosshair(false);
        if(HealthBar) HealthBar->SetVisibility(ESlateVisibility::Hidden);
	    if(AmmoInMagazine) AmmoInMagazine->SetVisibility(ESlateVisibility::Hidden);
	    if(TotalAmmo) TotalAmmo->SetVisibility(ESlateVisibility::Hidden);

		GameOverPanel->SetVisibility(ESlateVisibility::Visible);

		if(GameOverFadeAnim)
		{
			PlayAnimation(GameOverFadeAnim);
		}
	}
}


void UHordeShooterHUDWidget::OnRestartClicked()
{
    UWorld* World = GetWorld();
    if(World)
    {
        if (APlayerController* PC = GetOwningPlayer())
		{
			PC->bShowMouseCursor = false;
			PC->SetInputMode(FInputModeGameOnly());
		}

        UGameplayStatics::SetGamePaused(World, false);
        
        FString SafeLevelName = UGameplayStatics::GetCurrentLevelName(World, true);
		UGameplayStatics::OpenLevel(World, FName(*SafeLevelName));
    }
}

void UHordeShooterHUDWidget::ShowDamageIndicator(float Angle)
{
	if(DamageIndicatorClass && IndicatorCanvas)
	{
		//spawn sub-widget
		UUserWidget* IndicatorWidget = CreateWidget<UUserWidget>(this, DamageIndicatorClass);
		if(IndicatorWidget)
		{
			//add this subwidget to the specific canvas panel
			UCanvasPanelSlot* CanvasSlot = IndicatorCanvas->AddChildToCanvas(IndicatorWidget);
			if(CanvasSlot)
			{
				CanvasSlot->SetAnchors(FAnchors(0.5f));
				CanvasSlot->SetAlignment(FVector2D(0.5f, 0.5f));
				CanvasSlot->SetPosition(FVector2D(0.f, 0.f));
				CanvasSlot->SetAutoSize(true);
			}

			//rotate the widget to face teh damage source
			IndicatorWidget->SetRenderTransformAngle(Angle);
		}
	}
}

void UHordeShooterHUDWidget::ShowUpgradeScreen()
{
	

	if(UpgradePanel)
	{
		ToggleCrosshair(false);
		UpgradePanel->SetVisibility(ESlateVisibility::Visible);
	}
}

void UHordeShooterHUDWidget::ToggleSurgeOverlay(bool bIsActive)
{
	if(SurgeFadeAnim)
	{
		float CurrentTime = GetAnimationCurrentTime(SurgeFadeAnim);
		EUMGSequencePlayMode::Type PlayMode = bIsActive ? EUMGSequencePlayMode::Forward : EUMGSequencePlayMode::Reverse;

		PlayAnimation(SurgeFadeAnim, CurrentTime, 1, PlayMode);
	}
}

void UHordeShooterHUDWidget::ToggleInvulnerabilityEffect(bool bIsActive)
{
	if(InvulFadeAnim)
	{
		float CurrentTime = GetAnimationCurrentTime(InvulFadeAnim);
		EUMGSequencePlayMode::Type PlayMode = bIsActive ? EUMGSequencePlayMode::Forward : EUMGSequencePlayMode::Reverse;

		PlayAnimation(InvulFadeAnim, CurrentTime, 1, PlayMode);
	}
}

void UHordeShooterHUDWidget::HandleHazardOverlapChanged(bool bIsInHazard)
{
	if(!HazardOverlay) return;

	if(HazardFadeAnim)
	{
		float CurrentTime = GetAnimationCurrentTime(HazardFadeAnim);
		EUMGSequencePlayMode::Type PlayMode = bIsInHazard ? EUMGSequencePlayMode::Forward : EUMGSequencePlayMode::Reverse;

		PlayAnimation(HazardFadeAnim, CurrentTime, 1, PlayMode);
	}
}

void UHordeShooterHUDWidget::OnDamageUpgradeClicked()
{
	ExecuteUpgrade(EPlayerUpgradeType::WeaponDamage);
}

void UHordeShooterHUDWidget::OnHealthUpgradeClicked()
{
	ExecuteUpgrade(EPlayerUpgradeType::MaxHealth);
}

void UHordeShooterHUDWidget::OnAmmoUpgradeClicked()
{
	ExecuteUpgrade(EPlayerUpgradeType::AmmoCapacity);
}

void UHordeShooterHUDWidget::ExecuteUpgrade(EPlayerUpgradeType UpgradeType)
{
	if(AHordeShooterCharacter* PlayerChar = Cast<AHordeShooterCharacter>(GetOwningPlayerPawn()))
	{
		if(PlayerChar->ProgressionComponent) PlayerChar->ProgressionComponent->ApplyUpgrade(UpgradeType);
	}

	//restore combat HUD
	if(UpgradePanel) UpgradePanel->SetVisibility(ESlateVisibility::Hidden);
	ToggleCrosshair(true);

	//unpause game and restore input:
	if(AHordeShooterPlayerController* PC = Cast<AHordeShooterPlayerController>(GetOwningPlayer()))
	{
		PC->bShowMouseCursor = false;
		PC->SetInputMode(FInputModeGameOnly());
	}
	
	UGameplayStatics::SetGamePaused(GetWorld(), false);
}

void UHordeShooterHUDWidget::ShowPauseMenu()
{
	ToggleCrosshair(false);
	HideSubOverlays();
	if(PausePanel) PausePanel->SetVisibility(ESlateVisibility::Visible);
}

void UHordeShooterHUDWidget::HidePauseMenu()
{
	HideSubOverlays();
	if(PausePanel) PausePanel->SetVisibility(ESlateVisibility::Hidden);
	ToggleCrosshair(true);
}

bool UHordeShooterHUDWidget::IsPauseMenuVisible() const
{
	return PausePanel && PausePanel->GetVisibility() == ESlateVisibility::Visible;
}

void UHordeShooterHUDWidget::HideStartPrompt()
{
	if(StartPromptPanel)
	{
		if(Anim_PulsingPrompt) StopAnimation(Anim_PulsingPrompt);
		StartPromptPanel->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UHordeShooterHUDWidget::HandleResumeClicked()
{
	if(APlayerController* PC = GetOwningPlayer())
	{
		UGameplayStatics::SetGamePaused(GetWorld(), false);
		PC->SetInputMode(FInputModeGameOnly());
		PC->bShowMouseCursor = false;
	}
	HidePauseMenu();
}

void UHordeShooterHUDWidget::HandlePauseSettingsClicked()
{
	if(SubWidget_Settings)
	{
		SubWidget_Settings->RefreshSettings();
		SubWidget_Settings->SetVisibility(ESlateVisibility::Visible);
	}
}

void UHordeShooterHUDWidget::HandlePauseIntelClicked()
{
	if(SubWidget_Arsenal)
	{
		SubWidget_Arsenal->ResetToWeaponsTab();
		SubWidget_Arsenal->SetVisibility(ESlateVisibility::Visible);
	}
}

void UHordeShooterHUDWidget::HandleRestartClicked()
{
	UWorld* World = GetWorld();
	if(!World) return;

	if(APlayerController* PC = GetOwningPlayer())
	{
		PC->bShowMouseCursor = false;
		PC->SetInputMode(FInputModeGameOnly());
	}
	UGameplayStatics::SetGamePaused(World, false);
	FString CurrentLevel = UGameplayStatics::GetCurrentLevelName(World, true);
	UGameplayStatics::OpenLevel(World, FName(*CurrentLevel));
}

void UHordeShooterHUDWidget::HandleExitToMainMenuClicked()
{
	UWorld* World = GetWorld();
	if(!World) return;

	UGameplayStatics::SetGamePaused(World, false);

	if(UHordeGameInstance* GI = Cast<UHordeGameInstance>(GetGameInstance()))
	{
		UGameplayStatics::OpenLevel(World, GI->MainMenuLevelName);
	}
	else
	{
		UGameplayStatics::OpenLevel(World, FName("L_MainMenu"));
	}
}

void UHordeShooterHUDWidget::OnSubSettingsClosed()
{
	if(SubWidget_Settings) SubWidget_Settings->SetVisibility(ESlateVisibility::Hidden);
}

void UHordeShooterHUDWidget::OnSubArsenalClosed()
{
	if(SubWidget_Arsenal) SubWidget_Arsenal->SetVisibility(ESlateVisibility::Hidden);
}

void UHordeShooterHUDWidget::HideSubOverlays()
{
	if(SubWidget_Settings) SubWidget_Settings->SetVisibility(ESlateVisibility::Hidden);
	if(SubWidget_Arsenal)  SubWidget_Arsenal->SetVisibility(ESlateVisibility::Hidden);
}

void UHordeShooterHUDWidget::ToggleAltFireCooldown(bool bShow)
{
	if(AltFireRadialProgressBar)
	{
		AltFireRadialProgressBar->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void UHordeShooterHUDWidget::UpdateAltFireCooldown(float Progress, bool bIsReady)
{
	if(!AltFireRadialProgressBar) return;

	AltFireRadialProgressBar->SetPercent(Progress);
}