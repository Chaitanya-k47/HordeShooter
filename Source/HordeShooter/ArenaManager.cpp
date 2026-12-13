// Fill out your copyright notice in the Description page of Project Settings.

#include "ArenaManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavigationSystem.h"
#include "GameFramework/Character.h"
#include "Components/BoxComponent.h"
#include "DamageableInterface.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraComponent.h"
#include "DamageableInterface.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HordeShooterCharacter.h"
#include "HordeShooterEnemy.h"
#include "Components/CapsuleComponent.h"


// Sets default values
AArenaManager::AArenaManager()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;

	GridMesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("GridMesh"));
	RootComponent = GridMesh;

	RampMesh = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("RampMesh"));
	RampMesh->SetupAttachment(RootComponent);

	KillVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("KillVolume"));
	KillVolume->SetupAttachment(RootComponent);

	//purely for overlap event, no physics collisions.
	KillVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	KillVolume->SetCollisionResponseToAllChannels(ECR_Overlap);

	//allows collision to update when instances move
	GridMesh->bUseDefaultCollision = true;
	RampMesh->bUseDefaultCollision = true;
}

// Called when the game starts or when spawned
void AArenaManager::BeginPlay()
{
	Super::BeginPlay();
	
	//initialize the tracking arrays:
	int32 TotalBlocks = GridSizeX * GridSizeY;
	CurrentHeights.Init(0.f, TotalBlocks);
	TargetHeights.Init(0.f, TotalBlocks);
	InstanceTransforms.Init(FTransform::Identity, TotalBlocks);

	//block dimensions:
	if(GridMesh->GetStaticMesh())
	{
		FBox CubeBox = GridMesh->GetStaticMesh()->GetBoundingBox();
		MeshSizeX = CubeBox.GetSize().X;
		MeshSizeY = CubeBox.GetSize().Y;
		MeshSizeZ = CubeBox.GetSize().Z;
		
		//max Z coordinate on the unscaled cube.
		CachedCubeMaxZ = CubeBox.Max.Z;
		CachedCubeLocalCenter = CubeBox.GetCenter();
	}

	//ramp dimensions:
	if (RampMesh->GetStaticMesh())
	{
		FBox RBox = RampMesh->GetStaticMesh()->GetBoundingBox();
		RampMeshX = RBox.GetSize().X;
		RampMeshY = RBox.GetSize().Y;
		RampMeshZ = RBox.GetSize().Z;

		CachedRampLocalCenter = RBox.GetCenter(); 
		CachedRampMinZ = RBox.Min.Z;
	}

	//calculate max wall height:
	float MaxBlockHeight = BlockLocZ + (MaxStairSteps * BlockSize); //the maximum height a block will ever reach from the spawning location BlockLocZ.
	
	//this block is to be scaled along Z, hence the dimension in Z to be scaled upto:
	float TotalPillarHeight = (MaxStairSteps * BlockSize) + BlockSize; //adding a block more to the height for safety.

	//calculate the factor to scale the ramp to the size of block
	CachedRampScale = FVector((BlockSize/RampMeshX), (BlockSize/RampMeshY), BlockSize/RampMeshZ);

	//calculate absolute centre of the grid:
	float CenterX = ((GridSizeX - 1) * BlockSize)/2.0f;
	float CenterY = ((GridSizeY - 1) * BlockSize)/2.0f;
	FVector ArenaCenter = FVector(CenterX, CenterY, 0.0f) + GetActorLocation();
	CachedArenaCenter = ArenaCenter;

	//Scale and position kill volume:
	KillVolume->SetBoxExtent(FVector(1000000.0f, 1000000.0f, 5000.0f));
	KillVolume->SetRelativeLocation(FVector(CenterX, CenterY, BlockLocZ - 8000.0f));
	KillVolume->OnComponentBeginOverlap.AddDynamic(this, &AArenaManager::OnKillVolumeOverlap);

	//autp position the player:
	ACharacter* PlayerChar = UGameplayStatics::GetPlayerCharacter(GetWorld(), 0);
	if (PlayerChar)
	{
		PlayerSpawnHeight += TotalPillarHeight;
		PlayerChar->SetActorLocation(FVector(ArenaCenter.X, ArenaCenter.Y, PlayerSpawnHeight));
	}

	//resize nav mesh:
	TArray<AActor*> NavVolumes;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), ANavMeshBoundsVolume::StaticClass(), NavVolumes);
	if (NavVolumes.Num() > 0 && NavVolumes[0])
	{
		ANavMeshBoundsVolume* NavVolume = Cast<ANavMeshBoundsVolume>(NavVolumes[0]);
		
		//the default Unreal Engine brush is 200x200x200 units.
		//divide the desired size by 200 to get the exact scale.
		float ScaleX = (GridSizeX * BlockSize) / 200.0f;
		float ScaleY = (GridSizeY * BlockSize) / 200.0f;

		//dist between min and max height for the AI or player to navigate.
		float PlayableHeight = (MaxStairSteps * BlockSize);

		float ScaleZ = (PlayableHeight + NavMeshCeilingPadding) / 200.0f;

		//nav mesh Z centre: exact middle between the lowest floor and the highest wall
		float CenterZ = BlockLocZ + (PlayableHeight / 2.0f);

		FVector NavCenter = FVector(CenterX, CenterY, CenterZ) + GetActorLocation();

		NavVolume->SetActorLocation(NavCenter);
		NavVolume->SetActorScale3D(FVector(ScaleX, ScaleY, ScaleZ));
	}

	//generate flat grid:
	for(int32 X = 0; X < GridSizeX; ++X)
	{
		for(int32 Y = 0; Y < GridSizeY; ++Y)
		{
			FVector Location = FVector(X * BlockSize, Y * BlockSize, BlockLocZ) + GetActorLocation();
			FVector BlockScale = FVector(BlockSize/MeshSizeX, BlockSize/MeshSizeY, TotalPillarHeight/MeshSizeZ);

			FTransform BlockTransform(FRotator::ZeroRotator, Location, BlockScale);

			GridMesh->AddInstance(BlockTransform);

			//save it to InstanceTransforms array:
			int32 Index = (X * GridSizeY) + Y;
			InstanceTransforms[Index] = BlockTransform;
		}
	}
}

