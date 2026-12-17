// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "InputActionValue.h"
#include "DamageableInterface.h"

#include "HordeShooterCharacter.generated.h"

class UInputAction;
class UInputMappingContext;
class UCameraComponent;
class USkeletalMeshComponent;
class USceneComponent;
class HordeShooterWeapon;
class USoundBase;
class UAudioComponent;
class UNiagaraSystem;
class UPlayerProgressionComponent;
class UNiagaraComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnHazardOverlapChanged, bool, bIsInHazard);

UCLASS()
class HORDESHOOTER_API AHordeShooterCharacter : public ACharacter, public IDamageableInterface
{
	GENERATED_BODY()

public:
	// Sets default values for this character's properties
	AHordeShooterCharacter();

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

public:	
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	// Called to bind functionality to input
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	void UpgradeMaxHealth(float BonusHealth);
	void UpgradeAmmoCapacity(float NewAmmoMultiplier);

	//returns true if healed, otherwise returns false;
	bool Heal(float HealAmount);

	//if player falls of the arena:
	void ApplyVoidPenaltyAndRespawn(FVector TargetRespawnLoc);

	UPROPERTY(BlueprintAssignable, Category = "Events")
	FOnHazardOverlapChanged OnHazardOverlapChanged;

	void EnterHazardZone();
	void ExitHazardZone();

	FORCEINLINE float GetLowHealthThreshold() const { return LowHealthThreshold; }

protected:
	//Input actions:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputMappingContext* DefaultMappingContext;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* MoveAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* LookAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* JumpAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* DashAction;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* SlideAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* FireAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* SwitchWeaponAction;
	
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* AimAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* ReloadAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* PauseAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* GenerateArenaAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	UInputAction* MeleeAction;


public:
	//player health:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Player Stats")
	float MaxHealth = 100.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Player Stats")
	float CurrentHealth;

	UPROPERTY(EditDefaultsOnly, Category = "Player Stats")
	float VoidFallDamagePenalty = 20.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Revival")
	int32 CurrentLifeCores = 0;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Revival")
	int32 MaxLifeCores = 3;

	bool AddLifeCore();


	//surge mode:
	void ActivateSurge(float DurationToAdd); //stacks surge meter

	float GetTotalDamageMultiplier() const; //multiplies progression damage by surge damage

	float GetAnimPlayRate() const; //returns rate > 1.0f if surge is active

	UPROPERTY(BlueprintReadOnly, Category = "Surge")
	bool bIsSurgeActive = false;

	UPROPERTY(BlueprintReadOnly, Category = "Surge")
	float SurgeTimeRemaining = 0.0f;

	//first person camera component:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	UCameraComponent* FirstPersonCamera;

	//arms mesh:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mesh")
	USkeletalMeshComponent* CharacterArms;

	//for casting player shadow:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mesh")
	UStaticMeshComponent* ShadowProxyMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Upgrades")
	UPlayerProgressionComponent* ProgressionComponent;


protected:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera")
	USceneComponent* Pivot;

	//MOVEMENT SOUNDS
	UPROPERTY(EditDefaultsOnly, Category = "Sound|Movement")
	USoundBase* JumpSound;

	UPROPERTY(EditDefaultsOnly, Category = "Sound|Movement")
	USoundBase* DashSound;

	UPROPERTY(EditDefaultsOnly, Category = "Sound|Movement")
	USoundBase* FootstepSound;

	UPROPERTY(EditDefaultsOnly, Category = "Sound|Movement")
	float DistancePerFootstep = 250.f; //for pedometer implementation

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Sound|Movement")
	UAudioComponent* SlideAudioComponent;


protected:
	//Hit reaction sound:
	UPROPERTY(EditDefaultsOnly, Category = "Sound|Combat")
	USoundBase* SmallPainSound;

	UPROPERTY(EditDefaultsOnly, Category = "Sound|Combat")
	USoundBase* MediumPainSound;

	UPROPERTY(EditDefaultsOnly, Category = "Sound|Combat")
	USoundBase* LargePainSound;

	UPROPERTY(EditDefaultsOnly, Category = "Sound|Combat")
	USoundBase* DeathSound;

	UPROPERTY(EditDefaultsOnly, Category = "Sound|Combat")
	class USoundConcurrency* PlayerVoiceConcurrency;
	
