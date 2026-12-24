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
};