// Called every frame
void AArenaManager::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	//animating pillars and ramps:
	if(TransitionState == EArenaTransitionState::Flattening || TransitionState == EArenaTransitionState::Rising)
	{
		bool bStillMoving = false;
		
		//PILLARS:
		//smoothly transition current heights to target heights
		for(int32 i = 0; i < CurrentHeights.Num(); ++i)
		{
			CurrentHeights[i] = FMath::FInterpTo(CurrentHeights[i], TargetHeights[i], DeltaTime, TransitionSpeed);

			//update the stored instance transforms:
			FVector CurrentLoc = InstanceTransforms[i].GetLocation();
			CurrentLoc.Z = CurrentHeights[i];
			InstanceTransforms[i].SetLocation(CurrentLoc);

			//if target not reached yet:
			if(!FMath::IsNearlyEqual(CurrentHeights[i], TargetHeights[i], 1.0f)) bStillMoving = true;
		}
	
		//RAMPS:
		for (int32 i = 0; i < CurrentRampTransforms.Num(); ++i)
		{
			FVector CurrentLoc = CurrentRampTransforms[i].GetLocation();
			FVector TargetLoc = TargetRampTransforms[i].GetLocation();

			// Smoothly slide the ramps up!
			CurrentLoc.Z = FMath::FInterpTo(CurrentLoc.Z, TargetLoc.Z, DeltaTime, TransitionSpeed);
			CurrentRampTransforms[i].SetLocation(CurrentLoc);

			if(!FMath::IsNearlyEqual(CurrentLoc.Z, TargetLoc.Z, 1.0f)) bStillMoving = true;
		}

		//PUSH THE DATA TO THE GPU
		//params: (start index, array of Transforms, Rebuild Navigation?)
		GridMesh->BatchUpdateInstancesTransforms(0, InstanceTransforms, true, true);
		if(CurrentRampTransforms.Num() > 0)
		{
			RampMesh->BatchUpdateInstancesTransforms(0, CurrentRampTransforms, true, true);
		}

		//ANTI CLIPPING SAFEGUARD FOR PLAYER CHAR
		if(ACharacter* PlayerChar = UGameplayStatics::GetPlayerCharacter(GetWorld(), 0))
		{
			float CapHalfHeight = Cast<AHordeShooterCharacter>(PlayerChar)->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			float CapRadius = Cast<AHordeShooterCharacter>(PlayerChar)->GetCapsuleComponent()->GetScaledCapsuleRadius();

			//trace from capsule centre to a little below the feet
			FVector Start = PlayerChar->GetActorLocation();
			FVector End = Start - FVector(0.0f, 0.0f, CapHalfHeight + 50.0f);

			FCollisionShape Sphere = FCollisionShape::MakeSphere(CapRadius * 0.75f); // a little less than capsule radius so it doesnt touch the walls
			FHitResult Hit;
			FCollisionQueryParams Params;
			Params.AddIgnoredActor(PlayerChar);
			
			//trace against world static, blocks and ramps
			if(GetWorld()->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, ECC_WorldStatic, Sphere, Params))
			{
				float PlayerFeetZ =  PlayerChar->GetActorLocation().Z - CapHalfHeight;
				
				/*
					Hit.ImpactNormal.Z > 0.5f ensures it hit floor or ramp
					for FLOOR Hit.ImpactNormal.Z = 1.0f
					for RAMP (assuming 45 deg) Hit.ImpactNormal.Z = 0.707f approx

					if Hit.ImpactPoint.Z > PlayerFeetZ, it means the block is clipping above our feet
				*/
				if(Hit.ImpactNormal.Z > 0.5f && Hit.ImpactPoint.Z > PlayerFeetZ)
				{
					FVector NewLoc = PlayerChar->GetActorLocation();
					NewLoc.Z = Hit.ImpactPoint.Z + CapHalfHeight + 2.0f; //+2 unit buffer
					
					PlayerChar->SetActorLocation(NewLoc, false, nullptr, ETeleportType::TeleportPhysics);
					PlayerChar->GetCharacterMovement()->Velocity.Z = 0.0f; 
				}
			}
		}

		//STATE MACHINE LOGIC:
		//if target height reached by all blocks and ramps:
		if(!bStillMoving)
		{
			if(TransitionState == EArenaTransitionState::Flattening)
			{
				//if target height reached(stopped animating) and old state is "Flattening": means flattening done, now rise.
				GenerateAndRiseNewLayout();
			}
			else if(TransitionState == EArenaTransitionState::Rising)
			{
				//if target height reached(stopped animating) and old state is "Rising": means rising done, new layout is set, now build navmesh
				TransitionState = EArenaTransitionState::WaitingForNavMesh;

				//arena geometry is ready, tell the nav mesh to beging building:
				//safely release the lock and force the rebuild instantly
				if (UNavigationSystemV1* NavSys = UNavigationSystemV1::GetCurrent(GetWorld()))
				{
					NavSys->RemoveNavigationBuildLock(
						ENavigationBuildLock::Custom, 
						UNavigationSystemV1::ELockRemovalRebuildAction::Rebuild
					); 
				}
			}
		}
	}

	//navmesh check:
	if(TransitionState == EArenaTransitionState::WaitingForNavMesh)
	{
		if(UNavigationSystemV1* NavSys = UNavigationSystemV1::GetCurrent(GetWorld()))
		{
			if(!NavSys->IsNavigationBuildInProgress())
			{
				TransitionState = EArenaTransitionState::Idle;

				//broadcast
				OnArenaLayoutFinished.Broadcast();
			}
		}
	}

	//Anti Camping and Anti Stuck Tracker:
	if(ACharacter* PlayerChar = UGameplayStatics::GetPlayerCharacter(GetWorld(), 0))
	{
		FVector PlayerLoc = PlayerChar->GetActorLocation();
		float CapHalfHeight = Cast<AHordeShooterCharacter>(PlayerChar)->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();

		//ANTI STUCK FAIL SAFE
		FCollisionQueryParams StuckParams;
		StuckParams.AddIgnoredActor(PlayerChar);
			
		FCollisionObjectQueryParams StuckObjectParams;
		StuckObjectParams.AddObjectTypesToQuery(ECC_WorldStatic); // Only check Arena geometry

		FCollisionShape CoreSphere = FCollisionShape::MakeSphere(15.0f);
		bool bIsEncased = GetWorld()->OverlapAnyTestByObjectType(PlayerLoc, FQuat::Identity, StuckObjectParams, CoreSphere, StuckParams);

		if(bIsEncased) // if centre of the capsule overlaps with a solid block it means player is stuck under the floor.
		{
			FHitResult StuckHit;
			FVector StuckTraceStart = PlayerLoc + FVector(0.0f, 0.0f, CapHalfHeight + 10000.0f);
			FVector StuckTraceEnd = PlayerLoc;

			if(GetWorld()->LineTraceSingleByObjectType(StuckHit, StuckTraceStart, StuckTraceEnd, StuckObjectParams, StuckParams))
			{
				//Hit means player stuck under the block, so teleport them above the block
				FVector SafeLoc = PlayerLoc;
				SafeLoc.Z = StuckHit.ImpactPoint.Z + CapHalfHeight + 10.0f;

				PlayerChar->SetActorLocation(SafeLoc, false, nullptr, ETeleportType::TeleportPhysics);
				PlayerChar->GetCharacterMovement()->Velocity.Z = 0.0f;
			}
		}

		//if not stuck, then launch anticamping strike
		//ANTI CAMPING
		else if(bIsCombatActive)
		{
			//if airborne reset timer.
			if (!PlayerChar->GetCharacterMovement()->IsMovingOnGround())
			{
				PlayerCampTimer = 0.0f;
			}
			else
			{
				FVector ArenaLoc = GetActorLocation();

				//convert the player location to grid index:
				//PlayerLoc - ArenaLoc => arena to player displacement vector. i.e. how far is player from arena
				int32 GridX = FMath::RoundToInt((PlayerLoc.X - ArenaLoc.X)/BlockSize);
				int32 GridY = FMath::RoundToInt((PlayerLoc.Y - ArenaLoc.Y)/BlockSize);

				if(GridX >= 0 && GridX < GridSizeX && GridY >= 0 && GridY < GridSizeY)
				{
					int32 CurrentBlockIndex = (GridX * GridSizeY) + GridY;

					if(CurrentBlockIndex == LastPlayerBlockIndex)
					{
						PlayerCampTimer += DeltaTime;

						if(PlayerCampTimer >= MaxCampTime)
						{
							//drop lightning, and and reset the timer.
							PlayerCampTimer = 0.f;

							//calculate lightning position just in front of player:
							FVector CamForward = PlayerChar->GetViewRotation().Vector().GetSafeNormal2D();
							FVector CamRight = FVector::CrossProduct(FVector::UpVector, CamForward);

							float ForwardDist = FMath::RandRange(200.0f, 400.0f);
							float RightDist = FMath::RandRange(-150.0f, 150.0f);
							FVector StrikeOffset = (CamForward*ForwardDist) + (CamRight*RightDist);
							FVector TargetXY = PlayerChar->GetActorLocation() + StrikeOffset;

							//do a line trace from above the player to the ground to find the floor Z.
							FHitResult Hit;
							FVector TraceStart = FVector(TargetXY.X, TargetXY.Y, PlayerLoc.Z + 2000.f);
							FVector TraceEnd = FVector(TraceStart.X, TraceStart.Y, TraceStart.Z - 10000.f);
							FCollisionQueryParams Params;
							Params.AddIgnoredActor(PlayerChar);
								
							FCollisionObjectQueryParams ObjectParams;
							ObjectParams.AddObjectTypesToQuery(ECC_WorldStatic);

							if(GetWorld()->LineTraceSingleByObjectType(Hit, TraceStart, TraceEnd, ObjectParams, Params))
							{
								ExecuteLightningStrike(Hit.ImpactPoint);
							}
						}
					}
					else
					{
						LastPlayerBlockIndex = CurrentBlockIndex;
						PlayerCampTimer = 0.f;
					}
				}
			}
		}
	}
}

