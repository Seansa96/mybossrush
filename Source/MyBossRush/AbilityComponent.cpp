// Copyright Epic Games, Inc. All Rights Reserved.

#include "AbilityComponent.h"

#include "AbilityDefinition.h"
#include "CombatStatusComponent.h"
#include "CombatTargetingComponent.h"
#include "DodgeComponent.h"
#include "HealthComponent.h"
#include "ResourceComponent.h"
#include "TestEncounterBoss.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

UAbilityComponent::UAbilityComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	ActionBarSlots.SetNum(DefaultActionBarSize);
}

void UAbilityComponent::BeginPlay()
{
	Super::BeginPlay();

	if (ActionBarSlots.Num() < DefaultActionBarSize)
	{
		ActionBarSlots.SetNum(DefaultActionBarSize);
	}

	AActor* Owner = GetOwner();
	ResourceComponent = Owner ? Owner->FindComponentByClass<UResourceComponent>() : nullptr;
	CombatTargetingComponent = Owner ? Owner->FindComponentByClass<UCombatTargetingComponent>() : nullptr;
	OwnerHealthComponent = Owner ? Owner->FindComponentByClass<UHealthComponent>() : nullptr;
	if (OwnerHealthComponent)
	{
		OwnerHealthComponent->OnHealthComponentDepleted.AddUniqueDynamic(this, &UAbilityComponent::HandleOwnerDeath);
	}
	if (!DefaultHitImpactEffect)
	{
		DefaultHitImpactEffect = LoadObject<UParticleSystem>(nullptr, TEXT("/Game/StarterContent/Particles/P_Sparks.P_Sparks"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (!DefaultHitImpactSound)
	{
		DefaultHitImpactSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_AdventurersStrike_Hit.SFX_AdventurersStrike_Hit"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
}

void UAbilityComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CancelCurrentCast();
	CancelPendingHits();
	StopActiveImpactEmitters();
	if (OwnerHealthComponent)
	{
		OwnerHealthComponent->OnHealthComponentDepleted.RemoveDynamic(this, &UAbilityComponent::HandleOwnerDeath);
	}
	Super::EndPlay(EndPlayReason);
}

void UAbilityComponent::StopActiveImpactEmitters()
{
	for (const TWeakObjectPtr<UParticleSystemComponent>& WeakPSC : ActiveImpactEmitters)
	{
		if (UParticleSystemComponent* PSC = WeakPSC.Get())
		{
			PSC->DeactivateSystem();
		}
	}
	ActiveImpactEmitters.Reset();
}

void UAbilityComponent::HandleOwnerDeath(UHealthComponent* DeadHealth)
{
	CancelCurrentCast();
	CancelPendingHits();
	StopActiveAbilityMontage(0.0f);
}

bool UAbilityComponent::IsPlayingAbilityMontage() const
{
	if (!ActiveAbilityMontage)
	{
		return false;
	}
	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		if (const UAnimInstance* AnimInstance = Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr)
		{
			return AnimInstance->Montage_IsPlaying(ActiveAbilityMontage);
		}
	}
	return false;
}

void UAbilityComponent::StopActiveAbilityMontage(float BlendOutTime)
{
	if (!ActiveAbilityMontage)
	{
		return;
	}
	if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		if (UAnimInstance* AnimInstance = Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr)
		{
			if (AnimInstance->Montage_IsPlaying(ActiveAbilityMontage))
			{
				AnimInstance->Montage_Stop(BlendOutTime, ActiveAbilityMontage);
			}
		}
	}
	ActiveAbilityMontage = nullptr;
}

void UAbilityComponent::CancelPendingHits()
{
	if (UWorld* World = GetWorld())
	{
		FTimerManager& TimerManager = World->GetTimerManager();
		for (FPendingAbilityHit& Pending : PendingHits)
		{
			TimerManager.ClearTimer(Pending.TimerHandle);
		}
	}
	PendingHits.Reset();
}

bool UAbilityComponent::AddKnownAbility(UAbilityDefinition* AbilityDefinition)
{
	if (!AbilityDefinition || IsAbilityKnown(AbilityDefinition))
	{
		return false;
	}

	KnownAbilities.Add(AbilityDefinition);

	if (ActionBarSlots.Num() < DefaultActionBarSize)
	{
		ActionBarSlots.SetNum(DefaultActionBarSize);
	}
	if (FindSlotForAbility(AbilityDefinition) == INDEX_NONE)
	{
		for (int32 i = 0; i < ActionBarSlots.Num(); ++i)
		{
			if (!ActionBarSlots[i])
			{
				ActionBarSlots[i] = AbilityDefinition;
				break;
			}
		}
	}

	OnAbilitiesChanged.Broadcast(this);
	return true;
}

bool UAbilityComponent::RemoveKnownAbility(UAbilityDefinition* AbilityDefinition)
{
	if (!AbilityDefinition || KnownAbilities.Remove(AbilityDefinition) <= 0)
	{
		return false;
	}
	for (TObjectPtr<UAbilityDefinition>& Slot : ActionBarSlots)
	{
		if (Slot == AbilityDefinition)
		{
			Slot = nullptr;
		}
	}
	OnAbilitiesChanged.Broadcast(this);
	return true;
}

bool UAbilityComponent::AssignAbilityToSlot(UAbilityDefinition* AbilityDefinition, int32 SlotIndex)
{
	if (ActionBarSlots.Num() < DefaultActionBarSize)
	{
		ActionBarSlots.SetNum(DefaultActionBarSize);
	}
	if (!ActionBarSlots.IsValidIndex(SlotIndex))
	{
		return false;
	}
	if (AbilityDefinition && !IsAbilityKnown(AbilityDefinition))
	{
		return false;
	}

	if (AbilityDefinition)
	{
		const int32 ExistingSlot = FindSlotForAbility(AbilityDefinition);
		if (ExistingSlot != INDEX_NONE && ExistingSlot != SlotIndex)
		{
			ActionBarSlots[ExistingSlot] = ActionBarSlots[SlotIndex];
		}
	}

	ActionBarSlots[SlotIndex] = AbilityDefinition;
	OnAbilitiesChanged.Broadcast(this);
	return true;
}

bool UAbilityComponent::UseAbilityInSlot(int32 SlotIndex)
{
	return UseAbility(GetAbilityInSlot(SlotIndex));
}

UAbilityDefinition* UAbilityComponent::GetAbilityInSlot(int32 SlotIndex) const
{
	return ActionBarSlots.IsValidIndex(SlotIndex) ? ActionBarSlots[SlotIndex].Get() : nullptr;
}

int32 UAbilityComponent::FindSlotForAbility(UAbilityDefinition* AbilityDefinition) const
{
	if (!AbilityDefinition) return INDEX_NONE;
	for (int32 i = 0; i < ActionBarSlots.Num(); ++i)
	{
		if (ActionBarSlots[i] == AbilityDefinition)
		{
			return i;
		}
	}
	return INDEX_NONE;
}

UAbilityDefinition* UAbilityComponent::UnlockNextLockedAbility()
{
	for (UAbilityDefinition* Candidate : AllClassAbilities)
	{
		if (Candidate && !IsAbilityKnown(Candidate))
		{
			AddKnownAbility(Candidate);
			return Candidate;
		}
	}
	return nullptr;
}

bool UAbilityComponent::IsAbilityKnown(UAbilityDefinition* AbilityDefinition) const
{
	return AbilityDefinition && KnownAbilities.Contains(AbilityDefinition);
}

float UAbilityComponent::GetAbilityCooldownRemaining(const UAbilityDefinition* AbilityDefinition) const
{
	if (!AbilityDefinition || !GetWorld()) return 0.0f;
	if (const float* EndTime = AbilityCooldownEndTimes.Find(const_cast<UAbilityDefinition*>(AbilityDefinition)))
	{
		return FMath::Max(0.0f, *EndTime - GetWorld()->GetTimeSeconds());
	}
	return 0.0f;
}

bool UAbilityComponent::IsAbilityOnCooldown(const UAbilityDefinition* AbilityDefinition) const
{
	return GetAbilityCooldownRemaining(AbilityDefinition) > KINDA_SMALL_NUMBER;
}

float UAbilityComponent::GetEffectiveManaCost(const UAbilityDefinition* AbilityDefinition) const
{
	if (!AbilityDefinition) return 0.0f;
	if (const AActor* Owner = GetOwner())
	{
		if (const UCombatStatusComponent* Statuses = Owner->FindComponentByClass<UCombatStatusComponent>())
		{
			return Statuses->GetModifiedManaCost(AbilityDefinition->ManaCost);
		}
	}
	return AbilityDefinition->ManaCost;
}

bool UAbilityComponent::IsAbilityProcReady(const UAbilityDefinition* AbilityDefinition) const
{
	if (!AbilityDefinition || AbilityDefinition->RequiredStrikeCount <= 0)
	{
		return false;
	}
	return ConsecutiveStrikeCount >= AbilityDefinition->RequiredStrikeCount && !IsAbilityOnCooldown(AbilityDefinition);
}

bool UAbilityComponent::CanUseAbility(UAbilityDefinition* AbilityDefinition) const
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return false;
	}
	const UHealthComponent* OwnerHealth = OwnerHealthComponent ? OwnerHealthComponent.Get() : Owner->FindComponentByClass<UHealthComponent>();
	if (!bCombatEnabled || (OwnerHealth && OwnerHealth->IsDead()) || !IsValid(AbilityDefinition) || !IsAbilityKnown(AbilityDefinition) || !HasEnoughMana(AbilityDefinition))
	{
		return false;
	}

	if (IsAbilityOnCooldown(AbilityDefinition))
	{
		return false;
	}

	if (AbilityDefinition->RequiredStrikeCount > 0 && ConsecutiveStrikeCount < AbilityDefinition->RequiredStrikeCount)
	{
		return false;
	}

	if (AbilityDefinition->bRequiresTarget && !GetRequiredTargetHealth(AbilityDefinition))
	{
		return false;
	}

	return true;
}

