// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "HordeShooterEnemy.h"
#include "BlitzkriegerEnemy.generated.h"

class UNiagaraComponent;

/**
 * 
 */
UCLASS()
class HORDESHOOTER_API ABlitzkriegerEnemy : public AHordeShooterEnemy
{
	GENERATED_BODY()
	
public:

	ABlitzkriegerEnemy();

	//we ovverride the attack funtion from base class
	virtual void PerformAttack() override;

	virtual void ActivateEnemy(const FTransform& SpawnTransform, const TArray<float>& DifficultyMultipliers) override;
	virtual void DeactivateEnemy() override;

	//called by anim notify inside the attack montages:
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void CastLightningOnPlayer();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Stats")
	int32 NumberOfLightningsInAWave = 2;

protected:
	virtual void BeginPlay() override;

	//glowing eyes:
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Components")
	UNiagaraComponent* LeftEyeGlow;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Components")
	UNiagaraComponent* RightEyeGlow;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|VFX")
	float NormalEyeIntensity = 1.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|VFX")
	float AttackEyeIntensity = 25.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|VFX")
	float NormalEyeSize = 1.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|VFX")
	float AttackEyeSize = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Stats")
	FVector2D ConsecutiveStrikeDelayRange = FVector2D(0.2f, 0.4f);

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Stats")
	float BaseLightningDamage = 20.0f;

	//for run time scaling
	float CurrentLightningDamage;

private:
	void SetEyeIntensityAndSize(float Intensity, float Size);

	UFUNCTION()
	void OnSpellCastFinished();

	int32 RemainingStrikesToCast = 0;
	FTimerHandle StrikeWaveTimerHandle;

	void ExecuteNextStrikeInWave();

};