void AArenaManager::BeginNewLayoutGeneration()
{
	UWorld* World = GetWorld();
	if (!World) return;

	//prevent from spamming generation command:
	if(TransitionState != EArenaTransitionState::Idle) return;

	//lock the navmesh:
	if(UNavigationSystemV1* NavSys = UNavigationSystemV1::GetCurrent(GetWorld()))
	{
		NavSys->AddNavigationBuildLock(ENavigationBuildLock::Custom);
	}

	//force all the blocks to target lowest floor level:
	for(int32 i = 0; i < TargetHeights.Num(); ++i)
	{
		TargetHeights[i] = BlockLocZ;
	}

	//force all EXISTING ramps to target deep below lowest floor level:
	for(int32 i = 0; i < TargetRampTransforms.Num(); ++i)
	{
		FVector TargetLoc = TargetRampTransforms[i].GetLocation();
		TargetLoc.Z = BlockLocZ - 2000.f;
		TargetRampTransforms[i].SetLocation(TargetLoc);
	}

	//inform tick to start flattening anim:
	TransitionState = EArenaTransitionState::Flattening;
}

//Procedural generation:
void AArenaManager::GenerateAndRiseNewLayout()
{
	RampMesh->ClearInstances();
	CurrentRampTransforms.Empty();
	TargetRampTransforms.Empty();

	//initialize trackers:
	ValidSpawnPoints.Empty();
	BlockHasRamp.Init(false, GridSizeX * GridSizeY);

	//centre index of grid:
	const int32 CenterX = GridSizeX/2;
	const int32 CenterY = GridSizeY/2;
	const int32 TotalBlocks = GridSizeX * GridSizeY;

	int32 GenerationAttempts = 0;
	bool bLayoutIsValid = false;

	float ElevatedRatio = 0.0f;
	int32 HeightStepsSpan = 0;

	// =========================================================================
	// GENERATION & VARIETY VALIDATION LOOP
	// =========================================================================
	while(!bLayoutIsValid && GenerationAttempts < MaxRegenerationAttempts)
	{
		GenerationAttempts++;

		//pick a random seed offset for the noise so every generated layout is unique:
		FVector2D NoiseOffset = FVector2D(FMath::RandRange(-10000.f, 10000.f), FMath::RandRange(-10000.f, 10000.f));

		// 1. GENERATE PERLIN NOISE ARENA:
		for(int32 X = 0; X < GridSizeX; ++X)
		{
			for(int32 Y = 0; Y < GridSizeY; ++Y)
			{
				int32 Index = (X * GridSizeY) + Y;

				//symmetry rule:
				/*
					ex. for GridSize = 8
					Sample[0] == Sample[7]
					Sample[1] == Sample[6]
					Sample[2] == Sample[5]
					Sample[3] == Sample[4]
					Sample[i] == Sample[GridSize-1-i]

					bilateral condition:
						if(i >= Centre) mirror i.e. copy from (GridSize-1-i)
						else dont mirror and keep it i

					ex. i = 0, 1, 2, 3, 4, 5, 6, 7
						Centre = GridSize/2 = 4
						hence the samples become: 0, 1, 2, 3 ,3, 2, 3, 0
				*/
				int32 SampleX = X;
				int32 SampleY = Y;
				if(bUseSymmetry)
				{
					SampleX = (X >= CenterX) ? (GridSizeX-1-X) : X;
					SampleY = (Y >= CenterY) ? (GridSizeY-1-Y) : Y;
				}

				//Generate perlin noise:
				/*
					SampleX, SampleY: which tile of arena is being generated.
					NoiseFrequency: how "zoomed in" or "zoomed out" the terrain features are (large sweeping hills vs. choppy terrain), basically the sample scale.
					NoiseOffset: where arena is cut from the infinite Perlin noise landscape, giving a different layout each generation
					PerlinNoise2D(): samples that infinite smooth field and returns a value between approximately -1 and +1
				*/
				float RawNoise = FMath::PerlinNoise2D(
					FVector2D(
						SampleX * NoiseFrequency + NoiseOffset.X,
						SampleY * NoiseFrequency + NoiseOffset.Y
					)
				);

				//Normalize the noise between 0 and 1.
				/*
					formula: for [-1, 1] to [0, 1]
					normalized noise = (Raw - RawMin)/(RawMax - RawMin)
				*/
				float NormalizedNoise = (RawNoise + 1.f) / 2.f;

				//threshold: if its too low make the height zero i.e. flat ground
				if(NormalizedNoise < 0.2f) NormalizedNoise = 0.f;

				//quantization: turn smooth gradients into sharp blocky transition
				int32 HeightMultiplier = FMath::RoundToInt(NormalizedNoise * MaxStairSteps);
				HeightMultiplier = FMath::Clamp(HeightMultiplier, 0, MaxStairSteps);

				TargetHeights[Index] = BlockLocZ + (BlockSize * HeightMultiplier);
			}
		}

		// 2. EROSION PASS:
		//fill in pot holes and trenches.
		bool bNeedsErosion = true;

		while(bNeedsErosion)
		{
			bNeedsErosion = false;
			for(int32 X = 0; X < GridSizeX; ++X)
			{
				for(int32 Y = 0; Y < GridSizeY; ++Y)
				{
					int32 Index = (X * GridSizeY) + Y;
					float CurrentH = TargetHeights[Index];

					int32 HigherNeighbors = 0;
					float LowestHigherH = 999999.0f; //track the height of the lowest higher neighbor to pull this block up

					//check 4 neighbors
					TArray<int32> Neighbors;

					if(X + 1 < GridSizeX) Neighbors.Add(((X + 1) * GridSizeY) + Y);
					if(X - 1 >= 0) Neighbors.Add(((X - 1) * GridSizeY) + Y);
					if(Y + 1 < GridSizeY) Neighbors.Add((X * GridSizeY) + (Y + 1));
					if(Y - 1 >= 0) Neighbors.Add((X * GridSizeY) + (Y - 1));

					for(int32 N_Index : Neighbors)
					{
						if(TargetHeights[N_Index] > CurrentH + 10.0f /*tolerance*/)
						{
							HigherNeighbors++;
							if(TargetHeights[N_Index] < LowestHigherH) LowestHigherH = TargetHeights[N_Index]; //update the lowest heigher height
						}
					}

					//Skatepark: aggressively fills trenches (2 or more higher walls)
					//JungleGym: only fills deep 1x1 potholes (3 or more higher walls)
					int32 Threshold = (ArenaStyle == EArenaStyle::Skatepark) ? 2 : 3; 
					if(HigherNeighbors >= Threshold)
					{
						TargetHeights[Index] = LowestHigherH;
						bNeedsErosion = true; //rerun to ensure smooth cascading
					}
				}
			}
		}

		// 3. VALIDATE TERRAIN VARIETY:
		if(!bEnforceTerrainVariety)
		{
			bLayoutIsValid = true;
			break;
		}

		int32 ElevatedBlockCount = 0;
		float MinFoundHeight = 999999.0f;
		float MaxFoundHeight = -999999.0f;

		for(int32 i = 0; i < TotalBlocks; ++i)
		{
			float Height = TargetHeights[i];
			
			if(Height < MinFoundHeight) MinFoundHeight = Height;
			if(Height > MaxFoundHeight) MaxFoundHeight = Height;

			//any block at height above the base floor is considered elevated
			if(Height > MinFoundHeight + 10.0f) ElevatedBlockCount++;
		}

		ElevatedRatio = static_cast<float>(ElevatedBlockCount) / static_cast<float>(TotalBlocks);
		HeightStepsSpan = FMath::RoundToInt((MaxFoundHeight - MinFoundHeight) / BlockSize); //step difference between the highest and lowest block in the arena

		// Criteria:
		// A: feature density is within acceptable range (not empty floor, not giant flat roof)
		const bool bValidDensity = (ElevatedRatio >= MinElevatedTileRatio) && (ElevatedRatio <= MaxElevatedTileRatio);
		// B: vertical span meets minimum stair-step delta
		const bool bValidHeightSpan = (HeightStepsSpan >= MinRequiredHeightSteps);

		if (bValidDensity && bValidHeightSpan)
		{
			bLayoutIsValid = true;
		}
	}

	if(!bLayoutIsValid)
	{
		UE_LOG(LogTemp, Warning, TEXT("[ArenaManager] Could not satisfy terrain variety after %d attempts. Proceeding with best attempt."), MaxRegenerationAttempts);
		GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Yellow, FString::Printf(TEXT("[ArenaManager] Could not satisfy terrain variety after %d attempts. Proceeding with best attempt."), MaxRegenerationAttempts));
		GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Yellow, FString::Printf(TEXT("[ArenaManager] Elevated Ratio: %.2f, Height Steps Span: %d"), ElevatedRatio, HeightStepsSpan));
	}

	// 3. ACCESSIBILITY PASS:
	//if a cliff is a 2 step drop, the player cant jump it and ramps wont spawn
	//this loop pulls steep cliffs down so they gently slope, guaranteeing ramps can connect everywhere
	if(bEnforceAccessibility)
	{
		//the while loop iterates through the whole grid in multiple passes till the accessibility is enforced everywhere.

		bool bNeedsSmoothing = true;
		while(bNeedsSmoothing)
		{
			bNeedsSmoothing = false;

			//now loop through the ENTIRE grid, including the edges
			for(int32 X = 0; X < GridSizeX; ++X)
			{
				for(int32 Y = 0; Y < GridSizeY; ++Y)
				{
					int32 Index = (X * GridSizeY) + Y;
					float CurrentH = TargetHeights[Index];

					//safely collect valid neighbors(prevent checking outside array bounds)
					TArray<int32> Neighbors;
					if(X + 1 < GridSizeX)
						Neighbors.Add(((X + 1) * GridSizeY) + Y); //forward

					if(X - 1 >= 0)
						Neighbors.Add(((X - 1) * GridSizeY) + Y); //backward

					if(Y + 1 < GridSizeY)
						Neighbors.Add((X * GridSizeY) + (Y + 1)); //right

					if(Y - 1 >= 0)
						Neighbors.Add((X * GridSizeY) + (Y - 1)); // Left

					for(int32 N_Index : Neighbors)
					{
						//if this block is more than 1 step higher than its neighbor pull it down.
						if(CurrentH > TargetHeights[N_Index] + BlockSize)
						{
							TargetHeights[Index] = TargetHeights[N_Index] + BlockSize;
							bNeedsSmoothing = true;
						}
					}
				}
			}
		}
	}

	// 4. ANTI-VALLEY RULE AND RAMP DIR
	//we assign a ramp direction on every block index in the arena where:
	/*
		0 = none (no ramp)
		1 = +X
		2 = -X
		3 = +Y
		4 = -Y
	*/
	TArray<int32> ProposedRamps;
	ProposedRamps.Init(0, GridSizeX * GridSizeY);

	for(int32 X = 0; X < GridSizeX; ++X)
	{
		for(int32 Y = 0; Y < GridSizeY; ++Y)
		{
			int32 Index = (X * GridSizeY) + Y;
			float CurrentH = TargetHeights[Index];
			float RampTargetHeight = CurrentH + BlockSize;

			TArray<int32> ValidDirs;

			// +x neighbor
			if(X + 1 < GridSizeX && FMath::IsNearlyEqual(TargetHeights[((X + 1) * GridSizeY) + Y], RampTargetHeight, 5.0f)) ValidDirs.Add(1);
			// -x neighbor
			if(X - 1 >= 0 && FMath::IsNearlyEqual(TargetHeights[((X - 1) * GridSizeY) + Y], RampTargetHeight, 5.0f)) ValidDirs.Add(2);
			// +y neighbor
			if(Y + 1 < GridSizeY && FMath::IsNearlyEqual(TargetHeights[(X * GridSizeY) + (Y + 1)], RampTargetHeight, 5.0f)) ValidDirs.Add(3);
			// -y neighbor
			if(Y - 1 >= 0 && FMath::IsNearlyEqual(TargetHeights[(X * GridSizeY) + (Y - 1)], RampTargetHeight, 5.0f)) ValidDirs.Add(4);

			//if the block has 2 or more valid direction its a V-trap so we skip it. and also eliminate the direction bias situation
			if(ValidDirs.Num() == 1) ProposedRamps[Index] = ValidDirs[0];
		}
	}

	// 5. RAMP CLUSTERING AND CULLING
	for(int32 X = 0; X < GridSizeX; ++X)
	{
		for(int32 Y = 0; Y < GridSizeY; ++Y)
		{
			int32 Index = (X * GridSizeY) + Y;
			int32 Dir = ProposedRamps[Index];
			
			if(Dir == 0) continue; //no ramp to spawn here

			int32 SameDirNeighbors = 0;
			if(Dir == 1 || Dir == 2) // ramp facing in +X or -X so check neighbors in Y
			{
				if(Y + 1 < GridSizeY && ProposedRamps[(X * GridSizeY) + (Y + 1)] == Dir) SameDirNeighbors++;
				if(Y - 1 >= 0 && ProposedRamps[(X * GridSizeY) + (Y - 1)] == Dir) SameDirNeighbors++;
			}
			else //ramp facing Y, check X neighbors
			{
				if(X + 1 < GridSizeX && ProposedRamps[((X + 1) * GridSizeY) + Y] == Dir) SameDirNeighbors++;
				if(X - 1 >= 0 && ProposedRamps[((X - 1) * GridSizeY) + Y] == Dir) SameDirNeighbors++;
			}

			//JUNGLE GYM: culls skinny 1-block ramps. ramps MUST be at least 2 blocks wide
			//This turns messy terrain into sharp vertical walls, perfect for jumping cover
			if(ArenaStyle == EArenaStyle::JungleGym && SameDirNeighbors == 0)
			{
				ProposedRamps[Index] = 0;
			}
		}
	}

	// 6. SPAWN RAMPS:
	for(int32 X = 0; X < GridSizeX; ++X)
	{
		for(int32 Y = 0; Y < GridSizeY; ++Y)
		{
			int32 Index = (X * GridSizeY) + Y;
			int32 Dir = ProposedRamps[Index];

			if(Dir != 0)
			{
				float BaseZ = TargetHeights[Index];
				float Yaw = 0.0f;

				// Map the direction to rotation
				if (Dir == 1) Yaw = 90.0f;       // +X
				else if (Dir == 2) Yaw = 270.0f; // -X
				else if (Dir == 3) Yaw = 180.0f; // +Y
				else if (Dir == 4) Yaw = 0.0f;   // -Y

				SpawnRampTarget(X, Y, BaseZ, Yaw);
				BlockHasRamp[Index] = true;
			}
		}
	}

	//CACHE VALID SPAWN POINTS:
	for (int32 X = 0; X < GridSizeX; ++X)
	{
		for (int32 Y = 0; Y < GridSizeY; ++Y)
		{
			int32 Index = (X * GridSizeY) + Y;

			if(!BlockHasRamp[Index])
			{
				float BaseZ = TargetHeights[Index];
				float CubeScaleZ = ((MaxStairSteps * BlockSize) + BlockSize) / MeshSizeZ;
				float RoofZ = BaseZ + (CachedCubeMaxZ * CubeScaleZ) + GetActorLocation().Z;

				FVector CubePivotXY = FVector(X * BlockSize, Y * BlockSize, 0.0f) + GetActorLocation();
				FVector CubeScaleXY = FVector(BlockSize / MeshSizeX, BlockSize / MeshSizeY, 1.0f);
				FVector ScaledCubeOffset = CachedCubeLocalCenter * CubeScaleXY;
				FVector TrueCellCenterXY = CubePivotXY + FVector(ScaledCubeOffset.X, ScaledCubeOffset.Y, 0.0f);

				//exact centre of a grid cell, 100 units above floor
				FVector SpawnLoc = FVector(TrueCellCenterXY.X, TrueCellCenterXY.Y, RoofZ + 100.0f);
				
				//randomize yaw
				FRotator SpawnRot = FRotator(0.0f, FMath::RandRange(0.0f, 360.0f), 0.0f);

				ValidSpawnPoints.Add(FTransform(SpawnRot, SpawnLoc, FVector(1.0f)));
			}
		}
	}

	//tell the tick to start rising anim:
	TransitionState = EArenaTransitionState::Rising;
}

