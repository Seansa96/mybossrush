// Copyright Epic Games, Inc. All Rights Reserved.

#include "MyBossRushGameMode.h"
#include "EncounterMusicComponent.h"
#include "AdventurerCharacter.h"
#include "ArcaneExergyComponent.h"
#include "MageCharacter.h"
#include "TestEncounterBoss.h"
#include "InfernalLord.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMeshActor.h"
#include "EncounterArenaGate.h"
#include "EncounterHUD.h"
#include "HealthComponent.h"
#include "ResourceComponent.h"
#include "AbilityDefinition.h"
#include "AbilityComponent.h"
#include "AutoAttackComponent.h"
#include "CombatStatusComponent.h"
#include "DodgeComponent.h"
#include "CombatTargetingComponent.h"
#include "GearItemDefinition.h"
#include "GoldComponent.h"
#include "InventoryComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "TimerManager.h"

AMyBossRushGameMode::AMyBossRushGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	MusicComponent=CreateDefaultSubobject<UEncounterMusicComponent>(TEXT("MusicComponent"));
	MusicDefinition=FSoftObjectPath(TEXT("/Game/Audio/Music/DA_EncounterMusic.DA_EncounterMusic"));
	DefaultPawnClass = AAdventurerCharacter::StaticClass();
	HUDClass = AEncounterHUD::StaticClass();
	BossClass = ATestEncounterBoss::StaticClass();
}

void AMyBossRushGameMode::BeginPlay()
{
	Super::BeginPlay();
	EncounterMessage = TEXT("Preparing encounter...");
}

void AMyBossRushGameMode::SetCombatEnabled(bool bEnabled)
{
	if (!IsValid(EncounterPlayer)) return;
	if (auto* Ability = EncounterPlayer->FindComponentByClass<UAbilityComponent>())
	{
		Ability->bCombatEnabled = bEnabled;
		if (!bEnabled) Ability->ResetCombatState();
	}
	if (auto* Attack = EncounterPlayer->FindComponentByClass<UAutoAttackComponent>())
	{
		const bool bAllowAuto = bEnabled && EncounterPlayer->bUseAutoAttack;
		Attack->bCombatEnabled = bAllowAuto;
		if (!bAllowAuto) Attack->ResetAttack();
	}
}

void AMyBossRushGameMode::SetGateLocked(bool bLocked)
{
	if (IsValid(ArenaGate))
	{
		ArenaGate->SetGateLocked(bLocked);
	}
}

bool AMyBossRushGameMode::NearMarshal() const
{
	return IsInLobby() && IsValid(ArenaGate) && IsValid(Marshal) && IsValid(EncounterPlayer)
		&& FVector::Dist2D(Marshal->GetActorLocation(), EncounterPlayer->GetActorLocation()) < 210.f;
}

bool AMyBossRushGameMode::ChooseBoss(bool bInfernal)
{
	if (!bSelectingBoss || !NearMarshal()) return false;
	bSelectingBoss = false;
	bInfernalSelected = bInfernal;
	SpawnOrResetBoss(ArenaGate->BossSpawnWorldLocation);
	return IsValid(Boss);
}

