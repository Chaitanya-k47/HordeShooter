// Fill out your copyright notice in the Description page of Project Settings.


#include "HordeWaveManager.h"
#include "HordeShooterEnemy.h"
#include "HordeSpawnPoint.h"
#include "Kismet/GameplayStatics.h"
#include "ArenaManager.h"
#include "HordeShooterPlayerController.h"
#include "HordeShooterCharacter.h"
#include "HordeShooterProjectile.h"
#include "HordeShooterPickup.h"
#include "RodmasterRemnant.h"
#include "Components/DecalComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

// Sets default values
AHordeWaveManager::AHordeWaveManager()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = false;

}

// Called when the game starts or when spawned
void AHordeWaveManager::BeginPlay()
{
	Super::BeginPlay();

	//find all the spawn points in the level.
	AActor* ArenaActor = UGameplayStatics::GetActorOfClass(GetWorld(), AArenaManager::StaticClass());
	CachedArenaManager = Cast<AArenaManager>(ArenaActor);
	
	if(!CachedArenaManager || PoolConfiguration.Num() == 0) return;

	//create the enemy pools.
	InitializePools();

	//create decal pool:
	InitializeDecalPool();

	//create rodmaster remnant pool:
	InitializeRemnantPool();

	//create the energy orbs pickup pool:
	if(PickupClass)
	{
		FActorSpawnParameters SpawnParams;
		for(int32 i = 0; i < PickupPoolSize; i++)
		{
			AHordeShooterPickup* NewPickup = GetWorld()->SpawnActor<AHordeShooterPickup>(PickupClass, FVector(0,0,50000), FRotator::ZeroRotator, SpawnParams);
			if (NewPickup)
			{
				PickupPool.Add(NewPickup);
			}
		}
	}

	//create projectile pool:
	if(EnemyProjectileClass)
	{
		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		
		for(int32 i = 0; i < ProjectilePoolSize; i++)
		{
			AHordeShooterProjectile* Proj = GetWorld()->SpawnActor<AHordeShooterProjectile>(EnemyProjectileClass, FVector(0,0,50000), FRotator::ZeroRotator, SpawnParams);
			if(Proj) ProjectilePool.Add(Proj);
		}
	}

	//Bind to Arena layout delegate:
	CachedArenaManager->OnArenaLayoutFinished.AddDynamic(this, &AHordeWaveManager::OnArenaReady);
	CachedArenaManager->OnArenaLayoutFinished.AddDynamic(this, &AHordeWaveManager::ClearAllDecals); // to clear decals when arena layout shifts.

	//debug:
	GetWorldTimerManager().SetTimer(DebugTelemetryTimer, this, &AHordeWaveManager::PrintPoolStats, 0.2f, true);
}

void AHordeWaveManager::InitializePools()
{
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	//loop through enemy class to initialize their pools
	for(const auto& PoolKVP : PoolConfiguration)
	{
		TSubclassOf<AHordeShooterEnemy> EnemyClass = PoolKVP.Key;
		int32 AmountToSpawn = PoolKVP.Value;

		if(!EnemyClass) return;

		FEnemyPoolArray NewPool;
		for(int32 i = 0; i < AmountToSpawn; i++)
		{
			AHordeShooterEnemy* NewEnemy = GetWorld()->SpawnActor<AHordeShooterEnemy>(EnemyClass, FVector(0,0,50000), FRotator::ZeroRotator, SpawnParams);
			if(NewEnemy)
			{
				NewEnemy->OnEnemyKilled.AddDynamic(this, &AHordeWaveManager::OnEnemyDied); //bind to enemy death event
				NewPool.Pool.Add(NewEnemy);
			}
		}

		//add this pool to "pool dictionary"
		EnemyPools.Add(EnemyClass, NewPool);
	}

}

void AHordeWaveManager::OnArenaReady()
{
	GetWorldTimerManager().SetTimer(WaveTransitionTimerHandle, this, &AHordeWaveManager::StartNextWave, IntermissionTime, false);
}

