// Copyright Epic Games, Inc. All Rights Reserved.

#include "CombatStatusComponent.h"
#include "HealthComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

UCombatStatusComponent::UCombatStatusComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UCombatStatusComponent::BeginPlay()
{
	Super::BeginPlay();

	if (AActor* Owner = GetOwner())
	{
		OwnerHealthComponent = Owner->FindComponentByClass<UHealthComponent>();
		if (OwnerHealthComponent)
		{
			OwnerHealthComponent->OnHealthComponentDepleted.AddUniqueDynamic(this, &UCombatStatusComponent::HandleOwnerDeath);
		}
		if (ACharacter* Character = Cast<ACharacter>(Owner))
		{
			if (UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement())
			{
				CachedBaseWalkSpeed = MoveComp->MaxWalkSpeed;
				bHasCachedBaseWalkSpeed = true;
			}
		}
	}
}

void UCombatStatusComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (OwnerHealthComponent)
	{
		OwnerHealthComponent->OnHealthComponentDepleted.RemoveDynamic(this, &UCombatStatusComponent::HandleOwnerDeath);
	}
	ClearAllStatuses();
	Super::EndPlay(EndPlayReason);
}

void UCombatStatusComponent::HandleOwnerDeath(UHealthComponent* DeadHealth)
{
	ClearAllStatuses();
}

void UCombatStatusComponent::ApplyOrRefreshStatus(const FActiveCombatStatus& Status)
{
	if (Status.StatusId.IsNone() || Status.Duration <= 0.0f)
	{
		return;
	}

	FActiveCombatStatus Entry = Status;
	Entry.RemainingTime = Entry.Duration;
	Entry.DoTTickAccumulator = 0.0f;
	Entry.DoTDamageRemaining = Entry.bIsBleedDoT ? FMath::Max(0.0f, Entry.DoTTotalDamage) : 0.0f;
	Entry.DoTTicksRemaining = Entry.bIsBleedDoT
		? FMath::Max(1, FMath::RoundToInt(Entry.Duration / FMath::Max(0.1f, Entry.DoTTickInterval)))
		: 0;

	const int32 ExistingIdx = ActiveStatuses.IndexOfByPredicate([&Entry](const FActiveCombatStatus& Item)
	{
		return Item.StatusId == Entry.StatusId;
	});

	if (ExistingIdx != INDEX_NONE)
	{
		ActiveStatuses[ExistingIdx] = Entry;
	}
	else
	{
		ActiveStatuses.Add(Entry);
	}

	SyncMovementSpeed();
	OnStatusesChanged.Broadcast(this);
}

bool UCombatStatusComponent::RemoveStatus(FName StatusId)
{
	const int32 Removed = ActiveStatuses.RemoveAll([StatusId](const FActiveCombatStatus& Item)
	{
		return Item.StatusId == StatusId;
	});
	if (Removed > 0)
	{
		SyncMovementSpeed();
		OnStatusesChanged.Broadcast(this);
		return true;
	}
	return false;
}

void UCombatStatusComponent::ClearAllStatuses()
{
	if (ActiveStatuses.Num() == 0)
	{
		return;
	}
	ActiveStatuses.Reset();
	SyncMovementSpeed();
	OnStatusesChanged.Broadcast(this);
}

bool UCombatStatusComponent::HasStatus(FName StatusId) const
{
	return ActiveStatuses.ContainsByPredicate([StatusId](const FActiveCombatStatus& Item)
	{
		return Item.StatusId == StatusId && Item.RemainingTime > 0.0f;
	});
}

float UCombatStatusComponent::GetStatusRemainingTime(FName StatusId) const
{
	for (const FActiveCombatStatus& Item : ActiveStatuses)
	{
		if (Item.StatusId == StatusId)
		{
			return FMath::Max(0.0f, Item.RemainingTime);
		}
	}
	return 0.0f;
}

