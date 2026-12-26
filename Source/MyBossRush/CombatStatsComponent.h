// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CombatStatsComponent.generated.h"

class UEquipmentComponent;
class UHealthComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCombatStatsChangedSignature, UCombatStatsComponent*, CombatStatsComponent);

UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class MYBOSSRUSH_API UCombatStatsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCombatStatsComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Base", meta = (ClampMin = "1.0", UIMin = "50.0", UIMax = "1000.0"))
	float BaseMaxHealth = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Base", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "200.0"))
	float BaseArmor = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Scaling", meta = (ClampMin = "0.0", UIMin = "0.5", UIMax = "20.0"))
	float HealthPerStamina = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Scaling", meta = (ClampMin = "1.0", UIMin = "25.0", UIMax = "500.0"))
	float ArmorMitigationConstant = 100.0f;

	/** Base Intellect before equipped gear modifiers. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Caster", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "200.0"))
	float BaseIntellect = 0.0f;

	/** Spell damage increase (%) per point of Intellect. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Caster", meta = (ClampMin = "0.0", UIMin = "0.1", UIMax = "10.0"))
	float SpellDamagePercentPerIntellect = 1.0f;

	/** Base Haste (%) before gear and active buffs (speeds up casts, channels, and GCD). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Caster", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "100.0"))
	float BaseHastePercent = 0.0f;

	/** Base spell Critical Strike chance (%) before gear modifiers. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Caster", meta = (ClampMin = "0.0", ClampMax = "100.0", UIMin = "0.0", UIMax = "50.0"))
	float BaseCritChancePercent = 5.0f;

	/** Critical strike damage multiplier (e.g. 1.75 = 175% damage on crit). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats|Caster", meta = (ClampMin = "1.0", ClampMax = "4.0", UIMin = "1.25", UIMax = "2.5"))
	float CritDamageMultiplier = 1.75f;

	UPROPERTY(BlueprintAssignable, Category = "Stats")
	FCombatStatsChangedSignature OnStatsChanged;

	UFUNCTION(BlueprintCallable, Category = "Stats")
	void RecalculateStats();

	UFUNCTION(BlueprintPure, Category = "Stats")
	float GetBonusMaxHealth() const { return BonusMaxHealth; }

	UFUNCTION(BlueprintPure, Category = "Stats")
	float GetEffectiveMaxHealth() const { return FMath::Max(1.0f, BaseMaxHealth + BonusMaxHealth); }

	UFUNCTION(BlueprintPure, Category = "Stats")
	float GetTotalArmor() const { return FMath::Max(0.0f, BaseArmor + BonusArmor); }

	/** Returns multiplier applied to incoming physical damage (e.g. 0.85 for 15% physical reduction). */
	UFUNCTION(BlueprintPure, Category = "Stats")
	float GetPhysicalDamageMultiplier() const;

	/** Returns multiplier applied to auto-attack speed (e.g. 1.20 for +20% Attack Speed). */
	UFUNCTION(BlueprintPure, Category = "Stats")
	float GetAttackSpeedMultiplier() const { return FMath::Max(0.1f, 1.0f + BonusAttackSpeedPercent * 0.01f); }

	UFUNCTION(BlueprintPure, Category = "Stats")
	float GetBonusAttackSpeedPercent() const { return BonusAttackSpeedPercent; }

	UFUNCTION(BlueprintPure, Category = "Stats|Caster")
	float GetTotalIntellect() const { return FMath::Max(0.0f, BaseIntellect + BonusIntellect); }

	UFUNCTION(BlueprintPure, Category = "Stats|Caster")
	float GetSpellDamageMultiplier() const { return FMath::Max(0.1f, 1.0f + GetTotalIntellect() * SpellDamagePercentPerIntellect * 0.01f); }

	/** Combined Haste (%) from base, equipped gear, and active combat status buffs (e.g. Stolen Eternal Rage). */
	UFUNCTION(BlueprintPure, Category = "Stats|Caster")
	float GetTotalHastePercent() const;

	/** Divisor applied to cast times, channel durations, and GCD (e.g. 1.25 = 25% faster). */
	UFUNCTION(BlueprintPure, Category = "Stats|Caster")
	float GetHasteMultiplier() const { return FMath::Max(0.25f, 1.0f + GetTotalHastePercent() * 0.01f); }

	UFUNCTION(BlueprintPure, Category = "Stats|Caster")
	float GetCritChancePercent() const { return FMath::Clamp(BaseCritChancePercent + BonusCritChancePercent, 0.0f, 100.0f); }

	UFUNCTION(BlueprintPure, Category = "Stats|Caster")
	float GetCritDamageMultiplier() const { return FMath::Max(1.0f, CritDamageMultiplier); }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleEquipmentChanged(UEquipmentComponent* ChangedEquipment);

	UPROPERTY()
	TObjectPtr<UEquipmentComponent> EquipmentComponent;

	UPROPERTY()
	TObjectPtr<UHealthComponent> HealthComponent;

	float BonusMaxHealth = 0.0f;
	float BonusArmor = 0.0f;
	float BonusAttackSpeedPercent = 0.0f;
	float BonusIntellect = 0.0f;
	float BonusHastePercent = 0.0f;
	float BonusCritChancePercent = 0.0f;
};
