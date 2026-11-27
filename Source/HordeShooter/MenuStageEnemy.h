// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MenuStageReactionInterface.h"
#include "MenuStageEnemy.generated.h"

UCLASS()
class HORDESHOOTER_API AMenuStageEnemy : public AActor, public IMenuStageReactionInterface
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	AMenuStageEnemy();

	virtual void SetMenuReaction_Implementation(EMenuEnemyReaction Reaction) override;

	UPROPERTY(BlueprintReadOnly, Category = "Menu Reaction")
	EMenuEnemyReaction CurrentReaction = EMenuEnemyReaction::IdleDance;

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	class UCapsuleComponent* CapsuleComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	class USkeletalMeshComponent* MeshComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	class UWidgetComponent* SpeechBubbleComp;

	UFUNCTION()
	void HandleActorClicked(AActor* TouchedActor, FKey ButtonPressed);

	UFUNCTION()
	void OpenArsenalInMenu();

};
