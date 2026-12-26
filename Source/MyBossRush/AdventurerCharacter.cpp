// Copyright Epic Games, Inc. All Rights Reserved.

#include "AdventurerCharacter.h"
#include "AutoAttackComponent.h"
#include "AbilityComponent.h"
#include "AbilityDefinition.h"
#include "CombatStatsComponent.h"
#include "CombatStatusComponent.h"
#include "CombatTargetingComponent.h"
#include "DodgeComponent.h"
#include "EncounterHUD.h"
#include "EncounterVendorActor.h"
#include "EquipmentComponent.h"
#include "EquipmentVisualComponent.h"
#include "GearItemDefinition.h"
#include "GoldComponent.h"
#include "HealthComponent.h"
#include "InventoryComponent.h"
#include "MyBossRushGameMode.h"
#include "ResourceComponent.h"
#include "ShacklesRunestoneActor.h"
#include "TestEncounterBoss.h"
#include "WeaponDamageComponent.h"
#include "Components/InputComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "UObject/ConstructorHelpers.h"

AAdventurerCharacter::AAdventurerCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	AutoAttackComponent = CreateDefaultSubobject<UAutoAttackComponent>(TEXT("AutoAttackComponent"));
	HealthComponent = CreateDefaultSubobject<UHealthComponent>(TEXT("HealthComponent"));
	ResourceComponent = CreateDefaultSubobject<UResourceComponent>(TEXT("ResourceComponent"));
	TargetingComponent = CreateDefaultSubobject<UCombatTargetingComponent>(TEXT("TargetingComponent"));
	AbilityComponent = CreateDefaultSubobject<UAbilityComponent>(TEXT("AbilityComponent"));
	EquipmentComponent = CreateDefaultSubobject<UEquipmentComponent>(TEXT("EquipmentComponent"));
	EquipmentVisualComponent = CreateDefaultSubobject<UEquipmentVisualComponent>(TEXT("EquipmentVisualComponent"));
	WeaponDamageComponent = CreateDefaultSubobject<UWeaponDamageComponent>(TEXT("WeaponDamageComponent"));
	DodgeComponent = CreateDefaultSubobject<UDodgeComponent>(TEXT("DodgeComponent"));
	InventoryComponent = CreateDefaultSubobject<UInventoryComponent>(TEXT("InventoryComponent"));
	GoldComponent = CreateDefaultSubobject<UGoldComponent>(TEXT("GoldComponent"));
	CombatStatsComponent = CreateDefaultSubobject<UCombatStatsComponent>(TEXT("CombatStatsComponent"));
	CombatStatusComponent = CreateDefaultSubobject<UCombatStatusComponent>(TEXT("CombatStatusComponent"));

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> CharacterMesh(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn"));
	static ConstructorHelpers::FClassFinder<UAnimInstance> QuinnAnimation(TEXT("/Game/Characters/Mannequins/Animations/ABP_Quinn"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> DefaultSword(TEXT("/Game/ThirdParty/MirZAD_ArmingSword/SM_KnightArmingSword"));

	if (CharacterMesh.Succeeded()) GetMesh()->SetSkeletalMesh(CharacterMesh.Object);
	GetMesh()->SetRelativeLocation(FVector(0, 0, -90));
	GetMesh()->SetRelativeRotation(FRotator(0, -90, 0));
	if (QuinnAnimation.Class) GetMesh()->SetAnimInstanceClass(QuinnAnimation.Class);

	WeaponMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("WeaponMesh"));
	WeaponMesh->SetupAttachment(GetMesh(), WeaponAttachSocket);
	WeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WeaponMesh->SetGenerateOverlapEvents(false);
	WeaponMesh->CastShadow = true;
	if (DefaultSword.Succeeded())
	{
		SwordMesh = DefaultSword.Object;
	}
	ApplySwordAttachment();
}

void AAdventurerCharacter::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplySwordAttachment();
	if (EquipmentVisualComponent)
	{
		EquipmentVisualComponent->RefreshAllSlotVisuals();
	}
}

void AAdventurerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateTargetFacing(DeltaSeconds);
}

