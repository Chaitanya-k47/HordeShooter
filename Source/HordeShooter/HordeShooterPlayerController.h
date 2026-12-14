// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "HordeShooterPlayerController.generated.h"

class UHordeShooterHUDWidget;

UCLASS()
class HORDESHOOTER_API AHordeShooterPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	UPROPERTY()
	UHordeShooterHUDWidget* PlayerHUDWidget; //actual pointer to store the created widget instance

	void ShowGameOverScreen();
	void ShowUpgradeScreen();

	//ANNOUNCER SYSTEM:
	//called when an enemy dies
	//returns 'true' when killed enemy hits the drop threshold for LifeCoreEnergy else returns 'false'
	bool AddKill(FName DamageSource, bool bWasHeadshot, bool bIsAirborne, bool bIsLowHealth);

	//called when player takes damage, to ruin their spree
	void ResetSpree();

	//called when combo window expires
	void ResetMultiKill();

	//add flat style points
	void AddDirectStylePoints(int32 Points);

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

	//UI CONFIG:
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSubclassOf<UHordeShooterHUDWidget> PlayerHUDClass;

	UPROPERTY(EditDefaultsOnly, Category = "Audio|Announcer")
	class USoundConcurrency* AnnouncerConcurrency;

	//ANNOUNCER SYSTEM:
	UPROPERTY(EditDefaultsOnly, Category = "Audio|Announcer") USoundBase* Sound_FirstBlood;
	UPROPERTY(EditDefaultsOnly, Category = "Audio|Announcer") USoundBase* Sound_HeadShot;
	UPROPERTY(EditDefaultsOnly, Category = "Audio|Announcer") USoundBase* Sound_Pancake;
	UPROPERTY(EditDefaultsOnly, Category = "Audio|Announcer") USoundBase* Sound_DoubleKill;
	UPROPERTY(EditDefaultsOnly, Category = "Audio|Announcer") USoundBase* Sound_MultiKill;
	UPROPERTY(EditDefaultsOnly, Category = "Audio|Announcer") USoundBase* Sound_MegaKill;
	UPROPERTY(EditDefaultsOnly, Category = "Audio|Announcer") USoundBase* Sound_UltraKill;
	UPROPERTY(EditDefaultsOnly, Category = "Audio|Announcer") USoundBase* Sound_MonsterKill;
	UPROPERTY(EditDefaultsOnly, Category = "Audio|Announcer") USoundBase* Sound_Massacre;
	UPROPERTY(EditDefaultsOnly, Category = "Audio|Announcer") USoundBase* Sound_Unreal;
	UPROPERTY(EditDefaultsOnly, Category = "Audio|Announcer") USoundBase* Sound_Outstanding;
	UPROPERTY(EditDefaultsOnly, Category = "Audio|Announcer") USoundBase* Sound_KillingSpree;
	UPROPERTY(EditDefaultsOnly, Category = "Audio|Announcer") USoundBase* Sound_Rampage;
	UPROPERTY(EditDefaultsOnly, Category = "Audio|Announcer") USoundBase* Sound_Dominating;
	UPROPERTY(EditDefaultsOnly, Category = "Audio|Announcer") USoundBase* Sound_Unstoppable;
	UPROPERTY(EditDefaultsOnly, Category = "Audio|Announcer") USoundBase* Sound_GodLike;
	UPROPERTY(EditDefaultsOnly, Category = "Audio|Announcer") USoundBase* Sound_ComboKing;
	UPROPERTY(EditDefaultsOnly, Category = "Audio|Announcer") USoundBase* Sound_JackHammer; //melee kill
	UPROPERTY(EditDefaultsOnly, Category = "Audio|Announcer") USoundBase* Sound_TopGun;   //airborne kill
	UPROPERTY(EditDefaultsOnly, Category = "Audio|Announcer") USoundBase* Sound_Retribution;  //low health kill
	UPROPERTY(EditDefaultsOnly, Category = "Audio|Announcer") USoundBase* Sound_Eradication; //blast kill
	UPROPERTY(EditDefaultsOnly, Category = "Audio|Announcer") USoundBase* Sound_BloodBath;
	UPROPERTY(EditDefaultsOnly, Category = "Audio|Announcer") USoundBase* Sound_Rejected; //void kill

	UPROPERTY(EditDefaultsOnly, Category = "Audio|Announcer")
	float MultiKillWindow = 3.f; //3 sec to chain a multikill

	UPROPERTY(EditDefaultsOnly, Category = "Progression|Style")
	int32 StylePointsRequiredForCore = 50;

	UPROPERTY(EditDefaultsOnly, Category = "Progression|Style")
	int32 ActionStyleReward = 1;//standard reward for Headshot, Slam, Melee, Void, AltFire

	UPROPERTY(EditDefaultsOnly, Category = "Progression|Style")
	int32 SpreeStyleReward = 5; //reward every 5 kills without taking damage

	UPROPERTY(EditDefaultsOnly, Category = "Progression|Style")
	int32 MultiKillStyleReward = 5; //reward every 5 rapid kills starting at 10

private:
	bool bHasFirstBlood = false;
	int32 MultiKillCount = 0;
	int32 SpreeCount = 0;
	int32 StylePoints = 0;

	FTimerHandle MultiKillTimerHandle;
	void PlayAnnouncerSound(USoundBase* Sound);

};