bool UAbilityComponent::UseAbility(UAbilityDefinition* AbilityDefinition)
{
	if (!CanUseAbility(AbilityDefinition) || !GetWorld())
	{
		return false;
	}

	const float CurrentTime = GetWorld()->GetTimeSeconds();
	const UDodgeComponent* Dodge = GetOwner()->FindComponentByClass<UDodgeComponent>();
	const float DodgeWait = (Dodge && !AbilityDefinition->bCanContinueDuringDodge) ? Dodge->GetLockoutRemaining() : 0.f;
	const float GcdWait = AbilityDefinition->bTriggersGlobalCooldown ? GetGlobalCooldownRemaining() : 0.f;
	const float Wait = FMath::Max(DodgeWait, GcdWait);
	if (Wait > 0.f)
	{
		// On GCD or dodge lockout: queue latest input without spending Mana or starting cooldowns.
		QueuedAbility = AbilityDefinition;
		GetWorld()->GetTimerManager().SetTimer(QueueTimerHandle, this, &UAbilityComponent::ProcessAbilityQueue, FMath::Max(.001f, Wait), false);
		return true;
	}

	AActor* CapturedTarget = AbilityDefinition->bRequiresTarget ? GetRequiredTargetActor(AbilityDefinition) : nullptr;
	UHealthComponent* TargetHealthComponent = CapturedTarget ? CapturedTarget->FindComponentByClass<UHealthComponent>() : nullptr;
	if (AbilityDefinition->bRequiresTarget && (!IsValid(TargetHealthComponent) || TargetHealthComponent->IsDead()))
	{
		return false;
	}

	const float EffectiveManaCost = GetEffectiveManaCost(AbilityDefinition);
	if (EffectiveManaCost > 0.0f && (!ResourceComponent || !ResourceComponent->SpendResource(EResourceType::Mana, EffectiveManaCost)))
	{
		return false;
	}

	if (AbilityDefinition->bTriggersGlobalCooldown)
	{
		LastGlobalCooldownTime = CurrentTime;
	}
	if (AbilityDefinition->Cooldown > 0.0f)
	{
		AbilityCooldownEndTimes.Add(AbilityDefinition, CurrentTime + AbilityDefinition->Cooldown);
	}

	// Update Flourish 2-Strike proc counter
	if (AbilityDefinition->RequiredStrikeCount > 0)
	{
		ConsecutiveStrikeCount = 0;
	}
	else if (AbilityDefinition->bCountsAsStrikeForProcs)
	{
		++ConsecutiveStrikeCount;
	}

	// Trigger Poise "Mana-spending ability empowers next auto-attack"
	if (AbilityDefinition->ManaCost > 0.0f)
	{
		if (UCombatStatusComponent* OwnerStatuses = GetOwner()->FindComponentByClass<UCombatStatusComponent>())
		{
			OwnerStatuses->NotifyManaAbilityUsed();
		}
	}

	if (AbilityDefinition->CastSwingSound && GetWorld() && GetOwner())
	{
		const float Jitter = AbilityDefinition->SoundPitchRandomVariance > 0.0f
			? FMath::FRandRange(-AbilityDefinition->SoundPitchRandomVariance, AbilityDefinition->SoundPitchRandomVariance)
			: 0.0f;
		const float FinalCastPitch = FMath::Clamp(AbilityDefinition->CastSwingSoundPitch + Jitter, 0.25f, 3.0f);
		UGameplayStatics::PlaySoundAtLocation(GetWorld(), AbilityDefinition->CastSwingSound, GetOwner()->GetActorLocation(), AbilityDefinition->CastSwingSoundVolume, FinalCastPitch);
	}

	// Visual priority: dodge > Ability > auto-attack (same slot group interrupts lower-priority auto-attack).
	if (AbilityDefinition->AttackMontage && !(Dodge && Dodge->IsDodging()))
	{
		if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
		{
			Character->PlayAnimMontage(AbilityDefinition->AttackMontage, FMath::Max(0.1f, AbilityDefinition->MontagePlayRate));
			ActiveAbilityMontage = AbilityDefinition->AttackMontage;
		}
	}

	// Execute effect by type
	if (AbilityDefinition->EffectType == EAbilityEffectType::SelfBuff)
	{
		ApplySelfBuffEffect(AbilityDefinition);
		return true;
	}

	if (AbilityDefinition->EffectType == EAbilityEffectType::InterruptTargetCast)
	{
		if (ATestEncounterBoss* Boss = Cast<ATestEncounterBoss>(CapturedTarget))
		{
			Boss->TryInterruptCast();
		}
		if (AbilityDefinition->HitImpactSound && GetWorld() && CapturedTarget)
		{
			UGameplayStatics::PlaySoundAtLocation(GetWorld(), AbilityDefinition->HitImpactSound, CapturedTarget->GetActorLocation(), AbilityDefinition->HitImpactSoundVolume, AbilityDefinition->HitImpactSoundPitch);
		}
		return true;
	}

	if (AbilityDefinition->bRequiresTarget && (AbilityDefinition->BaseDamage > 0.0f || AbilityDefinition->EffectType == EAbilityEffectType::ApplyBleedDoT))
	{
		float AbilityDamageMultiplier = 1.0f;
		if (const UCombatStatusComponent* OwnerStatuses = GetOwner()->FindComponentByClass<UCombatStatusComponent>())
		{
			AbilityDamageMultiplier = OwnerStatuses->GetAbilityDamageMultiplier();
		}
		const float ComputedDamage = AbilityDefinition->BaseDamage * AbilityDamageMultiplier;
		const float Delay = FMath::Max(0.0f, AbilityDefinition->ContactTime);
		UParticleSystem* ImpactVFX = AbilityDefinition->HitImpactEffect ? AbilityDefinition->HitImpactEffect.Get() : DefaultHitImpactEffect.Get();
		USoundBase* ImpactSFX = AbilityDefinition->HitImpactSound ? AbilityDefinition->HitImpactSound.Get() : DefaultHitImpactSound.Get();
		if (Delay <= KINDA_SMALL_NUMBER)
		{
			ApplyCapturedHit(CapturedTarget, AbilityDefinition, ComputedDamage, AbilityRange, ImpactVFX, AbilityDefinition->HitImpactScale, AbilityDefinition->HitImpactDuration, ImpactSFX, AbilityDefinition->HitImpactSoundVolume, AbilityDefinition->HitImpactSoundPitch, AbilityDefinition->SoundPitchRandomVariance);
		}
		else
		{
			FPendingAbilityHit Pending;
			Pending.HitId = NextHitId++;
			Pending.CapturedTarget = CapturedTarget;
			Pending.AbilityDef = AbilityDefinition;
			Pending.Damage = ComputedDamage;
			Pending.Range = AbilityRange;
			Pending.ImpactEffect = ImpactVFX;
			Pending.ImpactScale = AbilityDefinition->HitImpactScale;
			Pending.ImpactDuration = AbilityDefinition->HitImpactDuration;
			Pending.ImpactSound = ImpactSFX;
			Pending.ImpactSoundVolume = AbilityDefinition->HitImpactSoundVolume;
			Pending.ImpactSoundPitch = AbilityDefinition->HitImpactSoundPitch;
			Pending.PitchRandomVariance = AbilityDefinition->SoundPitchRandomVariance;

			const int32 ScheduledId = Pending.HitId;
			FTimerDelegate Delegate;
			Delegate.BindUObject(this, &UAbilityComponent::ResolvePendingHit, ScheduledId);
			GetWorld()->GetTimerManager().SetTimer(Pending.TimerHandle, Delegate, Delay, false);
			PendingHits.Add(Pending);
		}
	}

	return true;
}