bool AAdventurerCharacter::ShouldFaceCurrentTarget(AActor*& OutTarget) const
{
	OutTarget = nullptr;
	if (!bFaceTargetInCombat || !TargetingComponent)
	{
		return false;
	}
	if (HealthComponent && HealthComponent->IsDead())
	{
		return false;
	}
	if (DodgeComponent && DodgeComponent->IsDodging())
	{
		return false;
	}
	if (const AMyBossRushGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<AMyBossRushGameMode>() : nullptr)
	{
		// Keep free movement facing in the Lobby (visiting Vendor, etc.); engage target-facing once inside the Arena
		if (Mode->IsInLobby())
		{
			return false;
		}
	}
	else
	{
		const bool bCombatActive = (AutoAttackComponent && AutoAttackComponent->bCombatEnabled)
			|| (AbilityComponent && AbilityComponent->bCombatEnabled);
		if (!bCombatActive)
		{
			return false;
		}
	}

	AActor* Target = TargetingComponent->GetCurrentTarget();
	if (!IsValid(Target))
	{
		return false;
	}
	if (const UHealthComponent* TargetHealth = Target->FindComponentByClass<UHealthComponent>())
	{
		if (TargetHealth->IsDead())
		{
			return false;
		}
	}
	if (const ATestEncounterBoss* TargetBoss = Cast<ATestEncounterBoss>(Target))
	{
		if (TargetBoss->IsSuspendedInAir())
		{
			return false;
		}
	}
	if (TargetFacingMaxRange > 0.0f && FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) > TargetFacingMaxRange)
	{
		return false;
	}

	OutTarget = Target;
	return true;
}

void AAdventurerCharacter::UpdateTargetFacing(float DeltaSeconds)
{
	UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	if (!MoveComp)
	{
		return;
	}

	// Keep Dodge Roll completely independent of target facing
	if (DodgeComponent && DodgeComponent->IsDodging())
	{
		return;
	}

	AActor* Target = nullptr;
	if (ShouldFaceCurrentTarget(Target) && IsValid(Target))
	{
		MoveComp->bOrientRotationToMovement = false;
		FVector ToTarget = Target->GetActorLocation() - GetActorLocation();
		ToTarget.Z = 0.0f;
		if (!ToTarget.IsNearlyZero())
		{
			const FRotator CurrentRot = GetActorRotation();
			const FRotator DesiredRot(CurrentRot.Pitch, ToTarget.Rotation().Yaw, CurrentRot.Roll);
			const FRotator NewRot = (TargetFacingTurnSpeed <= KINDA_SMALL_NUMBER)
				? DesiredRot
				: FMath::RInterpConstantTo(CurrentRot, DesiredRot, DeltaSeconds, TargetFacingTurnSpeed);
			SetActorRotation(NewRot);
		}
	}
	else
	{
		MoveComp->bOrientRotationToMovement = true;
	}
}

