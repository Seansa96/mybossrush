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
#if WITH_EDITOR
	FParse::Value(FCommandLine::Get(), TEXT("PreviewAutoSpeed="), PreviewSpeed);
#endif
	Super::BeginPlay();
	if (AttackMontage && AttackMontage->GetName() == TEXT("AM_AutoAttack"))
	{
		MovingCut = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/Animations/Adventurer/AM_OpenArc.AM_OpenArc"), nullptr, LOAD_NoWarn);
		PlantedCut = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/Animations/Adventurer/AM_OpenArcPlanted.AM_OpenArcPlanted"), nullptr, LOAD_NoWarn);
	}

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
	bPreparingCut = false;
	RecoveryStart = 0.f;
	if (ActiveCut)
	{
		if (ACharacter* Owner = Cast<ACharacter>(GetOwner()))
			if (UAnimInstance* Anim = Owner->GetMesh()->GetAnimInstance())
				Anim->Montage_Stop(BlendOutTime, ActiveCut);
		ActiveCut = nullptr;
	}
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
	const float EffectiveSpeed = FMath::Max(0.1f, AttackSpeed * AttackSpeedMultiplier * PreviewSpeed);
	const float AttackInterval = 1.0f / EffectiveSpeed;
	if (MovingCut && PlantedCut) UpdateCut(AttackInterval);
	// Legacy and custom montages retain their authored timing.
	else if (RecoveryStart > 0.f && AttackMontage)
	{
		ACharacter* Character = Cast<ACharacter>(GetOwner());
		UAnimInstance* Anim = Character && Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr;
		if (!Anim || !Anim->Montage_IsPlaying(AttackMontage)) RecoveryStart = 0.f;
		else if (Anim->Montage_GetPosition(AttackMontage) >= RecoveryStart)
		{
			Anim->Montage_SetPlayRate(AttackMontage, RecoveryRate);
			RecoveryStart = 0.f;
		}
	}
	if (TimeSinceLastAttack >= AttackInterval)
	{
		TryPerformAutoAttack(EffectiveSpeed);
	}
}