void UAbilityComponent::ApplySelfBuffEffect(const UAbilityDefinition* AbilityDefinition)
{
	if (!AbilityDefinition || !GetOwner()) return;
	UCombatStatusComponent* OwnerStatuses = GetOwner()->FindComponentByClass<UCombatStatusComponent>();
	if (!OwnerStatuses) return;

	FActiveCombatStatus Buff;
	Buff.StatusId = AbilityDefinition->StatusId.IsNone() ? FName(*AbilityDefinition->DisplayName.ToString()) : AbilityDefinition->StatusId;
	Buff.DisplayName = AbilityDefinition->DisplayName;
	Buff.bIsDebuff = false;
	Buff.bIsBleedDoT = false;
	Buff.Duration = FMath::Max(0.1f, AbilityDefinition->EffectDuration);
	Buff.BadgeColor = AbilityDefinition->StatusBadgeColor;
	Buff.AttackSpeedBonusPercent = AbilityDefinition->BuffAttackSpeedBonusPercent;
	Buff.MoveSpeedBonusPercent = AbilityDefinition->BuffMoveSpeedBonusPercent;
	Buff.AbilityDamageBonusPercent = AbilityDefinition->BuffAbilityDamageBonusPercent;
	Buff.DamageTakenReductionPercent = AbilityDefinition->BuffDamageReductionPercent;
	Buff.ManaRegenBonusPercent = AbilityDefinition->BuffManaRegenBonusPercent;
	Buff.ManaCostFlatReduction = AbilityDefinition->BuffManaCostFlatReduction;
	Buff.ManaCostReductionThreshold = AbilityDefinition->BuffManaCostReductionThreshold;
	Buff.AttackLifestealPercent = AbilityDefinition->BuffAttackLifestealPercent;
	Buff.EmpowerNextAutoOnManaAbilityBonus = AbilityDefinition->BuffEmpowerNextAutoBonus;
	Buff.SourceActor = GetOwner();
	OwnerStatuses->ApplyOrRefreshStatus(Buff);
}

