// Fill out your copyright notice in the Description page of Project Settings.


#include "HordeMainMenuWidget.h"
#include "HordeArsenalWidget.h"
#include "HordeSettingsWidget.h"
#include "HordeGameInstance.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Animation/WidgetAnimation.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "ShaderPipelineCache.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"

void UHordeMainMenuWidget::NativeConstruct()
{
    Super::NativeConstruct();

    //1. cache the 3d stage enemy
    TArray<AActor*> FoundActors;
    UGameplayStatics::GetAllActorsWithInterface(GetWorld(), UMenuStageReactionInterface::StaticClass(), FoundActors);
    if(FoundActors.Num() > 0) CachedStageEnemy = FoundActors[0];

    //2. hide all overlays
    HideAllOverlays();
    ShowMainMenuPanel();

    //3. navigation stack bindings
    if(Btn_Play)
    {
        Btn_Play->OnClicked.AddDynamic(this, &UHordeMainMenuWidget::HandlePlayClicked);
        Btn_Play->OnHovered.AddDynamic(this, &UHordeMainMenuWidget::OnPlayHovered);
        Btn_Play->OnUnhovered.AddDynamic(this, &UHordeMainMenuWidget::OnPlayUnhovered);
    }
    if(Btn_Arsenal)
	{
		Btn_Arsenal->OnClicked.AddDynamic(this, &UHordeMainMenuWidget::HandleArsenalClicked);
		Btn_Arsenal->OnHovered.AddDynamic(this, &UHordeMainMenuWidget::OnArsenalHovered);
		Btn_Arsenal->OnUnhovered.AddDynamic(this, &UHordeMainMenuWidget::OnArsenalUnhovered);
	}
	if(Btn_Settings)
	{
		Btn_Settings->OnClicked.AddDynamic(this, &UHordeMainMenuWidget::HandleSettingsClicked);
		Btn_Settings->OnHovered.AddDynamic(this, &UHordeMainMenuWidget::OnSettingsHovered);
		Btn_Settings->OnUnhovered.AddDynamic(this, &UHordeMainMenuWidget::OnSettingsUnhovered);
	}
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

    if(SubWidget_Arsenal)
	{
		SubWidget_Arsenal->OnArsenalClosed.RemoveDynamic(this, &UHordeMainMenuWidget::HandleArsenalClosed);
		SubWidget_Arsenal->OnArsenalClosed.AddDynamic(this, &UHordeMainMenuWidget::HandleArsenalClosed);
	}
	if(SubWidget_Settings)
	{
		SubWidget_Settings->OnSettingsClosed.RemoveDynamic(this, &UHordeMainMenuWidget::HandleSettingsClosed);
		SubWidget_Settings->OnSettingsClosed.AddDynamic(this, &UHordeMainMenuWidget::HandleSettingsClosed);
	}

    if(Btn_CloseCredits) Btn_CloseCredits->OnClicked.AddDynamic(this, &UHordeMainMenuWidget::HandleCloseCreditsClicked);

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
    }

    //8. shader pre-warm check:
    int32 RemainingShaders = FShaderPipelineCache::NumPrecompilesRemaining(); 
    if(RemainingShaders > 0) //shaders yet to compile
    {
        TotalInitialShadersToCompile = RemainingShaders;

        if(Overlay_ShaderPrewarm) Overlay_ShaderPrewarm->SetVisibility(ESlateVisibility::Visible);
		if(Btn_Play) Btn_Play->SetIsEnabled(false);

        GetWorld()->GetTimerManager().SetTimer(
			ShaderPrewarmTimerHandle, 
			this, 
			&UHordeMainMenuWidget::CheckShaderCompilationStatus, 
			0.1f, 
			true
		);
    }
    else //shaders already compiled
    {
        if(Overlay_ShaderPrewarm) Overlay_ShaderPrewarm->SetVisibility(ESlateVisibility::Collapsed);
    }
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
    OpenArsenalOverlay();
}