void UCombatStatusComponent::GetActiveStatusViews(bool bDebuffsOnly, TArray<FActiveStatusView>& OutViews) const
{
	OutViews.Reset();
	for (const FActiveCombatStatus& Item : ActiveStatuses)
	{
		if (Item.RemainingTime <= 0.0f) continue;
		if (bDebuffsOnly && !Item.bIsDebuff) continue;
		if (!bDebuffsOnly && Item.bIsDebuff) continue;

		FActiveStatusView View;
		View.StatusId = Item.StatusId;
		View.DisplayName = Item.DisplayName;
		View.bIsDebuff = Item.bIsDebuff;
		View.bIsDoT = Item.bIsBleedDoT;
		View.RemainingDuration = Item.RemainingTime;
		View.TotalDuration = Item.Duration;
		View.Stacks = Item.Stacks;
		View.TintColor = Item.BadgeColor;
		OutViews.Add(View);
	}
}

void UCombatStatusComponent::GetActiveBuffViews(TArray<FActiveStatusView>& OutViews) const
{
	GetActiveStatusViews(false, OutViews);
}

float UCombatStatusComponent::GetAttackSpeedMultiplier() const
{
	float BonusPercent = 0.0f;
	for (const FActiveCombatStatus& Item : ActiveStatuses)
	{
		if (Item.RemainingTime > 0.0f)
		{
			BonusPercent += Item.AttackSpeedBonusPercent;
		}
	}
	return FMath::Max(0.1f, 1.0f + BonusPercent * 0.01f);
}

float UCombatStatusComponent::GetMoveSpeedMultiplier() const
{
	float BonusPercent = 0.0f;
	for (const FActiveCombatStatus& Item : ActiveStatuses)
	{
		if (Item.RemainingTime > 0.0f)
		{
			BonusPercent += Item.MoveSpeedBonusPercent;
		}
	}
	return FMath::Max(0.1f, 1.0f + BonusPercent * 0.01f);
}

float UCombatStatusComponent::GetAbilityDamageMultiplier() const
{
	float BonusPercent = 0.0f;
	for (const FActiveCombatStatus& Item : ActiveStatuses)
	{
		if (Item.RemainingTime > 0.0f)
		{
			BonusPercent += Item.AbilityDamageBonusPercent;
		}
	}
	return FMath::Max(0.1f, 1.0f + BonusPercent * 0.01f);
}

float UCombatStatusComponent::GetDamageTakenMultiplier() const
{
	float Multiplier = 1.0f;
	for (const FActiveCombatStatus& Item : ActiveStatuses)
	{
		if (Item.RemainingTime > 0.0f && Item.DamageTakenReductionPercent > 0.0f)
		{
			const float Factor = FMath::Clamp(1.0f - Item.DamageTakenReductionPercent * 0.01f, 0.05f, 1.0f);
			Multiplier *= Factor;
		}
	}
	return Multiplier;
}

float UCombatStatusComponent::GetManaRegenMultiplier() const
{
	float BonusPercent = 0.0f;
	for (const FActiveCombatStatus& Item : ActiveStatuses)
	{
		if (Item.RemainingTime > 0.0f)
		{
			BonusPercent += Item.ManaRegenBonusPercent;
		}
	}
	return FMath::Max(0.1f, 1.0f + BonusPercent * 0.01f);
}

float UCombatStatusComponent::GetModifiedManaCost(float BaseCost) const
{
	float FinalCost = BaseCost;
	for (const FActiveCombatStatus& Item : ActiveStatuses)
	{
		if (Item.RemainingTime > 0.0f && Item.ManaCostFlatReduction > 0.0f && BaseCost >= Item.ManaCostReductionThreshold)
		{
			FinalCost = FMath::Max(0.0f, FinalCost - Item.ManaCostFlatReduction);
		}
	}
	return FinalCost;
}

float UCombatStatusComponent::GetAttackLifestealFraction() const
{
	float LifestealPercent = 0.0f;
	for (const FActiveCombatStatus& Item : ActiveStatuses)
	{
		if (Item.RemainingTime > 0.0f)
		{
			LifestealPercent += Item.AttackLifestealPercent;
		}
	}
	return FMath::Clamp(LifestealPercent * 0.01f, 0.0f, 2.0f);
}

float UCombatStatusComponent::GetHasteBonusPercent() const
{
	float BonusPercent = 0.0f;
	for (const FActiveCombatStatus& Item : ActiveStatuses)
	{
		if (Item.RemainingTime > 0.0f)
		{
			BonusPercent += Item.HasteBonusPercent;
		}
	}
	return BonusPercent;
}