	//Low Health config:
	UPROPERTY(EditDefaultsOnly, Category = "Player Stats")
	float LowHealthThreshold = 0.25f; // triggers low health effect at 25% health or lower

	bool bIsLowOnHealth = false;
	float CurrentLowHealthWeight = 0.0f;

	void CheckLowHealthState();
	
	UPROPERTY(EditDefaultsOnly, Category = "Sound|Combat")
	USoundBase* HeartBeatSound;

	UPROPERTY(EditDefaultsOnly, Category = "Sound|Combat")
	class USoundConcurrency* HeartbeatConcurrency;

	UPROPERTY(EditDefaultsOnly, Category = "Sound|Combat")
	class USoundMix* LowHealthSoundMix;

	UPROPERTY(EditDefaultsOnly, Category = "Sound|Combat")
	FVector2D HeartBeatDelayRange = FVector2D(0.4f, 0.8f);

	float CurrentHeartBeatDelay = 1.0f;
	FTimerHandle HeartBeatTimerHandle;

	void PlayHeartbeatTick();


	//FP camera FOV config:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|FOV")
	float IdleFOV = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|FOV")
	float RunFOV = 105.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|FOV")
	float DashFOV = 130.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|FOV")
	float RunFOVInterpSpeed = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|FOV")
	float DashFOVInterpSpeed = 8.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Lag")
	float MaxDashCameraLag = 11.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Lag")
	float CameraLagInterpSpeed = 6.f;

	UPROPERTY(BlueprintReadOnly)
	FInputActionValue MouseInputValue;

	UPROPERTY(BlueprintReadOnly)
	FInputActionValue MovementInputValue;


	//CAMERA TILT CONFIG
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Tilt")
	float MaxRunCameraTilt = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Tilt")
	float MaxDashCameraTilt = 2.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera|Tilt")
	float CameraTiltInterpSpeed = 8.0f;


	//Dash config:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Dash")
	float DashSpeed = 8300.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Dash")
	float DashDuration = 0.16f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Dash")
	int32 MaxDashes = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Dash")
	float SingleDashCooldown = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Dash")
	float DoubleDashCooldown = 2.3f;


	//Slide config:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Slide")
	float SlideSpeed = 2000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Slide")
	float SlideDropInterpSpeed = 12.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Slide")
	float SlideGravityMultiplier = 4000.f; //how fast character accelerate down a slope

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Slide")
	float MaxSlideSpeed = 3000.f; //hHard cap

	UPROPERTY(BlueprintReadOnly, Category = "Movement|Slide")
	bool bIsSliding = false;


	//Slam config:
	UPROPERTY(BlueprintReadOnly, Category = "Movement|Slam")
	bool bIsSlamming = false;

	bool bIsSlamDropping = false; //tracks the actual downward rush
	float CachedSlamVelocityZ = 0.0f;

	float SlamStartZ = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Slam")
	float MinSlamSpeed = 5000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Slam")
	float MaxSlamSpeed = 20000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Slam")
	float SlamDropTime = 0.2f; //exactly how many seconds the drop should take

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Slam")
	float MinSlamHeight = 200.f; //minimum fall distance/height to trigger scaling

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Slam")
	float MaxSlamHeight = 1500.f; //height at which the slam causes max damage.

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Slam")
	FVector2D SlamRadiusRange = FVector2D(300.f, 800.f); //min and max radius of slam aoe
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Slam")
	FVector2D SlamDamageRange = FVector2D(5.f, 50.f); //min and max damage of slam aoe

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Slam")
	FVector2D SlamImpulseRange = FVector2D(2000.0f, 6000.0f);

	FTimerHandle SlamHangTimerHandle; //tracks the freeze time

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement|Slam")
	float SlamHangTime = 0.15f;

	UPROPERTY(EditDefaultsOnly, Category = "Movement|Slam")
	TSubclassOf<class UCameraShakeBase> SlamCameraShake;

	UPROPERTY(EditDefaultsOnly, Category = "Movement|Slam")
	UNiagaraSystem* SlamVFX;

	UPROPERTY(EditDefaultsOnly, Category = "Movement|Slam")
	USoundBase* SlamSound;

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Movement|Slam")
	class UAudioComponent* FallAudioComp;