void AHordeWaveManager::StartNextWave()
{
	if(CurrentWaveIndex >= Waves.Num())
	{
		return;
	}

	ClearAllRemnants();

	//reset the counters for new wave:
	ActiveCoreEnemies = 0;
	ActiveFodderEnemies = 0;
	UnspawnedCoreEnemies = 0;
	UnspawnedFodderEnemies = 0;

	//read wave data
	FWaveConfig CurrentWave = Waves[CurrentWaveIndex];
	ShuffledSpawnStack.Empty();

	//add all the requested enemies to spawn queue
	for(const auto& EnemyKVP : CurrentWave.EnemyCounts)
	{
		TSubclassOf<AHordeShooterEnemy> EnemyClass = EnemyKVP.Key;
		int32 Count = EnemyKVP.Value;

		//peak at the enemy class to see if its fodder:
		bool bIsFodderClass = false;
		if(AHordeShooterEnemy* CDO = Cast<AHordeShooterEnemy>(EnemyClass->GetDefaultObject()))
		{
			bIsFodderClass = CDO->bIsFodder;
		}

		for(int32 i = 0; i < Count; i++)
		{
			ShuffledSpawnStack.Add(EnemyClass);

			if(bIsFodderClass) UnspawnedFodderEnemies++;
			else UnspawnedCoreEnemies++;
		}
	}

	//shuffle the spawn queue
	for(int32 i = ShuffledSpawnStack.Num() - 1; i > 0; i--)
	{
		int32 RandomIndex = FMath::RandRange(0, i);
		ShuffledSpawnStack.Swap(i, RandomIndex);
	}

	//start spawn timer:
	GetWorldTimerManager().SetTimer(SpawnTimerHandle, this, &AHordeWaveManager::SpawnSingleEnemy, CurrentWave.SpawnDelay, true);
	
	if(CachedArenaManager) CachedArenaManager->SetCombatActive(true);
}

void AHordeWaveManager::SpawnSingleEnemy()
{
	//if done spawning all the enemies in a wave:
	if(ShuffledSpawnStack.Num() <= 0)
	{
		GetWorldTimerManager().ClearTimer(SpawnTimerHandle);
		return;
	}

	//performance check: if too many enemies on the screen, skip this tick
	if(ActiveLivingEnemies >= MaxEnemiesOnScreen)
	{
		return;	
	}

	//index 0 : Attack multplier 
	//index 1 : Health multiplier
	TArray<float> DifficultyMultipliers = {1.f, 1.f};
	if(EnemyAttackScalingCurve)
	{
		//we add +1 so the wave index evaluates at X=1.f for wave index 0
		DifficultyMultipliers[0] = EnemyAttackScalingCurve->GetFloatValue(static_cast<float>(CurrentWaveIndex + 1));
	}
	if(EnemyHealthScalingCurve)
	{
		DifficultyMultipliers[1] = EnemyHealthScalingCurve->GetFloatValue(static_cast<float>(CurrentWaveIndex + 1));
	}

	//peek at the next class needed to spawn
	TSubclassOf<AHordeShooterEnemy> ClassToSpawn = ShuffledSpawnStack.Last();

	//check if the class is fodder:
	bool bIsFodderSpawn = false;
	if(AHordeShooterEnemy* CDO = Cast<AHordeShooterEnemy>(ClassToSpawn->GetDefaultObject()))
	{
		bIsFodderSpawn = CDO->bIsFodder;
	}

	//find an inactive enemy in the pool of this class:
	if(EnemyPools.Contains(ClassToSpawn))
	{
		for(AHordeShooterEnemy* Enemy : EnemyPools[ClassToSpawn].Pool)
		{
			if(Enemy && !Enemy->bIsActive && CachedArenaManager)
			{
				ShuffledSpawnStack.Pop();

				if(bIsFodderSpawn)
				{
					UnspawnedFodderEnemies--;
					ActiveFodderEnemies++;
				}
				else
				{
					UnspawnedCoreEnemies--;
					ActiveCoreEnemies++;
				}

				//Ask arena manager for random spawn point.
				FTransform SpawnTransform = CachedArenaManager->GetRandomSpawnPoint();
				Enemy->ActivateEnemy(SpawnTransform, DifficultyMultipliers);
				ActiveLivingEnemies++;
				return;
			}
		}
	}
}