void UCombatStatusComponent::NotifyManaAbilityUsed()
{
	float EmpowerBonus = 0.0f;
	for (const FActiveCombatStatus& Item : ActiveStatuses)
	{
		if (Item.RemainingTime > 0.0f && Item.EmpowerNextAutoOnManaAbilityBonus > 0.0f)
		{
			EmpowerBonus += Item.EmpowerNextAutoOnManaAbilityBonus;
		}
	}

	if (EmpowerBonus > 0.0f)
	{
		FActiveCombatStatus Empowered;
		Empowered.StatusId = TEXT("PoiseEmpoweredAuto");
		Empowered.DisplayName = FText::FromString(FString::Printf(TEXT("Empowered Auto +%.0f"), EmpowerBonus));
		Empowered.bIsDebuff = false;
		Empowered.Duration = 15.0f;
		Empowered.NextAutoFlatDamageBonus = EmpowerBonus;
		Empowered.BadgeColor = FLinearColor(0.95f, 0.80f, 0.25f, 1.0f);
		ApplyOrRefreshStatus(Empowered);
	}
}

float UCombatStatusComponent::ConsumeNextAutoFlatDamageBonus()
{
	float TotalBonus = 0.0f;
	bool bRemovedAny = false;
	for (int32 i = ActiveStatuses.Num() - 1; i >= 0; --i)
	{
		if (ActiveStatuses[i].RemainingTime > 0.0f && ActiveStatuses[i].NextAutoFlatDamageBonus > 0.0f)
		{
			TotalBonus += ActiveStatuses[i].NextAutoFlatDamageBonus;
			ActiveStatuses.RemoveAt(i);
			bRemovedAny = true;
		}
	}
	if (bRemovedAny)
	{
		OnStatusesChanged.Broadcast(this);
	}
	return TotalBonus;
}

void UCombatStatusComponent::SyncMovementSpeed()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character) return;
	UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement();
	if (!MoveComp) return;

	if (!bHasCachedBaseWalkSpeed)
	{
		CachedBaseWalkSpeed = MoveComp->MaxWalkSpeed;
		bHasCachedBaseWalkSpeed = true;
	}
	MoveComp->MaxWalkSpeed = CachedBaseWalkSpeed * GetMoveSpeedMultiplier();
}

void UCombatStatusComponent::ApplyDoTTick(FActiveCombatStatus& Status, float TickDamage)
{
	if (TickDamage <= 0.0f) return;

	UHealthComponent* TargetHealth = OwnerHealthComponent ? OwnerHealthComponent.Get() : (GetOwner() ? GetOwner()->FindComponentByClass<UHealthComponent>() : nullptr);
	if (!TargetHealth || TargetHealth->IsDead()) return;

	// Bleed ignores Armor; only modified by Buff/Debuff damage taken reductions.
	const float FinalDamage = TickDamage * GetDamageTakenMultiplier();
	const float Applied = TargetHealth->ApplyDamageFrom(Status.SourceActor.Get(), FinalDamage);

	if (Applied > 0.0f && Status.SourceActor.IsValid())
	{
		if (const UCombatStatusComponent* SourceStatuses = Status.SourceActor->FindComponentByClass<UCombatStatusComponent>())
		{
			const float Lifesteal = SourceStatuses->GetAttackLifestealFraction();
			if (Lifesteal > 0.0f)
			{
				if (UHealthComponent* SourceHealth = Status.SourceActor->FindComponentByClass<UHealthComponent>())
				{
					SourceHealth->ApplyHealing(Applied * Lifesteal);
				}
			}
		}
	}
}

void UCombatStatusComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (ActiveStatuses.Num() == 0)
	{
		return;
	}

	// Collect DoT payloads before calling ApplyDamage so synchronous death callbacks
	// (OnHealthComponentDepleted -> HandleOwnerDeath -> ClearAllStatuses) cannot clear
	// ActiveStatuses mid-iteration and trigger an out-of-bounds crash.
	struct FPendingDoTTick
	{
		TWeakObjectPtr<AActor> SourceActor;
		FName StatusId = NAME_None;
		float FinalDamage = 0.0f;
		EResourceType ResourceType = EResourceType::Mana;
		float ResourceGain = 0.0f;
		bool bTriggerTickEffects = false;
	};
	TArray<FPendingDoTTick> PendingDoTs;
	const float DamageTakenMultiplier = GetDamageTakenMultiplier();

	bool bAnyExpired = false;
	for (int32 i = ActiveStatuses.Num() - 1; i >= 0; --i)
	{
		FActiveCombatStatus& Status = ActiveStatuses[i];
		Status.RemainingTime -= DeltaTime;

		if (Status.bIsBleedDoT && Status.DoTDamageRemaining > 0.0f)
		{
			const float Interval = FMath::Max(0.1f, Status.DoTTickInterval);
			const int32 TotalTicks = FMath::Max(1, FMath::RoundToInt(Status.Duration / Interval));
			const float DamagePerTick = Status.DoTTotalDamage / static_cast<float>(TotalTicks);
			Status.DoTTickAccumulator += DeltaTime;
			while (Status.DoTTickAccumulator >= Interval && Status.DoTDamageRemaining > KINDA_SMALL_NUMBER)
			{
				Status.DoTTickAccumulator -= Interval;
				const float Chunk = FMath::Min(DamagePerTick, Status.DoTDamageRemaining);
				Status.DoTDamageRemaining = FMath::Max(0.0f, Status.DoTDamageRemaining - Chunk);
				Status.DoTTicksRemaining = FMath::Max(0, Status.DoTTicksRemaining - 1);
				PendingDoTs.Add({ Status.SourceActor, Status.StatusId, Chunk * DamageTakenMultiplier, Status.DoTTickResourceType, Status.DoTTickResourceGain, true });
			}
		}

		if (Status.RemainingTime <= 0.0f)
		{
			// Flush any fractional remaining DoT damage on final expiration so total equals exact configured DoTTotalDamage
			if (Status.bIsBleedDoT && Status.DoTDamageRemaining > KINDA_SMALL_NUMBER)
			{
				const float Remainder = Status.DoTDamageRemaining;
				Status.DoTDamageRemaining = 0.0f;
				const bool bIsFinalScheduledTick = Status.DoTTicksRemaining > 0;
				Status.DoTTicksRemaining = 0;
				PendingDoTs.Add({ Status.SourceActor, Status.StatusId, Remainder * DamageTakenMultiplier, Status.DoTTickResourceType, Status.DoTTickResourceGain, bIsFinalScheduledTick });
			}
			ActiveStatuses.RemoveAt(i);
			bAnyExpired = true;
		}
	}

	if (bAnyExpired)
	{
		SyncMovementSpeed();
		OnStatusesChanged.Broadcast(this);
	}

	if (PendingDoTs.Num() > 0)
	{
		UHealthComponent* TargetHealth = OwnerHealthComponent ? OwnerHealthComponent.Get() : (GetOwner() ? GetOwner()->FindComponentByClass<UHealthComponent>() : nullptr);
		for (const FPendingDoTTick& DoTTick : PendingDoTs)
		{
			if (!IsValid(this) || !IsValid(TargetHealth) || TargetHealth->IsDead())
			{
				break;
			}
			if (DoTTick.FinalDamage <= 0.0f)
			{
				continue;
			}
			const float Applied = TargetHealth->ApplyDamageFrom(DoTTick.SourceActor.Get(), DoTTick.FinalDamage);
			if (Applied > 0.0f)
			{
				if (DoTTick.SourceActor.IsValid())
				{
					if (const UCombatStatusComponent* SourceStatuses = DoTTick.SourceActor->FindComponentByClass<UCombatStatusComponent>())
					{
						const float Lifesteal = SourceStatuses->GetAttackLifestealFraction();
						if (Lifesteal > 0.0f)
						{
							if (UHealthComponent* SourceHealth = DoTTick.SourceActor->FindComponentByClass<UHealthComponent>())
							{
								SourceHealth->ApplyHealing(Applied * Lifesteal);
							}
						}
					}
					if (DoTTick.bTriggerTickEffects && DoTTick.ResourceGain > 0.0f)
					{
						if (UResourceComponent* SourceResources = DoTTick.SourceActor->FindComponentByClass<UResourceComponent>())
						{
							SourceResources->AddResource(DoTTick.ResourceType, DoTTick.ResourceGain);
						}
					}
				}
				if (DoTTick.bTriggerTickEffects)
				{
					OnDoTTick.Broadcast(this, DoTTick.StatusId, DoTTick.SourceActor.Get(), Applied);
				}
			}
		}
	}
}
