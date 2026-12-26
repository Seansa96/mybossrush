// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ResourceComponent.h"
#include "CombatStatusComponent.generated.h"


class UCombatStatusComponent;
class UHealthComponent;

USTRUCT(BlueprintType)
struct FActiveStatusView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Combat|Status")
	FName StatusId = NAME_None;

	UPROPERTY(BlueprintReadOnly, Category = "Combat|Status")
	FText DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "Combat|Status")
	bool bIsDebuff = false;

	UPROPERTY(BlueprintReadOnly, Category = "Combat|Status")
	bool bIsDoT = false;

	UPROPERTY(BlueprintReadOnly, Category = "Combat|Status")
	float RemainingDuration = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Combat|Status")
	float TotalDuration = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Combat|Status")
	int32 Stacks = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Combat|Status")
	FLinearColor TintColor = FLinearColor::White;
};

USTRUCT(BlueprintType)
struct FActiveCombatStatus
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Status")
	FName StatusId = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Status")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Status")
	bool bIsDebuff = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Status")
	bool bIsBleedDoT = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Status", meta = (ClampMin = "0.0"))
	float Duration = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat|Status")
	float RemainingTime = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Status", meta = (ClampMin = "1"))
	int32 Stacks = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Status")
	FLinearColor BadgeColor = FLinearColor(0.35f, 0.70f, 1.0f, 1.0f);

	// Buff modifier values
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Status")
	float AttackSpeedBonusPercent = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Status")
	float MoveSpeedBonusPercent = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Status")
	float AbilityDamageBonusPercent = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Status")
	float DamageTakenReductionPercent = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Status")
	float ManaRegenBonusPercent = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Status")
	float ManaCostFlatReduction = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Status")
	float ManaCostReductionThreshold = 10.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Status")
	float AttackLifestealPercent = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Status")
	float EmpowerNextAutoOnManaAbilityBonus = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Status")
	float HasteBonusPercent = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Status")
	float NextAutoFlatDamageBonus = 0.0f;

	// Bleed DoT Res Gen parameters
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Status")
	EResourceType DoTTickResourceType = EResourceType::Mana;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Status", meta = (ClampMin = "0.0"))
	float DoTTickResourceGain = 0.0f;

	int32 DoTTicksRemaining = 0;

	// Bleed DoT Params
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Status")
	float DoTTotalDamage = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Status")
	float DoTTickInterval = 1.0f;

	float DoTTickAccumulator = 0.0f;
	float DoTDamageRemaining = 0.0f;

	UPROPERTY()
	TWeakObjectPtr<AActor> SourceActor;
};
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FCombatStatusDoTTickSignature, UCombatStatusComponent*, TargetStatusComponent, FName, StatusId, AActor*, SourceActor, float, AppliedDamage);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCombatStatusesChangedSignature, UCombatStatusComponent*, StatusComponent);

UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class MYBOSSRUSH_API UCombatStatusComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCombatStatusComponent();

	UPROPERTY(BlueprintAssignable, Category = "Combat|Status")
	FCombatStatusesChangedSignature OnStatusesChanged;

	UPROPERTY(BlueprintAssignable, Category = "Combat|Status")
	FCombatStatusDoTTickSignature OnDoTTick;

	UFUNCTION(BlueprintCallable, Category = "Combat|Status")
	void ApplyOrRefreshStatus(const FActiveCombatStatus& Status);

	UFUNCTION(BlueprintCallable, Category = "Combat|Status")
	bool RemoveStatus(FName StatusId);

	UFUNCTION(BlueprintCallable, Category = "Combat|Status")
	void ClearAllStatuses();

	UFUNCTION(BlueprintPure, Category = "Combat|Status")
	bool HasStatus(FName StatusId) const;

	UFUNCTION(BlueprintPure, Category = "Combat|Status")
	float GetStatusRemainingTime(FName StatusId) const;

	UFUNCTION(BlueprintPure, Category = "Combat|Status")
	void GetActiveStatusViews(bool bDebuffsOnly, TArray<FActiveStatusView>& OutViews) const;

	UFUNCTION(BlueprintPure, Category = "Combat|Status")
	void GetActiveBuffViews(TArray<FActiveStatusView>& OutViews) const;

	UFUNCTION(BlueprintPure, Category = "Combat|Status")
	float GetAttackSpeedMultiplier() const;

	UFUNCTION(BlueprintPure, Category = "Combat|Status")
	float GetMoveSpeedMultiplier() const;

	UFUNCTION(BlueprintPure, Category = "Combat|Status")
	float GetAbilityDamageMultiplier() const;

	/** Multiplicative damage taken multiplier from active buffs/debuffs (applies to Physical and Bleed). */
	UFUNCTION(BlueprintPure, Category = "Combat|Status")
	float GetDamageTakenMultiplier() const;

	UFUNCTION(BlueprintPure, Category = "Combat|Status")
	float GetManaRegenMultiplier() const;

	UFUNCTION(BlueprintPure, Category = "Combat|Status")
	float GetModifiedManaCost(float BaseCost) const;

	UFUNCTION(BlueprintPure, Category = "Combat|Status")
	float GetAttackLifestealFraction() const;

	UFUNCTION(BlueprintPure, Category = "Combat|Status")
	float GetHasteBonusPercent() const;

	UFUNCTION(BlueprintCallable, Category = "Combat|Status")
	void NotifyManaAbilityUsed();

	UFUNCTION(BlueprintCallable, Category = "Combat|Status")
	float ConsumeNextAutoFlatDamageBonus();

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UFUNCTION()
	void HandleOwnerDeath(UHealthComponent* DeadHealth);

	void SyncMovementSpeed();
	void ApplyDoTTick(FActiveCombatStatus& Status, float TickDamage);

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Combat|Status", meta = (AllowPrivateAccess = "true"))
	TArray<FActiveCombatStatus> ActiveStatuses;

	UPROPERTY()
	TObjectPtr<UHealthComponent> OwnerHealthComponent;

	float CachedBaseWalkSpeed = 0.0f;
	bool bHasCachedBaseWalkSpeed = false;
};