void UHordeMainMenuWidget::OpenArsenalOverlay()
{
    HideAllOverlays();
    HideMainMenuPanel();

    if(SubWidget_Arsenal)
	{
		SubWidget_Arsenal->ResetToWeaponsTab();
		SubWidget_Arsenal->SetVisibility(ESlateVisibility::Visible);
	}

    //mark HasViewedArsenal in SaveGame and stop the pulsing animation
    if(UHordeGameInstance* GI = Cast<UHordeGameInstance>(GetGameInstance()))
    {
        GI->MarkArsenalViewed();
    }
    if(Anim_PulsingBadge) StopAnimation(Anim_PulsingBadge);
    if(Badge_ArsenalNotification) Badge_ArsenalNotification->SetVisibility(ESlateVisibility::Collapsed);

    ActiveOverlayReaction = EMenuEnemyReaction::Idle;
    BroadcastEnemyReaction(ActiveOverlayReaction);
}

void UHordeMainMenuWidget::HandleSettingsClicked()
{
    HideAllOverlays();
    HideMainMenuPanel();

	if(SubWidget_Settings)
	{
		SubWidget_Settings->RefreshSettings();
		SubWidget_Settings->SetVisibility(ESlateVisibility::Visible);
	}

    //lock reaction to Confused while Settings is open
	ActiveOverlayReaction = EMenuEnemyReaction::Idle;
	BroadcastEnemyReaction(ActiveOverlayReaction);
}

void UHordeMainMenuWidget::HandleCreditsClicked()
{
    HideAllOverlays();
    HideMainMenuPanel();
	if(Overlay_Credits) Overlay_Credits->SetVisibility(ESlateVisibility::Visible);

    //lock reaction to Clap while Credits is open
    ActiveOverlayReaction = EMenuEnemyReaction::Clap;
	BroadcastEnemyReaction(ActiveOverlayReaction);
}

void UHordeMainMenuWidget::HandleExitClicked()
{
    UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

void UHordeMainMenuWidget::HandleCloseCreditsClicked()
{
	HideAllOverlays();
	ShowMainMenuPanel();
}

void UHordeMainMenuWidget::HandleArsenalClosed()
{
	HideAllOverlays();
	ShowMainMenuPanel();
}

void UHordeMainMenuWidget::HandleSettingsClosed()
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
	if (SubWidget_Arsenal) SubWidget_Arsenal->SetVisibility(ESlateVisibility::Hidden);
	if (SubWidget_Settings) SubWidget_Settings->SetVisibility(ESlateVisibility::Hidden);
	if (Overlay_Credits) Overlay_Credits->SetVisibility(ESlateVisibility::Hidden);

    ActiveOverlayReaction = EMenuEnemyReaction::Idle;
	BroadcastEnemyReaction(EMenuEnemyReaction::Idle);
}

void UHordeMainMenuWidget::SetHoverReaction(EMenuEnemyReaction HoverReaction)
{
	//priority rule: do not override reaction if an overlay modal is currently open
	if(ActiveOverlayReaction != EMenuEnemyReaction::Idle)
	{
		return;
	}

	BroadcastEnemyReaction(HoverReaction);
}

void UHordeMainMenuWidget::BroadcastEnemyReaction(EMenuEnemyReaction Reaction)
{
    if(CachedStageEnemy)
	{
		IMenuStageReactionInterface::Execute_SetMenuReaction(CachedStageEnemy.GetObject(), Reaction);
	}
}

void UHordeMainMenuWidget::CheckShaderCompilationStatus()
{
    int32 Remaining = FShaderPipelineCache::NumPrecompilesRemaining();

    //update the progress bar:
    if(TotalInitialShadersToCompile > 0 && ProgressBar_ShaderPrewarm)
    {
        int32 Compiled = TotalInitialShadersToCompile - Remaining;
        float Progress = FMath::Clamp(static_cast<float>(Compiled) / static_cast<float>(TotalInitialShadersToCompile), 0.0f, 1.0f);

        ProgressBar_ShaderPrewarm->SetPercent(Progress);

        if(Text_ShaderPrewarmStatus)
		{
			FString StatusString = FString::Printf(TEXT("COMPILING SHADERS... %d%% (%d/%d REMAINING)"), FMath::RoundToInt(Progress * 100.0f), Remaining, TotalInitialShadersToCompile);
			Text_ShaderPrewarmStatus->SetText(FText::FromString(StatusString));
		}
    }

    //if compilation complete:
    if(Remaining <= 0)
	{
		GetWorld()->GetTimerManager().ClearTimer(ShaderPrewarmTimerHandle);

		if(Btn_Play) Btn_Play->SetIsEnabled(true);
		if(Overlay_ShaderPrewarm)
		{
			Overlay_ShaderPrewarm->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
}