	//MELEE CONFIG:
	UPROPERTY(EditDefaultsOnly, Category = "Combat|Melee")
	class UAnimMontage* ArmsMeleeMontage;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Melee")
	float MeleeDamage = 100.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Melee")
	float MeleeRange = 175.0f; //how far the buttstroke reaches

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Melee")
	float MeleeRadius = 35.0f; //thickness of the strike (makes it forgiving to aim)

	UPROPERTY(EditDefaultsOnly, Category = "Combat|Melee")
	float MeleeImpulse = 35000.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Sound|Combat")
	USoundBase* MeleeSwingSound;

	FTimerHandle MeleeTimerHandle;

	// --- MELEE FUNCTIONS ---
	void Melee();
	void FinishMelee();

	//Surge config:
	UPROPERTY(EditDefaultsOnly, Category = "Surge")
	float SurgeSpeedMultiplier = 1.5f; //from 1x to 1.5x speed, i.e. 50% faster movement speed

	UPROPERTY(EditDefaultsOnly, Category = "Surge")
	float SurgeDamageMultiplier = 2.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Surge")
	float SurgeDefenseMultiplier = 0.5f; //takes 50% less damage

	UPROPERTY(EditDefaultsOnly, Category = "Surge")
	float SurgeAnimMultiplier = 1.5f; //Reload/Switch 50% faster

	UPROPERTY(EditDefaultsOnly, Category = "Surge")
	float SurgeDashDamage = 75.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	UAudioComponent* SurgeAudioLoopComp;

	UPROPERTY(EditDefaultsOnly, Category = "Surge|Impact")
	class UNiagaraSystem* SurgeDashImpactVFX;

	UPROPERTY(EditDefaultsOnly, Category = "Surge|Impact")
	class USoundBase* SurgeDashImpactSFX;

	UPROPERTY(EditDefaultsOnly, Category = "Surge|Impact")
	TSubclassOf<class UCameraShakeBase> SurgeDashCameraShake;

	//SURGE slow-motion config:
	UPROPERTY(EditDefaultsOnly, Category = "Surge|Impact")
	float DelayBeforeSlowMo = 0.08f;

	UPROPERTY(EditDefaultsOnly, Category = "Surge|Impact")
	float SlowMoTimeScale = 0.25f; //scales down time to 25% of normal speed

	UPROPERTY(EditDefaultsOnly, Category = "Surge|Impact")
	float SlowMoRealDuration = 0.3f; //duration of the slowmotion effect (in real world seconds)

	UPROPERTY(EditDefaultsOnly, Category = "Surge|Impact")
	float SlowMoRecoverySpeed = 4.0f; //how fast time returns to normal after slowmotion ends


	//Revival blast config:
	UPROPERTY(EditDefaultsOnly, Category = "Revival")
	class UNiagaraSystem* RevivalBlastVFX;

	UPROPERTY(EditDefaultsOnly, Category = "Revival")
	class USoundBase* RevivalBlastSFX;

	UPROPERTY(EditDefaultsOnly, Category = "Revival")
	TSubclassOf<class UCameraShakeBase> RevivalBlastCameraShake;
	
	UPROPERTY(EditDefaultsOnly, Category = "Revival")
	float RevivalBlastRadius = 1000.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Revival")
	float RevivalBlastImpulse = 100000.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Revival")
	float InvulnerabilityDuration = 2.0f;


	//call for HUD changes
	UFUNCTION(BlueprintNativeEvent, Category = "Surge")
	void OnSurgeStateChanged(bool bIsActive);
	virtual void OnSurgeStateChanged_Implementation(bool bIsActive);

	UFUNCTION(BlueprintNativeEvent, Category = "Revival")
	void OnInvulnerabilityStateChanged(bool bIsActive);
	virtual void OnInvulnerabilityStateChanged_Implementation(bool bIsActive);

	//spped lines:
	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Movement")
	UNiagaraComponent* SpeedLinesVFXComp;


	//Weapon config:
	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	TArray<TSubclassOf<AHordeShooterWeapon>> DefaultWeaponClasses; //default weapon classes to spawn with and add to inventory

	UPROPERTY(VisibleInstanceOnly, BlueprintReadWrite, Category = "Weapon")
	TArray<AHordeShooterWeapon*> Inventory;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadWrite, Category = "Weapon")
	int32 CurrentWeaponIndex = 0; //start with primary weapon equipped