void AHordeWaveManager::OnEnemyDied(AHordeShooterEnemy* KilledEnemy)
{
	ActiveLivingEnemies--;

	//determine who died:
	if(KilledEnemy && KilledEnemy->bIsFodder) ActiveFodderEnemies--;
	else ActiveCoreEnemies--;

	//AmbientFodder injection:
	if(ActiveFodderEnemies <= 0 && UnspawnedFodderEnemies <= 0) //0 fodder enemies in arena as well as in stack
	{
		if((ActiveCoreEnemies + UnspawnedCoreEnemies) > 0) //and their are still core enemies left to fight
		{
			if(AmbientFodderClass && Waves[CurrentWaveIndex].AmbientFodderBatchSize > 0)
			{
				//inject fodder into the stack
				for(int32 i = 0; i < Waves[CurrentWaveIndex].AmbientFodderBatchSize; i++)
				{
					//insert at Index 0, the bottom of the stack so they spawn immediately
					ShuffledSpawnStack.Add(AmbientFodderClass);
					UnspawnedFodderEnemies++;
				}

				//If the SpawnTimer had stopped because the stack was empty, restart it
				if(!GetWorldTimerManager().IsTimerActive(SpawnTimerHandle))
				{
					float Delay = Waves[CurrentWaveIndex].SpawnDelay;
					GetWorldTimerManager().SetTimer(SpawnTimerHandle, this, &AHordeWaveManager::SpawnSingleEnemy, Delay, true);
				}
			}
		}
	}

	//if all the enemies in the wave have been spawned and all active nemies are dead i.e. wave is cleared.
	CheckWaveClearCondition();

	//Wave replenishment
	if(ShuffledSpawnStack.Num() > 0 && ActiveLivingEnemies < MaxEnemiesOnScreen)
	{
		float RandomReplenishDelay = FMath::RandRange(0.2f, 0.8f);
		FTimerHandle ReplenishTimer;
		GetWorldTimerManager().SetTimer(ReplenishTimer, this, &AHordeWaveManager::SpawnSingleEnemy, RandomReplenishDelay, false);
	}	
}

void AHordeWaveManager::CheckWaveClearCondition()
{
	if(ActiveLivingEnemies <= 0 && ShuffledSpawnStack.Num() <= 0 && ActiveLivingRemnants <= 0)
	{
		CurrentWaveIndex++;

		if(CachedArenaManager) CachedArenaManager->SetCombatActive(false);

		//check and trigger upgrade screen:
		//if current wave index is a multiple of UpgradeWaveInterval:
		if(CurrentWaveIndex % UpgradeWaveInterval == 0)
		{
			if(AHordeShooterPlayerController* PC = Cast<AHordeShooterPlayerController>(UGameplayStatics::GetPlayerController(GetWorld(), 0)))
			{
				if(AHordeShooterCharacter* PlayerChar = Cast<AHordeShooterCharacter>(PC->GetPawn()))
				{
					if(PlayerChar->CurrentHealth > 0.0f)
					{
						FTimerHandle WaitABit;
						GetWorldTimerManager().SetTimer(WaitABit, PC, &AHordeShooterPlayerController::ShowUpgradeScreen, 4.0f, false);
					}
				}
			}
		}

		FTimerHandle ArenaShiftTimer;
		GetWorldTimerManager().SetTimer(ArenaShiftTimer, this, &AHordeWaveManager::ExecuteArenaShiftAfterWave, 2.0f, false);
	}
}

void AHordeWaveManager::ExecuteArenaShiftAfterWave()
{
	ClearAllRemnants();
	ClearAllDecals();

	if(CachedArenaManager)
	{
		CachedArenaManager->BeginNewLayoutGeneration();
	}
}

void AHordeWaveManager::SpawnPickup(const FVector& Location, EPickupType Type, EPickupSize Size)
{	
	FVector TraceStart = Location;

	FHitResult Hit;
	FCollisionQueryParams Params;
	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_WorldStatic);

	//find the floor:
	if(GetWorld()->LineTraceSingleByObjectType(Hit, TraceStart, TraceStart - FVector(0, 0, 3000.f), ObjectParams, Params))
	{
		TraceStart = Hit.ImpactPoint + FVector(0, 0, 25.f);
	}

	//push the orb away from other orbs:
	FVector FinalSpawnLoc = TraceStart;
	float MinDistance = 200.0f;
	float MinDistSq = FMath::Square(MinDistance);
	
	for(AHordeShooterPickup* ActivePickup : PickupPool)
	{
		if(ActivePickup && ActivePickup->bIsActive)
		{
			float DistSq = FVector::DistSquared(ActivePickup->GetActorLocation(), FinalSpawnLoc);
			if(DistSq < MinDistSq) //too close, calculate push direction
			{
				FVector PushDir = (FinalSpawnLoc - ActivePickup->GetActorLocation()).GetSafeNormal2D();

				if(PushDir.IsNearlyZero()) //if the two orbs are exactly on top of each other, randomize a direction
				{
					PushDir = FVector(FMath::RandRange(-1.f, 1.f), FMath::RandRange(-1.f, 1.f), 0.0f).GetSafeNormal2D();
				}

				FinalSpawnLoc += PushDir * MinDistance;
			}
		}
	}

	//find first inactive pickup
	for(AHordeShooterPickup* Pickup : PickupPool)
	{
		if(Pickup && !Pickup->bIsActive)
		{
			Pickup->ActivatePickup(FinalSpawnLoc, Type, Size);
			return;
		}
	}
	
	// (Optional) If pool is exhausted, steal the oldest active one, or just ignore. 
	// 50 pool size should be enough for an arena.
}

