// Copyright Epic Games, Inc. All Rights Reserved.

#include "MageCharacter.h"

#include "AbilityComponent.h"
#include "AbilityDefinition.h"
#include "ArcaneExergyComponent.h"
#include "AutoAttackComponent.h"
#include "CombatStatsComponent.h"
#include "EquipmentVisualComponent.h"
#include "ResourceComponent.h"
#include "Components/StaticMeshComponent.h"

AMageCharacter::AMageCharacter()
{
	bUseAutoAttack = false;

	ArcaneExergyComponent = CreateDefaultSubobject<UArcaneExergyComponent>(TEXT("ArcaneExergyComponent"));

	if (AbilityComponent)
	{
		AbilityComponent->AbilityRange = 2200.0f;
	}
	if (AutoAttackComponent)
	{
		AutoAttackComponent->bCombatEnabled = false;
	}
	if (CombatStatsComponent)
	{
		CombatStatsComponent->BaseIntellect = 10.0f;
		CombatStatsComponent->BaseCritChancePercent = 5.0f;
		CombatStatsComponent->CritDamageMultiplier = 1.75f;
	}
	if (WeaponMesh)
	{
		WeaponMesh->SetVisibility(false);
	}
}

void AMageCharacter::InitializeClassLoadout()
{
	if (AutoAttackComponent)
	{
		AutoAttackComponent->bCombatEnabled = false;
	}
	if (WeaponMesh)
	{
		WeaponMesh->SetVisibility(false);
	}
	if (EquipmentVisualComponent)
	{
		EquipmentVisualComponent->RefreshAllSlotVisuals();
	}

	auto LoadOrFallback = [this](TObjectPtr<UAbilityDefinition>& Slot, const TCHAR* AssetPath) -> UAbilityDefinition*
	{
		if (!Slot)
		{
			Slot = LoadObject<UAbilityDefinition>(nullptr, AssetPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
		return Slot.Get();
	};

	LoadOrFallback(ArcaneBlastDefinition, TEXT("/Game/Mage/Abilities/DA_Mage_ArcaneBlast.DA_Mage_ArcaneBlast"));
	LoadOrFallback(ArcaneMissilesDefinition, TEXT("/Game/Mage/Abilities/DA_Mage_ArcaneMissiles.DA_Mage_ArcaneMissiles"));
	LoadOrFallback(ArcanePulseDefinition, TEXT("/Game/Mage/Abilities/DA_Mage_ArcanePulse.DA_Mage_ArcanePulse"));
	LoadOrFallback(ArcaneWrathDefinition, TEXT("/Game/Mage/Abilities/DA_Mage_ArcaneWrath.DA_Mage_ArcaneWrath"));
	LoadOrFallback(SpellstealDefinition, TEXT("/Game/Mage/Abilities/DA_Mage_Spellsteal.DA_Mage_Spellsteal"));
	LoadOrFallback(BlinkDefinition, TEXT("/Game/Mage/Abilities/DA_Mage_Blink.DA_Mage_Blink"));
	LoadOrFallback(ArcaneWardDefinition, TEXT("/Game/Mage/Abilities/DA_Mage_ArcaneWard.DA_Mage_ArcaneWard"));
	LoadOrFallback(EvocationDefinition, TEXT("/Game/Mage/Abilities/DA_Mage_Evocation.DA_Mage_Evocation"));

	LoadOrFallback(StolenSoulBoltDefinition, TEXT("/Game/Mage/Abilities/DA_Mage_StolenSoulBolt.DA_Mage_StolenSoulBolt"));
	LoadOrFallback(StolenEternalRageDefinition, TEXT("/Game/Mage/Abilities/DA_Mage_StolenEternalRage.DA_Mage_StolenEternalRage"));
	LoadOrFallback(StolenArcaneSurgeDefinition, TEXT("/Game/Mage/Abilities/DA_Mage_StolenArcaneSurge.DA_Mage_StolenArcaneSurge"));

	if (AbilityComponent)
	{
		AbilityComponent->AbilityRange = FMath::Max(AbilityComponent->AbilityRange, 2200.0f);

		UAbilityDefinition* Kit[] = {
			ArcaneBlastDefinition.Get(),
			ArcaneMissilesDefinition.Get(),
			ArcanePulseDefinition.Get(),
			ArcaneWrathDefinition.Get(),
			SpellstealDefinition.Get(),
			BlinkDefinition.Get(),
			ArcaneWardDefinition.Get(),
			EvocationDefinition.Get()
		};

		for (UAbilityDefinition* Ability : Kit)
		{
			if (Ability)
			{
				AbilityComponent->AllClassAbilities.AddUnique(Ability);
				if (Ability->bIsStartingAbility)
				{
					AbilityComponent->AddKnownAbility(Ability);
				}
			}
		}

		if (StolenSoulBoltDefinition && !AbilityComponent->SpellstealAbilityMap.Contains(TEXT("Soul Bolt")))
		{
			AbilityComponent->SpellstealAbilityMap.Add(TEXT("Soul Bolt"), StolenSoulBoltDefinition);
		}
		if (StolenEternalRageDefinition && !AbilityComponent->SpellstealAbilityMap.Contains(TEXT("Fires of Eternal Rage")))
		{
			AbilityComponent->SpellstealAbilityMap.Add(TEXT("Fires of Eternal Rage"), StolenEternalRageDefinition);
		}
		if (StolenArcaneSurgeDefinition && !AbilityComponent->DefaultStolenAbility)
		{
			AbilityComponent->DefaultStolenAbility = StolenArcaneSurgeDefinition;
		}
	}
}