void UAbilityComponent::ApplyBleedDoTEffect(AActor* Target, const UAbilityDefinition* AbilityDefinition)
{
	if (!Target || !AbilityDefinition) return;
	UCombatStatusComponent* TargetStatuses = Target->FindComponentByClass<UCombatStatusComponent>();
	if (!TargetStatuses) return;

	float AbilityDamageMultiplier = 1.0f;
	if (const AActor* Owner = GetOwner())
	{
		if (const UCombatStatusComponent* OwnerStatuses = Owner->FindComponentByClass<UCombatStatusComponent>())
		{
			AbilityDamageMultiplier = OwnerStatuses->GetAbilityDamageMultiplier();
		}
	}

	FActiveCombatStatus Bleed;
	Bleed.StatusId = AbilityDefinition->StatusId.IsNone() ? FName(TEXT("Rend")) : AbilityDefinition->StatusId;
	Bleed.DisplayName = AbilityDefinition->DisplayName;
	Bleed.bIsDebuff = true;
	Bleed.bIsBleedDoT = true;
	Bleed.Duration = FMath::Max(0.5f, AbilityDefinition->EffectDuration);
	Bleed.DoTTotalDamage = FMath::Max(0.0f, AbilityDefinition->DoTTotalDamage * AbilityDamageMultiplier);
	Bleed.DoTTickInterval = FMath::Max(0.1f, AbilityDefinition->DoTTickInterval);
	Bleed.DoTTickResourceType = AbilityDefinition->DoTTickResourceType;
	Bleed.DoTTickResourceGain = FMath::Max(0.0f, AbilityDefinition->DoTTickResourceGain);
	Bleed.BadgeColor = AbilityDefinition->StatusBadgeColor;
	Bleed.SourceActor = GetOwner();
	TargetStatuses->ApplyOrRefreshStatus(Bleed);
}

