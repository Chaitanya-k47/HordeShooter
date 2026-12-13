// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RodmasterRemnant.generated.h"

class UStaticMeshComponent;
class USphereComponent;
class UNiagaraComponent;
class UAudioComponent;

UCLASS()
class HORDESHOOTER_API ARodmasterRemnant : public AActor
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	ARodmasterRemnant();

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

	bool bPlayerCurrentlyInside = false;
	float CurrentDamageToPlayerPerPulse = 0;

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
};
