// Copyright Epic Games, Inc. All Rights Reserved.

#include "AutoAttackComponent.h"
#include "AbilityComponent.h"
#include "CombatStatsComponent.h"
#include "CombatStatusComponent.h"
#include "CombatTargetingComponent.h"
#include "DodgeComponent.h"
#include "HealthComponent.h"
#include "WeaponDamageComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"

UAutoAttackComponent::UAutoAttackComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.0f;
}

void UAutoAttackComponent::BeginPlay()
{
	Super::BeginPlay();

	if (AActor* Owner = GetOwner())
	{
		TargetingComponent = Owner->FindComponentByClass<UCombatTargetingComponent>();
		OwnerHealthComponent = Owner->FindComponentByClass<UHealthComponent>();
		if (OwnerHealthComponent)
		{
			OwnerHealthComponent->OnHealthComponentDepleted.AddUniqueDynamic(this, &UAutoAttackComponent::HandleOwnerDeath);
		}
	}

	if (!HitImpactEffect)
	{
		HitImpactEffect = LoadObject<UParticleSystem>(nullptr, TEXT("/Game/StarterContent/Particles/P_Sparks.P_Sparks"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (!SwingSound)
	{
		SwingSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_AutoAttack_Swing.SFX_AutoAttack_Swing"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (!HitSound)
	{
		HitSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_AutoAttack_Hit.SFX_AutoAttack_Hit"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
}

void UAutoAttackComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CancelPendingHits();
	StopActiveImpactEmitters();
	if (OwnerHealthComponent)
	{
		OwnerHealthComponent->OnHealthComponentDepleted.RemoveDynamic(this, &UAutoAttackComponent::HandleOwnerDeath);
	}
	Super::EndPlay(EndPlayReason);
}

void UAutoAttackComponent::ResetAttack()
{
	TimeSinceLastAttack = 0.0f;
	LastSwingSoundTime = -1000.0f;
	CadenceStepIndex = 0;
	CancelPendingHits();
	StopActiveImpactEmitters();
	StopAttackMontage(0.0f);
}

void UAutoAttackComponent::StopActiveImpactEmitters()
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

void UAutoAttackComponent::CancelPendingHits()
{
	if (UWorld* World = GetWorld())
	{
		FTimerManager& TimerManager = World->GetTimerManager();
		for (FPendingAutoHit& Pending : PendingHits)
		{
			TimerManager.ClearTimer(Pending.TimerHandle);
		}
	}
	PendingHits.Reset();
}

void UAutoAttackComponent::HandleOwnerDeath(UHealthComponent* DeadHealth)
{
	CadenceStepIndex = 0;
	LastSwingSoundTime = -1000.0f;
	CancelPendingHits();
	StopAttackMontage(0.0f);
}

float UAutoAttackComponent::AdvanceCadencePitchOffset()
{
	const UWorld* World = GetWorld();
	const float CurrentTime = World ? World->GetTimeSeconds() : 0.0f;
	if (LastSwingSoundTime >= 0.0f && (CurrentTime - LastSwingSoundTime) > CadenceResetWindow)
	{
		CadenceStepIndex = 0;
	}
	LastSwingSoundTime = CurrentTime;

	const int32 Cycle = FMath::Max(1, CadenceCycleLength);
	const int32 Step = CadenceStepIndex % Cycle;
	CadenceStepIndex = (CadenceStepIndex + 1) % Cycle;

	const float CenteredStep = static_cast<float>(Step) - static_cast<float>(Cycle - 1) * 0.5f;
	return CenteredStep * CadencePitchStep;
}

void UAutoAttackComponent::StopAttackMontage(float BlendOutTime)
{
	if (!AttackMontage) return;
	if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		if (UAnimInstance* AnimInstance = Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr)
		{
			if (AnimInstance->Montage_IsPlaying(AttackMontage))
			{
				AnimInstance->Montage_Stop(BlendOutTime, AttackMontage);
			}
		}
	}
}

void UAutoAttackComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const UHealthComponent* OwnerHealth = OwnerHealthComponent ? OwnerHealthComponent.Get() : (GetOwner() ? GetOwner()->FindComponentByClass<UHealthComponent>() : nullptr);
	if (!bCombatEnabled || (OwnerHealth && OwnerHealth->IsDead()))
	{
		if (PendingHits.Num() > 0)
		{
			CancelPendingHits();
		}
		return;
	}

	TimeSinceLastAttack += DeltaTime;

	float AttackSpeedMultiplier = 1.0f;
	if (const AActor* Owner = GetOwner())
	{
		if (const UCombatStatsComponent* Stats = Owner->FindComponentByClass<UCombatStatsComponent>())
		{
			AttackSpeedMultiplier *= Stats->GetAttackSpeedMultiplier();
		}
		if (const UCombatStatusComponent* Statuses = Owner->FindComponentByClass<UCombatStatusComponent>())
		{
			AttackSpeedMultiplier *= Statuses->GetAttackSpeedMultiplier();
		}
	}
	const float EffectiveSpeed = FMath::Max(0.1f, AttackSpeed * AttackSpeedMultiplier);
	const float AttackInterval = 1.0f / EffectiveSpeed;

	if (TimeSinceLastAttack >= AttackInterval)
	{
		TryPerformAutoAttack();
	}
}

void UAutoAttackComponent::TryPerformAutoAttack()
{
	if (!TargetingComponent || !TargetingComponent->HasValidTarget() || !TargetingComponent->IsTargetAlive())
	{
		return;
	}

	AActor* Target = TargetingComponent->GetCurrentTarget();
	AActor* Owner = GetOwner();

	if (!IsValid(Target) || !IsValid(Owner))
	{
		return;
	}

	const float Distance = Owner->GetDistanceTo(Target);
	if (Distance > AttackRange)
	{
		return;
	}

	if (!Target->FindComponentByClass<UHealthComponent>())
	{
		return;
	}

	const UWeaponDamageComponent* Weapon = Owner->FindComponentByClass<UWeaponDamageComponent>();
	float CapturedDamage = Weapon ? Weapon->GetWeaponDamageRoll() : BaseDamage;
	if (UCombatStatusComponent* Statuses = Owner->FindComponentByClass<UCombatStatusComponent>())
	{
		CapturedDamage += Statuses->ConsumeNextAutoFlatDamageBonus();
	}
	const float CapturedRange = AttackRange;
	const float CadencePitchOffset = AdvanceCadencePitchOffset();
	TimeSinceLastAttack = 0.0f;

	if (SwingSound && GetWorld())
	{
		const float Jitter = PitchRandomVariance > 0.0f ? FMath::FRandRange(-PitchRandomVariance, PitchRandomVariance) : 0.0f;
		const float FinalSwingPitch = FMath::Clamp(SwingSoundPitch + CadencePitchOffset + Jitter, 0.25f, 3.0f);
		UGameplayStatics::PlaySoundAtLocation(GetWorld(), SwingSound, Owner->GetActorLocation(), SwingSoundVolume, FinalSwingPitch);
	}

	// Visual priority: full-body dodge > Strike > auto-attack.
	// Skipping or interrupting the montage never cancels the mechanically scheduled hit.
	if (AttackMontage)
	{
		const UDodgeComponent* Dodge = Owner->FindComponentByClass<UDodgeComponent>();
		const UAbilityComponent* Ability = Owner->FindComponentByClass<UAbilityComponent>();
		const bool bBlockedByHigherPriorityAnim = (Dodge && Dodge->IsDodging()) || (Ability && Ability->IsPlayingAbilityMontage());
		if (!bBlockedByHigherPriorityAnim)
		{
			if (ACharacter* Character = Cast<ACharacter>(Owner))
			{
				Character->PlayAnimMontage(AttackMontage, FMath::Max(0.1f, MontagePlayRate));
			}
		}
	}

	const float Delay = FMath::Max(0.0f, ContactTime);
	if (Delay <= KINDA_SMALL_NUMBER || !GetWorld())
	{
		ApplyCapturedHit(Target, CapturedDamage, CapturedRange, CadencePitchOffset);
		return;
	}

	FPendingAutoHit Pending;
	Pending.HitId = NextHitId++;
	Pending.CapturedTarget = Target;
	Pending.Damage = CapturedDamage;
	Pending.Range = CapturedRange;
	Pending.CadencePitchOffset = CadencePitchOffset;

	const int32 ScheduledId = Pending.HitId;
	FTimerDelegate Delegate;
	Delegate.BindUObject(this, &UAutoAttackComponent::ResolvePendingHit, ScheduledId);
	GetWorld()->GetTimerManager().SetTimer(Pending.TimerHandle, Delegate, Delay, false);
	PendingHits.Add(Pending);
}

void UAutoAttackComponent::ResolvePendingHit(int32 HitId)
{
	const int32 Index = PendingHits.IndexOfByPredicate([HitId](const FPendingAutoHit& Entry) { return Entry.HitId == HitId; });
	if (Index == INDEX_NONE)
	{
		return;
	}

	const FPendingAutoHit Entry = PendingHits[Index];
	PendingHits.RemoveAtSwap(Index);

	ApplyCapturedHit(Entry.CapturedTarget.Get(), Entry.Damage, Entry.Range, Entry.CadencePitchOffset);
}

void UAutoAttackComponent::ApplyCapturedHit(AActor* CapturedTarget, float Damage, float Range, float CadencePitchOffset)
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

	const float AppliedDamage = TargetHealth->ApplyDamage(Damage);
	if (AppliedDamage > 0.0f)
	{
		if (const UCombatStatusComponent* OwnerStatuses = Owner->FindComponentByClass<UCombatStatusComponent>())
		{
			const float Lifesteal = OwnerStatuses->GetAttackLifestealFraction();
			if (Lifesteal > 0.0f)
			{
				if (UHealthComponent* OwnerHealthComp = OwnerHealthComponent ? OwnerHealthComponent.Get() : Owner->FindComponentByClass<UHealthComponent>())
				{
					OwnerHealthComp->ApplyHealing(AppliedDamage * Lifesteal);
				}
			}
		}
	}

	if (GetWorld())
	{
		const FVector ImpactLocation = CapturedTarget->GetActorLocation() + FVector(0.0f, 0.0f, 35.0f) + (Owner->GetActorLocation() - CapturedTarget->GetActorLocation()).GetSafeNormal2D() * 45.0f;
		if (HitImpactEffect)
		{
			if (UParticleSystemComponent* SpawnedVFX = UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), HitImpactEffect, ImpactLocation, FRotator::ZeroRotator, FVector(HitImpactScale), true))
			{
				const bool bShouldStop = HitImpactDuration > 0.0f || (SpawnedVFX->Template && SpawnedVFX->Template->IsLooping());
				if (bShouldStop)
				{
					ActiveImpactEmitters.RemoveAll([](const TWeakObjectPtr<UParticleSystemComponent>& Item) { return !Item.IsValid(); });
					ActiveImpactEmitters.Add(SpawnedVFX);
					const float StopDelay = HitImpactDuration > 0.0f ? HitImpactDuration : 0.18f;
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
		if (HitSound)
		{
			const float Jitter = PitchRandomVariance > 0.0f ? FMath::FRandRange(-PitchRandomVariance, PitchRandomVariance) : 0.0f;
			const float FinalHitPitch = FMath::Clamp(HitSoundPitch + CadencePitchOffset + Jitter, 0.25f, 3.0f);
			UGameplayStatics::PlaySoundAtLocation(GetWorld(), HitSound, ImpactLocation, HitSoundVolume, FinalHitPitch);
		}
	}
}
