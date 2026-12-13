// Fill out your copyright notice in the Description page of Project Settings.


#include "HordeShooterCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"
#include "DrawDebugHelpers.h"

#include "InputAction.h"
#include "InputMappingContext.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Components/SceneComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"

#include "HordeShooterWeapon.h"
#include "HordeShooterEnemy.h"
#include "HordeShooterPlayerController.h"
#include "HordeShooterHUDWidget.h"
#include "Components/AudioComponent.h"
#include "ArenaManager.h"
#include "PlayerProgressionComponent.h"
#include "HordeGameInstance.h"


// Sets default values
AHordeShooterCharacter::AHordeShooterCharacter()
{
 	// Set this character to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;
	GetMesh()->SetTickGroup(ETickingGroup::TG_PostUpdateWork);

	//Setup first person camera and mesh:
	Pivot = CreateDefaultSubobject<USceneComponent>(TEXT("Pivot"));
	Pivot->SetupAttachment(GetRootComponent());

	ShadowProxyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShadowProxyMesh"));
	ShadowProxyMesh->SetupAttachment(GetRootComponent());
	ShadowProxyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ShadowProxyMesh->SetCollisionProfileName(TEXT("NoCollision"));
	ShadowProxyMesh->SetHiddenInGame(true);
	ShadowProxyMesh->bCastHiddenShadow = true; 

	CharacterArms = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("CharacterArms"));
	CharacterArms->SetupAttachment(Pivot);
	CharacterArms->SetCastShadow(false);
	CharacterArms->SetRenderCustomDepth(true);

	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(CharacterArms, FName("head")); //attach camera to Head bone.
	FirstPersonCamera->bUsePawnControlRotation = false;

	SlideAudioComponent = CreateDefaultSubobject<UAudioComponent>(TEXT("SlideAudioComponent"));
	SlideAudioComponent->SetupAttachment(GetRootComponent());
	SlideAudioComponent->bAutoActivate = false;

	SpeedLinesVFXComp = CreateDefaultSubobject<UNiagaraComponent>(TEXT("SpeedLinesVFXComp"));
	SpeedLinesVFXComp->SetupAttachment(CharacterArms);
	SpeedLinesVFXComp->bAutoActivate = false;
	
	//keep absolute Rotation TRUE so we can manually control exactly where it points
	SpeedLinesVFXComp->SetUsingAbsoluteRotation(true);
	//FallVFXComp->SetWorldRotation(FRotator::ZeroRotator);

	FallAudioComp = CreateDefaultSubobject<UAudioComponent>(TEXT("FallAudioComp"));
	FallAudioComp->SetupAttachment(GetRootComponent());
	FallAudioComp->bAutoActivate = false;

	SurgeAudioLoopComp = CreateDefaultSubobject<UAudioComponent>(TEXT("SurgeAudioLoopComp"));
	SurgeAudioLoopComp->SetupAttachment(RootComponent);
	SurgeAudioLoopComp->bAutoActivate = false;

	ProgressionComponent = CreateDefaultSubobject<UPlayerProgressionComponent>(TEXT("ProgressionComponent"));

	//Movement config:
	GetCharacterMovement()->MaxWalkSpeed = 1500.f; // Base run speed (up from 600)
	GetCharacterMovement()->MaxAcceleration = 4000.f; // Snappy start
	GetCharacterMovement()->BrakingDecelerationWalking = 4000.f; // Snappy stop (no ice skating)
	GetCharacterMovement()->GroundFriction = 8.0f;
	GetCharacterMovement()->SetWalkableFloorAngle(55.f);

	GetCharacterMovement()->GravityScale = 2.f;
	GetCharacterMovement()->JumpZVelocity = 1000.f;
	GetCharacterMovement()->AirControl = 0.8f;
	GetCharacterMovement()->FallingLateralFriction = 3.0f;

}

// Called when the game starts or when spawned
void AHordeShooterCharacter::BeginPlay()
{
	Super::BeginPlay();

	CurrentHealth = MaxHealth;
	DefaultDistancePerFootstep = DistancePerFootstep;
	
	//initialize target FOV to base FOV
	TargetFOV = IdleFOV;

	if(FirstPersonCamera)
	{
		BaseCameraLocation = FirstPersonCamera->GetRelativeLocation();
		BaseCameraRotation = FirstPersonCamera->GetRelativeRotation();
	}

	//initialize capsule half height values for sliding
	DefaultHalfHeight = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
	CrouchedHalfHeight = GetCharacterMovement()->GetCrouchedHalfHeight();
	TargetHalfHeight = DefaultHalfHeight;

	//initialize dash variables
	AvailableDashes = MaxDashes;
	AirDashesUsed = 0;

	//add input mapping context
	APlayerController* PlayerController = Cast<APlayerController>(Controller);
	if(PlayerController)
	{
		ULocalPlayer* LocalPlayer = PlayerController->GetLocalPlayer();
		UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(LocalPlayer);
		if(Subsystem)
		{
			FModifyContextOptions ContextOptions;
			ContextOptions.bNotifyUserSettings = true;
			Subsystem->AddMappingContext(DefaultMappingContext, 0, ContextOptions);
		}
	}


	//wait 0.1 seconds to guarantee the HUD has been created by the playercontroller
	FTimerHandle HUDInitTimer;
	GetWorldTimerManager().SetTimer(HUDInitTimer, [this]()
	{
		if(AHordeShooterPlayerController* PC = Cast<AHordeShooterPlayerController>(GetController()))
		{
			if(PC->PlayerHUDWidget)
			{
				PC->PlayerHUDWidget->UpdateHealth(CurrentHealth, MaxHealth);
				PC->PlayerHUDWidget->UpdateLifeCoresAmount(CurrentLifeCores, MaxLifeCores);
			}
		}

		//spawn weapons and add to inventory:
		for(const TSubclassOf<AHordeShooterWeapon>& WeaponClass : DefaultWeaponClasses)
		{
			if(!WeaponClass) continue;

			FActorSpawnParameters SpawnParams;
			SpawnParams.Owner = this;

			AHordeShooterWeapon* SpawnedWeapon = GetWorld()->SpawnActor<AHordeShooterWeapon>(WeaponClass, SpawnParams);

			int32 Index = Inventory.Add(SpawnedWeapon);
			SpawnedWeapon->CurrentOwner = this;

			if(Index == CurrentWeaponIndex)
			{
				//equip weapon.
				EquipWeapon(SpawnedWeapon);
			}
		}

	}, 0.1f, false);

}

