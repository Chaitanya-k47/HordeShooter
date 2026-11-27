// Fill out your copyright notice in the Description page of Project Settings.


#include "MenuStageEnemy.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Components/Button.h"
#include "MenuPlayerController.h"
#include "HordeMainMenuWidget.h"
#include "Kismet/GameplayStatics.h"

// Sets default values
AMenuStageEnemy::AMenuStageEnemy()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = false;

	CapsuleComp = CreateDefaultSubobject<UCapsuleComponent>(TEXT("CapsuleComp"));
	RootComponent = CapsuleComp;
	CapsuleComp->InitCapsuleSize(45.0f, 95.0f);
	CapsuleComp->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	CapsuleComp->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	CapsuleComp->SetCollisionResponseToAllChannels(ECR_Block);

	MeshComp = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("MeshComp"));
	MeshComp->SetupAttachment(RootComponent);
	MeshComp->SetRelativeLocation(FVector(0.0f, 0.0f, -95.0f));
	MeshComp->SetRelativeRotation(FRotator(0.0f, -90.0f, 0.0f));
	MeshComp->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	MeshComp->SetCollisionEnabled(ECollisionEnabled::QueryOnly);

	SpeechBubbleComp = CreateDefaultSubobject<UWidgetComponent>(TEXT("SpeechBubbleComp"));
	SpeechBubbleComp->SetupAttachment(RootComponent);
	SpeechBubbleComp->SetRelativeLocation(FVector(0.0f, 0.0f, 130.0f));
	//Screen space: faces camera automatically, crystal clear resolution
	SpeechBubbleComp->SetWidgetSpace(EWidgetSpace::Screen);
	SpeechBubbleComp->SetDrawSize(FVector2D(260.0f, 90.0f));


}

// Called when the game starts or when spawned
void AMenuStageEnemy::BeginPlay()
{
	Super::BeginPlay();

	OnClicked.AddDynamic(this, &AMenuStageEnemy::HandleActorClicked);

	if(SpeechBubbleComp)
	{
		if(UUserWidget* BubbleWidget = SpeechBubbleComp->GetUserWidgetObject())
		{
			if(UButton* ClickBtn = Cast<UButton>(BubbleWidget->GetWidgetFromName(FName("Btn_BubbleClick"))))
			{
				ClickBtn->OnClicked.AddDynamic(this, &AMenuStageEnemy::OpenArsenalInMenu);
			}

		}
	}
	
}

void AMenuStageEnemy::SetMenuReaction_Implementation(EMenuEnemyReaction Reaction)
{
	CurrentReaction = Reaction;
}

void AMenuStageEnemy::HandleActorClicked(AActor* TouchedActor, FKey ButtonPressed)
{
	OpenArsenalInMenu();
}

void AMenuStageEnemy::OpenArsenalInMenu()
{
	if(APlayerController* PC = UGameplayStatics::GetPlayerController(GetWorld(), 0))
	{
		if(AMenuPlayerController* MenuPC = Cast<AMenuPlayerController>(PC))
		{
			if(MenuPC->MainMenuWidget)
			{
				MenuPC->MainMenuWidget->OpenArsenalOverlay();
			}
		}
	}
}
