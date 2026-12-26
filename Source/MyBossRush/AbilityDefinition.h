// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "ResourceComponent.h"
#include "AbilityDefinition.generated.h"

class UAnimMontage;
class UParticleSystem;
class USoundBase;
class UTexture2D;

UENUM(BlueprintType)
enum class EAbilityEffectType : uint8
{
	DirectDamage,
	ApplyBleedDoT,
	InterruptTargetCast,
	SelfBuff,
	ChanneledDamage,
	ArcaneWrathDump,
	EvocationChannel,
	BlinkTeleport,
	SpellstealInterrupt
};

UCLASS(BlueprintType)
class MYBOSSRUSH_API UAbilityDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ability|Presentation")
	TObjectPtr<UTexture2D> Icon;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability", meta = (MultiLine = "true"))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Progression", meta = (ClampMin = "0", UIMin = "0", UIMax = "10"))
	int32 ProgressionTier = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Progression")
	bool bIsStartingAbility = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Progression")
	FText UnlockSourceLabel;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Progression", meta = (ClampMin = "0", UIMin = "0", UIMax = "500"))
	int32 VendorTestGoldCost = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "250.0"))
	float BaseDamage = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Resource", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "100.0"))
	float ManaCost = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Timing", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "30.0"))
	float Cooldown = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Timing", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "10.0"))
	float CastTime = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Timing")
	bool bHasCastTime = false;

	/** When true, this ability channels over CastTime (firing ChannelTickCount ticks for ChanneledDamage or completing at the end for EvocationChannel). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Timing")
	bool bIsChanneled = false;

	/** Number of damage bolts/ticks fired across a ChanneledDamage channel (e.g. Arcane Missiles). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Timing", meta = (ClampMin = "1", UIMin = "1", UIMax = "12"))
	int32 ChannelTickCount = 4;

	/** When true, caster Haste reduces CastTime/channel duration. Set false on Arcane Wrath to keep its cast time constant at 3.0s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Timing")
	bool bAffectedByHaste = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Timing")
	bool bTriggersGlobalCooldown = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Casting")
	bool bCanBeUsedWhileCasting = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Casting")
	bool bCancelsCurrentCast = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Movement")
	bool bCanContinueDuringDodge = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Targeting")
	bool bRequiresTarget = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Effect")
	EAbilityEffectType EffectType = EAbilityEffectType::DirectDamage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Effect|DoT")
	EResourceType DoTTickResourceType = EResourceType::Mana; 

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Effect|DoT", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "50.0"))
	float DoTTickResourceGain = 0.0f; 


	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Effect")
	FName StatusId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Effect")
	bool bCountsAsStrikeForProcs = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Effect", meta = (ClampMin = "0", UIMin = "0", UIMax = "5"))
	int32 RequiredStrikeCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Effect", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "60.0"))
	float EffectDuration = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Effect|DoT", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "300.0"))
	float DoTTotalDamage = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Effect|DoT", meta = (ClampMin = "0.1", UIMin = "0.25", UIMax = "5.0"))
	float DoTTickInterval = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Effect|Buff", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "200.0"))
	float BuffAttackSpeedBonusPercent = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Effect|Buff", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "200.0"))
	float BuffMoveSpeedBonusPercent = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Effect|Buff", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "200.0"))
	float BuffAbilityDamageBonusPercent = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Effect|Buff", meta = (ClampMin = "0.0", ClampMax = "95.0", UIMin = "0.0", UIMax = "90.0"))
	float BuffDamageReductionPercent = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Effect|Buff", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "200.0"))
	float BuffManaRegenBonusPercent = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Effect|Buff", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "50.0"))
	float BuffManaCostFlatReduction = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Effect|Buff", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "50.0"))
	float BuffManaCostReductionThreshold = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Effect|Buff", meta = (ClampMin = "0.0", ClampMax = "100.0", UIMin = "0.0", UIMax = "100.0"))
	float BuffAttackLifestealPercent = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Effect|Buff", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "50.0"))
	float BuffEmpowerNextAutoBonus = 0.0f;

	/** Haste (%) granted while this SelfBuff is active (e.g. Stolen Eternal Rage +40% Haste). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Effect|Buff", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "200.0"))
	float BuffHasteBonusPercent = 0.0f;

	/** When true, damage scales with Intellect (SpellDamageMultiplier) and rolls Critical Strike (CritDamageMultiplier). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Effect|Caster")
	bool bUseSpellScaling = false;

	/** Base Arcane Exergy stacks granted when this spell finishes/channels (doubled during Evocation). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Effect|Exergy", meta = (ClampMin = "0", UIMin = "0", UIMax = "5"))
	int32 ExergyStacksGranted = 0;

	/** When true, Arcane Exergy stacks multiply this spell's damage. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Effect|Exergy")
	bool bAffectedByExergyDamage = false;

	/** When true, Arcane Exergy stacks modify this spell's cast/channel time. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Effect|Exergy")
	bool bAffectedByExergyCastTime = false;

	/** When true, Arcane Exergy stacks modify this spell's Mana cost. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Effect|Exergy")
	bool bAffectedByExergyManaCost = false;

	/** Teleport distance (cm) for BlinkTeleport abilities. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Effect|Mobility", meta = (ClampMin = "100.0", UIMin = "300.0", UIMax = "2000.0"))
	float BlinkDistance = 900.0f;

	/** Maximum seconds a stolen ability stays slotted after a successful Spellsteal interrupt. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Effect|Spellsteal", meta = (ClampMin = "1.0", UIMin = "5.0", UIMax = "30.0"))
	float SpellstealHoldDuration = 15.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Effect")
	FLinearColor StatusBadgeColor = FLinearColor(0.35f, 0.72f, 1.0f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Animation")
	TObjectPtr<UAnimMontage> AttackMontage = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Animation", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "1.5"))
	float ContactTime = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Animation", meta = (ClampMin = "0.1", UIMin = "0.25", UIMax = "3.0"))
	float MontagePlayRate = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|VFX")
	TObjectPtr<UParticleSystem> HitImpactEffect = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|VFX", meta = (ClampMin = "0.1", UIMin = "0.1", UIMax = "3.0"))
	float HitImpactScale = 1.25f;

	/** Seconds before deactivating a spawned hit impact emitter (prevents looping emitters like P_Sparks from spouting forever). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|VFX", meta = (ClampMin = "0.0", UIMin = "0.05", UIMax = "2.0"))
	float HitImpactDuration = 0.22f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Audio")
	TObjectPtr<USoundBase> CastSwingSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Audio", meta = (ClampMin = "0.0", ClampMax = "2.0", UIMin = "0.0", UIMax = "1.5"))
	float CastSwingSoundVolume = 0.80f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Audio", meta = (ClampMin = "0.25", ClampMax = "3.0", UIMin = "0.5", UIMax = "2.0"))
	float CastSwingSoundPitch = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Audio")
	TObjectPtr<USoundBase> HitImpactSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Audio", meta = (ClampMin = "0.0", ClampMax = "2.0", UIMin = "0.0", UIMax = "1.5"))
	float HitImpactSoundVolume = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Audio", meta = (ClampMin = "0.25", ClampMax = "3.0", UIMin = "0.5", UIMax = "2.0"))
	float HitImpactSoundPitch = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Audio", meta = (ClampMin = "0.0", ClampMax = "0.3", UIMin = "0.0", UIMax = "0.15"))
	float SoundPitchRandomVariance = 0.02f;
};