// Called every frame
void AHordeShooterCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	//Low health screen:
	float TargetWeight = bIsLowOnHealth ? 1.0f : 0.0f;
	CurrentLowHealthWeight = FMath::FInterpTo(CurrentLowHealthWeight, TargetWeight, DeltaTime, 3.0f);

	//override fps camera post process settings only when in transitioning state:
	if(CurrentLowHealthWeight > 0.01f && FirstPersonCamera)
	{
		FPostProcessSettings& PP = FirstPersonCamera->PostProcessSettings;

		//desaturation: (1.0: full color, 0.2: almost b/W)
		PP.bOverride_ColorSaturation = true;
		float Saturation = FMath::Lerp(1.0f, 0.5f, CurrentLowHealthWeight);
		PP.ColorSaturation = FVector4(Saturation, Saturation, Saturation, 1.0f);

		//CHROMATIC ABERRATION (0.0 is clear, 3.0 is heavy color splitting distortion)
		PP.bOverride_SceneFringeIntensity = true;
		PP.SceneFringeIntensity = FMath::Lerp(0.0f, 3.0f, CurrentLowHealthWeight);

		//VIGNETTE (Darkens the corners of the screen to create tunnel vision)
		PP.bOverride_VignetteIntensity = true;
		PP.VignetteIntensity = FMath::Lerp(0.4f, 1.0f, CurrentLowHealthWeight);
	}
	else if(FirstPersonCamera)
	{
		FirstPersonCamera->PostProcessSettings.bOverride_ColorSaturation = false;
		FirstPersonCamera->PostProcessSettings.bOverride_SceneFringeIntensity = false;
		FirstPersonCamera->PostProcessSettings.bOverride_VignetteIntensity = false;
	}

	if(bIsSliding)
	{
		AddMovementInput(CachedInputDirection, 1.0f);
	}

	if(bIsSlamDropping)
	{
		GetCharacterMovement()->Velocity = FVector(0.0f, 0.0f, CachedSlamVelocityZ);
	}

	Pivot->SetRelativeRotation(FRotator(GetControlRotation().Pitch, 0.f, 0.f));

	//dash traversal logic:
	if(bIsDashing)
	{
		DashTimer -= DeltaTime;

		if(DashTimer > 0.f)
			GetCharacterMovement()->Velocity = CurrentDashDirection*DashSpeed;
		else
		{
			bIsDashing = false;

			if(SpeedLinesVFXComp) SpeedLinesVFXComp->Deactivate();

			//kill dash momentum if in air
			if(GetCharacterMovement()->IsFalling())
			{
				FVector CurrentVelocity  = GetCharacterMovement()->Velocity;
				FVector HorizontalVelocity = FVector(CurrentVelocity.X, CurrentVelocity.Y, 0.f);
				float NormalSpeed = GetCharacterMovement()->MaxWalkSpeed;

				if(HorizontalVelocity.Size() > NormalSpeed)
				{
					HorizontalVelocity = HorizontalVelocity.GetSafeNormal() * NormalSpeed;
				}

				GetCharacterMovement()->Velocity = FVector(HorizontalVelocity.X, HorizontalVelocity.Y, CurrentVelocity.Z);

			}
		}
	}

	//dash ui update:
	if(AHordeShooterPlayerController* PC = Cast<AHordeShooterPlayerController>(Controller))
	{
		if(PC->PlayerHUDWidget)
		{
			float TimeLeft = 0.f;
			float TotalCooldown = SingleDashCooldown;

			//if a dash is currently recharging grab the exact time remaining
			if(GetWorldTimerManager().IsTimerActive(DashTimerHandle))
			{
				TimeLeft = GetWorldTimerManager().GetTimerRemaining(DashTimerHandle);
				TotalCooldown = (AvailableDashes <= 0) ? DoubleDashCooldown : SingleDashCooldown;
			}

			bool bCanDash = (AvailableDashes > 0) && !bIsSliding && !bIsAiming && !bIsSlamming;
			if(GetCharacterMovement()->IsFalling() && AirDashesUsed >= MaxDashes)
			{
				bCanDash = false;
			}

			PC->PlayerHUDWidget->UpdateDashBars(AvailableDashes, TimeLeft, TotalCooldown, bCanDash);
		}
	}

	//sliding on slope physics:
	if(bIsSliding && GetCharacterMovement()->IsMovingOnGround())
	{
		FVector FloorNormal = GetCharacterMovement()->CurrentFloor.HitResult.ImpactNormal;
		FVector DownhillForce = FVector::VectorPlaneProject(FVector(0.f, 0.f, -1.f), FloorNormal);
		GetCharacterMovement()->Velocity += (DownhillForce * SlideGravityMultiplier * DeltaTime);

		if(GetCharacterMovement()->Velocity.Size2D() > MaxSlideSpeed)
		{
			float CurrentZ = GetCharacterMovement()->Velocity.Z;
			FVector CappedVelocity = GetCharacterMovement()->Velocity.GetSafeNormal2D() * MaxSlideSpeed;
			GetCharacterMovement()->Velocity = FVector(CappedVelocity.X, CappedVelocity.Y, CurrentZ);
		}
			
	}

	//surge logic:
	if(bIsSurgeActive)
	{
		SurgeTimeRemaining -= DeltaTime;

		if(bIsDashing) HandleSurgeDashKill();
		if(SurgeTimeRemaining <= 0.0f) DeactivateSurge();
	}

	if(bIsRecoveringTime)
	{
		float CurrentTimeDilation = UGameplayStatics::GetGlobalTimeDilation(GetWorld());
		float UndilatedDeltaTime = FApp::GetDeltaTime();

		float NewTimeDilation = FMath::FInterpTo(CurrentTimeDilation, 1.0f, UndilatedDeltaTime, SlowMoRecoverySpeed);
		UGameplayStatics::SetGlobalTimeDilation(GetWorld(), NewTimeDilation);

		if(NewTimeDilation >= 0.99f)
		{
			UGameplayStatics::SetGlobalTimeDilation(GetWorld(), 1.0f);
			bIsRecoveringTime = false;
		}
	}

	//On death:
	if(CurrentHealth <= 0.f)
	{
		if(!GetCharacterMovement()->IsFalling())
		{
			if(!bDeathTimerStarted)
			{
				bDeathTimerStarted = true;

				//clear the fail safe timer:
				GetWorldTimerManager().ClearTimer(FailsafeGameOverTimerHandle);
				GetWorldTimerManager().SetTimer(GameOverTimerHandle, this, &AHordeShooterCharacter::TriggerGameOverScreen, 2.5f, false);
			}

			if(FirstPersonCamera)
			{
				FVector CurrentLoc = FirstPersonCamera->GetRelativeLocation();
				FRotator CurrentRot = FirstPersonCamera->GetRelativeRotation();
				
				float FloorZ = -GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 20.0f;

				FVector TargetLoc = FVector(0.0f, 0.0f, FloorZ);
				FRotator TargetRot = FRotator(-20.0f, CurrentRot.Yaw, 20.0f);  //(p, y ,r)

				FirstPersonCamera->SetRelativeLocation(FMath::VInterpTo(CurrentLoc, TargetLoc, DeltaTime, 4.0f));
				FirstPersonCamera->SetRelativeRotation(FMath::RInterpTo(CurrentRot, TargetRot, DeltaTime, 3.0f));
			}
		}

		return;
	}

	Pivot->SetRelativeRotation(FRotator(GetControlRotation().Pitch, 0.f, 0.f));

	//Dynamic FOV state logic:
	if(FirstPersonCamera)
	{
		// 1. Calculate directional movement alignment
		FVector VelocityDir = GetCharacterMovement()->Velocity.GetSafeNormal();
		FVector ActorForward = GetActorForwardVector();
		FVector ActorRight = GetActorRightVector();
		
		float ForwardAlignment = FVector::DotProduct(VelocityDir, ActorForward);
		float RightAlignment = FVector::DotProduct(VelocityDir, ActorRight);
		float ForwardFactor = FMath::Abs(ForwardAlignment); 

		float CurrentInterpSpeed = RunFOVInterpSpeed;
		float CurrentSpeed = GetVelocity().Size2D();

		FVector TargetCameraLocation = BaseCameraLocation;
		float RollOffset = 0.f;

		//PEDOMETER:
		if (GetCharacterMovement()->IsMovingOnGround() && CurrentSpeed > 10.f && !bIsSliding && !bIsDashing)
		{
			//distance covered this exact frame
			AccumulatedStepDistance += (CurrentSpeed * DeltaTime);

			if (AccumulatedStepDistance >= DistancePerFootstep)
			{
				PlayFootstepSound();
				
				//reset the tracker(but keep any overflow distance for perfect accuracy)
				//AccumulatedStepDistance -= DistancePerFootstep;
				AccumulatedStepDistance = 0.f;
			}
		}
		else if(CurrentSpeed <= 10.f || GetCharacterMovement()->IsFalling())
		{
			//reset pedometer
			AccumulatedStepDistance = 0.f;
		
		}

		// STATE 1: DASHING
		if(bIsDashing)
		{
			TargetFOV = FMath::Lerp(IdleFOV, DashFOV, ForwardFactor);
			CurrentInterpSpeed = DashFOVInterpSpeed;
			
			//this one works the best:
			FVector LagOffset = FVector(0.f, 0.f, -RightAlignment * MaxDashCameraLag);
			TargetCameraLocation = BaseCameraLocation + LagOffset;

			RollOffset = RightAlignment * MaxDashCameraTilt;
		}

		// STATE 2: RUNNING
		else if(CurrentSpeed > 10.f)
		{
			TargetFOV = RunFOV; // Standard run FOV
			CurrentInterpSpeed = RunFOVInterpSpeed;

			RollOffset = RightAlignment * MaxRunCameraTilt;
		}

		// STATE 3: IDLE
		else
		{
			TargetFOV = IdleFOV;
			CurrentInterpSpeed = RunFOVInterpSpeed; 
		}

		// --- APPLY FOV ONLY ---
		float CurrentFOV = FirstPersonCamera->FieldOfView;
		float NewFOV = FMath::FInterpTo(CurrentFOV, TargetFOV, DeltaTime, CurrentInterpSpeed);
		FirstPersonCamera->SetFieldOfView(NewFOV);

		// --- APPLY CAMERA TRANSLATION LAG WHEN DASHING ---
		FVector CurrentCameraLocation = FirstPersonCamera->GetRelativeLocation();
		FVector NewCameraLocation = FMath::VInterpTo(CurrentCameraLocation, TargetCameraLocation, DeltaTime, CameraLagInterpSpeed);
		FirstPersonCamera->SetRelativeLocation(NewCameraLocation);

		// --- APPLY CAMERA TILT FOR SIDEWAYS MOVEMENT ---
		FRotator CurrentCameraRotation = FirstPersonCamera->GetRelativeRotation();
		float AbsoluteTargetRoll = BaseCameraRotation.Roll + RollOffset;
		float NewRoll = FMath::FInterpTo(CurrentCameraRotation.Roll, AbsoluteTargetRoll, DeltaTime, CameraTiltInterpSpeed);
		FirstPersonCamera->SetRelativeRotation(FRotator(BaseCameraRotation.Pitch, BaseCameraRotation.Yaw, NewRoll));

		// --- HANDLE CAPSULE HALF HEIGHT INTERP FOR SLIDING ---
		if(GetCapsuleComponent())
		{
			float CurrentHalfHeight = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
			float NewHalfHeight = FMath::FInterpTo(CurrentHalfHeight, TargetHalfHeight, DeltaTime, SlideDropInterpSpeed);
			GetCapsuleComponent()->SetCapsuleHalfHeight(NewHalfHeight);
		}
	}
}