void UAbilityComponent::ResolvePendingHit(int32 HitId)
{
	const int32 Index = PendingHits.IndexOfByPredicate([HitId](const FPendingAbilityHit& Entry) { return Entry.HitId == HitId; });
	if (Index == INDEX_NONE)
	{
		return;
	}

	const FPendingAbilityHit Entry = PendingHits[Index];
	PendingHits.RemoveAtSwap(Index);

	ApplyCapturedHit(Entry.CapturedTarget.Get(), Entry.AbilityDef.Get(), Entry.Damage, Entry.Range, Entry.ImpactEffect.Get(), Entry.ImpactScale, Entry.ImpactDuration, Entry.ImpactSound.Get(), Entry.ImpactSoundVolume, Entry.ImpactSoundPitch, Entry.PitchRandomVariance);
}

void UAbilityComponent::ApplyCapturedHit(AActor* CapturedTarget, UAbilityDefinition* AbilityDef, float Damage, float Range, UParticleSystem* ImpactEffect, float ImpactScale, float ImpactDuration, USoundBase* ImpactSound, float ImpactSoundVolume, float ImpactSoundPitch, float PitchRandomVariance)
{
	AActor* Owner = GetOwner();
	if (!bCombatEnabled || !IsValid(Owner))
	{
		return;
	}

	const UHealthComponent* OwnerHealth = OwnerHealthComponent ? OwnerHealthComponent.Get() : Owner->FindComponentByClass<UHealthComponent>();
	if (OwnerHealth && OwnerHealth->IsDead())
	{
		return;
	}

	if (!IsValid(CapturedTarget))
	{
		return;
	}

	UHealthComponent* TargetHealth = CapturedTarget->FindComponentByClass<UHealthComponent>();
	if (!IsValid(TargetHealth) || TargetHealth->IsDead())
	{
		return;
	}

	if (Owner->GetDistanceTo(CapturedTarget) > Range)
	{
		return;
	}

	if (Damage > 0.0f)
	{
		const float AppliedDamage = TargetHealth->ApplyDamageFrom(Owner, Damage);
		if (AppliedDamage > 0.0f)
		{
			if (const UCombatStatusComponent* OwnerStatuses = Owner->FindComponentByClass<UCombatStatusComponent>())
			{
				const float Lifesteal = OwnerStatuses->GetAttackLifestealFraction();
				if (Lifesteal > 0.0f)
				{
					if (UHealthComponent* MutableOwnerHealth = OwnerHealthComponent ? OwnerHealthComponent.Get() : Owner->FindComponentByClass<UHealthComponent>())
					{
						MutableOwnerHealth->ApplyHealing(AppliedDamage * Lifesteal);
					}
				}
			}
		}
	}

	if (AbilityDef && AbilityDef->EffectType == EAbilityEffectType::ApplyBleedDoT)
	{
		ApplyBleedDoTEffect(CapturedTarget, AbilityDef);
	}

	if (GetWorld())
	{
		const FVector ImpactLocation = CapturedTarget->GetActorLocation() + FVector(0.0f, 0.0f, 45.0f) + (Owner->GetActorLocation() - CapturedTarget->GetActorLocation()).GetSafeNormal2D() * 50.0f;
		if (ImpactEffect)
		{
			if (UParticleSystemComponent* SpawnedVFX = UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), ImpactEffect, ImpactLocation, FRotator::ZeroRotator, FVector(ImpactScale), true))
			{
				const bool bShouldStop = ImpactDuration > 0.0f || (SpawnedVFX->Template && SpawnedVFX->Template->IsLooping());
				if (bShouldStop)
				{
					ActiveImpactEmitters.RemoveAll([](const TWeakObjectPtr<UParticleSystemComponent>& Item) { return !Item.IsValid(); });
					ActiveImpactEmitters.Add(SpawnedVFX);
					const float StopDelay = ImpactDuration > 0.0f ? ImpactDuration : 0.22f;
					TWeakObjectPtr<UParticleSystemComponent> WeakPSC(SpawnedVFX);
					FTimerHandle StopHandle;
					GetWorld()->GetTimerManager().SetTimer(StopHandle, [WeakPSC]()
					{
						if (UParticleSystemComponent* PSC = WeakPSC.Get())
						{
							PSC->DeactivateSystem();
						}
					}, StopDelay, false);
				}
			}
		}
		if (ImpactSound)
		{
			const float Jitter = PitchRandomVariance > 0.0f ? FMath::FRandRange(-PitchRandomVariance, PitchRandomVariance) : 0.0f;
			const float FinalHitPitch = FMath::Clamp(ImpactSoundPitch + Jitter, 0.25f, 3.0f);
			UGameplayStatics::PlaySoundAtLocation(GetWorld(), ImpactSound, ImpactLocation, ImpactSoundVolume, FinalHitPitch);
		}
	}
}

