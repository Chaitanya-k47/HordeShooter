// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DamageableInterface.h"
#include "RodmasterRemnant.generated.h"

class UStaticMeshComponent;
class USphereComponent;
class UNiagaraComponent;
class UAudioComponent;
class AHordeWaveManager;

UCLASS()
class HORDESHOOTER_API ARodmasterRemnant : public AActor, public IDamageableInterface
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	ARodmasterRemnant();

	virtual bool ReactToHit(float DamageAmount, const FVector& HitImpulse, FName HitBoneName, FName DamageSource = NAME_None) override;

	void ActivateRemnant(const FTransform &TargetTransform, const TArray<float>& DifficultyMultipliers);
	void DeactivateRemnant();

	UFUNCTION(BlueprintPure)
	UStaticMeshComponent* GetLegsMeshComp() const{ return LegsMeshComp; }

	bool bIsActive = false;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UStaticMeshComponent* LegsMeshComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	USphereComponent* HazardRadiusComp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UNiagaraComponent* FieldVFX;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UAudioComponent* AmbientAudio;

	UPROPERTY(EditDefaultsOnly, Category = "Remnant|HitFlash")
	TObjectPtr<UMaterialInterface> HitFlashMaterial;

	UPROPERTY(EditDefaultsOnly, Category = "Remnant|HitFlash")
	float HitFlashDuration = 0.1f;

	//STATS:
	UPROPERTY(EditDefaultsOnly, Category = "Remnant|Stats")
	float MaxHealth = 350.0f;

	float CurrentHealth = 350.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Remnant|Stats")
	float MeleeDamageMultiplier = 2.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Remnant|Stats")
	float SurgeDashDamageMultiplier = 3.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Remnant|Stats")
	int32 StylePointsOnDestroyed = 15;

	UPROPERTY(EditDefaultsOnly, Category = "Remnant|Spawning")
	int32 EnragedBatchSize = 2;

	UPROPERTY(EditDefaultsOnly, Category = "Remnant|Spawning")
	float InitialEnragedSpawnDelay = 3.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Remnant|Spawning")
	float EnragedSpawnInterval = 7.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Remnant|Destruction")
	class UNiagaraSystem* DestructionVFX;

	UPROPERTY(EditDefaultsOnly, Category = "Remnant|Destruction")
	class USoundBase* DestructionSFX;


	//hazard field config
	UPROPERTY(EditDefaultsOnly, Category = "Hazard Config")
	float FieldRadius = 600.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Hazard Config")
	float DefaultDamageToPlayerPerPulse = 12.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Hazard Config")
	float HealToEnemiesPerPulse = 25.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Hazard Config")
	float PulseInterval = 0.5f; // 0 tick. pulses twice per second.

private:
	FTimerHandle PulseTimerHandle;
	void ExecuteHazardPulse();

	FTimerHandle EnragedSpawnTimerHandle;
	void SpawnEnragedBatch();
	void DestroyRemnant();

	bool bPlayerCurrentlyInside = false;
	float CurrentDamageToPlayerPerPulse = 0;

	AHordeWaveManager* CachedWaveManager = nullptr;

	UFUNCTION()
	void HandleSphereBeginOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex,
		bool bFromSweep,
		const FHitResult& SweepResult
	);

	UFUNCTION()
	void HandleSphereEndOverlap(
		UPrimitiveComponent* OverlappedComponent,
		AActor* OtherActor,
		UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex
	);

	FTimerHandle HitFlashTimerHandle;
	void TriggerHitFlash();
	void ClearHitFlash();
};
