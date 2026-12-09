// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "HordeRadialProgressBar.generated.h"

/**
 * 
 */
UCLASS()
class HORDESHOOTER_API UHordeRadialProgressBar : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintImplementableEvent, Category = "Progress")
	void SetPercent(float InPercent);
	
};