void UAbilityComponent::ProcessAbilityQueue()
{
	if (QueuedAbility)
	{
		UAbilityDefinition* AbilityToCast = QueuedAbility;
		QueuedAbility = nullptr;
		UseAbility(AbilityToCast);
	}
}

void UAbilityComponent::CancelCurrentCast()
{
	QueuedAbility = nullptr;
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(QueueTimerHandle);
	}
}

float UAbilityComponent::GetGlobalCooldownRemaining() const
{
	return GetWorld() ? FMath::Max(0.f, GlobalCooldownDuration - (GetWorld()->GetTimeSeconds() - LastGlobalCooldownTime)) : 0.f;
}

void UAbilityComponent::ResetCombatState()
{
	CancelCurrentCast();
	CancelPendingHits();
	StopActiveImpactEmitters();
	StopActiveAbilityMontage(0.0f);
	LastGlobalCooldownTime = -1000.f;
	ConsecutiveStrikeCount = 0;
	AbilityCooldownEndTimes.Reset();
}

AActor* UAbilityComponent::GetRequiredTargetActor(UAbilityDefinition* AbilityDefinition) const
{
	if (!AbilityDefinition || !AbilityDefinition->bRequiresTarget || !CombatTargetingComponent || !CombatTargetingComponent->HasValidTarget() || !CombatTargetingComponent->IsTargetAlive())
	{
		return nullptr;
	}

	AActor* CurrentTarget = CombatTargetingComponent->GetCurrentTarget();
	return IsValid(CurrentTarget) && GetOwner() && GetOwner()->GetDistanceTo(CurrentTarget) <= AbilityRange ? CurrentTarget : nullptr;
}

UHealthComponent* UAbilityComponent::GetRequiredTargetHealth(UAbilityDefinition* AbilityDefinition) const
{
	AActor* CurrentTarget = GetRequiredTargetActor(AbilityDefinition);
	return CurrentTarget ? CurrentTarget->FindComponentByClass<UHealthComponent>() : nullptr;
}

bool UAbilityComponent::HasEnoughMana(UAbilityDefinition* AbilityDefinition) const
{
	if (!AbilityDefinition)
	{
		return false;
	}

	const float Cost = GetEffectiveManaCost(AbilityDefinition);
	return Cost <= 0.0f || (ResourceComponent && ResourceComponent->CanSpendResource(EResourceType::Mana, Cost));
}