void UAutoAttackComponent::UpdateCut(float Interval)
{
	ACharacter* Owner = Cast<ACharacter>(GetOwner());
	UAnimInstance* Anim = Owner && Owner->GetMesh() ? Owner->GetMesh()->GetAnimInstance() : nullptr;
	if (!Anim) return;
	const auto* Dodge = Owner->FindComponentByClass<UDodgeComponent>();
	const auto* Ability = Owner->FindComponentByClass<UAbilityComponent>();
	const bool Busy = (Dodge && Dodge->IsDodging()) || (Ability && Ability->IsPlayingAbilityMontage());
	const bool Moving = Owner->GetVelocity().SizeSquared() > 25.;
	if (ActiveCut && !Anim->Montage_IsPlaying(ActiveCut))
	{
		ActiveCut = nullptr;
		bPreparingCut = false;
	}
	if (Busy) return;
	if (ActiveCut == PlantedCut && Moving)
	{
		const float Position = Anim->Montage_GetPosition(ActiveCut);
		const float Rate = Anim->Montage_GetPlayRate(ActiveCut);
		Anim->Montage_Play(MovingCut, Rate, EMontagePlayReturnType::MontageLength, Position);
		ActiveCut = MovingCut;
	}
	const float Remaining = Interval - TimeSinceLastAttack;
	if (ActiveCut && !bPreparingCut)
	{
		const float Pose = Anim->Montage_GetPosition(ActiveCut);
		if (Pose < .25f && TimeSinceLastAttack < ContactTime)
		{
			const float Left = ContactTime - TimeSinceLastAttack;
			const float Rate = Left > .11f && Pose < .15f ? (.15f - Pose) / (Left - .09f) : (.25f - Pose) / Left;
			Anim->Montage_SetPlayRate(ActiveCut, FMath::Clamp(Rate, .1f, 2.f));
			return;
		}
		if (Pose < .25f + MinimumFollowThrough)
		{
			if (Pose >= .25f) Anim->Montage_SetPlayRate(ActiveCut, .5f);
			return;
		}
		Anim->Montage_SetPlayRate(ActiveCut, RecoveryRate);
	}
	// Anticipation is cosmetic: no resource, target or damage commitment until the usual swing.
	if (!TargetingComponent || !TargetingComponent->IsTargetAlive() ||
		!TargetingComponent->GetCurrentTarget() || Owner->GetDistanceTo(TargetingComponent->GetCurrentTarget()) > AttackRange)
	{
		if (bPreparingCut) StopAttackMontage(.1f);
		return;
	}
	const float Lead = FMath::Min(AnticipationLead, FMath::Max(0.f, Interval - ContactTime - .23f));
	if (Remaining > Lead)
	{
		if (bPreparingCut) StopAttackMontage(.1f);
		return;
	}
	if (!bPreparingCut)
	{
		ActiveCut = Moving ? MovingCut : PlantedCut;
		FAlphaBlendArgs Blend;
		Blend.BlendOption = EAlphaBlendOption::CubicInOut;
		Blend.BlendTime = SwingBlendIn + Lead * .45f;
		Anim->Montage_PlayWithBlendIn(ActiveCut, Blend, 1.f);
		bPreparingCut = true;
	}
	// Ease through the first 150 ms of source motion, then snap through the contact pose.
	const float Pose = Anim->Montage_GetPosition(ActiveCut);
	const float UntilHit = FMath::Max(.01f, Remaining + ContactTime);
	const float Rate = UntilHit > .11f && Pose < .15f ? (.15f - Pose) / (UntilHit - .09f) : (.25f - Pose) / UntilHit;
	Anim->Montage_SetPlayRate(ActiveCut, FMath::Clamp(Rate, .1f, 2.f));
	if (Remaining <= 0.f)
	{
		bPreparingCut = false;
		RecoveryRate = FMath::Clamp(ReturnSpeed / Interval, .25f, MaxRecoveryMultiplier);
	}
}

void UAutoAttackComponent::TryPerformAutoAttack(float EffectiveSpeed)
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
	if (AttackMontage && !(MovingCut && PlantedCut))
	{
		const UDodgeComponent* Dodge = Owner->FindComponentByClass<UDodgeComponent>();
		const UAbilityComponent* Ability = Owner->FindComponentByClass<UAbilityComponent>();
		const bool bBlockedByHigherPriorityAnim = (Dodge && Dodge->IsDodging()) || (Ability && Ability->IsPlayingAbilityMontage());
		if (!bBlockedByHigherPriorityAnim)
		{
			if (ACharacter* Character = Cast<ACharacter>(Owner))
			{
				UAnimInstance* Anim = Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr;
				const float Rate = FMath::Max(.1f, MontagePlayRate);
				const float ContactPose = FMath::Max(0.f, ContactTime) * Rate;
				// At extreme haste, let the current cut finish instead of looping its anticipation.
				if (Anim && (!Anim->Montage_IsPlaying(AttackMontage) ||
					Anim->Montage_GetPosition(AttackMontage) >= ContactPose + MinimumFollowThrough * Rate))
				{
					FAlphaBlendArgs Blend;
					Blend.BlendOption = EAlphaBlendOption::CubicInOut;
					Blend.BlendTime = FMath::Clamp(SwingBlendIn / FMath::Sqrt(FMath::Max(1.f, EffectiveSpeed)), .0f, ContactTime);
					Anim->Montage_PlayWithBlendIn(AttackMontage, Blend, Rate);
					RecoveryStart = ContactPose;
					RecoveryRate = Rate * FMath::Clamp(FMath::Sqrt(EffectiveSpeed), 1.f, FMath::Max(1.f, MaxRecoveryMultiplier));
				}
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

	const float AppliedDamage = TargetHealth->ApplyDamageFrom(Owner, Damage);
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