// Called to bind functionality to input
void AHordeShooterCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if(EnhancedInputComponent)
	{
		//bind Move and Look using callbacks
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AHordeShooterCharacter::Move);
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Completed, this, &AHordeShooterCharacter::Move);
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Canceled, this, &AHordeShooterCharacter::Move);

		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AHordeShooterCharacter::Look);
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Completed, this, &AHordeShooterCharacter::Look);
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Canceled, this, &AHordeShooterCharacter::Look);

		//bind jump using built-in Jump functions
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &AHordeShooterCharacter::Jump);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &AHordeShooterCharacter::StopJumping);
	
		//bind dash using callback
		EnhancedInputComponent->BindAction(DashAction, ETriggerEvent::Started, this, &AHordeShooterCharacter::Dash);

		//bind slide using callbacks
		EnhancedInputComponent->BindAction(SlideAction, ETriggerEvent::Started, this, &AHordeShooterCharacter::StartSlide);
		EnhancedInputComponent->BindAction(SlideAction, ETriggerEvent::Completed, this, &AHordeShooterCharacter::StopSlide);

		//bind fire using callback
		EnhancedInputComponent->BindAction(FireAction, ETriggerEvent::Started, this, &AHordeShooterCharacter::FireWeapon);
		EnhancedInputComponent->BindAction(FireAction, ETriggerEvent::Completed, this, &AHordeShooterCharacter::StopFiringWeapon);

		//bind switch weapon using callback
		EnhancedInputComponent->BindAction(SwitchWeaponAction, ETriggerEvent::Started, this, &AHordeShooterCharacter::SwitchWeapon);

		//bind aim using callbacks
		EnhancedInputComponent->BindAction(AimAction, ETriggerEvent::Started, this, &AHordeShooterCharacter::StartAiming);
		EnhancedInputComponent->BindAction(AimAction, ETriggerEvent::Completed, this, &AHordeShooterCharacter::StopAiming);
		
		//bind reload using callback
		EnhancedInputComponent->BindAction(ReloadAction, ETriggerEvent::Started, this, &AHordeShooterCharacter::ReloadWeapon);

		EnhancedInputComponent->BindAction(PauseAction, ETriggerEvent::Started, this, &AHordeShooterCharacter::TogglePause);
	
		EnhancedInputComponent->BindAction(GenerateArenaAction, ETriggerEvent::Started, this, &AHordeShooterCharacter::GenerateArena);

		EnhancedInputComponent->BindAction(MeleeAction, ETriggerEvent::Started, this, &AHordeShooterCharacter::Melee);
	}
}

void AHordeShooterCharacter::CheckLowHealthState()
{
	float TriggerHealth = MaxHealth * LowHealthThreshold;

	bool bWasLowOnHealth = bIsLowOnHealth; 
	bIsLowOnHealth = (CurrentHealth > 0.0f && CurrentHealth <= TriggerHealth);

	FVector2D HealthRange(1.0f, TriggerHealth);
	CurrentHeartBeatDelay = FMath::GetMappedRangeValueClamped(HealthRange, HeartBeatDelayRange, CurrentHealth);

	if(!bIsLowOnHealth) //heal or die (exit state)
	{
		if(bWasLowOnHealth)
		{
			//remove the muffle, exit the state
			if(LowHealthSoundMix) UGameplayStatics::PopSoundMixModifier(GetWorld(), LowHealthSoundMix);
		}
		GetWorldTimerManager().ClearTimer(HeartBeatTimerHandle);
		return;
	}

	if(bIsLowOnHealth && !bWasLowOnHealth) //did we just enter low health state 
	{
		//push (activate) the muffle
		if(LowHealthSoundMix) UGameplayStatics::PushSoundMixModifier(GetWorld(), LowHealthSoundMix);

		//if not beating, then start beating
		if(!GetWorldTimerManager().IsTimerActive(HeartBeatTimerHandle))
		{
			PlayHeartbeatTick();
		}
	}
}

void AHordeShooterCharacter::PlayHeartbeatTick()
{
	if(!bIsLowOnHealth || CurrentHealth <= 0.0f) return;

	if(HeartBeatSound) 
	{
		UGameplayStatics::PlaySound2D(GetWorld(), HeartBeatSound, 1.0f, 1.0f, 0.0f, HeartbeatConcurrency);
	}

	GetWorldTimerManager().SetTimer(HeartBeatTimerHandle, this, &AHordeShooterCharacter::PlayHeartbeatTick, CurrentHeartBeatDelay, false);
}

void AHordeShooterCharacter::UpgradeMaxHealth(float BonusHealth)
{
	MaxHealth += BonusHealth;
	CurrentHealth += BonusHealth; //heal the player instantly when they upgrade max health

	if(AHordeShooterPlayerController* PC = Cast<AHordeShooterPlayerController>(GetController()))
	{
		if (PC->PlayerHUDWidget) PC->PlayerHUDWidget->UpdateHealth(CurrentHealth, MaxHealth);
	}
}

void AHordeShooterCharacter::UpgradeAmmoCapacity(float NewAmmoMultiplier)
{
	for(AHordeShooterWeapon* Weapon : Inventory)
	{
		if(Weapon) Weapon->RecalculateAmmoCapacity(NewAmmoMultiplier);
	}
}

void AHordeShooterCharacter::Move(const FInputActionValue& Value)
{
	if(CurrentHealth <= 0.0f) return;

	MovementInputValue = Value;

	//disable movement input while sliding, as player must not be able to change direction while sliding.
	if(bIsSliding || bIsSlamming) return;

	FVector2D MovementVector = Value.Get<FVector2D>();
	if(Controller != nullptr)
	{
		AddMovementInput(GetActorForwardVector(), MovementVector.Y); //forward/backward
		AddMovementInput(GetActorRightVector(), MovementVector.X); //right/left
	}
}

void AHordeShooterCharacter::Look(const FInputActionValue& Value)
{
	if(CurrentHealth <= 0.0f) return;

	MouseInputValue = Value;

	FVector2D LookAxisVector = Value.Get<FVector2D>();
	if(Controller !=nullptr)
	{
		float Sensitivity = 1.0f;
		if(UHordeGameInstance* GI = Cast<UHordeGameInstance>(GetGameInstance()))
		{
			Sensitivity = GI->GetMouseSensitivity();
		}

		AddControllerYawInput(LookAxisVector.X * Sensitivity); //yaw
		AddControllerPitchInput(-LookAxisVector.Y * Sensitivity); //pitch
	}	
}

void AHordeShooterCharacter::Dash()
{
	if(AvailableDashes <= 0 || bIsDashing || bIsSliding || bIsAiming || bIsSlamming || bIsMeleeing) return;

	if(GetCharacterMovement()->IsFalling() && AirDashesUsed >= MaxDashes) return;

	//get input direction i.e. WASD:
	FVector InputDirection = GetLastMovementInputVector();

	//now calculate dash direction based on input direction:
	//-> if no WASD key pressed(no input dir), dash forward
	//-> else dash in input dir(first normalize input dir)
	CurrentDashDirection = (InputDirection.IsNearlyZero()) ? GetActorForwardVector() : InputDirection.GetSafeNormal();

	if(GetCharacterMovement()->IsMovingOnGround())
	{
		//get the normal of ground surface:
		FVector FloorNormal = GetCharacterMovement()->CurrentFloor.HitResult.ImpactNormal;

		//project dash direction onto the floor plane:
		CurrentDashDirection = FVector::VectorPlaneProject(CurrentDashDirection, FloorNormal).GetSafeNormal();

	}
	else
	{
		CurrentDashDirection.Z = 0.f; //keep dash horizontal in air
		CurrentDashDirection.Normalize();
		AirDashesUsed++;

	}

	//trigger state:
	AvailableDashes--;
	bIsDashing = true;
	DashTimer = DashDuration;
	DashDamagedActors.Empty();

	if(SpeedLinesVFXComp)
	{
		SpeedLinesVFXComp->SetWorldRotation(CurrentDashDirection.Rotation());
		SpeedLinesVFXComp->Activate(true);
	}

	if(DashSound)
	{
		UGameplayStatics::PlaySoundAtLocation(GetWorld(), DashSound, GetActorLocation());
	}

	//clear the timer in case player dashed again while it was recharging:
	GetWorldTimerManager().ClearTimer(DashTimerHandle);

	//handle cooldown:
	float CooldownTime = (AvailableDashes <= 0) ? DoubleDashCooldown : SingleDashCooldown;

	GetWorldTimerManager().SetTimer(
		DashTimerHandle,
		this,
		&AHordeShooterCharacter::RechargeDash,
		CooldownTime,
		false
	);	
}