void AHordeWaveManager::SpawnEnemyProjectile(const FVector& Location, const FVector& Direction, AActor* Shooter, FLinearColor PlasmaColor, float InDamage, float InSpeed)
{
	for(AHordeShooterProjectile* Proj : ProjectilePool)
	{
		if(Proj && !Proj->bIsActive)
		{
			Proj->ActivateProjectile(Location, Direction, Shooter, PlasmaColor, InDamage, InSpeed);
			return;
		}
	}
}

void AHordeWaveManager::InitializeDecalPool()
{
	if(!BloodDecalMaterial) return;

	DecalPool.Empty();
	DecalMIDs.Empty();
	DecalPool.Reserve(DecalPoolSize);
	DecalMIDs.Reserve(DecalPoolSize);

	for(int32 i = 0; i < DecalPoolSize; ++i)
	{
		//create a decal
		UDecalComponent* Decal = NewObject<UDecalComponent>(this);
		if(Decal)
		{
			Decal->RegisterComponentWithWorld(GetWorld());
			Decal->SetVisibility(false);
			Decal->bDestroyOwnerAfterFade = false;

			//create and cache dynamic material instance for this decal.
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BloodDecalMaterial, this);
			Decal->SetDecalMaterial(MID);

			DecalPool.Add(Decal);
			DecalMIDs.Add(MID);
		}
	}
}

void AHordeWaveManager::SpawnBloodSplatter(const FVector& ImpactPoint, const FVector& ImpactNormal, bool bHeadshot)
{
	if(DecalPool.Num() == 0) return;

	//grab the oldest decal from the pool
	UDecalComponent* Decal = DecalPool[DecalHeadIndex];
	UMaterialInstanceDynamic* MID = DecalMIDs[DecalHeadIndex];

	//increment the head index for next time
	DecalHeadIndex = (DecalHeadIndex + 1) % DecalPoolSize;

	if(!Decal || !MID) return;

	//randomize the decal variation
	float RandomIndex = static_cast<float>(FMath::RandRange(0, 8));
	MID->SetScalarParameterValue(FName("AtlasIndex"), RandomIndex);
	MID->SetScalarParameterValue(FName("SpawnTime"), GetWorld()->GetTimeSeconds());

	//randomize its scale and spin:
	float RandomSize = FMath::RandRange(DecalSizeRange.X, DecalSizeRange.Y);
	if(bHeadshot)
	{
		double MidSize = (DecalSizeRange.X + DecalSizeRange.Y) * 0.5f;
		RandomSize = FMath::RandRange(MidSize, DecalSizeRange.Y);
	}
	Decal->DecalSize = FVector(DecalProjectionDepth, RandomSize, RandomSize); //(x=projection_depth, y=width, z=height)

	//orient along -ImpactNormal and apply random rotation around that axis
	FRotator DecalRotation = (-ImpactNormal).Rotation();
	DecalRotation.Roll = FMath::RandRange(0.f, 360.f);

	//set position and make visible.
	Decal->SetWorldLocationAndRotation(ImpactPoint, DecalRotation);
	Decal->SetVisibility(true);
}

void AHordeWaveManager::SpawnDelayedBloodSplatter(FVector ImpactPoint, FVector ImpactNormal, float Delay, bool bHeadshot)
{
	if(Delay <= 0.0f)
	{
		SpawnBloodSplatter(ImpactPoint, ImpactNormal, bHeadshot);
		return;
	}

	//Local timer handle; Unreal's TimerManager manages delegate lifetime automatically
	FTimerHandle DropTimerHandle;
	FTimerDelegate DropDelegate = FTimerDelegate::CreateWeakLambda(this, [this, ImpactPoint, ImpactNormal, bHeadshot]()
	{
		SpawnBloodSplatter(ImpactPoint, ImpactNormal, bHeadshot);
	});

	GetWorldTimerManager().SetTimer(DropTimerHandle, DropDelegate, Delay, false);
}

