// Copyright Epic Games, Inc. All Rights Reserved.

#include "EncounterArenaGate.h"
#include "AdventurerCharacter.h"
#include "MyBossRushGameMode.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "UObject/ConstructorHelpers.h"

AEncounterArenaGate::AEncounterArenaGate()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	GateBarrierMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GateBarrierMesh"));
	GateBarrierMesh->SetupAttachment(RootComponent);
	GateBarrierMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 0.0f));
	GateBarrierMesh->SetRelativeScale3D(FVector(0.35f, 5.2f, 2.2f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube"));
	if (CubeMesh.Succeeded())
	{
		GateBarrierMesh->SetStaticMesh(CubeMesh.Object);
	}

	// Positioned just inside the Arena side (+X) of the doorway so crossing into the arena locks the gate behind the player.
	ArenaEntryTrigger = CreateDefaultSubobject<UBoxComponent>(TEXT("ArenaEntryTrigger"));
	ArenaEntryTrigger->SetupAttachment(RootComponent);
	ArenaEntryTrigger->SetRelativeLocation(FVector(180.0f, 0.0f, 0.0f));
	ArenaEntryTrigger->SetBoxExtent(FVector(70.0f, 260.0f, 160.0f));
	ArenaEntryTrigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	ArenaEntryTrigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	ArenaEntryTrigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);

	GateSignText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("GateSignText"));
	GateSignText->SetupAttachment(RootComponent);
	GateSignText->SetRelativeLocation(FVector(-45.0f, 0.0f, 155.0f));
	GateSignText->SetRelativeRotation(FRotator(0.0f, 180.0f, 0.0f));
	GateSignText->SetHorizontalAlignment(EHTA_Center);
	GateSignText->SetWorldSize(32.0f);
	GateSignText->SetTextRenderColor(FColor(255, 110, 90));
	GateSignText->SetText(FText::FromString(TEXT("BOSS ARENA ->")));

	SetGateLocked(false);
}

void AEncounterArenaGate::BeginPlay()
{
	Super::BeginPlay();
	if (ArenaEntryTrigger)
	{
		ArenaEntryTrigger->OnComponentBeginOverlap.AddUniqueDynamic(this, &AEncounterArenaGate::HandleThresholdOverlap);
	}
	SetGateLocked(false);
}

void AEncounterArenaGate::SetGateLocked(bool bLocked)
{
	bIsLocked = bLocked;
	if (GateBarrierMesh)
	{
		GateBarrierMesh->SetVisibility(bLocked);
		GateBarrierMesh->SetCollisionEnabled(bLocked ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
		GateBarrierMesh->SetCollisionResponseToAllChannels(bLocked ? ECR_Block : ECR_Ignore);
	}
}

void AEncounterArenaGate::HandleThresholdOverlap(
	UPrimitiveComponent* OverlappedComponent,
	AActor* OtherActor,
	UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex,
	bool bFromSweep,
	const FHitResult& SweepResult)
{
	if (bIsLocked || !Cast<AAdventurerCharacter>(OtherActor))
	{
		return;
	}
	if (AMyBossRushGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<AMyBossRushGameMode>() : nullptr)
	{
		if (Mode->IsInLobby())
		{
			Mode->EnterArenaFromLobby();
		}
	}
}