void AHordeShooterCharacter::RechargeDash()
{
	if(AvailableDashes == 0)
	{
		AvailableDashes = MaxDashes;
	}
	else if (AvailableDashes < MaxDashes)
	{
		//Just give one back
		AvailableDashes++;
	}
}

void AHordeShooterCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);

	if (AirDashesUsed > 0)
	{
		AirDashesUsed = 0;
	}

	//SLAM impact logic:
	if(bIsSlamming)
	{
		bIsSlamming = false;
		bIsSlamDropping = false;

		//clear hang timer if lander early:
		GetWorldTimerManager().ClearTimer(SlamHangTimerHandle);
		
		//gravity restor
		GetCharacterMovement()->GravityScale = 2.0f;

		//turn collision back on
		GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);

		//kill th drop effect and sound:
		if(SpeedLinesVFXComp) SpeedLinesVFXComp->Deactivate();
		if(FallAudioComp) FallAudioComp->FadeOut(0.15f, 0.0f);

		//fall distance:
		float FallDistance = SlamStartZ - GetActorLocation().Z;

		//map the fall to min/max ranges:
		FVector2D HeightRange(MinSlamHeight, MaxSlamHeight);

		//FMath::GetMappedRangeValueClamped(InputRange, OutputRange, Value);
		float Radius = FMath::GetMappedRangeValueClamped(HeightRange, SlamRadiusRange, FallDistance);
		float Damage = FMath::GetMappedRangeValueClamped(HeightRange, SlamDamageRange, FallDistance);
		float Impulse = FMath::GetMappedRangeValueClamped(HeightRange, SlamImpulseRange, FallDistance);

		//camera shake:
		if(SlamCameraShake && FallDistance > MinSlamHeight)
		{
			if(AHordeShooterPlayerController* PC = Cast<AHordeShooterPlayerController>(GetController()))
			{
				//shake intensity: 1x for short falls, up to 5x for massive drops
				float ShakeScale = FMath::GetMappedRangeValueClamped(HeightRange, FVector2D(1.f, 5.f), FallDistance);
				PC->ClientStartCameraShake(SlamCameraShake, ShakeScale);
			}
		}

		//execute AOE overlap:
		TArray<FOverlapResult> OverlapResults;
		FCollisionShape SphereCol = FCollisionShape::MakeSphere(Radius);
		FCollisionQueryParams QueryParams;
		QueryParams.AddIgnoredActor(this); //ignore player character

		FCollisionObjectQueryParams ObjectQueryParams;
		ObjectQueryParams.AddObjectTypesToQuery(ECC_Pawn); //only hit enemies

		bool bHasOverlaps = GetWorld()->OverlapMultiByObjectType(
			OverlapResults,
			GetActorLocation(),
			FQuat::Identity,
			ObjectQueryParams,
			SphereCol,
			QueryParams
		);

		if(bHasOverlaps)
		{
			TSet<AActor*> DamagedActors; //tracks whose been already hit

			for(const FOverlapResult& Overlap : OverlapResults)
			{
				AActor* HitActor = Overlap.GetActor();

				if(HitActor && !DamagedActors.Contains(HitActor))
				{
					if(HitActor && HitActor->GetClass()->ImplementsInterface(UDamageableInterface::StaticClass()))
					{
						if(IDamageableInterface* DamageableActor = Cast<IDamageableInterface>(HitActor))
						{
							DamagedActors.Add(HitActor); //mark hit.
							FVector PushDirection = (HitActor->GetActorLocation() - GetActorLocation()).GetSafeNormal();
							PushDirection.Z += 0.8f;
							DamageableActor->ReactToHit(Damage * GetTotalDamageMultiplier(), PushDirection * Impulse, NAME_None, FName("Slam"));
						}
					}
				}
			}
		}

		if(SlamSound) UGameplayStatics::PlaySoundAtLocation(GetWorld(), SlamSound, GetActorLocation());
		if (SlamVFX)
		{
			float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			FVector FloorLocation = GetActorLocation() - FVector(0.0f, 0.0f, HalfHeight-10);

			UNiagaraComponent* Blast = UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), SlamVFX, FloorLocation, FRotator::ZeroRotator);
			if (Blast)
			{
				//send the dynamically calculated radius to niagara material
				Blast->SetFloatParameter(FName("BlastScale"), Radius); 
			}
		}
	}
}

void AHordeShooterCharacter::StartSlide()
{
	if(bIsSliding || bIsDashing || bIsAiming || bIsSlamming || bIsMeleeing) return;

	if(GetCharacterMovement()->IsMovingOnGround())
	{
		bIsSliding = true;
		TargetHalfHeight = CrouchedHalfHeight;

		if(SlideAudioComponent && SlideAudioComponent->Sound) SlideAudioComponent->Play();

		GetCharacterMovement()->MaxWalkSpeed = (bIsSurgeActive ? MaxSlideSpeed * SurgeSpeedMultiplier : MaxSlideSpeed);
		GetCharacterMovement()->GroundFriction = 0.0f;
		GetCharacterMovement()->BrakingDecelerationWalking = 1000.0f;

		GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);

		FVector InputDirection = GetLastMovementInputVector();
		CachedInputDirection = (InputDirection.IsNearlyZero()) ? GetActorForwardVector() : InputDirection.GetSafeNormal();
		CachedInputDirection.Z = 0.f; //keep slide horizontal
		CachedInputDirection.Normalize();

		GetCharacterMovement()->Velocity += FVector((CachedInputDirection * SlideSpeed).X, (CachedInputDirection * SlideSpeed).Y, 0.0f);
	
		if (SpeedLinesVFXComp)
		{
			SpeedLinesVFXComp->SetWorldRotation(CachedInputDirection.Rotation());
			SpeedLinesVFXComp->Activate(true);
		}
	}
	else if(!bIsSlamming)
	{
		//if in air, do Slam:
		//height check, if too low to slam. a short line trace of length MinSlamHeight from capsule bottom to floor
		//if this hits the floor means character is too low on height to slam.
		FHitResult Hit;
		FVector Start = GetActorLocation();

		float TraceLength = GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + MinSlamHeight;
		FVector End = Start - FVector(0.0f, 0.0f, TraceLength);

		FCollisionQueryParams Params;
		Params.AddIgnoredActor(this);

		//if hit abort slam.
		if(GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params)) return;

		//else perform slam:
		bIsSlamming = true;
		SlamStartZ = GetActorLocation().Z; //cache the height

		//freeze mid air
		GetCharacterMovement()->Velocity = FVector::ZeroVector;
		GetCharacterMovement()->GravityScale = 0.0f;

		GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);

		//start hang timer:
		GetWorldTimerManager().SetTimer(SlamHangTimerHandle, this, &AHordeShooterCharacter::ExecuteSlamDrop, SlamHangTime, false);
	}

}

void AHordeShooterCharacter::StopSlide()
{
	//if slamming and not sliding the fn aborts instantly.
	if(!bIsSliding) return;

	bIsSliding = false;
	TargetHalfHeight = DefaultHalfHeight;

	if(SlideAudioComponent)
	{
		SlideAudioComponent->FadeOut(0.2f, 0.0f);
	}
	
	GetCharacterMovement()->MaxWalkSpeed = (bIsSurgeActive ? 1500.f * SurgeSpeedMultiplier : 1500.f);
	DistancePerFootstep = (bIsSurgeActive ? DefaultDistancePerFootstep * SurgeSpeedMultiplier : DefaultDistancePerFootstep);

	//reset friction and deceleration to default UE values.
	GetCharacterMovement()->GroundFriction = 8.0f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2048.0f;

	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	
	if(SpeedLinesVFXComp) SpeedLinesVFXComp->Deactivate();
}