void AArenaManager::SpawnRampTarget(int32 X, int32 Y, float BaseZ, float YawRotation)
{
	FRotator RampRot = FRotator(0.0f, YawRotation, 0.0f);

	//the cube pivot's placement in the world
	FVector CubePivotXY = FVector(X * BlockSize, Y * BlockSize, 0.0f) + GetActorLocation();

	//the TRUE physical center of the cube by applying its scaled offset
	FVector CubeScaleXY = FVector(BlockSize/MeshSizeX, BlockSize/MeshSizeY, 1.0f);
	FVector ScaledCubeOffset = CachedCubeLocalCenter * CubeScaleXY;

	//the actual deadcenter of the physical block geometry, no matter where the pivot is
	//i.e. cube pivot added to its geometric centre.
	FVector TrueCellCenterXY = CubePivotXY + FVector(ScaledCubeOffset.X, ScaledCubeOffset.Y, 0.0f);

	//the exact top of the pillar 
	//BaseZ = CurrentH = TargetHeights[Current block Index] i.e. the final height of the local centre of the cube/block/pillar
	//CubeScaleZ = Scale of the cube/pillar along Z axis
	//(CachedCubeMaxZ * CubeScaleZ) => returns the max Z coordinate of the scaled cube/pillar by multiplying original max Z with current cube scale in Z.
	//i.e. Z coordinate of scaled cube roof relative to the current cube centre BaseZ.
	//then we get the global Z coordinate of cube/pillar roof by adding BaseZ(local origin/centre of pillar relative to level origin i.e. the global coordinate) to (CachedCubeMaxZ * CubeScaleZ).
	float CubeScaleZ = ((MaxStairSteps * BlockSize) + BlockSize) / MeshSizeZ; // TotalPillarHeight / DefaultMeshSize
	float RoofZ = BaseZ + (CachedCubeMaxZ * CubeScaleZ);

	//PIVOT CORRECTION MATH
	//find how far offcenter the pivot is, and scale it up to BlockSize
	FVector ScaledCenterOffset = CachedRampLocalCenter * CachedRampScale;
	
	//Rotate that offset so it matches the direction the ramp is facing
	FVector RotatedCenterOffset = RampRot.RotateVector(ScaledCenterOffset);

	//THE FINAL TARGET COORDINATES
	//force the XY center of the ramp to match the center of the grid cell
	float TargetX = TrueCellCenterXY.X - RotatedCenterOffset.X;
	float TargetY = TrueCellCenterXY.Y - RotatedCenterOffset.Y;

	//force the absolute lowest point of the ramp to sit flush on the RoofZ
	float TargetZ = RoofZ - (CachedRampMinZ * CachedRampScale.Z) + GetActorLocation().Z;

	FVector TargetLoc = FVector(TargetX, TargetY, TargetZ);
	
	//start it deep underground
	FVector StartLoc = FVector(TargetX, TargetY, BlockLocZ - 2000.0f) + GetActorLocation().Z;

	FTransform StartTransform(RampRot, StartLoc, CachedRampScale);
	FTransform TargetTransform(RampRot, TargetLoc, CachedRampScale);

	RampMesh->AddInstance(StartTransform);
	
	CurrentRampTransforms.Add(StartTransform);
	TargetRampTransforms.Add(TargetTransform);
}

