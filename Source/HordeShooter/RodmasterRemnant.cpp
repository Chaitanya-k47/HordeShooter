// Fill out your copyright notice in the Description page of Project Settings.


#include "RodmasterRemnant.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "NiagaraComponent.h"
#include "Components/AudioComponent.h"
#include "DamageableInterface.h"
#include "HordeShooterCharacter.h"
#include "HordeShooterEnemy.h"
#include "Kismet/GameplayStatics.h"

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

void ARodmasterRemnant::ActivateRemnant(const FTransform &TargetTransform)
{
	bIsActive = true;
	SetActorTransform(TargetTransform, false, nullptr, ETeleportType::TeleportPhysics);

	LegsMeshComp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	HazardRadiusComp->SetCollisionEnabled(ECollisionEnabled::QueryOnly);

	SetActorHiddenInGame(false);

	if(FieldVFX)
	{
		FieldVFX->SetFloatParameter(FName("FieldRadius"), FieldRadius);
		FieldVFX->Activate(true);
	}
	if(AmbientAudio->Sound) AmbientAudio->Play();

	//start periodic pulse
	GetWorldTimerManager().SetTimer(PulseTimerHandle, this, &ARodmasterRemnant::ExecuteHazardPulse, PulseInterval, true);
}

void ARodmasterRemnant::DeactivateRemnant()
{
	bIsActive = false;
	GetWorldTimerManager().ClearTimer(PulseTimerHandle);

	LegsMeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HazardRadiusComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	if(FieldVFX) FieldVFX->DeactivateImmediate();
	if(AmbientAudio) AmbientAudio->Stop();

	SetActorHiddenInGame(true);
	SetActorLocation(FVector(0.0f, 0.0f, 50000.0f), false, nullptr, ETeleportType::TeleportPhysics);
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
				Damageable->ReactToHit(DamageToPlayerPerPulse, FVector::ZeroVector, NAME_None, FName("HazardZone"));
			}
		}
		else if(AHordeShooterEnemy* Enemy = Cast<AHordeShooterEnemy>(Actor)) //heal enemy
		{
			Enemy->Heal(HealToEnemiesPerPulse);
		}

	}
}