void AHordeWaveManager::ClearAllDecals()
{
	for(UDecalComponent* Decal : DecalPool)
	{
		if(Decal)
		{
			Decal->SetVisibility(false);
		}
	}
	DecalHeadIndex = 0;
}

void AHordeWaveManager::InitializeRemnantPool()
{
	if(!RodmasterRemnantClass) return;

	RemnantPool.Empty();
	RemnantPool.Reserve(RemnantPoolSize);

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	for(int32 i = 0; i < RemnantPoolSize; i++)
	{
		ARodmasterRemnant* Remnant = GetWorld()->SpawnActor<ARodmasterRemnant>(RodmasterRemnantClass, FVector(0.0f, 0.0f, 50000.0f), FRotator::ZeroRotator, SpawnParams);
		if(Remnant)
		{
			Remnant->DeactivateRemnant();
			RemnantPool.Add(Remnant);
		}
	}
}

void AHordeWaveManager::SpawnRodmasterRemnant(const FVector& OriginLocation, const FVector& ForwardDirection)
{
	if(RemnantPool.Num() == 0) return;

	//trace straight down
	FHitResult FloorHit;
	FCollisionQueryParams Params;
	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_WorldStatic);

	FVector TraceStart = OriginLocation + FVector(0.0f, 0.0f, 50.0f);
	FVector TraceEnd = OriginLocation - FVector(0.0f, 0.0f, 1500.0f);

	//If he exploded over the void, dont spawn and return
	if(!GetWorld()->LineTraceSingleByObjectType(FloorHit, TraceStart, TraceEnd, ObjectParams, Params))
	{
		return;
	}

	//crab the olded mesh form pool
	ARodmasterRemnant* Remnant = RemnantPool[RemnantHeadIndex];
	RemnantHeadIndex = (RemnantHeadIndex + 1) % RemnantPool.Num();
	if(Remnant)
	{
		//claculate feet offset
		float MeshMinZ = Remnant->GetLegsMeshComp()->GetStaticMesh()->GetBoundingBox().Min.Z * Remnant->GetLegsMeshComp()->GetComponentScale().Z;
		FVector SpawnLoc = FloorHit.ImpactPoint + (FloorHit.ImpactNormal * (-MeshMinZ + Remnant->GetLegsMeshComp()->GetComponentScale().Z));

		//align local +Z strictly to the ramp normal, and local +X to Rodmaster's last forward vector
		FMatrix AlignMatrix = FRotationMatrix::MakeFromZX(FloorHit.ImpactNormal, ForwardDirection);
		FTransform RemnantTransform(AlignMatrix.Rotator(), SpawnLoc, FVector(1.0f));

		//index 0 : Attack multplier 
		//index 1 : Health multiplier
		TArray<float> DifficultyMultipliers = {1.f, 1.f};
		if(EnemyAttackScalingCurve)
		{
			//we add +1 so the wave index evaluates at X=1.f for wave index 0
			DifficultyMultipliers[0] = EnemyAttackScalingCurve->GetFloatValue(static_cast<float>(CurrentWaveIndex + 1));
		}
		if(EnemyHealthScalingCurve)
		{
			DifficultyMultipliers[1] = EnemyHealthScalingCurve->GetFloatValue(static_cast<float>(CurrentWaveIndex + 1));
		}

		Remnant->ActivateRemnant(RemnantTransform, DifficultyMultipliers);
		ActiveLivingRemnants++;
	}

}

void AHordeWaveManager::OnRemnantDestroyed(ARodmasterRemnant* DestroyedRemnant)
{
	ActiveLivingRemnants = FMath::Max(0, ActiveLivingRemnants - 1);

	CheckWaveClearCondition();
}