FTransform AArenaManager::GetRandomSpawnPoint() const
{
	if(ValidSpawnPoints.Num() > 0)
	{
		int32 RandomIndex = FMath::RandRange(0, ValidSpawnPoints.Num() - 1);
		return ValidSpawnPoints[RandomIndex];
	}

	return FTransform::Identity;
}

void AArenaManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	//FAILSAFE: If the player restarts the level or quits while the arena is moving
	//release the NavMesh lock so the Engine doesnt crash
	if(TransitionState != EArenaTransitionState::Idle)
	{
		if(UNavigationSystemV1* NavSys = UNavigationSystemV1::GetCurrent(GetWorld()))
		{
			//release the lock, and tell it NOT to rebuild (since the world is being destroyed anyway)
			NavSys->RemoveNavigationBuildLock(
				ENavigationBuildLock::Custom, 
				UNavigationSystemV1::ELockRemovalRebuildAction::NoRebuild
			);
		}
	}

	Super::EndPlay(EndPlayReason);
}

void AArenaManager::OnKillVolumeOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if(!OtherActor || OtherActor == this) return;

	//if its player, penalize them for falling off the arena:
	if(OtherActor->IsA(AHordeShooterCharacter::StaticClass()))
	{
		AHordeShooterCharacter* Player = Cast<AHordeShooterCharacter>(OtherActor);

		FVector RespawnLoc = CachedArenaCenter;
		RespawnLoc.Z = PlayerSpawnHeight;

		Player->ApplyVoidPenaltyAndRespawn(RespawnLoc);
	}

	//if enemy, instant kill
	else if(OtherActor->GetClass()->ImplementsInterface(UDamageableInterface::StaticClass()))
	{

		// FAILSAFE: Ignore inactive pooled enemies
		if(AHordeShooterEnemy* Enemy = Cast<AHordeShooterEnemy>(OtherActor))
		{
			if(!Enemy->bIsActive) return;
		}

		if(IDamageableInterface* DamageableActor = Cast<IDamageableInterface>(OtherActor))
		{
			DamageableActor->ReactToHit(99999.0f, FVector::ZeroVector, NAME_None, FName("Void"));
		}
	}
}

