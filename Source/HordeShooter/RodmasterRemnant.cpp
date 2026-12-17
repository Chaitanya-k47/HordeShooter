// Fill out your copyright notice in the Description page of Project Settings.


#include "RodmasterRemnant.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Components/AudioComponent.h"
#include "DamageableInterface.h"
#include "HordeShooterCharacter.h"
#include "HordeShooterEnemy.h"
#include "HordeWaveManager.h"
#include "HordeShooterPlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"

// Sets default values
ARodmasterRemnant::ARodmasterRemnant()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = false;

	HazardRadiusComp = CreateDefaultSubobject<USphereComponent>(TEXT("HazardRadiusComp"));
	LegsMeshComp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LegsMeshComp"));

	RootComponent = HazardRadiusComp;
	LegsMeshComp->SetupAttachment(RootComponent);
	
	HazardRadiusComp->InitSphereRadius(FieldRadius);
	HazardRadiusComp->SetGenerateOverlapEvents(false);
	HazardRadiusComp->SetCollisionProfileName(TEXT("Custom"));
	HazardRadiusComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HazardRadiusComp->SetCollisionObjectType(ECC_WorldDynamic);
	HazardRadiusComp->SetCollisionResponseToAllChannels(ECR_Ignore);
	HazardRadiusComp->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap); //detect player and enemies

	LegsMeshComp->SetMobility(EComponentMobility::Movable);
	LegsMeshComp->SetCanEverAffectNavigation(false);
	LegsMeshComp->CanCharacterStepUpOn = ECB_No;
	LegsMeshComp->SetGenerateOverlapEvents(false);
	LegsMeshComp->SetCollisionProfileName(TEXT("Custom")); //Block bullets (Visibility) and Pawns, let floor/void traces pass through
	LegsMeshComp->SetCollisionObjectType(ECC_WorldDynamic);
	LegsMeshComp->SetCollisionResponseToAllChannels(ECR_Block);
	LegsMeshComp->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	FieldVFX = CreateDefaultSubobject<UNiagaraComponent>(TEXT("FieldVFX"));
	FieldVFX->SetupAttachment(RootComponent);
	FieldVFX->bAutoActivate = false;

	AmbientAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("AmbientAudio"));
	AmbientAudio->SetupAttachment(RootComponent);
	AmbientAudio->bAutoActivate = false;
}

void ARodmasterRemnant::BeginPlay()
{
	Super::BeginPlay();

	AActor* WaveManagerActor = UGameplayStatics::GetActorOfClass(GetWorld(), AHordeWaveManager::StaticClass());
	CachedWaveManager = Cast<AHordeWaveManager>(WaveManagerActor);

	if(HazardRadiusComp)
	{
		HazardRadiusComp->OnComponentBeginOverlap.AddDynamic(this, &ARodmasterRemnant::HandleSphereBeginOverlap);
		HazardRadiusComp->OnComponentEndOverlap.AddDynamic(this, &ARodmasterRemnant::HandleSphereEndOverlap);
	}
}

void ARodmasterRemnant::ActivateRemnant(const FTransform &TargetTransform, const TArray<float>& DifficultyMultipliers)
{
	bIsActive = true;
	CurrentHealth = MaxHealth;
	CurrentDamageToPlayerPerPulse = DefaultDamageToPlayerPerPulse * DifficultyMultipliers[0];

	SetActorTransform(TargetTransform, false, nullptr, ETeleportType::TeleportPhysics);

	LegsMeshComp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	HazardRadiusComp->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	HazardRadiusComp->SetGenerateOverlapEvents(true);

	SetActorHiddenInGame(false);

	if(FieldVFX)
	{
		FieldVFX->SetFloatParameter(FName("FieldRadius"), FieldRadius);
		FieldVFX->Activate(true);
	}
	if(AmbientAudio->Sound) AmbientAudio->Play();

	//start periodic pulse
	GetWorldTimerManager().SetTimer(PulseTimerHandle, this, &ARodmasterRemnant::ExecuteHazardPulse, PulseInterval, true);
	GetWorldTimerManager().SetTimer(EnragedSpawnTimerHandle, this, &ARodmasterRemnant::SpawnEnragedBatch, EnragedSpawnInterval, true, InitialEnragedSpawnDelay);
}

void ARodmasterRemnant::DeactivateRemnant()
{
	bIsActive = false;
	GetWorldTimerManager().ClearTimer(PulseTimerHandle);
	GetWorldTimerManager().ClearTimer(EnragedSpawnTimerHandle);
	GetWorldTimerManager().ClearTimer(HitFlashTimerHandle);
	
	ClearHitFlash();

	LegsMeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HazardRadiusComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HazardRadiusComp->SetGenerateOverlapEvents(false);

	if(FieldVFX) FieldVFX->DeactivateImmediate();
	if(AmbientAudio) AmbientAudio->Stop();

	SetActorHiddenInGame(true);
	SetActorLocation(FVector(0.0f, 0.0f, 50000.0f), false, nullptr, ETeleportType::TeleportPhysics);

	GEngine->AddOnScreenDebugMessage(5, 4.0f, FColor::Blue, FString::Printf(TEXT("Remnant Deactivated.")));
}

