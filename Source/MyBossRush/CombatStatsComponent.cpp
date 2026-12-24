// Copyright Epic Games, Inc. All Rights Reserved.

#include "CombatStatsComponent.h"
#include "EquipmentComponent.h"
#include "GearItemDefinition.h"
#include "HealthComponent.h"
#include "GameFramework/Actor.h"

UCombatStatsComponent::UCombatStatsComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UCombatStatsComponent::BeginPlay()
{
	Super::BeginPlay();

	if (AActor* Owner = GetOwner())
	{
		EquipmentComponent = Owner->FindComponentByClass<UEquipmentComponent>();
		HealthComponent = Owner->FindComponentByClass<UHealthComponent>();
		if (EquipmentComponent)
		{
			EquipmentComponent->OnEquipmentChanged.AddUniqueDynamic(this, &UCombatStatsComponent::HandleEquipmentChanged);
		}
	}

	RecalculateStats();
}

void UCombatStatsComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (EquipmentComponent)
	{
		EquipmentComponent->OnEquipmentChanged.RemoveDynamic(this, &UCombatStatsComponent::HandleEquipmentChanged);
	}
	Super::EndPlay(EndPlayReason);
}

void UCombatStatsComponent::HandleEquipmentChanged(UEquipmentComponent* ChangedEquipment)
{
	RecalculateStats();
}

float UCombatStatsComponent::GetPhysicalDamageMultiplier() const
{
	const float Armor = GetTotalArmor();
	const float Constant = FMath::Max(1.0f, ArmorMitigationConstant);
	return FMath::Clamp(Constant / (Constant + Armor), 0.1f, 1.0f);
}

void UCombatStatsComponent::RecalculateStats()
{
	float TotalStamina = 0.0f;
	float TotalArmor = 0.0f;
	float TotalAttackSpeed = 0.0f;

	if (!EquipmentComponent && GetOwner())
	{
		EquipmentComponent = GetOwner()->FindComponentByClass<UEquipmentComponent>();
	}
	if (!HealthComponent && GetOwner())
	{
		HealthComponent = GetOwner()->FindComponentByClass<UHealthComponent>();
	}

	if (EquipmentComponent)
	{
		const EGearSlot Slots[] = {
			EGearSlot::Weapon,
			EGearSlot::Helmet,
			EGearSlot::Chest,
			EGearSlot::Boots,
			EGearSlot::Hands,
			EGearSlot::Legs
		};
		for (EGearSlot Slot : Slots)
		{
			if (const UGearItemDefinition* Item = EquipmentComponent->GetEquippedItem(Slot))
			{
				for (const FGearStatModifier& Mod : Item->StatModifiers)
				{
					switch (Mod.Stat)
					{
					case EGearStat::Stamina:
						TotalStamina += Mod.Value;
						break;
					case EGearStat::Armor:
						TotalArmor += Mod.Value;
						break;
					case EGearStat::AttackSpeed:
						TotalAttackSpeed += Mod.Value;
						break;
					default:
						break;
					}
				}
			}
		}
	}

	const float PreviousMaxHealth = GetEffectiveMaxHealth();
	BonusMaxHealth = FMath::Max(0.0f, TotalStamina * HealthPerStamina);
	BonusArmor = FMath::Max(0.0f, TotalArmor);
	BonusAttackSpeedPercent = TotalAttackSpeed;

	if (HealthComponent)
	{
		const float NewMaxHealth = GetEffectiveMaxHealth();
		const float Delta = NewMaxHealth - PreviousMaxHealth;
		HealthComponent->MaxHealth = NewMaxHealth;
		if (!HealthComponent->IsDead())
		{
			if (Delta > 0.0f)
			{
				HealthComponent->CurrentHealth = FMath::Clamp(HealthComponent->CurrentHealth + Delta, 1.0f, NewMaxHealth);
			}
			else
			{
				HealthComponent->CurrentHealth = FMath::Clamp(HealthComponent->CurrentHealth, 1.0f, NewMaxHealth);
			}
		}
	}

	OnStatsChanged.Broadcast(this);
}