void AArenaManager::FireOneLightningAtPlayer(float CustomPlayerDamage)
{
	if(!bIsCombatActive) return;

	if(ACharacter* PlayerChar = UGameplayStatics::GetPlayerCharacter(GetWorld(), 0))
	{
		FVector PlayerLoc = PlayerChar->GetActorLocation();	

		//pick a random xy coordinate in 1000 meter radius of player:
		FVector CamForward = PlayerChar->GetViewRotation().Vector().GetSafeNormal2D();
		FVector CamRight = FVector::CrossProduct(FVector::UpVector, CamForward);

		float RandomAngle = FMath::DegreesToRadians(FMath::RandRange(LightningSpawnAngleRange.Min, LightningSpawnAngleRange.Max));
		float RandomDist = FMath::RandRange(LightningSpawnRadiusRange.Min, LightningSpawnRadiusRange.Max);
		
		FVector Direction = CamForward * FMath::Cos(RandomAngle) + CamRight * FMath::Sin(RandomAngle);

		FVector Offset = Direction * RandomDist;

		FVector TargetXY = PlayerLoc + Offset;

		//do a line trace from above the player to the ground to find the floor Z.
		FHitResult Hit;
		FVector TraceStart = FVector(TargetXY.X, TargetXY.Y, PlayerLoc.Z + 2000.f);
		FVector TraceEnd = FVector(TraceStart.X, TraceStart.Y, TraceStart.Z - 10000.f);
		FCollisionQueryParams Params;
		Params.AddIgnoredActor(PlayerChar);

		FCollisionObjectQueryParams ObjectParams;
		ObjectParams.AddObjectTypesToQuery(ECC_WorldStatic);

		if(GetWorld()->LineTraceSingleByObjectType(Hit, TraceStart, TraceEnd, ObjectParams, Params))
		{
			FVector StrikeLoc = Hit.ImpactPoint;
			
			if(LightningTelegraphVFX)
			{
				UNiagaraComponent* Telegraph = UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), LightningTelegraphVFX, StrikeLoc);
				if(Telegraph) Telegraph->SetVariableFloat(FName("LifetimeOverride"), TelegraphTime);
				if(Telegraph) Telegraph->SetVariableVec3(FName("SpriteFacingOverride"), Hit.ImpactNormal);
			}

			FTimerHandle StrikeHandle;
			FTimerDelegate StrikeDelegate = FTimerDelegate::CreateWeakLambda(this, [this, StrikeLoc, CustomPlayerDamage]()
			{
				ExecuteLightningStrike(StrikeLoc, CustomPlayerDamage);
			});
	
			GetWorldTimerManager().SetTimer(StrikeHandle, StrikeDelegate, TelegraphTime, false);
		}
	}
}