void AHordeShooterCharacter::ExecuteSlamDrop()
{
	if (!bIsSlamming) return; //failsafe
	
	//trace down to find floor:
	FHitResult Hit;
	FVector Start = GetActorLocation();
	FVector End = Start - FVector(0.0f, 0.0f, 150000.0f); // Look 1500 meters down
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(this);

	float TargetZVelocity = -MinSlamSpeed; //default fallback speed

	if(GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
	{
		float DistanceToFloor = Start.Z - Hit.ImpactPoint.Z;
		TargetZVelocity = -(DistanceToFloor / SlamDropTime);

		//edge case clamp: dont go insanely fast from great height, and dont float slowly from 1 meter up
		TargetZVelocity = FMath::Clamp(TargetZVelocity, -MaxSlamSpeed, -MinSlamSpeed);
	}
	
	//cache the drop vel and enable drop state:
	CachedSlamVelocityZ = TargetZVelocity;
	bIsSlamDropping = true;

	if (SpeedLinesVFXComp)
	{
		//FVector(0, 0, -1) points straight at the floor
		SpeedLinesVFXComp->SetWorldRotation(FVector(0.0f, 0.0f, -1.0f).Rotation());
		SpeedLinesVFXComp->Activate(true);
	}	
	if(FallAudioComp && FallAudioComp->Sound) FallAudioComp->Play();

}

void AHordeShooterCharacter::OnJumped_Implementation()
{
	Super::OnJumped_Implementation();

	if (JumpSound)
	{
		UGameplayStatics::PlaySoundAtLocation(GetWorld(), JumpSound, GetActorLocation());
	}	
}

void AHordeShooterCharacter::PlayFootstepSound()
{
	if(FootstepSound)
	{
		UGameplayStatics::PlaySoundAtLocation(GetWorld(), FootstepSound, GetActorLocation());
	}
}

void AHordeShooterCharacter::EquipWeapon(AHordeShooterWeapon* NewWeapon)
{
	if(!NewWeapon || NewWeapon == CurrentEquippedWeapon) return;

	AHordeShooterWeapon* PreviousWeapon = nullptr;

	//unequip/holster current weapon if we have one
	if(CurrentEquippedWeapon)
	{
		//unbind the HUD from old weapon
		if(AHordeShooterPlayerController* PC = Cast<AHordeShooterPlayerController>(GetController()))
		{
			if (PC->PlayerHUDWidget)
			{
				CurrentEquippedWeapon->OnAmmoChanged.RemoveAll(PC->PlayerHUDWidget);
			}
		}

		CurrentEquippedWeapon->SetActorHiddenInGame(true);
		CurrentEquippedWeapon->SetActorEnableCollision(false);
		CurrentEquippedWeapon->bIsEquipped = false;
		PreviousWeapon = CurrentEquippedWeapon;
	}

	CurrentEquippedWeapon = NewWeapon;
	CurrentEquippedWeapon->AttachToComponent(
		CharacterArms,
		FAttachmentTransformRules::KeepRelativeTransform,
		FName("ik_hand_gun")
	);

	CurrentEquippedWeapon->SetActorHiddenInGame(false);
	CurrentEquippedWeapon->SetActorEnableCollision(true);
	CurrentEquippedWeapon->bIsEquipped = true;

	if(AHordeShooterPlayerController* PC = Cast<AHordeShooterPlayerController>(GetController()))
	{
		if(PC->PlayerHUDWidget)
		{
			//update the hud for new weapon
			PC->PlayerHUDWidget->UpdateAmmo(CurrentEquippedWeapon->CurrentAmmo, CurrentEquippedWeapon->TotalAmmoReserve);

			//bind delegate to update HUD when ammo changes:
			CurrentEquippedWeapon->OnAmmoChanged.AddDynamic(PC->PlayerHUDWidget, &UHordeShooterHUDWidget::UpdateAmmo);

			PC->PlayerHUDWidget->ToggleAltFireCooldown(CurrentEquippedWeapon->bHasAltFireCooldown);
		}
	}

	float PlayRate = GetAnimPlayRate();
	float EquipTime = 0.15f; //fallback time
	if(CurrentEquippedWeapon->ArmsEquipMontage && CharacterArms)
	{
		if(UAnimInstance* AnimInst = CharacterArms->GetAnimInstance())
		{
			AnimInst->Montage_Play(CurrentEquippedWeapon->ArmsEquipMontage, PlayRate);
			EquipTime = CurrentEquippedWeapon->ArmsEquipMontage->GetPlayLength() / PlayRate;
		}
	}

	//wait for the Equip animation to finish before unlocking the weapon
	GetWorldTimerManager().SetTimer(WeaponSwitchTimerHandle, this, &AHordeShooterCharacter::FinishEquipping, EquipTime, false);
}

void AHordeShooterCharacter::FinishEquipping()
{
	bIsSwitchingWeapons = false;

	//input buffering execution:
	if(bIsFireButtonDown)
	{
		FireWeapon();
	}
	
	if(bIsAimButtonDown)
	{
		StartAiming();
	}
}

void AHordeShooterCharacter::FireWeapon()
{
	//cache input:
	bIsFireButtonDown = true;

	if(bIsSwitchingWeapons || bIsMeleeing) return;

	if(CurrentEquippedWeapon)
	{
		CurrentEquippedWeapon->StartFire();
	}
}

void AHordeShooterCharacter::StopFiringWeapon()
{
	//cache input:
	bIsFireButtonDown = false;

	if(CurrentEquippedWeapon)
	{
		CurrentEquippedWeapon->StopFire();
	}
}

void AHordeShooterCharacter::SwitchWeapon(const FInputActionValue& Value)
{
	if(Inventory.Num() <= 1 || bIsSwitchingWeapons) return;
	
	const float ScrollValue = Value.Get<float>();
	if(FMath::IsNearlyZero(ScrollValue)) return;

	//force player out of aiming or firing:
	StopFiringWeapon();
	if(bIsAiming) StopAiming();

	const int32 Direction = (ScrollValue > 0.f) ? 1 : -1;
	int32 NextIndex = (CurrentWeaponIndex + Direction + Inventory.Num()) % Inventory.Num();
	PendingWeapon = Inventory[NextIndex];

	bIsSwitchingWeapons = true;
	if (CurrentEquippedWeapon)
	{
		CurrentEquippedWeapon->OnHolstered();
	}

	//play holster anim
	float PlayRate = GetAnimPlayRate();
	float HolsterTime = 0.15f; //fallback time just in case

	if(CurrentEquippedWeapon && CurrentEquippedWeapon->ArmsHolsterMontage && CharacterArms)
	{
		if(UAnimInstance* AnimInst = CharacterArms->GetAnimInstance())
		{
			AnimInst->Montage_Play(CurrentEquippedWeapon->ArmsHolsterMontage, PlayRate);
			HolsterTime = CurrentEquippedWeapon->ArmsHolsterMontage->GetPlayLength() / PlayRate;
		}
	}

	//start timer, wait for anim to finish
	GetWorldTimerManager().SetTimer(WeaponSwitchTimerHandle, this, &AHordeShooterCharacter::PerformWeaponSwitch, HolsterTime, false);
}

void AHordeShooterCharacter::PerformWeaponSwitch()
{
	CurrentWeaponIndex = Inventory.Find(PendingWeapon);
	EquipWeapon(PendingWeapon);
}


void AHordeShooterCharacter::StartAiming()
{
	//cache input:
	bIsAimButtonDown = true;

	if(!CurrentEquippedWeapon || bIsSwitchingWeapons || bIsMeleeing) return;
	
	if(CurrentEquippedWeapon->bCanAim)
	{
		if(bIsSliding || bIsDashing) return;

		bIsAiming = true;

		//hide Crosshair
		if (AHordeShooterPlayerController* PC = Cast<AHordeShooterPlayerController>(GetController()))
		{
			if (PC->PlayerHUDWidget) PC->PlayerHUDWidget->ToggleCrosshair(false);
		}
	}
	else
	{
		//cant aim, hence try alt fire if available.
		CurrentEquippedWeapon->StartAltFire();
	}
}

void AHordeShooterCharacter::StopAiming()
{
	//cache input:
	bIsAimButtonDown = false;

	if(!CurrentEquippedWeapon) return;
	
	if(CurrentEquippedWeapon->bCanAim)
	{
		bIsAiming = false;

		// Show Crosshair
		if (AHordeShooterPlayerController* PC = Cast<AHordeShooterPlayerController>(GetController()))
		{
			if (PC->PlayerHUDWidget) PC->PlayerHUDWidget->ToggleCrosshair(true);
		}
	}
	else
	{
		//stop alt fire if it was active.
		CurrentEquippedWeapon->StopAltFire();
	}
	
}

void AHordeShooterCharacter::ReloadWeapon()
{
	if (bIsSwitchingWeapons) return;

	if(CurrentEquippedWeapon)
	{
		CurrentEquippedWeapon->Reload();
	}
}

void AHordeShooterCharacter::FinishReloading()
{
	//input buffering execution:
	if(bIsFireButtonDown)
	{
		FireWeapon();
	}
	
	if(bIsAimButtonDown)
	{
		StartAiming();
	}

	return;
}

bool AHordeShooterCharacter::IsCloseToWall()
{
	if(!FirstPersonCamera) return false;

	FVector Start = FirstPersonCamera->GetComponentLocation();
	FVector Direction = FirstPersonCamera->GetForwardVector();
	FVector End = Start + (Direction * WallCheckDistance);

	FHitResult HitResult;
	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);

	bool bHit = GetWorld()->LineTraceSingleByChannel(
		HitResult,
		Start,
		End,
		ECC_Visibility,
		QueryParams
	);

	//DrawDebugLine(GetWorld(), Start, End, bHit ? FColor::Red : FColor::Green, false, -1.0f, 0, 2.0f);
	if(bHit && HitResult.GetActor() && HitResult.GetActor()->IsA(APawn::StaticClass())) return false; //ignore pawns, only check for walls
	else if(bHit && CurrentEquippedWeapon) CurrentEquippedWeapon->bIsLowered = true;
	else
	{
		if(CurrentEquippedWeapon) CurrentEquippedWeapon->bIsLowered = false;
	}

	return bHit;
}