void AHordeWaveManager::SpawnEnragedFodderBatch(const FVector& OriginLocation, int32 Count)
{
	if(!AmbientFodderClass || !EnemyPools.Contains(AmbientFodderClass)) return;

	if(ActiveLivingEnemies >= MaxEnemiesOnScreen) return;

	int32 Spawned = 0;
	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_WorldStatic);

	for(AHordeShooterEnemy* Enemy : EnemyPools[AmbientFodderClass].Pool)
	{
		if(Enemy && !Enemy->bIsActive && Spawned < Count)
		{
			if(ActiveLivingEnemies >= MaxEnemiesOnScreen) break;

			float Angle = FMath::RandRange(0.0f, 360.0f);
			float Dist = FMath::RandRange(200.0f, 350.0f);
			FVector Offset = FVector(FMath::Cos(FMath::DegreesToRadians(Angle)), FMath::Sin(FMath::DegreesToRadians(Angle)), 0.0f) * Dist;

			FVector TraceStart = OriginLocation + Offset + FVector(0.0f, 0.0f, 3000.0f);
			FVector TraceEnd = TraceStart - FVector(0.0f, 0.0f, 4000.0f);
			FHitResult Hit;

			FVector SpawnPos = OriginLocation + Offset;
			if(GetWorld()->LineTraceSingleByObjectType(Hit, TraceStart, TraceEnd, ObjectParams, FCollisionQueryParams()))
			{
				SpawnPos = Hit.ImpactPoint + FVector(0.0f, 0.0f, 100.0f);
			}

			FTransform SpawnTransform(FRotator(0.0f, FMath::RandRange(0.0f, 360.0f), 0.0f), SpawnPos, FVector(1.0f));

			//index 0 : Attack multplier 
			//index 1 : Health multiplier
			TArray<float> DifficultyMultipliers = {1.f, 1.f};
			if(EnemyAttackScalingCurve)
			{
				//we add +1 so the wave index evaluates at X=1.f for wave index 0
				DifficultyMultipliers[0] = EnemyAttackScalingCurve->GetFloatValue(static_cast<float>(CurrentWaveIndex + 1));
			}
			if(EnemyHealthScalingCurve)
			{
				DifficultyMultipliers[1] = EnemyHealthScalingCurve->GetFloatValue(static_cast<float>(CurrentWaveIndex + 1));
			}
			Enemy->ActivateEnemy(SpawnTransform, DifficultyMultipliers);
			Enemy->SetEnraged(true);

			ActiveLivingEnemies++;
			ActiveFodderEnemies++;
			Spawned++;
		}
	}
}

void AHordeWaveManager::ClearAllRemnants()
{
	for(ARodmasterRemnant* Remnant : RemnantPool)
	{
		if(Remnant) Remnant->DeactivateRemnant();
	}
	RemnantHeadIndex = 0;

	ActiveLivingRemnants = 0;
}

void AHordeWaveManager::PrintPoolStats()
{
	if (!GEngine) return;

	int32 AliveCount = 0;
	int32 DeadRagdollCount = 0;
	int32 InactivePoolCount = 0;

	// 1. Loop through every class pool in our dictionary
	for (const auto& PoolKVP : EnemyPools)
	{
		// 2. Loop through the actual zombies inside that specific pool
		for (AHordeShooterEnemy* Enemy : PoolKVP.Value.Pool)
		{
			if (!Enemy) continue;

			if (Enemy->bIsActive && !Enemy->bIsDead)
			{
				AliveCount++;
			}
			else if (Enemy->bIsActive && Enemy->bIsDead)
			{
				DeadRagdollCount++;
			}
			else if (!Enemy->bIsActive)
			{
				InactivePoolCount++;
			}
		}
	}

	GEngine->AddOnScreenDebugMessage(1, 0.3f, FColor::Green,  FString::Printf(TEXT("[POOL] Alive & Active: %d"), AliveCount));
	GEngine->AddOnScreenDebugMessage(2, 0.3f, FColor::Red,    FString::Printf(TEXT("[POOL] Dead & Ragdolling: %d"), DeadRagdollCount));
	GEngine->AddOnScreenDebugMessage(3, 0.3f, FColor::Cyan,   FString::Printf(TEXT("[POOL] Inactive (Ready): %d"), InactivePoolCount));
	
	// Print the remaining elements in our Stack!
	GEngine->AddOnScreenDebugMessage(4, 0.3f, FColor::Yellow, FString::Printf(TEXT("[WAVE] Left to Spawn: %d"), ShuffledSpawnStack.Num()));
	GEngine->AddOnScreenDebugMessage(5, 0.3f, FColor::Orange, FString::Printf(TEXT("[WAVE] Max Screen Budget: %d"), MaxEnemiesOnScreen));

	GEngine->AddOnScreenDebugMessage(5, 0.3f, FColor::Blue, FString::Printf(TEXT("[WAVE] Active Living Remnants: %d"), ActiveLivingRemnants));
	
}


