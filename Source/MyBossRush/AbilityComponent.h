// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AbilityComponent.generated.h"

class UAbilityDefinition;
class UAnimMontage;
class UCombatTargetingComponent;
class UHealthComponent;
class UParticleSystem;
class UParticleSystemComponent;
class UResourceComponent;
class USoundBase;
class UAbilityComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FAbilityStateChangedSignature, UAbilityComponent*, AbilityComponent);

UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class MYBOSSRUSH_API UAbilityComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UAbilityComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ability")
	bool bCombatEnabled = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ability", meta=(ClampMin="0.0", UIMin="50.0", UIMax="1500.0"))
	float AbilityRange = 250.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ability|VFX")
	TObjectPtr<UParticleSystem> DefaultHitImpactEffect = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ability|Audio")
	TObjectPtr<USoundBase> DefaultHitImpactSound = nullptr;

	UFUNCTION(BlueprintPure, Category="Ability")
	float GetGlobalCooldownRemaining() const;

	UFUNCTION(BlueprintPure, Category="Ability")
	float GetAbilityCooldownRemaining(const UAbilityDefinition* AbilityDefinition) const;

	UFUNCTION(BlueprintPure, Category="Ability")
	bool IsAbilityOnCooldown(const UAbilityDefinition* AbilityDefinition) const;

	UFUNCTION(BlueprintPure, Category="Ability")
	float GetEffectiveManaCost(const UAbilityDefinition* AbilityDefinition) const;

	UFUNCTION(BlueprintPure, Category="Ability")
	int32 GetStrikeProcCount() const { return ConsecutiveStrikeCount; }

	UFUNCTION(BlueprintPure, Category="Ability")
	bool IsAbilityProcReady(const UAbilityDefinition* AbilityDefinition) const;

	UFUNCTION(BlueprintPure, Category="Ability")
	UAbilityDefinition* GetQueuedAbility() const { return QueuedAbility; }

	UFUNCTION(BlueprintPure, Category="Ability")
	int32 GetPendingHitCount() const { return PendingHits.Num(); }

	UFUNCTION(BlueprintPure, Category="Ability")
	bool IsPlayingAbilityMontage() const;

	UFUNCTION(BlueprintCallable, Category="Ability")
	void CancelPendingHits();

	UFUNCTION(BlueprintCallable, Category="Ability")
	void ResetCombatState();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ability")
	TArray<TObjectPtr<UAbilityDefinition>> KnownAbilities;

	/** Ordered progression list for the Ability Tree (Starting + Unlock Tiers 1..N). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Progression")
	TArray<TObjectPtr<UAbilityDefinition>> AllClassAbilities;

	/** WoW-style action bar slots (indices 0..7 correspond to hotkeys 1..8). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|ActionBar")
	TArray<TObjectPtr<UAbilityDefinition>> ActionBarSlots;

	UPROPERTY(BlueprintAssignable, Category = "Ability")
	FAbilityStateChangedSignature OnAbilitiesChanged;

	static constexpr int32 DefaultActionBarSize = 8;

	UFUNCTION(BlueprintCallable, Category = "Ability|ActionBar")
	bool AssignAbilityToSlot(UAbilityDefinition* AbilityDefinition, int32 SlotIndex);

	UFUNCTION(BlueprintCallable, Category = "Ability|ActionBar")
	bool UseAbilityInSlot(int32 SlotIndex);

	UFUNCTION(BlueprintPure, Category = "Ability|ActionBar")
	UAbilityDefinition* GetAbilityInSlot(int32 SlotIndex) const;

	UFUNCTION(BlueprintPure, Category = "Ability|ActionBar")
	int32 FindSlotForAbility(UAbilityDefinition* AbilityDefinition) const;

	/** Unlocks the next locked ability in AllClassAbilities order (e.g. on boss victory). Returns newly unlocked ability or nullptr. */
	UFUNCTION(BlueprintCallable, Category = "Ability|Progression")
	UAbilityDefinition* UnlockNextLockedAbility();

	UFUNCTION(BlueprintCallable, Category = "Ability")
	bool AddKnownAbility(UAbilityDefinition* AbilityDefinition);

	UFUNCTION(BlueprintCallable, Category = "Ability")
	bool RemoveKnownAbility(UAbilityDefinition* AbilityDefinition);

	UFUNCTION(BlueprintPure, Category = "Ability")
	bool IsAbilityKnown(UAbilityDefinition* AbilityDefinition) const;

	UFUNCTION(BlueprintPure, Category = "Ability")
	bool CanUseAbility(UAbilityDefinition* AbilityDefinition) const;

	UFUNCTION(BlueprintCallable, Category = "Ability")
	bool UseAbility(UAbilityDefinition* AbilityDefinition);

	UFUNCTION(BlueprintCallable, Category = "Ability")
	void CancelCurrentCast();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	struct FPendingAbilityHit
	{
		int32 HitId = 0;
		TWeakObjectPtr<AActor> CapturedTarget;
		TWeakObjectPtr<UAbilityDefinition> AbilityDef;
		float Damage = 0.0f;
		float Range = 0.0f;
		TWeakObjectPtr<UParticleSystem> ImpactEffect;
		float ImpactScale = 1.25f;
		float ImpactDuration = 0.22f;
		TWeakObjectPtr<USoundBase> ImpactSound;
		float ImpactSoundVolume = 1.0f;
		float ImpactSoundPitch = 1.0f;
		float PitchRandomVariance = 0.02f;
		FTimerHandle TimerHandle;
	};

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Ability", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UResourceComponent> ResourceComponent;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Ability", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCombatTargetingComponent> CombatTargetingComponent;

	UPROPERTY()
	TObjectPtr<UHealthComponent> OwnerHealthComponent;

	UPROPERTY()
	TObjectPtr<UAnimMontage> ActiveAbilityMontage = nullptr;

	UFUNCTION()
	void HandleOwnerDeath(UHealthComponent* DeadHealth);

	AActor* GetRequiredTargetActor(UAbilityDefinition* AbilityDefinition) const;
	UHealthComponent* GetRequiredTargetHealth(UAbilityDefinition* AbilityDefinition) const;
	bool HasEnoughMana(UAbilityDefinition* AbilityDefinition) const;

	void ProcessAbilityQueue();
	void ResolvePendingHit(int32 HitId);
	void ApplyCapturedHit(AActor* CapturedTarget, UAbilityDefinition* AbilityDef, float Damage, float Range, UParticleSystem* ImpactEffect, float ImpactScale, float ImpactDuration, USoundBase* ImpactSound, float ImpactSoundVolume, float ImpactSoundPitch, float PitchRandomVariance);
	void ApplySelfBuffEffect(const UAbilityDefinition* AbilityDefinition);
	void ApplyBleedDoTEffect(AActor* Target, const UAbilityDefinition* AbilityDefinition);
	void StopActiveImpactEmitters();
	void StopActiveAbilityMontage(float BlendOutTime);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability|Cooldown", meta = (AllowPrivateAccess = "true", ClampMin = "0.0", UIMin = "0.0", UIMax = "5.0"))
	float GlobalCooldownDuration = 1.0f;

	float LastGlobalCooldownTime = -1000.0f;
	int32 ConsecutiveStrikeCount = 0;

	UPROPERTY()
	TMap<TObjectPtr<UAbilityDefinition>, float> AbilityCooldownEndTimes;

	UPROPERTY()
	TObjectPtr<UAbilityDefinition> QueuedAbility = nullptr;

	FTimerHandle QueueTimerHandle;
	int32 NextHitId = 1;
	TArray<FPendingAbilityHit> PendingHits;
	TArray<TWeakObjectPtr<UParticleSystemComponent>> ActiveImpactEmitters;
};