bool AHordeShooterCharacter::ReactToHit(float DamageAmount, const FVector& HitImpulse, FName HitBoneName, FName DamageSource)
{
	if(bIsInvulnerable) return false;

	GetCharacterMovement()->AddImpulse(HitImpulse, false);

	if(CurrentHealth <= 0.f) return false; //already dead
	
	float FinalDamage = DamageAmount;
	if(DamageSource == FName("RayGunAlt")) FinalDamage = DamageAmount * 0.25f; //RayGunAlt does quarter damage
	if(bIsSurgeActive) FinalDamage *= SurgeDefenseMultiplier;

	CurrentHealth -= FinalDamage;

	CheckLowHealthState();

	//play hit reaction sounds if alive
	if(CurrentHealth > 0.f)
	{
		//default to small pain sounds
		USoundBase* HitReactionSound = SmallPainSound;

		if(DamageSource == FName("Lightning")) //medium pain
		{
			HitReactionSound = MediumPainSound;
		}
		else if(DamageSource == FName("RodSlam") || DamageSource == FName("Plasma") || DamageSource == FName("Overcharge")) //large pain
		{
			HitReactionSound = LargePainSound;
		}

		if(HitReactionSound)
		{
			UGameplayStatics::PlaySound2D(GetWorld(), HitReactionSound, 1.0f, 1.0f, 0.0f, PlayerVoiceConcurrency);
		}
	}

	//calculate damage direction angle
	FVector DamageDirection = -HitImpulse.GetSafeNormal2D();
	if(DamageDirection.IsNearlyZero()) DamageDirection = GetActorForwardVector();

	FVector CamForward = FirstPersonCamera->GetForwardVector().GetSafeNormal2D();
	FVector CamRight = FirstPersonCamera->GetRightVector().GetSafeNormal2D();

	//now we decompose the damage direction into forward and right components of camera's orientation
	float ForwardDot = FVector::DotProduct(DamageDirection, CamForward); //X component (FWD of camera)
	float RightDot = FVector::DotProduct(DamageDirection, CamRight); //Y component (RGT of camera)

	//Atan2(Y, X) converts the X and Y components into an angle in radians
	float HitAngle = FMath::RadiansToDegrees(FMath::Atan2(RightDot, ForwardDot));

	//update UI and reset spree
	if(AHordeShooterPlayerController* PC = Cast<AHordeShooterPlayerController>(GetController()))
	{
		PC->ResetSpree();
		
		if(PC->PlayerHUDWidget)
		{
			PC->PlayerHUDWidget->UpdateHealth(CurrentHealth, MaxHealth);
			PC->PlayerHUDWidget->ShowDamageIndicator(HitAngle);
		}
	}
	
	if(CurrentHealth <= 0)
	{
		if(CurrentLifeCores > 0 && DamageSource != FName("Void")) //cannot revive if you fell off the arena and die
		{
			TriggerRevivalBlast();
			return false; // Skip the death sequence completely!
		}

		PlayerDie();
	}

	return false; //player takes normal damage.
}

void AHordeShooterCharacter::PlayerDie()
{
	//disable player movement and actions
	GetWorldTimerManager().ClearTimer(SlamHangTimerHandle);
	
	GetCharacterMovement()->GravityScale = 2.0f;
	GetCharacterMovement()->MaxWalkSpeed = 0.0f;
	GetCharacterMovement()->JumpZVelocity = 0.0f;
	GetCharacterMovement()->GroundFriction = 2.0f;
	GetCharacterMovement()->BrakingDecelerationWalking = 0.0f;
	
	bIsAiming = false;
	bIsSliding = false;
	bIsDashing = false;
	bIsSlamming = false;
	bIsSlamDropping = false;

	if(bIsSurgeActive) DeactivateSurge();
	if(SpeedLinesVFXComp) SpeedLinesVFXComp->Deactivate();
	if(FallAudioComp) FallAudioComp->FadeOut(0.15f, 0.0f);
	if(LowHealthSoundMix) UGameplayStatics::PopSoundMixModifier(GetWorld(), LowHealthSoundMix);
	if(bIsInvulnerable) EndInvulnerability();

	UGameplayStatics::SetGlobalTimeDilation(GetWorld(), 1.0f);
	bIsRecoveringTime = false;
	GetWorldTimerManager().ClearTimer(SlowMoDelayTimerHandle);
	GetWorldTimerManager().ClearTimer(SlowMoTimerHandle);

	if(DeathSound)
	{
		UGameplayStatics::PlaySound2D(GetWorld(), DeathSound, 1.0f, 1.0f, 0.0f, PlayerVoiceConcurrency);
	}

	//hide/Disable weapon
	if(CurrentEquippedWeapon)
	{
		CurrentEquippedWeapon->StopFire();
		CurrentEquippedWeapon->bIsEquipped = false;

		if(CurrentEquippedWeapon->ArmsHolsterMontage && CharacterArms)
		{
			if(UAnimInstance* AnimInst = CharacterArms->GetAnimInstance())
			{
				AnimInst->Montage_Play(CurrentEquippedWeapon->ArmsHolsterMontage, 0.80f);
			}
		}
	}
	
	//tell the Controller to show the Game Over screen
	if(AHordeShooterPlayerController* PC = Cast<AHordeShooterPlayerController>(GetController()))
	{
		PC->ResetSpree();
		PC->ResetMultiKill();
	}

	//detach camera from skeleton and attack to capsule for camera drop effect:
	if(FirstPersonCamera)
	{
		FirstPersonCamera->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
		FirstPersonCamera->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::KeepWorldTransform);
	}

	GetWorldTimerManager().SetTimer(FailsafeGameOverTimerHandle, this, &AHordeShooterCharacter::TriggerGameOverScreen, 5.0f, false);
}

void AHordeShooterCharacter::TriggerGameOverScreen()
{
	if(bGameOverTriggered) return;
	bGameOverTriggered = true;

	if(AHordeShooterPlayerController* PC = Cast<AHordeShooterPlayerController>(GetController()))
	{
		PC->ShowGameOverScreen();
	}
}

void AHordeShooterCharacter::FellOutOfWorld(const class UDamageType& dmgType)
{
	TriggerGameOverScreen();

	Super::FellOutOfWorld(dmgType);
}

void AHordeShooterCharacter::TogglePause()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) return;

	AHordeShooterPlayerController* HordePC = Cast<AHordeShooterPlayerController>(PC);
	UHordeShooterHUDWidget* HUD = HordePC ? HordePC->PlayerHUDWidget : nullptr;

	bool bIsPaused = UGameplayStatics::IsGamePaused(GetWorld());

	if (bIsPaused)
	{
		// UNPAUSE
		UGameplayStatics::SetGamePaused(GetWorld(), false);
		PC->SetInputMode(FInputModeGameOnly());
		PC->bShowMouseCursor = false;

		if (HUD) HUD->HidePauseMenu();
	}
	else
	{
		// Cannot pause if player is dead or game over is active
		if (CurrentHealth <= 0.0f) return;

		// PAUSE
		UGameplayStatics::SetGamePaused(GetWorld(), true);
		FInputModeGameAndUI InputMode;
		InputMode.SetHideCursorDuringCapture(false);
		if (HUD)
		{
			InputMode.SetWidgetToFocus(HUD->TakeWidget());
			HUD->ShowPauseMenu();
		}
		PC->SetInputMode(InputMode);
		PC->bShowMouseCursor = true;
	}
}

void AHordeShooterCharacter::GenerateArena()
{
#if !WITH_EDITOR
	// In packaged / release builds: Strictly lock button once Wave 1 has initiated
	if (bHasInitiatedFirstWave)
	{
		return;
	}
#endif

	AActor* ArenaActor = UGameplayStatics::GetActorOfClass(GetWorld(), AArenaManager::StaticClass());
	if (AArenaManager* ArenaManager = Cast<AArenaManager>(ArenaActor))
	{
		ArenaManager->BeginNewLayoutGeneration();
		bHasInitiatedFirstWave = true;

		// Hide the pulsing "[ENTER] TO INITIATE" prompt on the HUD
		if (AHordeShooterPlayerController* PC = Cast<AHordeShooterPlayerController>(GetController()))
		{
			if (PC->PlayerHUDWidget)
			{
				PC->PlayerHUDWidget->HideStartPrompt();
			}
		}
	}
}

