// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "DamageableInterface.h"
#include "HordeShooterPickup.h"

#include "HordeShooterEnemy.generated.h"

class UAnimMontage;
class UAudioComponent;
class USoundBase;
class UNiagaraComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnAttackFinishedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEnemyKilledSignature, AHordeShooterEnemy*, KilledEnemy);

USTRUCT(BlueprintType)
struct FAmmoDropConfig
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly)
	EPickupSize Size = EPickupSize::Small;

	UPROPERTY(EditDefaultsOnly, meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DropChance = 0.2f; //20% chance to drop this pickup size
};

USTRUCT(BlueprintType)
struct FHealthDropConfig
{
	GENERATED_BODY()

	//drop size when melee attack
	UPROPERTY(EditDefaultsOnly, Category = "Health Drops")
	EPickupSize MeleeDropSize = EPickupSize::Small;

	//dropsize when proximity attacjk with gun
	UPROPERTY(EditDefaultsOnly, Category = "Health Drops")
	EPickupSize ProximityDropSize = EPickupSize::Medium;

	// How close does the player need to be to trigger the Proximity Drop?
	UPROPERTY(EditDefaultsOnly, Category = "Health Drops")
	float ProximityRadius = 400.0f;
};

UCLASS()
class HORDESHOOTER_API AHordeShooterEnemy : public ACharacter, public IDamageableInterface
{
	GENERATED_BODY()

public:
	// Sets default values for this character's properties
	AHordeShooterEnemy();


	//STATS:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Stats")
	float MaxHealth = 100.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat|Stats")
	float CurrentHealth;

	//True: this enemy gets obliterated by one shot melee, False otherwise.
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Stats")
	bool bIsFodder = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Stats")
	float AttackRange = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Stats")
	float FleeRange = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Stats")
	float AttackDamage = 10.f;

	
	//MOVEMENT SPEEDS:
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Combat|Movement")
	float WalkSpeed = 500.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Combat|Movement")
	float SprintSpeed = 500.0f;


	//AI behaviour flags:
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Combat|AI")
	bool bAlwaysFacePlayer = false; // True = uses 4-way strafing animations. False = uses 1-way forward animation

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Combat|AI")
	bool bStopToAttack = false; // True = halts to play attack anim. False = plays attack anim while moving

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Combat|AI")
	bool bStrafeDuringCooldown = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Combat|AI")
	bool bCancelsAttackInFleeRange = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Combat|AI")
	bool bChargeOnPlayerWhileAttacking = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Combat|AI")
	float AttackCooldown = 0.f;

	//Instanty aborts any ongoing attack:
	void CancelAttack();


	//DROPPED PICKUPS:
	//list of possible drops for this enemy
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Drops")
	TArray<FAmmoDropConfig> AmmoDrops;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Drops")
	FHealthDropConfig HealthDropSettings;
	

	
	//Maps specific bone name to damage multipliers.
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Combat|Stats")
	TMap<FName, float> BoneDamageMultipliers;
  

	//Action Montages (C++):
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Animation")
	TArray<UAnimMontage*> AttackMontages;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Animation")
	TArray<UAnimMontage*> HitReactionMontages;


	//Audio:
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Components")
	UAudioComponent* SprintAudioComp;

	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Combat|Audio")
	USoundBase* AttackSound;


	//STATE flags (read by AI controller):
	bool bIsAttacking = false;
	bool bIsStunned = false;
	bool bIsDead = false;


	//COMBAT ACTIONS:
	virtual void PerformAttack();
	void PlayHitReaction();

	UFUNCTION(BlueprintCallable)
	void ExecuteAttack(); //called by anim notify to apply damage to player


	//broadcast to AI controller when attack anim finishes.
	FOnAttackFinishedSignature OnAttackFinished;

	//broadcast to wave manager when enemy dies.
	UPROPERTY(BlueprintAssignable, Category = "Events")
	FOnEnemyKilledSignature OnEnemyKilled;

	//POOLING SYSTEM:
	bool bIsActive = false; //used by the horde wave manager to track if the enemy is currently active

	virtual void ActivateEnemy(const FTransform& SpawnTransform, const TArray<float>& DifficultyMultipliers); //for Difficulty multipliers index 0 is Attack multplier, index 1 is Health multiplier.
	virtual void DeactivateEnemy();

	//returns true if healed, false if dead or already at max health.
	virtual bool Heal(float HealAmount);

	void SetEnraged(bool bEnrage);
	bool IsEnraged() const{ return bIsEnraged; }

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

	//Intercept the Engine's hard KillZ deletion
	virtual void FellOutOfWorld(const class UDamageType& dmgType) override;

	//DAMAGE INTERFACE:
	virtual bool ReactToHit(float DamageAmount, const FVector& HitImpulse, FName HitBoneName, FName DamageSource = NAME_None) override;
	virtual void Die();


	//Enraged Config:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat|State")
	bool bIsEnraged = false;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Enraged")
	float EnragedHealthMultiplier = 1.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Enraged")
	float EnragedDamageMultiplier = 1.5f;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Enraged")
	float EnragedSpeedMultiplier = 1.4f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UNiagaraComponent* EnragedVFXComp;

	float BaseWalkSpeed;
	float BaseSprintSpeed;

	// Hook for BP to turn eyes bright red/fire when enraged
	UFUNCTION(BlueprintImplementableEvent, Category = "Combat|Enraged")
	void OnEnragedStateChanged(bool bEnrage);

	//Callback when c++ action montages finishes
	UFUNCTION()
	void OnMontageEnded(UAnimMontage* Montage, bool bInterrupted);

	UFUNCTION(BlueprintCallable, Category = "VFX")
	void DeactivateNiagaraImmediate(UNiagaraComponent* NiagaraComp);

	//HYBRID BP HOOKS for ENEMY VARIENTS:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Combat")
	void OnHit(float DamageAmount); 
	virtual void OnHit_Implementation(float DamageAmount); //default c++ implementation.

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Combat")
	void OnDeath(); 
	virtual void OnDeath_Implementation(); //default c++ implementation.

	//defaults to the actor center, but bosses can offset it
	virtual FVector GetLootDropLocation() const { return GetActorLocation(); }

	//cache these so pooling doesnt cause infinite compound scaling
	float BaseMaxHealth;
	float BaseAttackDamage;
	
	FName LastDamageSource;

private:
	FVector LastHitImpulse;
	FName LastHitBoneName;
	FTimerHandle DespawnTimerHandle;

	class 
	AHordeWaveManager* CachedWaveManager = nullptr; //cached reference to the wave manager for spawning ammo drops

	UPROPERTY()
	TObjectPtr<UAudioComponent> AttackSoundRef = nullptr;

};