bool ARodmasterRemnant::ReactToHit(float DamageAmount, const FVector& HitImpulse, FName HitBoneName, FName DamageSource)
{
	if(!bIsActive || CurrentHealth <= 0.0f) return false;

	float FinalDamage = DamageAmount;

	if(DamageSource == FName("Melee")) FinalDamage *= MeleeDamageMultiplier;
	else if(DamageSource == FName("SurgeDash"))FinalDamage *= SurgeDashDamageMultiplier;

	CurrentHealth -= FinalDamage;

	TriggerHitFlash();

	if(CurrentHealth <= 0.0f)
	{
		DestroyRemnant();
	}

	return false;
}

void ARodmasterRemnant::DestroyRemnant()
{
	GEngine->AddOnScreenDebugMessage(5, 4.0f, FColor::Blue, FString::Printf(TEXT("Remnant DESTROYED.")));

	if(DestructionVFX)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), DestructionVFX, GetActorLocation(), GetActorRotation());
	}
	if(DestructionSFX)
	{
		UGameplayStatics::PlaySoundAtLocation(GetWorld(), DestructionSFX, GetActorLocation());
	}

	if(APlayerController* BasePC = UGameplayStatics::GetPlayerController(GetWorld(), 0))
	{
		if(AHordeShooterPlayerController* PC = Cast<AHordeShooterPlayerController>(BasePC))
		{
			PC->AddDirectStylePoints(StylePointsOnDestroyed);
		}
	}

	CachedWaveManager->OnRemnantDestroyed(this);
	DeactivateRemnant();
}

void ARodmasterRemnant::SpawnEnragedBatch()
{
	if(!bIsActive) return;

	CachedWaveManager->SpawnEnragedFodderBatch(GetActorLocation(), EnragedBatchSize);
}

void ARodmasterRemnant::ExecuteHazardPulse()
{
	if(!bIsActive) return;

	TArray<AActor*> OverlappingActors;
	HazardRadiusComp->GetOverlappingActors(OverlappingActors);

	for(AActor* Actor : OverlappingActors)
	{
		if(!Actor || Actor == this) continue;
	
		//apply damage to player
		if(Actor->IsA(AHordeShooterCharacter::StaticClass()))
		{
			if(IDamageableInterface* Damageable = Cast<IDamageableInterface>(Actor))
			{
				Damageable->ReactToHit(CurrentDamageToPlayerPerPulse, FVector::ZeroVector, NAME_None, FName("HazardZone"));
			}
		}
		else if(AHordeShooterEnemy* Enemy = Cast<AHordeShooterEnemy>(Actor)) //heal enemy
		{
			Enemy->Heal(HealToEnemiesPerPulse);
		}

	}
}

void ARodmasterRemnant::HandleSphereBeginOverlap(UPrimitiveComponent *OverlappedComponent, AActor *OtherActor, UPrimitiveComponent *OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult &SweepResult)
{
	if(bPlayerCurrentlyInside) return;

	if(AHordeShooterCharacter* Player = Cast<AHordeShooterCharacter>(OtherActor))
	{
		bPlayerCurrentlyInside = true;
		Player->EnterHazardZone();
	}
}

void ARodmasterRemnant::HandleSphereEndOverlap(UPrimitiveComponent *OverlappedComponent, AActor *OtherActor, UPrimitiveComponent *OtherComp, int32 OtherBodyIndex)
{
	if(!bPlayerCurrentlyInside) return;

	if(AHordeShooterCharacter* Player = Cast<AHordeShooterCharacter>(OtherActor))
	{
		bPlayerCurrentlyInside = false;
		Player->ExitHazardZone();
	}
}

void ARodmasterRemnant::TriggerHitFlash()
{
	if(!LegsMeshComp || !HitFlashMaterial) return;

	LegsMeshComp->SetOverlayMaterial(HitFlashMaterial);
	
	GetWorldTimerManager().SetTimer(
		HitFlashTimerHandle,
		this,
		&ARodmasterRemnant::ClearHitFlash,
		HitFlashDuration,
		false
	);
}

void ARodmasterRemnant::ClearHitFlash()
{
	if(LegsMeshComp)
	{
		LegsMeshComp->SetOverlayMaterial(nullptr);
	}
}

void ARodmasterRemnant::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(PulseTimerHandle);
	GetWorldTimerManager().ClearTimer(EnragedSpawnTimerHandle);
	GetWorldTimerManager().ClearTimer(HitFlashTimerHandle);

	ClearHitFlash();

	//if remnant expire while player is still inside.
	if(bPlayerCurrentlyInside)
	{
		bPlayerCurrentlyInside = false;
		if(AHordeShooterCharacter* Player = Cast<AHordeShooterCharacter>(GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr))
		{
			Player->ExitHazardZone();
		}
	}

	Super::EndPlay(EndPlayReason);
}