bool AMyBossRushGameMode::ChoosePlayerClass(bool bSelectMage)
{
	if (!bSelectingBoss || !NearMarshal() || !IsValid(EncounterPlayer)) return false;
	bSelectingBoss = false;
	if (bMageSelected == bSelectMage)
	{
		return true;
	}

	UClass* TargetClass = nullptr;
	if (bSelectMage)
	{
		if (!MageClass)
		{
			MageClass = LoadClass<AMageCharacter>(nullptr, TEXT("/Game/Mage/BP_Mage.BP_Mage_C"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		TargetClass = MageClass ? MageClass.Get() : AMageCharacter::StaticClass();
	}
	else
	{
		TargetClass = DefaultPawnClass ? DefaultPawnClass.Get() : AAdventurerCharacter::StaticClass();
		if (TargetClass && TargetClass->IsChildOf(AMageCharacter::StaticClass()))
		{
			TargetClass = LoadClass<AAdventurerCharacter>(nullptr, TEXT("/Game/Blueprints/Encounter/BP_Adventurer.BP_Adventurer_C"), nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (!TargetClass) TargetClass = AAdventurerCharacter::StaticClass();
		}
	}

	const FTransform CurrentTransform = EncounterPlayer->GetActorTransform();
	AController* OldController = EncounterPlayer->GetController();
	EncounterPlayer->CloseAllMenus();

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AAdventurerCharacter* NewPawn = GetWorld()->SpawnActor<AAdventurerCharacter>(TargetClass, CurrentTransform.GetLocation(), CurrentTransform.Rotator(), Params);
	if (!IsValid(NewPawn))
	{
		return false;
	}

	AAdventurerCharacter* OldPawn = EncounterPlayer;
	EncounterPlayer = NewPawn;
	bMageSelected = bSelectMage;
	if (OldController)
	{
		OldController->Possess(NewPawn);
	}
	if (IsValid(OldPawn))
	{
		OldPawn->Destroy();
	}

	SetCombatEnabled(false);
	if (IsValid(Boss))
	{
		Boss->ResetEncounter(EncounterPlayer);
	}
	if (auto* Targeting = EncounterPlayer->FindComponentByClass<UCombatTargetingComponent>())
	{
		Targeting->SetTarget(Boss);
	}
	return true;
}

void AMyBossRushGameMode::SpawnOrResetBoss(const FVector& SpawnLocation)
{
	if (IsValid(Boss)) Boss->Destroy();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	UClass* BossSpawnClass = BossClass ? BossClass.Get() : ATestEncounterBoss::StaticClass();
	if (bInfernalSelected)
	{
		if (!InfernalClass)
			InfernalClass = LoadClass<AInfernalLord>(nullptr, TEXT("/Game/InfernalLord/BP_InfernalLord.BP_InfernalLord_C"));
		BossSpawnClass = InfernalClass ? InfernalClass.Get() : AInfernalLord::StaticClass();
	}
	Boss = GetWorld()->SpawnActor<ATestEncounterBoss>(BossSpawnClass, SpawnLocation, FRotator::ZeroRotator, Params);
	if (IsValid(Boss)) Boss->ResetEncounter(EncounterPlayer);
	if (IsValid(EncounterPlayer))
	{
		if (auto* Targeting = EncounterPlayer->FindComponentByClass<UCombatTargetingComponent>())
		{
			Targeting->SetTarget(Boss);
		}
	}
}

void AMyBossRushGameMode::ResetEncounter(bool bToLobby, bool bTeleportPlayer)
{
	bEncounterActive = false;
	bSelectingBoss = false;
	DeathResetRemaining = 0.0f;
	Countdown = StartCountdownDuration;
	SetCombatEnabled(false);
	GetWorldTimerManager().ClearAllTimersForObject(this);

	if (IsValid(EncounterPlayer))
	{
		EncounterPlayer->GetCharacterMovement()->StopMovementImmediately();
		EncounterPlayer->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		if (bTeleportPlayer)
		{
			FTransform TargetTransform = PlayerStartTransform;
			if (!bToLobby && IsValid(ArenaGate))
			{
				TargetTransform = FTransform(FRotator::ZeroRotator, ArenaGate->RematchPlayerWorldLocation);
			}
			EncounterPlayer->SetActorTransform(TargetTransform, false, nullptr, ETeleportType::TeleportPhysics);
		}
		if (auto* Health = EncounterPlayer->FindComponentByClass<UHealthComponent>()) Health->ResetHealth();
		if (auto* Resource = EncounterPlayer->FindComponentByClass<UResourceComponent>())
			Resource->SetResource(EResourceType::Mana, Resource->GetMaxResource(EResourceType::Mana));
		if (auto* Ability = EncounterPlayer->FindComponentByClass<UAbilityComponent>()) Ability->ResetCombatState();
		if (auto* Exergy = EncounterPlayer->FindComponentByClass<UArcaneExergyComponent>()) Exergy->ResetExergyState();
		if (auto* Attack = EncounterPlayer->FindComponentByClass<UAutoAttackComponent>()) Attack->ResetAttack();
		if (auto* Dodge = EncounterPlayer->FindComponentByClass<UDodgeComponent>()) Dodge->ResetDodge();
		if (auto* Statuses = EncounterPlayer->FindComponentByClass<UCombatStatusComponent>()) Statuses->ClearAllStatuses();
	}

	const FVector BossPos = IsValid(ArenaGate)
		? ArenaGate->BossSpawnWorldLocation
		: (PlayerStartTransform.GetLocation() + PlayerStartTransform.GetRotation().GetForwardVector() * BossSpawnDistance);
	SpawnOrResetBoss(BossPos);

	if (bToLobby)
	{
		Phase = EEncounterPhase::Lobby;
		SetGateLocked(false);
		EncounterMessage.Empty();
	}
	else
	{
		Phase = EEncounterPhase::Countdown;
		SetGateLocked(true);
		EncounterMessage = FString::Printf(TEXT("Get ready: %d"), FMath::Max(1, FMath::CeilToInt(Countdown)));
	}
}

void AMyBossRushGameMode::EnterArenaFromLobby()
{
	if (!bInitialized || Phase != EEncounterPhase::Lobby) return;
	if (IsValid(EncounterPlayer))
	{
		EncounterPlayer->CloseAllMenus();
	}
	// Keep player right where they walked across the threshold and lock the gate behind them.
	ResetEncounter(false, false);
}

void AMyBossRushGameMode::ReturnToLobby()
{
	if (!bInitialized) return;
	ResetEncounter(bHasLobbyGate, true);
}

void AMyBossRushGameMode::RestartEncounter()
{
	if (!bInitialized) return;
	if (Phase == EEncounterPhase::Victory || Phase == EEncounterPhase::DefeatReset)
	{
		ResetEncounter(false, true);
	}
}

void AMyBossRushGameMode::StartEncounter()
{
	if (!IsValid(Boss))
	{
		EncounterMessage = TEXT("Boss spawn failed");
		return;
	}
	Phase = EEncounterPhase::Active;
	bEncounterActive = true;
	SetCombatEnabled(true);
	Boss->SetEncounterActive(true);
	EncounterMessage.Empty();
}

void AMyBossRushGameMode::GrantVictoryRewards()
{
	++BossKillsCount;
	TArray<FString> RewardParts;

	if (IsValid(EncounterPlayer))
	{
		if (VictoryGoldReward > 0)
		{
			if (UGoldComponent* Gold = EncounterPlayer->FindComponentByClass<UGoldComponent>())
			{
				Gold->AddGold(VictoryGoldReward);
				RewardParts.Add(FString::Printf(TEXT("+%dg"), VictoryGoldReward));
			}
		}

		if (VictoryGearRewards.Num() > 0)
		{
			UGearItemDefinition* Drop = VictoryGearRewards[(BossKillsCount - 1) % VictoryGearRewards.Num()];
			if (Drop)
			{
				if (UInventoryComponent* Inv = EncounterPlayer->FindComponentByClass<UInventoryComponent>())
				{
					if (Inv->AddItem(Drop))
					{
						RewardParts.Add(Drop->DisplayName.ToString());
					}
					else
					{
						RewardParts.Add(TEXT("Inventory Full"));
					}
				}
			}
		}

		if (bUnlockNextAbilityOnVictory)
		{
			if (UAbilityComponent* AbilityComp = EncounterPlayer->FindComponentByClass<UAbilityComponent>())
			{
				if (UAbilityDefinition* Unlocked = AbilityComp->UnlockNextLockedAbility())
				{
					RewardParts.Add(FString::Printf(TEXT("Unlocked %s"), *Unlocked->DisplayName.ToString()));
				}
			}
		}
	}

	const FString RewardSummary = RewardParts.Num() > 0
		? FString::Printf(TEXT(" (%s)"), *FString::Join(RewardParts, TEXT(", ")))
		: FString();
	EncounterMessage = bHasLobbyGate
		? FString::Printf(TEXT("Victory!%s  Return to Lobby or R to rematch"), *RewardSummary)
		: FString::Printf(TEXT("Victory!%s  R to retry"), *RewardSummary);
}

void AMyBossRushGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bInitialized)
	{
		EncounterPlayer = Cast<AAdventurerCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
		if (!IsValid(EncounterPlayer)) return;
		PlayerStartTransform = EncounterPlayer->GetActorTransform();
		ArenaGate = Cast<AEncounterArenaGate>(UGameplayStatics::GetActorOfClass(this, AEncounterArenaGate::StaticClass()));
		bHasLobbyGate = IsValid(ArenaGate);
		if (bHasLobbyGate)
		{
			const FVector Pos = PlayerStartTransform.TransformPosition(MarshalOffset);
			auto* Stand = GetWorld()->SpawnActor<AStaticMeshActor>(Pos, PlayerStartTransform.Rotator());
			if (Stand)
			{
				Marshal = Stand;
				Stand->SetMobility(EComponentMobility::Movable);
				Stand->SetActorEnableCollision(false);
				auto* Mesh = Stand->GetStaticMeshComponent();
				Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
				Mesh->SetWorldScale3D(FVector(.65,.65,1.6));
				auto* Label = NewObject<UTextRenderComponent>(Stand);
				Label->SetupAttachment(Mesh);
				Label->SetAbsolute(false, false, true);
				Label->SetRelativeLocationAndRotation(FVector(0,0,65), FRotator(0,180,0));
				Label->SetHorizontalAlignment(EHTA_Center);
				Label->SetWorldSize(21);
				Label->SetText(FText::FromString(TEXT("Arena Marshal [E]")));
				Label->RegisterComponent();
			}
		}
		bInitialized = true;
		ResetEncounter(bHasLobbyGate, false);
		return;
	}

	if (!NearMarshal()) bSelectingBoss = false;
	if (Phase == EEncounterPhase::Lobby)
	{
		return;
	}

	if (Phase == EEncounterPhase::DefeatReset)
	{
		DeathResetRemaining -= DeltaSeconds;
		EncounterMessage = FString::Printf(TEXT("Defeated - returning in %d"), FMath::Max(1, FMath::CeilToInt(DeathResetRemaining)));
		if (DeathResetRemaining <= 0.0f)
		{
			ResetEncounter(bHasLobbyGate, true);
		}
		return;
	}

	if (Phase == EEncounterPhase::Victory)
	{
		// If the player walks back into the Lobby through the opened gate, seamlessly transition back to Lobby state.
		if (bHasLobbyGate && IsValid(ArenaGate) && IsValid(EncounterPlayer))
		{
			if (EncounterPlayer->GetActorLocation().X < ArenaGate->GetActorLocation().X - 100.0f)
			{
				ResetEncounter(true, false);
			}
		}
		return;
	}

	if (Phase == EEncounterPhase::Countdown)
	{
		Countdown -= DeltaSeconds;
		EncounterMessage = FString::Printf(TEXT("Get ready: %d"), FMath::Max(1, FMath::CeilToInt(Countdown)));
		if (Countdown <= 0.0f) StartEncounter();
		return;
	}

	const auto* Health = EncounterPlayer->FindComponentByClass<UHealthComponent>();
	if (Health && Health->IsDead())
	{
		Phase = EEncounterPhase::DefeatReset;
		bEncounterActive = false;
		DeathResetRemaining = DefeatRetryDelay;
		SetCombatEnabled(false);
		if (auto* Dodge = EncounterPlayer->FindComponentByClass<UDodgeComponent>()) Dodge->ResetDodge();
		EncounterPlayer->GetCharacterMovement()->StopMovementImmediately();
		EncounterPlayer->GetCharacterMovement()->DisableMovement();
		if (IsValid(Boss)) Boss->SetEncounterActive(false);
	}
	else if (IsValid(Boss) && Boss->Health->IsDead())
	{
		Phase = EEncounterPhase::Victory;
		bEncounterActive = false;
		SetCombatEnabled(false);
		Boss->SetEncounterActive(false);
		SetGateLocked(false);
		GrantVictoryRewards();
	}
}