void AHordeShooterCharacter::Melee()
{
	//prevent meleeing if already meleeing, switching weapons, slamming, or dead
	if(bIsMeleeing || bIsSwitchingWeapons || bIsSlamming || CurrentEquippedWeapon->bIsLowered || CurrentHealth <= 0.f) return;

	bIsMeleeing = true;

	//interrupt current actions
	if(CurrentEquippedWeapon)
	{
		StopFiringWeapon();
		if(bIsAiming) StopAiming();
		
		// If the weapon was reloading, cancel the reload timer, and stop animations:
		if(CurrentEquippedWeapon->bIsReloading)
		{
			CurrentEquippedWeapon->bIsReloading = false;

			if(CurrentEquippedWeapon->ArmsReloadMontage)
			{
				UAnimInstance* ArmsAnimInstance = CharacterArms->GetAnimInstance();
				if(ArmsAnimInstance) ArmsAnimInstance->Montage_Stop(0.1f, nullptr);
			}
			if(CurrentEquippedWeapon->Mesh && CurrentEquippedWeapon->Mesh->GetAnimInstance())
			{
				UAnimInstance* GunMeshAnimInstance = CurrentEquippedWeapon->Mesh->GetAnimInstance();
				if(GunMeshAnimInstance) GunMeshAnimInstance->Montage_Stop(0.1f, nullptr);
			}
		}
	}

	float MeleeDuration = 0.5f; //fallbacxk
	if(ArmsMeleeMontage && CharacterArms && CharacterArms->GetAnimInstance())
	{
		CharacterArms->GetAnimInstance()->Montage_Play(ArmsMeleeMontage);
		MeleeDuration = ArmsMeleeMontage->GetPlayLength();
	}

	if(MeleeSwingSound)
	{
		UGameplayStatics::PlaySoundAtLocation(GetWorld(), MeleeSwingSound, GetActorLocation());
	}

	GetWorldTimerManager().SetTimer(MeleeTimerHandle, this, &AHordeShooterCharacter::FinishMelee, MeleeDuration, false);
}

void AHordeShooterCharacter::FinishMelee()
{
	bIsMeleeing = false;

	//Input Buffering
	if(bIsFireButtonDown) FireWeapon();
	if(bIsAimButtonDown) StartAiming();
}

void AHordeShooterCharacter::ExecuteMeleeHit()
{
	if(!FirstPersonCamera) return;

	FVector Start = FirstPersonCamera->GetComponentLocation();
	FVector Forward = FirstPersonCamera->GetForwardVector();
	FVector End = Start + (Forward * MeleeRange);

	//using a Sphere Sweep instead of a line Trace so the attack feels "thick" and connects easily
	FCollisionShape Sphere = FCollisionShape::MakeSphere(MeleeRadius);
	FHitResult HitResult;
	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);
	if(CurrentEquippedWeapon) QueryParams.AddIgnoredActor(CurrentEquippedWeapon);

	QueryParams.bReturnPhysicalMaterial = true;

	bool bHit = GetWorld()->SweepSingleByChannel(
		HitResult, 
		Start, 
		End, 
		FQuat::Identity, 
		ECC_Visibility, 
		Sphere, 
		QueryParams
	);

	if(bHit)
	{
		//get surface type
		EPhysicalSurface SurfaceType = SurfaceType_Default;
		if(HitResult.PhysMaterial.IsValid())
		{
			SurfaceType = HitResult.PhysMaterial->SurfaceType;
		}

		//play effects
		if(CurrentEquippedWeapon)
		{
			FImpactEffects Effects = CurrentEquippedWeapon->GetImpactEffects(SurfaceType);

			if(Effects.MeleeHitSound)
			{
				UGameplayStatics::PlaySoundAtLocation(GetWorld(), Effects.MeleeHitSound, HitResult.ImpactPoint);
			}

			if(Effects.MeleeHitImpactVFX)
			{
				UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Effects.MeleeHitImpactVFX, HitResult.ImpactPoint, HitResult.ImpactNormal.Rotation());
			}
		}

		if(HitResult.GetActor() && HitResult.GetActor()->GetClass()->ImplementsInterface(UDamageableInterface::StaticClass()))
		{
			IDamageableInterface* DamageableActor = Cast<IDamageableInterface>(HitResult.GetActor());
			if(DamageableActor)
			{
				//GetTotalDamageMultiplier() includes progression multiplier and surge multiplier if active
				float FinalDamage = MeleeDamage * GetTotalDamageMultiplier();

				FVector PushDirection = Forward;
				PushDirection.Z += 0.2f;

				DamageableActor->ReactToHit(FinalDamage, PushDirection.GetSafeNormal() * MeleeImpulse, HitResult.BoneName, FName("Melee"));
			}
		}
	}
}

bool AHordeShooterCharacter::Heal(float HealAmount)
{
	if(CurrentHealth >= MaxHealth || CurrentHealth <= 0.0f) return false;

	CurrentHealth += HealAmount;
	CurrentHealth = FMath::Clamp(CurrentHealth, 0.f, MaxHealth);

	CheckLowHealthState();

	if(AHordeShooterPlayerController* PC = Cast<AHordeShooterPlayerController>(GetController()))
	{
		if(PC->PlayerHUDWidget) PC->PlayerHUDWidget->UpdateHealth(CurrentHealth, MaxHealth);
	}

	return true;
}

void AHordeShooterCharacter::ActivateSurge(float DurationToAdd)
{
	SurgeTimeRemaining += DurationToAdd;

	if(!bIsSurgeActive)
	{
		bIsSurgeActive = true;
		if(SurgeAudioLoopComp->Sound) SurgeAudioLoopComp->Play();
		if(!bIsSliding)
		{
			GetCharacterMovement()->MaxWalkSpeed = 1500.0f * SurgeSpeedMultiplier;
			DistancePerFootstep *= SurgeSpeedMultiplier;
		}

		OnSurgeStateChanged(true);
	}
}

void AHordeShooterCharacter::DeactivateSurge()
{
	bIsSurgeActive = false;
	SurgeTimeRemaining = 0.0f;
	UGameplayStatics::SetGlobalTimeDilation(GetWorld(), 1.0f);
	bIsRecoveringTime = false;
	GetWorldTimerManager().ClearTimer(SlowMoDelayTimerHandle);
	GetWorldTimerManager().ClearTimer(SlowMoTimerHandle);
	
	SurgeAudioLoopComp->FadeOut(0.2f, 0.0f);

	if(!bIsSliding)
	{
		GetCharacterMovement()->MaxWalkSpeed = 1500.0f;
		DistancePerFootstep /= SurgeSpeedMultiplier;
	}

	OnSurgeStateChanged(false);
}

void AHordeShooterCharacter::HandleSurgeDashKill()
{
	FVector Start = GetActorLocation();
	FVector End = Start + (CurrentDashDirection * 150.0f);

	FCollisionShape Sphere = FCollisionShape::MakeSphere(80.0f);
	TArray<FHitResult> HitResults;
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(this);
	
	if(GetWorld()->SweepMultiByChannel(HitResults, Start, End, FQuat::Identity, ECC_Pawn, Sphere, Params))
	{
		bool bHitFodder = false;

		for(const FHitResult& Hit : HitResults)
		{
			AActor* HitActor = Hit.GetActor();
			if(HitActor && !DashDamagedActors.Contains(HitActor) && HitActor->GetClass()->ImplementsInterface(UDamageableInterface::StaticClass()))
			{
				AHordeShooterEnemy* Enemy = Cast<AHordeShooterEnemy>(HitActor);
				if(Enemy && Enemy->bIsDead) continue;

				DashDamagedActors.Add(HitActor);
				IDamageableInterface* Damageable = Cast<IDamageableInterface>(HitActor);

				//default Setup for Non-Fodder Enemies
				float DamageToApply = SurgeDashDamage;
				FVector ImpulseToApply = CurrentDashDirection * 200000.0f;
				FName OutDamageSource = FName("SurgeDash");
				FName OutHitBoneName = Hit.BoneName;
				FVector OutHitLocation = Hit.ImpactPoint;

				//for fodder enemies
				if(Enemy->bIsFodder)
				{
					DamageToApply = 99999.0f;
					ImpulseToApply = CurrentDashDirection * 400000.0f;
					OutDamageSource = FName("Melee");
					OutHitBoneName = FName("Spine2");
					OutHitLocation = Enemy->GetMesh()->GetSocketLocation(OutHitBoneName);

					bHitFodder = true;
				}

				Damageable->ReactToHit(DamageToApply, ImpulseToApply, Hit.BoneName, OutDamageSource); 
				if(SurgeDashImpactVFX) UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), SurgeDashImpactVFX, OutHitLocation, CurrentDashDirection.Rotation());
				if(SurgeDashImpactSFX) UGameplayStatics::PlaySoundAtLocation(GetWorld(), SurgeDashImpactSFX, OutHitLocation);
			}
		}

		if(bHitFodder)
		{
			if(AHordeShooterPlayerController* PC = Cast<AHordeShooterPlayerController>(GetController()))
			{
				if(SurgeDashCameraShake) PC->ClientStartCameraShake(SurgeDashCameraShake);
			}

			//dont queue another slow mo if we are already in slow mo and about to start a slowmo and are recovering from a slowmo:
			if(!GetWorldTimerManager().IsTimerActive(SlowMoDelayTimerHandle) && !GetWorldTimerManager().IsTimerActive(SlowMoTimerHandle) && !bIsRecoveringTime)
			{
				//start micro delay:
				GetWorldTimerManager().SetTimer(SlowMoDelayTimerHandle, this, &AHordeShooterCharacter::TriggerSlowMo, DelayBeforeSlowMo, false);
			}
		}	
	}
}

