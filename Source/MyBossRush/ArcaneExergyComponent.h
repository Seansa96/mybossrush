// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ArcaneExergyComponent.generated.h"

class UArcaneExergyComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FArcaneExergyChangedSignature, UArcaneExergyComponent*, ExergyComponent);

/**
 * Manages the Arcane Mage's signature Arcane Exergy resource mechanic:
 * - Uncapped Exergy stacks increase spell damage, cast time, and Mana cost while slowing Mana regeneration.
 * - Dumping stacks via Arcane Wrath triggers a 10s Recovery window (no Exergy gain, massively increased Mana regen).
 * - Completing Evocation grants 10 stacks and 10s of Inverted Exergy (+2 stacks/cast, shorter casts, cheaper Mana,
 *   boosted Mana regen, and doubled Exergy damage scaling).
 */
UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class MYBOSSRUSH_API UArcaneExergyComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UArcaneExergyComponent();

	/** Spell damage bonus (%) per Arcane Exergy stack (doubled during Evocation's Inverted Exergy window). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mage|Exergy", meta = (ClampMin = "0.0", UIMin = "1.0", UIMax = "50.0"))
	float DamageBonusPerStackPercent = 12.0f;

	/** Cast & channel duration increase (%) per stack normally. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mage|Exergy", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "40.0"))
	float CastTimePenaltyPerStackPercent = 10.0f;

	/** Cast & channel duration reduction (%) per stack during Inverted Exergy. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mage|Exergy|Evocation", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "25.0"))
	float InvertedCastTimeReductionPerStackPercent = 4.0f;

	/** Minimum cast-time multiplier floor during Inverted Exergy so casts never become instantaneous/zero. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mage|Exergy|Evocation", meta = (ClampMin = "0.15", ClampMax = "1.0", UIMin = "0.2", UIMax = "0.8"))
	float MinCastTimeMultiplier = 0.35f;

	/** Mana cost increase (%) per stack normally. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mage|Exergy", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "50.0"))
	float ManaCostPenaltyPerStackPercent = 15.0f;

	/** Mana cost reduction (%) per stack during Inverted Exergy. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mage|Exergy|Evocation", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "25.0"))
	float InvertedManaCostReductionPerStackPercent = 5.0f;

	/** Minimum Mana cost multiplier floor during Inverted Exergy. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mage|Exergy|Evocation", meta = (ClampMin = "0.1", ClampMax = "1.0", UIMin = "0.1", UIMax = "0.8"))
	float MinManaCostMultiplier = 0.25f;

	/** Mana regeneration reduction (%) per stack normally (floored at MinManaRegenMultiplier). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mage|Exergy", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "30.0"))
	float ManaRegenPenaltyPerStackPercent = 10.0f;

	/** Minimum Mana regeneration multiplier floor at high normal Exergy stacks. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mage|Exergy", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "0.5"))
	float MinManaRegenMultiplier = 0.10f;

	/** Mana regeneration bonus (%) per stack during Inverted Exergy. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mage|Exergy|Evocation", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "50.0"))
	float InvertedManaRegenBonusPerStackPercent = 15.0f;

	/** Seconds after dumping stacks via Arcane Wrath during which new Exergy cannot be gained and Mana regen surges. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mage|Exergy|Dump", meta = (ClampMin = "1.0", UIMin = "3.0", UIMax = "20.0"))
	float RecoveryDuration = 10.0f;

	/** Mana regeneration multiplier active during the post-dump Recovery window (e.g. 4.0 = 400% regen). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mage|Exergy|Dump", meta = (ClampMin = "1.0", UIMin = "1.5", UIMax = "10.0"))
	float RecoveryManaRegenMultiplier = 4.0f;

	/** Stacks immediately granted upon completing an Evocation channel. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mage|Exergy|Evocation", meta = (ClampMin = "1", UIMin = "4", UIMax = "20"))
	int32 EvocationStacksGranted = 10;

	/** Duration (seconds) of Evocation's Inverted Exergy state. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mage|Exergy|Evocation", meta = (ClampMin = "1.0", UIMin = "4.0", UIMax = "25.0"))
	float EvocationInvertedDuration = 10.0f;

	/** Multiplier applied to Exergy stack gains per cast during Inverted Exergy (2 = gain 2 stacks instead of 1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mage|Exergy|Evocation", meta = (ClampMin = "1", UIMin = "1", UIMax = "4"))
	int32 EvocationStackGainMultiplier = 2;

	/** Multiplier applied to Exergy's damage bonus per stack during Inverted Exergy (2.0 = doubled). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mage|Exergy|Evocation", meta = (ClampMin = "1.0", UIMin = "1.0", UIMax = "4.0"))
	float EvocationDamageBonusMultiplier = 2.0f;

	UPROPERTY(BlueprintAssignable, Category = "Mage|Exergy")
	FArcaneExergyChangedSignature OnExergyChanged;

	/** Adds stacks (blocked during post-dump Recovery; doubled during Evocation). Returns actual stacks added. */
	UFUNCTION(BlueprintCallable, Category = "Mage|Exergy")
	int32 AddExergyStacks(int32 BaseStacks = 1);

	/** Dumps all current Exergy stacks, entering Recovery (no Exergy gain, huge Mana regen). Returns dumped stack count. */
	UFUNCTION(BlueprintCallable, Category = "Mage|Exergy")
	int32 DumpExergyStacks();

	/** True when Evocation is allowed (at 0 stacks after having dumped stacks at least once). */
	UFUNCTION(BlueprintPure, Category = "Mage|Exergy")
	bool CanUseEvocation() const { return bHasDumpedStacks && ExergyStacks == 0; }

	/** Called when Evocation's 5s channel completes: grants 10 stacks and starts the 10s Inverted Exergy window. */
	UFUNCTION(BlueprintCallable, Category = "Mage|Exergy")
	void ActivateEvocationAscendance();

	UFUNCTION(BlueprintCallable, Category = "Mage|Exergy")
	void ResetExergyState();

	UFUNCTION(BlueprintPure, Category = "Mage|Exergy")
	int32 GetExergyStacks() const { return ExergyStacks; }

	UFUNCTION(BlueprintPure, Category = "Mage|Exergy")
	bool HasDumpedStacks() const { return bHasDumpedStacks; }

	UFUNCTION(BlueprintPure, Category = "Mage|Exergy")
	bool IsInRecovery() const { return RecoveryRemaining > KINDA_SMALL_NUMBER; }

	UFUNCTION(BlueprintPure, Category = "Mage|Exergy")
	float GetRecoveryRemaining() const { return FMath::Max(0.0f, RecoveryRemaining); }

	UFUNCTION(BlueprintPure, Category = "Mage|Exergy")
	bool IsInverted() const { return InvertedRemaining > KINDA_SMALL_NUMBER; }

	UFUNCTION(BlueprintPure, Category = "Mage|Exergy")
	float GetInvertedRemaining() const { return FMath::Max(0.0f, InvertedRemaining); }

	UFUNCTION(BlueprintPure, Category = "Mage|Exergy")
	float GetDamageMultiplier() const;

	UFUNCTION(BlueprintPure, Category = "Mage|Exergy")
	float GetCastTimeMultiplier() const;

	UFUNCTION(BlueprintPure, Category = "Mage|Exergy")
	float GetManaCostMultiplier() const;

	UFUNCTION(BlueprintPure, Category = "Mage|Exergy")
	float GetManaRegenMultiplier() const;

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	int32 ExergyStacks = 0;
	bool bHasDumpedStacks = false;
	float RecoveryRemaining = 0.0f;
	float InvertedRemaining = 0.0f;
};
