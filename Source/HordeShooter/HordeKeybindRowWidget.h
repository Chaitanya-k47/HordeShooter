// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Framework/Commands/InputChord.h"
#include "HordeKeybindRowWidget.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnKeybindCommittedSignature);

class UTextBlock;
class UInputKeySelector;

/**
 * 
 */
UCLASS()
class HORDESHOOTER_API UHordeKeybindRowWidget : public UUserWidget
{
	GENERATED_BODY()
	
public:
	//initialize the row with the action mapping name, display name, and current key
	void InitRow(FName InMappingName, const FText &InDisplayName, const FKey &CurrentKey);

	UPROPERTY(BlueprintAssignable, Category = "Keybinds")
	FOnKeybindCommittedSignature OnKeybindCommitted;

	FName GetActionMappingName() const { return ActionMappingName; }

protected: 
	virtual void NativeConstruct() override;

	UPROPERTY(meta = (BindWidget))
	UTextBlock* Text_ActionName;

	UPROPERTY(meta = (BindWidget))
	UInputKeySelector* KeySelector_Action;

	UFUNCTION()
	void HandleKeySelected(FInputChord SelectedKey);

private:
	FName ActionMappingName = NAME_None;

};