public:

	UPROPERTY(VisibleInstanceOnly, BlueprintReadWrite, Category = "Weapon")
	AHordeShooterWeapon* CurrentEquippedWeapon;

	UFUNCTION(BlueprintCallable, Category = "Weapon")
	const TArray<AHordeShooterWeapon*>& GetInventory() const { return Inventory; }

	UPROPERTY(BlueprintReadOnly)
	bool bIsAiming = false;

	UPROPERTY(BlueprintReadOnly)
	bool bIsMeleeing = false;

	//called by the (Anim Notify) at the exact apex of the swing
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void ExecuteMeleeHit();

protected:
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	virtual void EquipWeapon(AHordeShooterWeapon* NewWeapon);

	//Weapon collision/clipping config:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapon")
	float WallCheckDistance = 100.f;

public:
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Weapon")
	bool IsCloseToWall();

	void FinishReloading();

protected:
	//Input callbacks:
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);

	//Dash callbacks:
	void Dash();
	void RechargeDash();

	virtual void Landed(const FHitResult& Hit) override;

	//Slide callbacks:
	void StartSlide();
	void StopSlide();

	//Fire weapon callback:
	void FireWeapon();
	void StopFiringWeapon();

	//switch weapon callback:
	void SwitchWeapon(const FInputActionValue& Value);

	//Aim callback:
	void StartAiming();
	void StopAiming();

	//Reload callback:
	void ReloadWeapon();

	//jump fn override.
	virtual void OnJumped_Implementation() override;

	//Damageable interface:
	virtual bool ReactToHit(float DamageAmount, const FVector& HitImpulse, FName HitBoneName, FName DamageSource = NAME_None) override;
	void PlayerDie();

	//Generate new arena layout callback:
	void GenerateArena();

	//Slam callback:
	void ExecuteSlamDrop();

	virtual void FellOutOfWorld(const class UDamageType& dmgType) override; 

	//tracks whether Wave 1 has initiated
	bool bHasInitiatedFirstWave = false;

	//override input callbacks
	void TogglePause();

private:
	//State variables:
	bool bIsDashing = false;

	FVector CurrentDashDirection;

	float DashTimer;
	float TargetFOV;
	
	FTimerHandle DashTimerHandle;

	int32 AvailableDashes;
	int32 AirDashesUsed;

	FVector BaseCameraLocation;
	FRotator BaseCameraRotation;

	float DefaultHalfHeight;
	float CrouchedHalfHeight;
	float TargetHalfHeight;

	//input buffering
	FVector CachedInputDirection;
	bool bIsFireButtonDown = false;
	bool bIsAimButtonDown = false;

	float AccumulatedStepDistance = 0.f; //for footstep sfx
	void PlayFootstepSound();

	//weapon switch state machine variables:
	bool bIsSwitchingWeapons = false;
	FTimerHandle WeaponSwitchTimerHandle;

	UPROPERTY()
	AHordeShooterWeapon* PendingWeapon = nullptr; //used to store the weapon we want to equip while playing equip/holster animations

	void PerformWeaponSwitch(); //happens after holster anim finishes.(updates backend and UI)
	void FinishEquipping(); //happens after equip anim finishes.

	//surge:
	void DeactivateSurge();
	void HandleSurgeDashKill();
	TSet<AActor*> DashDamagedActors;

	FTimerHandle SlowMoDelayTimerHandle;
	FTimerHandle SlowMoTimerHandle;
	bool bIsRecoveringTime = false;

	void TriggerSlowMo();
	void BeginTimeRecovery();

	float DefaultDistancePerFootstep;

	FTimerHandle GameOverTimerHandle;
	FTimerHandle FailsafeGameOverTimerHandle;
	bool bDeathTimerStarted = false;
	bool bGameOverTriggered = false;

	void TriggerGameOverScreen();

	FVector CachedVoidRespawnLoc;
	FTimerHandle VoidRespawnTimerHandle;
	void ExecuteVoidTeleport();

	bool bIsInvulnerable = false;
	FTimerHandle InvulnerabilityTimerHandle;

	void TriggerRevivalBlast();
	void EndInvulnerability();

	int32 ActiveHazardZoneCount = 0;

};
