// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AutoAttackComponent.generated.h"

class UAnimMontage;
class UCombatTargetingComponent;
class UHealthComponent;
class UParticleSystem;
class UParticleSystemComponent;
class USoundBase;

UCLASS(ClassGroup=(Combat), meta=(BlueprintSpawnableComponent))
class MYBOSSRUSH_API UAutoAttackComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UAutoAttackComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|AutoAttack")
	bool bCombatEnabled = true;

	UFUNCTION(BlueprintCallable, Category="Combat|AutoAttack")
	void ResetAttack();

	UFUNCTION(BlueprintCallable, Category="Combat|AutoAttack")
	void CancelPendingHits();

	UFUNCTION(BlueprintPure, Category="Combat|AutoAttack")
	int32 GetPendingHitCount() const { return PendingHits.Num(); }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|AutoAttack", meta = (ClampMin = "0.1", UIMin = "0.2", UIMax = "5.0"))
	float AttackSpeed = 1.0f; // Attacks per second

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|AutoAttack", meta = (ClampMin = "0.0", UIMin = "50.0", UIMax = "1000.0"))
	float AttackRange = 240.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|AutoAttack", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "200.0"))
	float BaseDamage = 5.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Animation")
	TObjectPtr<UAnimMontage> AttackMontage = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Animation", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "1.5"))
	float ContactTime = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Animation", meta = (ClampMin = "0.1", UIMin = "0.25", UIMax = "3.0"))
	float MontagePlayRate = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Auto Attack|Animation", meta=(ClampMin="0", UIMin="0", UIMax="0.15"))
	float SwingBlendIn = .075f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Auto Attack|Animation", meta=(ClampMin="1", UIMin="1", UIMax="3"))
	float MaxRecoveryMultiplier = 1.65f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Auto Attack|Animation", meta=(ClampMin="0", UIMin="0", UIMax="0.15"))
	float MinimumFollowThrough = .055f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|VFX")
	TObjectPtr<UParticleSystem> HitImpactEffect = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|VFX", meta = (ClampMin = "0.1", UIMin = "0.1", UIMax = "3.0"))
	float HitImpactScale = 0.7f;

	/** Seconds before deactivating a spawned hit impact emitter (prevents looping emitters like P_Sparks from spouting forever). Set 0 to let one-shot emitters finish naturally. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|VFX", meta = (ClampMin = "0.0", UIMin = "0.05", UIMax = "2.0"))
	float HitImpactDuration = 0.18f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Audio")
	TObjectPtr<USoundBase> SwingSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Audio", meta = (ClampMin = "0.0", ClampMax = "2.0", UIMin = "0.0", UIMax = "1.5"))
	float SwingSoundVolume = 0.65f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Audio", meta = (ClampMin = "0.25", ClampMax = "3.0", UIMin = "0.5", UIMax = "2.0"))
	float SwingSoundPitch = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Audio")
	TObjectPtr<USoundBase> HitSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Audio", meta = (ClampMin = "0.0", ClampMax = "2.0", UIMin = "0.0", UIMax = "1.5"))
	float HitSoundVolume = 0.85f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Audio", meta = (ClampMin = "0.25", ClampMax = "3.0", UIMin = "0.5", UIMax = "2.0"))
	float HitSoundPitch = 1.0f;

	/** Number of consecutive swings in a rhythmic pitch cadence cycle (e.g. 3 gives a 1-2-3 pulse). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Audio", meta = (ClampMin = "1", ClampMax = "8", UIMin = "1", UIMax = "6"))
	int32 CadenceCycleLength = 3;

	/** Pitch step per beat in the cadence cycle (set 0 for flat pitch). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Audio", meta = (ClampMin = "-0.25", ClampMax = "0.25", UIMin = "-0.15", UIMax = "0.15"))
	float CadencePitchStep = 0.045f;

	/** Seconds of inactivity before the rhythmic cadence resets to beat 1. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Audio", meta = (ClampMin = "0.1", UIMin = "0.3", UIMax = "5.0"))
	float CadenceResetWindow = 1.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Audio", meta = (ClampMin = "0.0", ClampMax = "0.3", UIMin = "0.0", UIMax = "0.15"))
	float PitchRandomVariance = 0.015f;

	UFUNCTION(BlueprintPure, Category = "Combat|Audio")
	int32 GetCadenceStepIndex() const { return CadenceStepIndex; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	struct FPendingAutoHit
	{
		int32 HitId = 0;
		TWeakObjectPtr<AActor> CapturedTarget;
		float Damage = 0.0f;
		float Range = 0.0f;
		float CadencePitchOffset = 0.0f;
		FTimerHandle TimerHandle;
	};

	UPROPERTY()
	TObjectPtr<UCombatTargetingComponent> TargetingComponent;

	UPROPERTY()
	TObjectPtr<UHealthComponent> OwnerHealthComponent;

	float TimeSinceLastAttack = 0.0f;
	float LastSwingSoundTime = -1000.0f;
	int32 CadenceStepIndex = 0;
	int32 NextHitId = 1;
	TArray<FPendingAutoHit> PendingHits;
	TArray<TWeakObjectPtr<UParticleSystemComponent>> ActiveImpactEmitters;

	UFUNCTION()
	void HandleOwnerDeath(UHealthComponent* DeadHealth);

	float AdvanceCadencePitchOffset();
	void TryPerformAutoAttack(float EffectiveSpeed);
	float RecoveryRate = 1.f;
	float RecoveryStart = 0.f;
	float PreviewSpeed = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Auto Attack|Animation", meta=(AllowPrivateAccess="true", ClampMin="0", UIMin="0", UIMax=".4"))
	float AnticipationLead = .24f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Auto Attack|Animation", meta=(AllowPrivateAccess="true", ClampMin=".25", UIMin=".3", UIMax="1.5"))
	float ReturnSpeed = .48f;
	UPROPERTY(Transient) TObjectPtr<UAnimMontage> MovingCut;
	UPROPERTY(Transient) TObjectPtr<UAnimMontage> PlantedCut;
	UPROPERTY(Transient) TObjectPtr<UAnimMontage> ActiveCut;
	bool bPreparingCut = false;
	void UpdateCut(float Interval);
	void ResolvePendingHit(int32 HitId);
	void ApplyCapturedHit(AActor* CapturedTarget, float Damage, float Range, float CadencePitchOffset);
	void StopActiveImpactEmitters();
	void StopAttackMontage(float BlendOutTime);
};
