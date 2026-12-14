// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Curves/CurveFloat.h"
#include "HordeWaveManager.generated.h"

class AHordeShooterEnemy;
class AArenaManager;
class AHordeShooterPickup;
class AHordeShooterProjectile;
class ARodmasterRemnant;
class UDecalComponent;
class UMaterialInstanceDynamic;
enum class EPickupSize : uint8;
enum class EPickupType : uint8;

USTRUCT()
struct FEnemyPoolArray
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<AHordeShooterEnemy*> Pool;
};

USTRUCT(BlueprintType)
struct FWaveConfig
{
	GENERATED_BODY()

	//TMap<EnemyClass, Count>
	//ex. BP_Zombie: 10, BP_BlitzKrieger: 2
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TMap<TSubclassOf<AHordeShooterEnemy>, int32> EnemyCounts;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float SpawnDelay = 1.f; //time in between spawing a single enemy.

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 AmbientFodderBatchSize = 5;

};

UCLASS()
class HORDESHOOTER_API AHordeWaveManager : public AActor
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	AHordeWaveManager();

	void SpawnPickup(const FVector& Location, EPickupType Type, EPickupSize Size);

	void SpawnEnemyProjectile(const FVector& Location, const FVector& Direction, AActor* Shooter, FLinearColor PlasmaColor, float InDamage, float InSpeed);

	UFUNCTION()
	void SpawnBloodSplatter(const FVector& ImpactPoint, const FVector& ImpactNormal, bool bHeadshot = false);
	
	//Delayed splatter (passes FVector by value for thread/timer safety)
	void SpawnDelayedBloodSplatter(FVector ImpactPoint, FVector ImpactNormal, float Delay, bool bHeadshot = false);

	void SpawnRodmasterRemnant(const FVector& OriginLocation, const FVector& ForwardDirection);

	void OnRemnantDestroyed(ARodmasterRemnant* DestroyedRemnant);

	void SpawnEnragedFodderBatch(const FVector& OriginLocation, int32 Count);

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

	//HORDE SETTINGS:
	UPROPERTY(EditAnywhere, Category = "Horde Setup|Pool")
	TMap<TSubclassOf<AHordeShooterEnemy>, int32> PoolConfiguration;

	UPROPERTY(EditAnywhere, Category = "Horde Setup")
	int32 MaxEnemiesOnScreen = 15; //performance cap.

	UPROPERTY(EditAnywhere, Category = "Horde Setup")
	TArray<FWaveConfig> Waves; //array of waves/wave configs.

	UPROPERTY(EditDefaultsOnly, Category = "Horde Setup|Progression")
	UCurveFloat* EnemyHealthScalingCurve;

	UPROPERTY(EditDefaultsOnly, Category = "Horde Setup|Progression")
	UCurveFloat* EnemyAttackScalingCurve;

	UPROPERTY(EditAnywhere, Category = "Horde Setup")
	float IntermissionTime = 5.f;

	UPROPERTY(EditDefaultsOnly, Category = "Horde Setup|Pool")
	TSubclassOf<AHordeShooterPickup> PickupClass;

	UPROPERTY(EditDefaultsOnly, Category = "Horde Setup|Pool")
	int32 PickupPoolSize = 50;

	UPROPERTY(EditDefaultsOnly, Category = "Horde Setup|Pool")
	TSubclassOf<AHordeShooterProjectile> EnemyProjectileClass;

	UPROPERTY(EditDefaultsOnly, Category = "Horde Setup|Pool")
	int32 ProjectilePoolSize = 30; 

	UPROPERTY(EditAnywhere, Category = "Horde Setup|Progression")
	int32 UpgradeWaveInterval = 1;


	//Ambient fodder failsafe:
	UPROPERTY(EditAnywhere, Category = "Horde Setup|Ambient Fodder")
	TSubclassOf<AHordeShooterEnemy> AmbientFodderClass;


	//Blood splatter decal:
	UPROPERTY(EditDefaultsOnly, Category = "Horde Setup|Decals")
	UMaterialInterface* BloodDecalMaterial;

	UPROPERTY(EditDefaultsOnly, Category = "Horde Setup|Decals")
	int32 DecalPoolSize = 128; //total active decals in arena.

	UPROPERTY(EditDefaultsOnly, Category = "Horde Setup|Decals")
	float DecalProjectionDepth = 15.0f; //how far the decal will project into the surface

	UPROPERTY(EditDefaultsOnly, Category = "Horde Setup|Decals")
	FVector2D DecalSizeRange = FVector2D(40.0f, 90.0f); //randomized decal size range


	//Rodmaster Amongus ref:
	UPROPERTY(EditDefaultsOnly, Category = "Horde Setup|Remnants")
	TSubclassOf<ARodmasterRemnant> RodmasterRemnantClass;

	UPROPERTY(EditDefaultsOnly, Category = "Horde Setup|Remnants")
	int32 RemnantPoolSize = 8;
	 

private:
	//POOLING AND TRACKING
	UPROPERTY()
	AArenaManager* CachedArenaManager;

	//TMap<EnemyClass, Pool> i.e. an enemy class mapped to its individual pool. hence we have multiple pools for multiple enemy classes.
	UPROPERTY()
	TMap<TSubclassOf<AHordeShooterEnemy>, FEnemyPoolArray> EnemyPools;

	//shuffle bag stack for current wave spawning
	TArray<TSubclassOf<AHordeShooterEnemy>> ShuffledSpawnStack;

	int32 CurrentWaveIndex = 0;
	int32 ActiveLivingEnemies = 0;

	int32 ActiveCoreEnemies = 0;
	int32 UnspawnedCoreEnemies = 0;

	int32 ActiveFodderEnemies = 0;
	int32 UnspawnedFodderEnemies = 0;

	int32 ActiveLivingRemnants = 0;

	//decal pool:
	UPROPERTY()
	TArray<UDecalComponent*> DecalPool; //pool of decals to be reused for blood splatter.

	UPROPERTY()
	TArray<UMaterialInstanceDynamic*> DecalMIDs; //pool of dynamic material instances for each and evercy decal in the pool.
	/*
		creating a separate pool of MIDs for each decal allows us to change the color of the decal without affecting other decals in the pool.
		otherwise, if we just used the same material for all decals, changing the color of one decal would change the color of all decals in the pool, which is not what we want.

		also this saves us from having to create a new MID every time we spawn a decal, which would be expensive.
	*/

	//ring buffer index for decal pool:
	int32 DecalHeadIndex = 0;

	void InitializeDecalPool();
	void ClearAllDecals();

	UPROPERTY()
	TArray<ARodmasterRemnant*> RemnantPool;
	int32 RemnantHeadIndex = 0;

	void InitializeRemnantPool();
	void ClearAllRemnants();

	void ExecuteArenaShiftAfterWave();

	void CheckWaveClearCondition();

	//TIMERS AND LOGIC:
	FTimerHandle SpawnTimerHandle;
	FTimerHandle WaveTransitionTimerHandle;

	void InitializePools();
	void StartNextWave();
	void SpawnSingleEnemy();

	UFUNCTION()
	void OnArenaReady();

	//callback for enemy death. to be bound to a delegate in enemy class.
	UFUNCTION()
	void OnEnemyDied(AHordeShooterEnemy* KilledEnemy);

	UPROPERTY()
	TArray<AHordeShooterPickup*> PickupPool;

	UPROPERTY()
	TArray<AHordeShooterProjectile*> ProjectilePool;

	// --- POOL DEBUGGER ---
	FTimerHandle DebugTelemetryTimer;
	void PrintPoolStats();
};