void AArenaManager::ExecuteLightningStrike(FVector StrikeLocation, float CustomPlayerDamage)
{
	float SkyZ = BlockLocZ + (MaxStairSteps * BlockSize) + LightningSpawnOffset;
	FVector SkyLocation = FVector(StrikeLocation.X, StrikeLocation.Y, SkyZ);

	if(LightningVFX)
	{
		UNiagaraComponent* Bolt = UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), LightningVFX, SkyLocation);
		if(Bolt) Bolt->SetVectorParameter(FName("TraceEnd"), StrikeLocation);
	}


	if(LightningImpactVFX)
	{
		FVector SparkLoc = StrikeLocation + FVector(0.0f, 0.0f, 15.0f);
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), LightningImpactVFX, SparkLoc);
	}

	if(LightningSound) UGameplayStatics::PlaySoundAtLocation(GetWorld(), LightningSound, StrikeLocation);

	if(LightningCameraShake)
	{
		//automatically calculates distance from player and scales camera shake
		UGameplayStatics::PlayWorldCameraShake(
			GetWorld(),
			LightningCameraShake,
			StrikeLocation,
			LightningShakeInnerRadius,
			LightningShakeOuterRadius,
			1.f, // 1 = linear fadeout
			false //bOrientShakeTowardsEpicenter
		);
	}

	//AOE Damage:
	TArray<FOverlapResult> OverlapResults;
	FCollisionShape SphereCol = FCollisionShape::MakeSphere(LightningRadius);
	FCollisionQueryParams QueryParams;

	FCollisionObjectQueryParams ObjectQueryParams;
	ObjectQueryParams.AddObjectTypesToQuery(ECC_Pawn); //both player and enemy

	bool bHasOverlaps = GetWorld()->OverlapMultiByObjectType(
		OverlapResults,
		StrikeLocation,
		FQuat::Identity,
		ObjectQueryParams,
		SphereCol,
		QueryParams
	);

	if(bHasOverlaps)
	{
		TSet<AActor*> DamagedActors;

		for(const FOverlapResult& Overlap : OverlapResults)
		{
			AActor* HitActor =  Overlap.GetActor();
			if(HitActor && !DamagedActors.Contains(HitActor) && HitActor->GetClass()->ImplementsInterface(UDamageableInterface::StaticClass()))
			{
				DamagedActors.Add(HitActor);
				IDamageableInterface* DamageableActor = Cast<IDamageableInterface>(HitActor);

				float DamageToApply = LightningEnemyDamage;
				if(HitActor->IsA(AHordeShooterCharacter::StaticClass()))
				{
					if(CustomPlayerDamage >= 0.0f) // if custom player damage was passed:
					{
						DamageToApply = CustomPlayerDamage;
					}
					else //else fallback to LightningPlayerDamage
					{
						DamageToApply = LightningPlayerDamage;
					}
				}

				FVector PushDirection = (HitActor->GetActorLocation() - StrikeLocation).GetSafeNormal2D();
				PushDirection.Z += 0.25f;
				PushDirection.Normalize();

				DamageableActor->ReactToHit(DamageToApply, PushDirection * LightningImpulse, NAME_None, FName("Lightning"));
			}
		}
	}
}

void AArenaManager::SetCombatActive(bool bIsActive)
{
	bIsCombatActive = bIsActive;

	if(!bIsCombatActive)
	{
		PlayerCampTimer = 0.f;
	}
}