void AHordeShooterCharacter::TriggerSlowMo()
{
	//slowdown time:
	UGameplayStatics::SetGlobalTimeDilation(GetWorld(), SlowMoTimeScale);
	bIsRecoveringTime = false;

	//now the game slows down to 25% of original speed, hence x secs at normal speed is now 4x sec in slow mo.
	//but we want the slow mo timer to be exactly 0.3 sec in real world hence we scale the timer:
	//dialated timer = SlowMoRealDuration * SlowMoTimeScale = 0.075;
	float DilatedTimer = SlowMoRealDuration * SlowMoTimeScale;
	GetWorldTimerManager().SetTimer(SlowMoTimerHandle, this, &AHordeShooterCharacter::BeginTimeRecovery, DilatedTimer, false);
}

void AHordeShooterCharacter::BeginTimeRecovery()
{
	bIsRecoveringTime = true;
}

float AHordeShooterCharacter::GetTotalDamageMultiplier() const
{
	float Mult = ProgressionComponent ? ProgressionComponent->GetDamageMultiplier() : 1.0f;
	if(bIsSurgeActive) Mult *= SurgeDamageMultiplier;
	return Mult;
}

float AHordeShooterCharacter::GetAnimPlayRate() const
{
	return bIsSurgeActive ? SurgeAnimMultiplier : 1.0f;
}

void AHordeShooterCharacter::OnSurgeStateChanged_Implementation(bool bIsActive)
{
	if(AHordeShooterPlayerController* PC = Cast<AHordeShooterPlayerController>(GetController()))
	{
		if(PC->PlayerHUDWidget) 
		{
			PC->PlayerHUDWidget->ToggleSurgeOverlay(bIsActive);
		}
	}
}

void AHordeShooterCharacter::OnInvulnerabilityStateChanged_Implementation(bool bIsActive)
{
	if(AHordeShooterPlayerController* PC = Cast<AHordeShooterPlayerController>(GetController()))
	{
		if(PC->PlayerHUDWidget) 
		{
			PC->PlayerHUDWidget->ToggleInvulnerabilityEffect(bIsActive);
		}
	}
}

void AHordeShooterCharacter::ApplyVoidPenaltyAndRespawn(FVector TargetRespawnLoc)
{
	if(CurrentHealth <= 0.f) return;

	//apply damage penalty:
	ReactToHit(VoidFallDamagePenalty, FVector::ZeroVector, NAME_None, FName("Void"));

	//if penalty killed the player, return and let PlayerDie() handle the rest:
	if(CurrentHealth <= 0.f) return;

	CachedVoidRespawnLoc = TargetRespawnLoc;

	//freeze the player
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	
	//camera fade:
	if(APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if(PC->PlayerCameraManager)
		{
			//from aplha 0 to 1 in 0.5 seconds, black fade, dont fade audio, hold when finished.
			PC->PlayerCameraManager->StartCameraFade(0.0f, 1.0f, 0.5f, FLinearColor::Black, false, true);
		}
	}

	//set timer for teleportation:
	GetWorldTimerManager().SetTimer(VoidRespawnTimerHandle, this, &AHordeShooterCharacter::ExecuteVoidTeleport, 1.0f, false);
}

void AHordeShooterCharacter::EnterHazardZone()
{
	ActiveHazardZoneCount++;

	//only broadcast the moment when we step in the FIRST hazard zone
	if(ActiveHazardZoneCount == 1)
	{
		OnHazardOverlapChanged.Broadcast(true);
	}
}

void AHordeShooterCharacter::ExitHazardZone()
{
	//clamp at 0, so it cant go negative
	ActiveHazardZoneCount = FMath::Max(0, ActiveHazardZoneCount - 1);

	//only broadcast when we have left all the hazard zones
	if(ActiveHazardZoneCount == 0)
	{
		OnHazardOverlapChanged.Broadcast(false);
	}
}

void AHordeShooterCharacter::ExecuteVoidTeleport()
{
	SetActorLocation(CachedVoidRespawnLoc, false, nullptr, ETeleportType::TeleportPhysics);

	//unfreeze player movement:
	GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	GetCharacterMovement()->Velocity = FVector::ZeroVector;

	if(APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if(PC->PlayerCameraManager)
		{
			//From Alpha 1 to 0, over 0.5s, Color Black, don't fade audio, do not hold
			PC->PlayerCameraManager->StartCameraFade(1.0f, 0.0f, 0.5f, FLinearColor::Black, false, false);
		}
	}
}

bool AHordeShooterCharacter::AddLifeCore()
{
	if(CurrentLifeCores >= MaxLifeCores) return false;
	CurrentLifeCores++;

	if(AHordeShooterPlayerController* PC = Cast<AHordeShooterPlayerController>(GetController()))
	{
		if(PC->PlayerHUDWidget) PC->PlayerHUDWidget->UpdateLifeCoresAmount(CurrentLifeCores, MaxLifeCores);
	}

	return true;
}

void AHordeShooterCharacter::TriggerRevivalBlast()
{
	CurrentLifeCores--;

	if(AHordeShooterPlayerController* PC = Cast<AHordeShooterPlayerController>(GetController()))
	{
		if(PC->PlayerHUDWidget) PC->PlayerHUDWidget->UpdateLifeCoresAmount(CurrentLifeCores, MaxLifeCores);
	}

	//max out health:
	CurrentHealth = MaxHealth;
	CheckLowHealthState(); //clear the lowhelath screen

	//max out ammo for all weapons
	for(AHordeShooterWeapon* Weapon : Inventory)
	{
		if(Weapon) Weapon->AddAmmo(1.0f); //100% refill
	}

	//update HUD
	if(AHordeShooterPlayerController* PC = Cast<AHordeShooterPlayerController>(GetController()))
	{
		if(PC->PlayerHUDWidget)	
		{
			PC->PlayerHUDWidget->UpdateHealth(CurrentHealth, MaxHealth);
			PC->PlayerHUDWidget->UpdateAmmo(CurrentEquippedWeapon->CurrentAmmo, CurrentEquippedWeapon->TotalAmmoReserve);
			if(RevivalBlastCameraShake) PC->ClientStartCameraShake(RevivalBlastCameraShake, 1.0f);
		}
	}

	//start invulberability
	bIsInvulnerable = true;
	OnInvulnerabilityStateChanged(true);
	GetWorldTimerManager().SetTimer(InvulnerabilityTimerHandle, this, &AHordeShooterCharacter::EndInvulnerability, InvulnerabilityDuration, false);

	if(RevivalBlastVFX) UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), RevivalBlastVFX, GetActorLocation());
	if(RevivalBlastSFX) UGameplayStatics::PlaySound2D(GetWorld(), RevivalBlastSFX);

	//knockback blast
	TArray<FOverlapResult> OverlapResults;
	FCollisionShape SphereCol = FCollisionShape::MakeSphere(RevivalBlastRadius);
	FCollisionObjectQueryParams ObjectQueryParams;
	ObjectQueryParams.AddObjectTypesToQuery(ECC_Pawn);

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);

	if(GetWorld()->OverlapMultiByObjectType(OverlapResults, GetActorLocation(), FQuat::Identity, ObjectQueryParams, SphereCol, QueryParams))
	{
		TSet<AActor*> PushedActors;
		for (const FOverlapResult& Overlap : OverlapResults)
		{
			AActor* HitActor = Overlap.GetActor();
			if (HitActor && !PushedActors.Contains(HitActor))
			{
				PushedActors.Add(HitActor);
				if(AHordeShooterEnemy* Enemy = Cast<AHordeShooterEnemy>(HitActor))
				{
					FVector PushDir = (Enemy->GetActorLocation() - GetActorLocation()).GetSafeNormal();
					PushDir.Z += 0.5f; 
					
					if(Enemy->GetCharacterMovement())
					{
						Enemy->GetCharacterMovement()->AddImpulse(PushDir * RevivalBlastImpulse, false); //force mode
					}
				}
			}
		}
	}
}


void AHordeShooterCharacter::EndInvulnerability()
{
	bIsInvulnerable = false;
	OnInvulnerabilityStateChanged(false);
}