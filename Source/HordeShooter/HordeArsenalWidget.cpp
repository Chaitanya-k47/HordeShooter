// Fill out your copyright notice in the Description page of Project Settings.

#include "HordeArsenalWidget.h"

#include "Components/Button.h"
#include "Components/WidgetSwitcher.h"

void UHordeArsenalWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if(Btn_CloseArsenal)
	{
		Btn_CloseArsenal->OnClicked.RemoveDynamic(this, &UHordeArsenalWidget::HandleCloseClicked);
		Btn_CloseArsenal->OnClicked.AddDynamic(this, &UHordeArsenalWidget::HandleCloseClicked);
	}

	if(Btn_TabWeapons) Btn_TabWeapons->OnClicked.AddDynamic(this, &UHordeArsenalWidget::SelectTabWeapons);
	if(Btn_TabEnemies) Btn_TabEnemies->OnClicked.AddDynamic(this, &UHordeArsenalWidget::SelectTabEnemies);
	if(Btn_TabEnergies) Btn_TabEnergies->OnClicked.AddDynamic(this, &UHordeArsenalWidget::SelectTabEnergies);

	ResetToWeaponsTab();
}

void UHordeArsenalWidget::ResetToWeaponsTab()
{
	SelectTabWeapons();
}

void UHordeArsenalWidget::HandleCloseClicked()
{
	OnArsenalClosed.Broadcast();
}

void UHordeArsenalWidget::SelectTabWeapons()
{
	if(Switcher_ArsenalTabs) Switcher_ArsenalTabs->SetActiveWidgetIndex(0);
}

void UHordeArsenalWidget::SelectTabEnemies()
{
	if(Switcher_ArsenalTabs) Switcher_ArsenalTabs->SetActiveWidgetIndex(1);
}

void UHordeArsenalWidget::SelectTabEnergies()
{
	if(Switcher_ArsenalTabs) Switcher_ArsenalTabs->SetActiveWidgetIndex(2);
}

