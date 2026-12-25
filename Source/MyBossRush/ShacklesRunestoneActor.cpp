// Copyright Epic Games, Inc. All Rights Reserved.

#include "ShacklesRunestoneActor.h"
#include "CombatStatusComponent.h"
#include "HealthComponent.h"
#include "TestEncounterBoss.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AShacklesRunestoneActor::AShacklesRunestoneActor()
{
	PrimaryActorTick.bCanEverTick = true;

	Collision = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Collision"));
	Collision->InitCapsuleSize(55.0f, 110.0f);
	Collision->SetCollisionProfileName(TEXT("Pawn"));
	RootComponent = Collision;

	StoneMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StoneMesh"));
	StoneMesh->SetupAttachment(RootComponent);
	StoneMesh->SetRelativeLocation(FVector(0.0f, 0.0f, 0.0f));
	StoneMesh->SetRelativeScale3D(FVector(0.9f, 0.9f, 2.2f));
	StoneMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PillarMesh(TEXT("/Engine/BasicShapes/Cylinder"));
	if (PillarMesh.Succeeded())
	{
		StoneMesh->SetStaticMesh(PillarMesh.Object);
	}

	Health = CreateDefaultSubobject<UHealthComponent>(TEXT("Health"));
	Health->MaxHealth = 100.0f;
	Health->CurrentHealth = 100.0f;

	StatusComponent = CreateDefaultSubobject<UCombatStatusComponent>(TEXT("StatusComponent"));

	OverheadLabel = CreateDefaultSubobject<UTextRenderComponent>(TEXT("OverheadLabel"));
	OverheadLabel->SetupAttachment(RootComponent);
	OverheadLabel->SetRelativeLocation(FVector(0.0f, 0.0f, 122.0f));
	OverheadLabel->SetHorizontalAlignment(EHTA_Center);
	OverheadLabel->SetWorldSize(24.0f);
	OverheadLabel->SetTextRenderColor(FColor(210, 120, 255));
	OverheadLabel->SetText(FText::FromString(TEXT("Runestone (100/100)")));
	// HUD draws a clean camera-facing nameplate snugly above the pillar mesh; keep 3D text hidden by default to avoid double labels.
	OverheadLabel->SetVisibility(false);
}

void AShacklesRunestoneActor::BeginPlay()
{
	Super::BeginPlay();
	if (StoneMesh && VisualMesh)
	{
		StoneMesh->SetStaticMesh(VisualMesh);
		StoneMesh->SetRelativeTransform(VisualTransform);
	}
	if (Health)
	{
		Health->OnHealthComponentDepleted.AddUniqueDynamic(this, &AShacklesRunestoneActor::HandleRunestoneDepleted);
	}
	if (StoneMesh)
	{
		if (UMaterialInstanceDynamic* MID = StoneMesh->CreateAndSetMaterialInstanceDynamic(0))
		{
			MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.32f, 0.06f, 0.55f, 1.0f));
		}
	}
}

void AShacklesRunestoneActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (StoneMesh && VisualMesh)
	{
		StoneMesh->SetStaticMesh(VisualMesh);
		StoneMesh->SetRelativeTransform(VisualTransform);
	}
}

void AShacklesRunestoneActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Health)
	{
		Health->OnHealthComponentDepleted.RemoveDynamic(this, &AShacklesRunestoneActor::HandleRunestoneDepleted);
	}
	Super::EndPlay(EndPlayReason);
}

void AShacklesRunestoneActor::InitializeRunestone(ATestEncounterBoss* InOwnerBoss, float InMaxHealth)
{
	OwnerBoss = InOwnerBoss;
	bNotifiedDeath = false;
	if (Health)
	{
		Health->MaxHealth = FMath::Max(1.0f, InMaxHealth);
		Health->ResetHealth();
	}
	if (OverheadLabel && Health)
	{
		OverheadLabel->SetText(FText::FromString(FString::Printf(TEXT("Runestone (%.0f/%.0f)"), Health->CurrentHealth, Health->MaxHealth)));
	}
}

bool AShacklesRunestoneActor::IsAlive() const
{
	return IsValid(this) && Health && !Health->IsDead();
}

void AShacklesRunestoneActor::HandleRunestoneDepleted(UHealthComponent* DeadHealth)
{
	if (bNotifiedDeath) return;
	bNotifiedDeath = true;
	if (StatusComponent) StatusComponent->ClearAllStatuses();
	if (ATestEncounterBoss* Boss = OwnerBoss.Get())
	{
		Boss->NotifyRunestoneDestroyed(this);
	}
	Destroy();
}

void AShacklesRunestoneActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!IsAlive()) return;

	if (OverheadLabel && Health)
	{
		OverheadLabel->SetText(FText::FromString(FString::Printf(TEXT("Runestone (%.0f/%.0f)"), Health->CurrentHealth, Health->MaxHealth)));
	}

	if (ATestEncounterBoss* Boss = OwnerBoss.Get())
	{
		if (GetWorld())
		{
			const FVector Start = GetActorLocation() + FVector(0.0f, 0.0f, 110.0f);
			const FVector End = Boss->GetActorLocation();
			DrawDebugLine(GetWorld(), Start, End, TetherBeamColor, false, -1.0f, 0, 8.0f);
		}
	}
}