void AAdventurerCharacter::ApplySwordAttachment()
{
	if (!WeaponMesh || !GetMesh()) return;
	if (!SwordMesh)
	{
		SwordMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/ThirdParty/MirZAD_ArmingSword/SM_KnightArmingSword.SM_KnightArmingSword"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (SwordMesh)
	{
		WeaponMesh->SetStaticMesh(SwordMesh);
	}
	WeaponMesh->AttachToComponent(GetMesh(), FAttachmentTransformRules::KeepRelativeTransform, WeaponAttachSocket);
	WeaponMesh->SetRelativeLocation(SwordRelativeLocation);
	WeaponMesh->SetRelativeRotation(SwordRelativeRotation);
	WeaponMesh->SetRelativeScale3D(SwordRelativeScale);
}

void AAdventurerCharacter::BeginPlay()
{
	// Load ABP_Adventurer (which links unmodified ABP_Quinn locomotion + UpperBody/DefaultSlot blending) if no custom AnimBP was assigned.
	if (GetMesh() && (!GetMesh()->GetAnimClass() || GetMesh()->GetAnimClass()->GetName().StartsWith(TEXT("ABP_Quinn"))))
	{
		if (UClass* AdventurerAnimClass = LoadClass<UAnimInstance>(nullptr, TEXT("/Game/Animations/Adventurer/ABP_Adventurer.ABP_Adventurer_C"), nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			GetMesh()->SetAnimInstanceClass(AdventurerAnimClass);
		}
	}

	Super::BeginPlay();
	InitializeClassLoadout();

	if (CombatStatsComponent)
	{
		CombatStatsComponent->RecalculateStats();
	}
}

void AAdventurerCharacter::InitializeClassLoadout()
{
	ApplySwordAttachment();

	if (AutoAttackComponent && !AutoAttackComponent->AttackMontage)
	{
		AutoAttackComponent->AttackMontage = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/Animations/Adventurer/AM_AutoAttack.AM_AutoAttack"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (DodgeComponent && !DodgeComponent->RollMontage)
	{
		DodgeComponent->RollMontage = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/Animations/Adventurer/AM_DodgeRoll.AM_DodgeRoll"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	if (!AdventurerStrikeDefinition)
	{
		AdventurerStrikeDefinition = LoadObject<UAbilityDefinition>(nullptr, TEXT("/Game/Testing/DA_AdventurersStrike.DA_AdventurersStrike"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (!AdventurerFlourishDefinition)
	{
		AdventurerFlourishDefinition = LoadObject<UAbilityDefinition>(nullptr, TEXT("/Game/Testing/DA_AdventurersFlourish.DA_AdventurersFlourish"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (!StartingWeapon)
	{
		StartingWeapon = LoadObject<UGearItemDefinition>(nullptr, TEXT("/Game/Testing/DA_TrainingSword.DA_TrainingSword"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (!AdventurerStrikeDefinition)
	{
		AdventurerStrikeDefinition = NewObject<UAbilityDefinition>(this);
		AdventurerStrikeDefinition->DisplayName = FText::FromString(TEXT("Adventurer's Strike"));
		AdventurerStrikeDefinition->BaseDamage = 5.f;
		AdventurerStrikeDefinition->ManaCost = 10.f;
		AdventurerStrikeDefinition->ContactTime = 0.27f;
		AdventurerStrikeDefinition->bIsStartingAbility = true;
		AdventurerStrikeDefinition->AttackMontage = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/Animations/Adventurer/AM_AdventurersStrike.AM_AdventurersStrike"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	UGearItemDefinition* Weapon = StartingWeapon;
	if (!Weapon)
	{
		Weapon = NewObject<UGearItemDefinition>(this);
		Weapon->DisplayName = FText::FromString(TEXT("Training Sword"));
		Weapon->WeaponDamageRange.MinDamage = 15.f;
		Weapon->WeaponDamageRange.MaxDamage = 15.f;
	}
	if (EquipmentComponent && !EquipmentComponent->IsSlotOccupied(EGearSlot::Weapon))
	{
		EquipmentComponent->EquipItem(Weapon);
	}
	if (EquipmentVisualComponent)
	{
		EquipmentVisualComponent->RefreshAllSlotVisuals();
	}

	if (AbilityComponent)
	{
		if (AbilityComponent->AllClassAbilities.Num() == 0)
		{
			const TCHAR* DefaultAbilityPaths[] = {
				TEXT("/Game/Testing/DA_AdventurersStrike.DA_AdventurersStrike"),
				TEXT("/Game/Testing/DA_AdventurersFlourish.DA_AdventurersFlourish"),
				TEXT("/Game/Testing/DA_AdventurersRend.DA_AdventurersRend"),
				TEXT("/Game/Testing/DA_AdventurersInterrupt.DA_AdventurersInterrupt"),
				TEXT("/Game/Testing/DA_Dash.DA_Dash"),
				TEXT("/Game/Testing/DA_AdventurersDefense.DA_AdventurersDefense"),
				TEXT("/Game/Testing/DA_AdventurersPoise.DA_AdventurersPoise"),
				TEXT("/Game/Testing/DA_AdventurersRage.DA_AdventurersRage")
			};
			for (const TCHAR* Path : DefaultAbilityPaths)
			{
				if (UAbilityDefinition* Loaded = LoadObject<UAbilityDefinition>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
				{
					AbilityComponent->AllClassAbilities.AddUnique(Loaded);
				}
			}
		}

		if (AdventurerStrikeDefinition)
		{
			AbilityComponent->AddKnownAbility(AdventurerStrikeDefinition);
		}
		if (AdventurerFlourishDefinition)
		{
			AbilityComponent->AddKnownAbility(AdventurerFlourishDefinition);
		}
		for (UAbilityDefinition* Candidate : AbilityComponent->AllClassAbilities)
		{
			if (Candidate && Candidate->bIsStartingAbility)
			{
				AbilityComponent->AddKnownAbility(Candidate);
			}
		}
	}
}

void AAdventurerCharacter::SetupPlayerInputComponent(UInputComponent* Input)
{
	Super::SetupPlayerInputComponent(Input);
	Input->BindKey(EKeys::One, IE_Pressed, this, &AAdventurerCharacter::UseSlot0);
	Input->BindKey(EKeys::Two, IE_Pressed, this, &AAdventurerCharacter::UseSlot1);
	Input->BindKey(EKeys::Three, IE_Pressed, this, &AAdventurerCharacter::UseSlot2);
	Input->BindKey(EKeys::Four, IE_Pressed, this, &AAdventurerCharacter::UseSlot3);
	Input->BindKey(EKeys::Five, IE_Pressed, this, &AAdventurerCharacter::UseSlot4);
	Input->BindKey(EKeys::Six, IE_Pressed, this, &AAdventurerCharacter::UseSlot5);
	Input->BindKey(EKeys::Seven, IE_Pressed, this, &AAdventurerCharacter::UseSlot6);
	Input->BindKey(EKeys::Eight, IE_Pressed, this, &AAdventurerCharacter::UseSlot7);
	Input->BindKey(EKeys::LeftShift, IE_Pressed, this, &AAdventurerCharacter::Roll);
	Input->BindKey(EKeys::R, IE_Pressed, this, &AAdventurerCharacter::Retry);
	Input->BindKey(EKeys::I, IE_Pressed, this, &AAdventurerCharacter::ToggleInventoryMenu);
	Input->BindKey(EKeys::B, IE_Pressed, this, &AAdventurerCharacter::ToggleInventoryMenu);
	Input->BindKey(EKeys::K, IE_Pressed, this, &AAdventurerCharacter::ToggleAbilityTreeMenu);
	Input->BindKey(EKeys::E, IE_Pressed, this, &AAdventurerCharacter::InteractNearby);
	Input->BindKey(EKeys::Tab, IE_Pressed, this, &AAdventurerCharacter::HandleCycleTargetInput);
	Input->BindKey(EKeys::Escape, IE_Pressed, this, &AAdventurerCharacter::CloseAllMenus);
}

bool AAdventurerCharacter::CycleTarget()
{
	if (!TargetingComponent || !GetWorld()) return false;

	TArray<AActor*> Candidates;
	for (TActorIterator<AShacklesRunestoneActor> It(GetWorld()); It; ++It)
	{
		AShacklesRunestoneActor* Stone = *It;
		if (IsValid(Stone) && Stone->IsAlive())
		{
			Candidates.Add(Stone);
		}
	}
	for (TActorIterator<ATestEncounterBoss> It(GetWorld()); It; ++It)
	{
		ATestEncounterBoss* Boss = *It;
		if (IsValid(Boss) && Boss->Health && !Boss->Health->IsDead() && !Boss->IsSuspendedInAir())
		{
			Candidates.Add(Boss);
		}
	}

	if (Candidates.Num() == 0) return false;

	Candidates.Sort([this](const AActor& A, const AActor& B)
	{
		return FVector::DistSquared2D(GetActorLocation(), A.GetActorLocation()) < FVector::DistSquared2D(GetActorLocation(), B.GetActorLocation());
	});

	AActor* Current = TargetingComponent->GetCurrentTarget();
	const int32 CurrentIdx = Candidates.IndexOfByKey(Current);
	const int32 NextIdx = (CurrentIdx == INDEX_NONE) ? 0 : ((CurrentIdx + 1) % Candidates.Num());
	return TargetingComponent->SetTarget(Candidates[NextIdx]);
}

void AAdventurerCharacter::UseStrike()
{
	if (AbilityComponent)
	{
		AbilityComponent->UseAbility(AdventurerStrikeDefinition);
	}
}

void AAdventurerCharacter::UseActionSlot(int32 SlotIndex)
{
	if (AbilityComponent)
	{
		if (auto* Mode = GetWorld()->GetAuthGameMode<AMyBossRushGameMode>(); Mode && Mode->bSelectingBoss)
		{
			if (SlotIndex == 0 || SlotIndex == 1) Mode->ChooseBoss(SlotIndex == 1);
			else if (SlotIndex == 2 || SlotIndex == 3) Mode->ChoosePlayerClass(SlotIndex == 3);
			return;
		}
		AbilityComponent->UseAbilityInSlot(SlotIndex);
	}
}

void AAdventurerCharacter::Roll()
{
	if (DodgeComponent)
	{
		DodgeComponent->TryDodge();
	}
}

void AAdventurerCharacter::Retry()
{
	if (AMyBossRushGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<AMyBossRushGameMode>() : nullptr)
	{
		Mode->RestartEncounter();
	}
}

void AAdventurerCharacter::ToggleInventoryMenu()
{
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (AEncounterHUD* HUD = Cast<AEncounterHUD>(PC->GetHUD()))
		{
			HUD->ToggleInventoryMenu();
		}
	}
}

void AAdventurerCharacter::ToggleAbilityTreeMenu()
{
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (AEncounterHUD* HUD = Cast<AEncounterHUD>(PC->GetHUD()))
		{
			HUD->ToggleAbilityTreeMenu();
		}
	}
}

void AAdventurerCharacter::InteractNearby()
{
	if (auto* Mode = GetWorld()->GetAuthGameMode<AMyBossRushGameMode>(); Mode && Mode->NearMarshal())
	{
		const bool bOpen = !Mode->bSelectingBoss;
		CloseAllMenus();
		Mode->bSelectingBoss = bOpen;
		return;
	}
	AEncounterVendorActor* Vendor = FindNearbyVendor();
	if (!Vendor) return;
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (AEncounterHUD* HUD = Cast<AEncounterHUD>(PC->GetHUD()))
		{
			HUD->OpenVendorMenu(Vendor);
		}
	}
}

void AAdventurerCharacter::CloseAllMenus()
{
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (AEncounterHUD* HUD = Cast<AEncounterHUD>(PC->GetHUD()))
		{
			if (auto* Mode = GetWorld()->GetAuthGameMode<AMyBossRushGameMode>()) Mode->bSelectingBoss = false;
			HUD->CloseAllMenus();
		}
	}
}

bool AAdventurerCharacter::EquipFromInventory(int32 InventorySlotIndex)
{
	if (!InventoryComponent || !EquipmentComponent) return false;
	UGearItemDefinition* Item = InventoryComponent->GetItemAtIndex(InventorySlotIndex);
	if (!Item || !EquipmentComponent->CanEquipItem(Item)) return false;

	InventoryComponent->RemoveItemAtIndex(InventorySlotIndex);
	UGearItemDefinition* Previous = EquipmentComponent->EquipItem(Item);
	if (Previous)
	{
		// Place previously equipped item back into inventory (preferring same slot via AddItem/MoveItem)
		if (InventoryComponent->AddItem(Previous))
		{
			const int32 MaxSlots = InventoryComponent->GetMaxInventorySize();
			for (int32 i = 0; i < MaxSlots; ++i)
			{
				if (InventoryComponent->GetItemAtIndex(i) == Previous && i != InventorySlotIndex && InventoryComponent->IsSlotEmpty(InventorySlotIndex))
				{
					InventoryComponent->MoveItem(i, InventorySlotIndex);
					break;
				}
			}
		}
	}
	return true;
}

bool AAdventurerCharacter::UnequipToInventory(EGearSlot GearSlot)
{
	if (!InventoryComponent || !EquipmentComponent || InventoryComponent->IsFull()) return false;
	if (!EquipmentComponent->IsSlotOccupied(GearSlot)) return false;
	UGearItemDefinition* Unequipped = EquipmentComponent->UnequipSlot(GearSlot);
	if (!Unequipped) return false;
	return InventoryComponent->AddItem(Unequipped);
}

bool AAdventurerCharacter::CanSellGearNow() const
{
	if (FindNearbyVendor() != nullptr) return true;
	if (const AMyBossRushGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<AMyBossRushGameMode>() : nullptr)
	{
		return Mode->IsInLobby();
	}
	return false;
}

bool AAdventurerCharacter::SellInventoryItem(int32 InventorySlotIndex, int32& OutGoldEarned, FString& OutReason)
{
	OutGoldEarned = 0;
	if (!CanSellGearNow())
	{
		OutReason = TEXT("Return to Lobby or visit the Vendor to sell gear");
		return false;
	}
	AEncounterVendorActor* SaleVendor = FindNearbyVendor();
	if (!SaleVendor && GetWorld())
	{
		for (TActorIterator<AEncounterVendorActor> It(GetWorld()); It; ++It)
		{
			if (IsValid(*It)) { SaleVendor = *It; break; }
		}
	}
	if (SaleVendor) return SaleVendor->TrySellInventorySlot(this, InventorySlotIndex, OutGoldEarned, OutReason);
	OutReason = TEXT("No vendor is available to retain buyback history");
	return false;
}

AEncounterVendorActor* AAdventurerCharacter::FindNearbyVendor() const
{
	UWorld* World = GetWorld();
	if (!World) return nullptr;
	AEncounterVendorActor* Closest = nullptr;
	float BestDistSq = FLT_MAX;
	for (TActorIterator<AEncounterVendorActor> It(World); It; ++It)
	{
		AEncounterVendorActor* Candidate = *It;
		if (IsValid(Candidate) && Candidate->IsActorInRange(this))
		{
			const float DistSq = FVector::DistSquared2D(GetActorLocation(), Candidate->GetActorLocation());
			if (DistSq < BestDistSq)
			{
				BestDistSq = DistSq;
				Closest = Candidate;
			}
		}
	}
	return Closest;
}
