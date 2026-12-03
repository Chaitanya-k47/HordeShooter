// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "HordeArsenalWidget.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnArsenalClosedSignature);

class UButton;
class UWidgetSwitcher;

/**
 * 
 */
UCLASS()
class HORDESHOOTER_API UHordeArsenalWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(BlueprintAssignable, Category = "Events")
	FOnArsenalClosedSignature OnArsenalClosed;

	UFUNCTION(BlueprintCallable, Category = "Arsenal")
	void ResetToWeaponsTab();

protected:
	virtual void NativeConstruct() override;

	UPROPERTY(meta = (BindWidget)) UButton* Btn_CloseArsenal;
	UPROPERTY(meta = (BindWidget)) UButton* Btn_TabWeapons;
	UPROPERTY(meta = (BindWidget)) UButton* Btn_TabEnemies;
	UPROPERTY(meta = (BindWidget)) UButton* Btn_TabEnergies;
	UPROPERTY(meta = (BindWidget)) UWidgetSwitcher* Switcher_ArsenalTabs;

private:
	UFUNCTION() void HandleCloseClicked();
	UFUNCTION() void SelectTabWeapons();
	UFUNCTION() void SelectTabEnemies();
	UFUNCTION() void SelectTabEnergies();
	
};
