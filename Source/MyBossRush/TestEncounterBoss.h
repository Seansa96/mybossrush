// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TargetableInterface.h"
#include "TestEncounterBoss.generated.h"

class AShacklesRunestoneActor;
class AShadowLaserEyeActor;
class UActorVoiceComponent;
class UAnimInstance;
class UAnimMontage;
class UAnimSequence;
class UAudioComponent;
class UCombatStatusComponent;
class UParticleSystem;
class UParticleSystemComponent;
class USkeletalMesh;
class USkeletalMeshComponent;
class USoundBase;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EBossAttackType : uint8
{
	None,
	ConeCleave,
	SoulBolt,
	GrandCataclysm,
	ShacklesOfNight,
	ShadowLaser
};

USTRUCT(BlueprintType)
struct FSevarogEffectStyle
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Effect") TObjectPtr<UParticleSystem> Particle;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Effect", meta=(ClampMin=".01", UIMin=".05", UIMax="5")) float Scale = .5f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Effect", meta=(ClampMin=".05", UIMin=".1", UIMax="5")) float Lifetime = .7f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Effect") FVector Offset = FVector(0,0,45);
};

UCLASS()
class MYBOSSRUSH_API ATestEncounterBoss : public AActor, public ITargetableInterface
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Presentation|Soul Bolt") FSevarogEffectStyle SoulCastEffect;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Presentation|Soul Bolt") FSevarogEffectStyle SoulImpactEffect;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Presentation|Cataclysm") FSevarogEffectStyle CataclysmChannelEffect;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Presentation|Cataclysm") FSevarogEffectStyle CataclysmBlastEffect;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Presentation|Shackles") FSevarogEffectStyle ShacklesPulseEffect;
private:
	void SpawnSpellEffect(const FSevarogEffectStyle& Style, AActor* At, bool bChannel = false);
	TWeakObjectPtr<UParticleSystemComponent> SpellChannel;
	struct FTimedSpellEffect { TWeakObjectPtr<UParticleSystemComponent> Particle; double End; };
	TArray<FTimedSpellEffect> SpellEffects;
public:
	ATestEncounterBoss();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void ResetEncounter(APawn* Player);
	virtual void SetEncounterActive(bool bActive);

	UFUNCTION(BlueprintPure, Category="Encounter")
	bool IsWindingUp() const { return bAttacking && bWindup && ActiveAttackType == EBossAttackType::ConeCleave; }

	UFUNCTION(BlueprintPure, Category="Encounter")
	float GetWindupProgress() const { return IsWindingUp() ? FMath::Clamp(PhaseElapsed / FMath::Max(WindupDuration, 0.01f), 0.0f, 1.0f) : 0.0f; }

	UFUNCTION(BlueprintPure, Category="Encounter")
	float GetWindupDuration() const { return WindupDuration; }

	UFUNCTION(BlueprintPure, Category="Encounter|Cast")
	virtual bool IsCasting() const { return bAttacking && bWindup && ActiveAttackType != EBossAttackType::None; }

	UFUNCTION(BlueprintPure, Category="Encounter|Cast")
	virtual bool IsCurrentCastInterruptible() const { return bAttacking && bWindup && ActiveAttackType == EBossAttackType::SoulBolt; }

	UFUNCTION(BlueprintPure, Category="Encounter|Cast")
	EBossAttackType GetActiveAttackType() const { return ActiveAttackType; }

	UFUNCTION(BlueprintPure, Category="Encounter|Cast")
	virtual FString GetCurrentCastName() const;

	UFUNCTION(BlueprintPure, Category="Encounter|Cast")
	virtual float GetCurrentCastDuration() const;

	UFUNCTION(BlueprintPure, Category="Encounter|Cast")
	virtual float GetCurrentCastProgress() const;

	UFUNCTION(BlueprintPure, Category="Encounter|Cast")
	virtual float GetCurrentCastRemainingSeconds() const;

	UFUNCTION(BlueprintCallable, Category="Encounter|Cast")
	virtual bool TryInterruptCast();

	UFUNCTION(BlueprintPure, Category="Encounter")
	bool IsInsideCone(const FVector& WorldPosition) const;

	UFUNCTION(BlueprintPure, Category="Encounter")
	bool IsSuspendedInAir() const { return bSuspendedForShackles; }

	UFUNCTION(BlueprintPure, Category="Encounter")
	int32 GetShacklesDamageStacks() const { return ShacklesDamageStacks; }

	UFUNCTION(BlueprintPure, Category="Encounter")
	float GetBossDamageMultiplier() const { return 1.0f + static_cast<float>(ShacklesDamageStacks) * (ShacklesDamageBonusPerStackPercent * 0.01f); }

	UFUNCTION(BlueprintPure, Category="Encounter|Shackles")
	int32 GetLivingRunestoneCount() const;

	UFUNCTION(BlueprintPure, Category="Encounter|Shackles")
	float GetShacklesNextPulseRemaining() const;

	UFUNCTION(BlueprintPure, Category="Encounter|ShadowLaser")
	int32 GetActiveLaserCount() const;

	UFUNCTION(BlueprintPure, Category="Encounter|ShadowLaser")
	int32 GetRemainingSequentialLasers() const { return RemainingSequentialLasers; }

	UFUNCTION(BlueprintPure, Category="Encounter|ShadowLaser")
	bool IsLaserSequenceActive() const { return RemainingSequentialLasers > 0 || GetActiveLaserCount() > 0; }

	UFUNCTION(BlueprintPure, Category="Encounter|Movement")
	bool IsChasingPlayer() const { return bChasingForCone || bPlayingMoveAnim; }

	UFUNCTION(BlueprintPure, Category="Encounter")
	float GetGroundZ() const { return GroundZ; }

	UFUNCTION(BlueprintCallable, Category="Encounter|Abilities")
	void TeleportForConeAttack(bool bForceNearPlayer = false);

	UFUNCTION(BlueprintCallable, Category="Encounter|Abilities")
	void TriggerGrandCataclysm();

	UFUNCTION(BlueprintCallable, Category="Encounter|Abilities")
	void TriggerShacklesOfNight();

	UFUNCTION(BlueprintCallable, Category="Encounter|Abilities")
	void TriggerShadowLaser();

	void NotifyRunestoneDestroyed(AShacklesRunestoneActor* DestroyedStone);
	void CleanupSpawnedEncounterActors();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter")
	FString BossDisplayName = TEXT("Sevarog");
	/** Optional encounter-specific track; empty uses the shared music definition. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Music")
	TSoftObjectPtr<USoundBase> BattleMusic;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter", meta=(ClampMin="0.0", UIMin="100.0", UIMax="1500.0"))
	float ConeRange = 450.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter", meta=(ClampMin="1.0", ClampMax="180.0", UIMin="15.0", UIMax="180.0"))
	float ConeAngle = 90.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter", meta=(ClampMin="0.0", UIMin="0.0", UIMax="200.0"))
	float ConeDamage = 25.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter", meta=(ClampMin="0.01", UIMin="0.2", UIMax="5.0"))
	float WindupDuration = 1.2f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter", meta=(ClampMin="0.01", UIMin="0.2", UIMax="6.0"))
	float RecoveryDuration = 2.0f;

	// Movement & Teleportation
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Movement")
	bool bEnableMovement = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Movement", meta=(ClampMin="0.0", UIMin="0.0", UIMax="800.0"))
	float MoveSpeed = 380.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Movement", meta=(ClampMin="30.0", UIMin="90.0", UIMax="1080.0"))
	float TurnSpeed = 360.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Movement", meta=(ClampMin="80.0", UIMin="100.0", UIMax="500.0"))
	float PreferredMeleeDistance = 210.0f;
	/** Distance at which a walking Sevarog starts Cone Cleave (slightly inside ConeRange so he chases into range first). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Movement", meta=(ClampMin="120.0", UIMin="150.0", UIMax="1000.0"))
	float ConeEngageDistance = 380.0f;
	/** Max seconds Sevarog chases on foot before forcing an attack or teleport so he cannot be kited forever. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Movement", meta=(ClampMin="0.5", UIMin="1.0", UIMax="10.0"))
	float MaxChaseDurationBeforeCone = 3.5f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Movement")
	bool bEnableTeleportForCone = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Movement")
	bool bTeleportBeforeFirstCone = false;
	/** Minimum seconds between Cone-attack teleports so Sevarog walks & chases naturally between teleports. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Movement", meta=(ClampMin="0.0", UIMin="0.0", UIMax="45.0"))
	float TeleportCooldown = 12.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Movement", meta=(ClampMin="0.0", ClampMax="1.0", UIMin="0.0", UIMax="1.0"))
	float TeleportNearPlayerChance = 0.55f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Movement", meta=(ClampMin="120.0", UIMin="150.0", UIMax="600.0"))
	float TeleportNearPlayerDistance = 280.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Movement", meta=(ClampMin="0.0", UIMin="0.0", UIMax="1.5"))
	float PostTeleportConeDelay = 0.35f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Movement")
	TArray<FVector> TeleportAnchors;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Movement")
	FVector2D ArenaBoundsMin = FVector2D(-1320.0f, -1320.0f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Movement")
	FVector2D ArenaBoundsMax = FVector2D(1320.0f, 1320.0f);

	// Soul Bolt (interruptible)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|SoulCast")
	bool bEnableSoulBoltCast = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|SoulCast")
	FString SoulBoltDisplayName = TEXT("Soul Bolt");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|SoulCast", meta=(ClampMin="0.2", UIMin="0.5", UIMax="5.0"))
	float SoulBoltCastDuration = 2.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|SoulCast", meta=(ClampMin="0.0", UIMin="5.0", UIMax="150.0"))
	float SoulBoltDamage = 35.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|SoulCast", meta=(ClampMin="1", UIMin="1", UIMax="5"))
	int32 ConeAttacksBeforeSoulBolt = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|SoulCast", meta=(ClampMin="1.0", UIMin="5.0", UIMax="20.0"))
	float SoulBoltCooldown = 15.0f;

	// Ability 1: Grand Cataclysm (every 60s, 5s purple haze channel -> 40% Adventurer HP flat blast)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|GrandCataclysm")
	bool bEnableGrandCataclysm = true;
	/** Seconds into the fight before the first Grand Cataclysm cast. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|GrandCataclysm", meta=(ClampMin="5.0", UIMin="10.0", UIMax="120.0"))
	float FirstCataclysmDelay = 60.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|GrandCataclysm", meta=(ClampMin="5.0", UIMin="10.0", UIMax="120.0"))
	float CataclysmCooldown = 60.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|GrandCataclysm", meta=(ClampMin="0.5", UIMin="1.0", UIMax="10.0"))
	float CataclysmChannelDuration = 5.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|GrandCataclysm", meta=(ClampMin="0.0", UIMin="5.0", UIMax="150.0"))
	float CataclysmDamage = 40.0f;
	/** True = arena-wide soft-enrage check lined up with Adventurer's Defense (60s CD). False = avoidable via CataclysmBlastRadius / Dodge i-frames. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|GrandCataclysm")
	bool bCataclysmUnavoidable = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|GrandCataclysm", meta=(ClampMin="0.0", UIMin="0.0", UIMax="2000.0"))
	float CataclysmBlastRadius = 0.0f;

	// Ability 2: Shackles of Night (boss ascends high above, spawns 2 corner 100-HP runestones, pulses +10% permanent boss dmg + 10 unavoidable AoE every 10s)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|ShacklesOfNight")
	bool bEnableShacklesOfNight = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|ShacklesOfNight", meta=(ClampMin="2.0", UIMin="5.0", UIMax="90.0"))
	float FirstShacklesDelay = 28.0f;
	/** Cooldown measured after both Runestones are destroyed so long Runestone phases never cause back-to-back Shackles. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|ShacklesOfNight", meta=(ClampMin="10.0", UIMin="15.0", UIMax="120.0"))
	float ShacklesCooldown = 45.0f;
	/** When true, waits for an active Shadow Laser sequence to finish before suspending the boss for Shackles. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|ShacklesOfNight")
	bool bDeferShacklesWhileLasersActive = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|ShacklesOfNight", meta=(ClampMin="150.0", UIMin="250.0", UIMax="1200.0"))
	float ShacklesHoverHeight = 620.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|ShacklesOfNight", meta=(ClampMin="1.0", UIMin="3.0", UIMax="30.0"))
	float ShacklesPulseInterval = 10.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|ShacklesOfNight", meta=(ClampMin="0.0", UIMin="1.0", UIMax="50.0"))
	float ShacklesPulseDamage = 10.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|ShacklesOfNight", meta=(ClampMin="0.0", UIMin="1.0", UIMax="50.0"))
	float ShacklesDamageBonusPerStackPercent = 10.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|ShacklesOfNight", meta=(ClampMin="10.0", UIMin="20.0", UIMax="500.0"))
	float RunestoneMaxHealth = 100.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|ShacklesOfNight")
	TSubclassOf<AShacklesRunestoneActor> RunestoneClass;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|ShacklesOfNight")
	TArray<FVector> RunestoneCornerLocations;

	// Ability 3: Shadow Laser (4 arena-perimeter eyeballs track 2s -> lock 1s -> fire 20 dmg Blaze lines sequentially while boss acts concurrently)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|ShadowLaser")
	bool bEnableShadowLaser = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|ShadowLaser", meta=(ClampMin="2.0", UIMin="2.0", UIMax="60.0"))
	float FirstShadowLaserDelay = 9.0f;
	/** Cooldown measured after the last beam in the sequence finishes firing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|ShadowLaser", meta=(ClampMin="5.0", UIMin="5.0", UIMax="90.0"))
	float ShadowLaserCooldown = 25.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|ShadowLaser", meta=(ClampMin="0.1", UIMin="0.2", UIMax="3.0"))
	float ShadowLaserCastDuration = 0.8f;
	/** Short recovery after casting Shadow Laser so Sevarog immediately resumes chasing/casting while beams fire. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|ShadowLaser", meta=(ClampMin="0.0", UIMin="0.0", UIMax="3.0"))
	float ShadowLaserPostCastRecovery = 0.6f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|ShadowLaser", meta=(ClampMin="1", ClampMax="8", UIMin="1", UIMax="6"))
	int32 ShadowLaserCount = 4;
	/** True = spawns one beam at a time in sequence (clean, readable, dodgeable). False = spawns all beams at once using ShadowLaserStagger. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|ShadowLaser")
	bool bShadowLaserSequential = true;
	/** Seconds between one beam firing and the next eyeball spawning when bShadowLaserSequential is true. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|ShadowLaser", meta=(ClampMin="0.0", UIMin="0.0", UIMax="5.0"))
	float ShadowLaserDelayBetweenBeams = 1.0f;
	/** Only used when bShadowLaserSequential is false (overlap stagger between simultaneous beams). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|ShadowLaser", meta=(ClampMin="0.0", UIMin="0.0", UIMax="3.0"))
	float ShadowLaserStagger = 0.35f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|ShadowLaser", meta=(ClampMin="0.2", UIMin="0.5", UIMax="5.0"))
	float ShadowLaserTrackDuration = 2.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|ShadowLaser", meta=(ClampMin="0.2", UIMin="0.3", UIMax="3.0"))
	float ShadowLaserFireDelay = 1.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|ShadowLaser", meta=(ClampMin="0.0", UIMin="5.0", UIMax="100.0"))
	float ShadowLaserDamage = 20.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|ShadowLaser", meta=(ClampMin="20.0", UIMin="30.0", UIMax="150.0"))
	float ShadowLaserBeamHalfWidth = 65.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|ShadowLaser")
	TSubclassOf<AShadowLaserEyeActor> ShadowLaserEyeClass;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|ShadowLaser")
	TArray<FVector> ShadowLaserPerimeterAnchors;

	// Animation & Presentation
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Animation")
	TObjectPtr<USkeletalMesh> BossSkeletalMesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Animation")
	TSubclassOf<UAnimInstance> BossAnimClass;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Animation")
	TObjectPtr<UAnimMontage> ConeAttackMontage;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Animation")
	TObjectPtr<UAnimSequence> IdleAnimation;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Animation")
	TObjectPtr<UAnimSequence> MoveAnimation;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Animation")
	TObjectPtr<UAnimSequence> ChannelAnimation;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Animation")
	TObjectPtr<UAnimSequence> HoverAnimation;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Animation")
	TObjectPtr<UAnimSequence> DeathAnimation;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Animation", meta=(ClampMin="0.05", UIMin="0.05", UIMax="3.0"))
	float AttackImpactTime = 0.755f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Animation", meta=(ClampMin="0.1", UIMin="0.25", UIMax="3.0"))
	float MinRecoveryPlayRate = 1.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Animation")
	FVector MeshRelativeLocation = FVector(0.0f, 0.0f, -90.0f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Animation")
	FRotator MeshRelativeRotation = FRotator(0.0f, -90.0f, 0.0f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Animation")
	FVector MeshRelativeScale = FVector(0.85f, 0.85f, 0.85f);

	// Audio
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Cone VFX")
	TObjectPtr<UParticleSystem> ConeWindupEffect;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Cone VFX", meta=(ClampMin="0.01", UIMin="0.05", UIMax="3.0"))
	float ConeWindupEffectScale = .35f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Cone VFX", meta=(UIMin="-300.0", UIMax="300.0"))
	FVector ConeWindupEffectOffset = FVector(0.f, 0.f, 50.f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Cone VFX")
	FRotator ConeWindupEffectRotation = FRotator::ZeroRotator;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Cone VFX")
	TObjectPtr<UParticleSystem> ConeImpactEffect;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Cone VFX", meta=(ClampMin="0.01", UIMin="0.05", UIMax="3.0"))
	float ConeImpactEffectScale = .5f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Cone VFX", meta=(ClampMin="0.01", UIMin="0.05", UIMax="3.0"))
	float ConeImpactEffectDuration = .4f;
	/** Local offset from the boss's ground position; cosmetic only, never changes cone geometry. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Cone VFX", meta=(UIMin="-500.0", UIMax="500.0"))
	FVector ConeImpactEffectOffset = FVector(100.f, 0.f, 5.f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Cone VFX")
	FRotator ConeImpactEffectRotation = FRotator::ZeroRotator;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Audio")
	TObjectPtr<USoundBase> ConeWindupSound = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Audio", meta=(ClampMin="0.0", ClampMax="2.0", UIMin="0.0", UIMax="1.5"))
	float ConeWindupSoundVolume = 0.85f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Audio", meta=(ClampMin="0.25", ClampMax="3.0", UIMin="0.5", UIMax="2.0"))
	float ConeWindupSoundPitch = 1.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Audio")
	bool bScaleWindupSoundToDuration = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Audio", meta=(ClampMin="0.1", UIMin="0.2", UIMax="5.0"))
	float WindupSoundReferenceDuration = 1.2f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Audio")
	TObjectPtr<USoundBase> ConeImpactSound = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Audio", meta=(ClampMin="0.0", ClampMax="2.0", UIMin="0.0", UIMax="1.5"))
	float ConeImpactSoundVolume = 1.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Audio", meta=(ClampMin="0.25", ClampMax="3.0", UIMin="0.5", UIMax="2.0"))
	float ConeImpactSoundPitch = 1.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Audio")
	TObjectPtr<USoundBase> PlayerHitSound = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Audio", meta=(ClampMin="0.0", ClampMax="2.0", UIMin="0.0", UIMax="1.5"))
	float PlayerHitSoundVolume = 0.90f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Audio", meta=(ClampMin="0.25", ClampMax="3.0", UIMin="0.5", UIMax="2.0"))
	float PlayerHitSoundPitch = 1.0f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Audio")
	TObjectPtr<USoundBase> SoulBoltCastSound = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Audio")
	TObjectPtr<USoundBase> SoulBoltImpactSound = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Audio")
	TObjectPtr<USoundBase> CastInterruptedSound = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Audio")
	TObjectPtr<USoundBase> TeleportSound = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Audio")
	TObjectPtr<USoundBase> CataclysmChannelSound = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Audio")
	TObjectPtr<USoundBase> CataclysmBlastSound = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Audio")
	TObjectPtr<USoundBase> ShacklesPulseSound = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Audio")
	TObjectPtr<USoundBase> ShacklesChargeSound = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Audio", meta=(ClampMin="0.0", ClampMax="2.0", UIMin="0.0", UIMax="1.5"))
	float ShacklesChargeSoundVolume = 0.85f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Encounter|Audio")
	bool bScaleShacklesChargeSoundToInterval = true;

	void GetConeVertices(TArray<FVector>& Vertices) const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Encounter")
	TObjectPtr<class UHealthComponent> Health;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Encounter")
	TObjectPtr<UCombatStatusComponent> StatusComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Encounter")
	TObjectPtr<USkeletalMeshComponent> BossMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Encounter|GrandCataclysm")
	TObjectPtr<UStaticMeshComponent> CataclysmHazeMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Encounter|Voice")
	TObjectPtr<UActorVoiceComponent> VoiceComponent;

private:
	friend class FMageSlice1FoundationTest;
	void BeginNextAttack();
	void BeginWindup();
	void BeginSoulBoltCast();
	void BeginGrandCataclysm();
	void BeginShacklesOfNight();
	void BeginShadowLaserCast();
	void HitPlayer();
	void ResolveSoulBolt();
	void ResolveGrandCataclysm();
	void FireShacklesPulse();
	void EndShacklesOfNight();
	void SpawnShadowLaserEyes();
	AShadowLaserEyeActor* SpawnSingleShadowLaserEye(int32 AnchorIndex, float StartupDelay);
	void UpdateSequentialShadowLasers(float DeltaSeconds);
	bool TryStartPriorityScheduledAbility();
	void UpdateMovementTowardPlayer(float DeltaSeconds);
	void UpdateCataclysmHazeVisuals(bool bVisible, float Progress);
	virtual void ApplyPresentationAssets();
	void ApplyDefaultVoiceAssets();
	void StopAllBossAnimations();
	void StopWindupSound();
	void StartShacklesChargeSound();
	void StopConeImpactPresentation();
	void PlayConeAttackAnimation();
	void PlayLoopingSequenceOrAnimBP(UAnimSequence* Seq);
	void TransitionToRecoveryPlayRate();
	void PlayDeathAnimation();
	FVector ClampToArena(const FVector& Pos, float Z) const;

	UPROPERTY()
	TObjectPtr<APawn> TargetPlayer;
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> ActiveWindupAudio;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> ActiveConeImpactAudio;
	UPROPERTY(Transient) TObjectPtr<UParticleSystemComponent> ActiveConeWindupEffect;
	UPROPERTY(Transient) TObjectPtr<UParticleSystemComponent> ActiveConeImpactEffect;
	FTimerHandle ConeImpactEffectTimer;
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<class UCapsuleComponent> Collision;

	TArray<TWeakObjectPtr<AShacklesRunestoneActor>> ActiveRunestones;
	TArray<TWeakObjectPtr<AShadowLaserEyeActor>> ActiveLaserEyes;
	TWeakObjectPtr<AShadowLaserEyeActor> ActiveSequentialLaser;

	EBossAttackType ActiveAttackType = EBossAttackType::None;
	int32 ConesCompletedSinceSoulBolt = 0;
	int32 TotalConesStarted = 0;
	int32 ShacklesDamageStacks = 0;
	int32 NextAnchorIndex = 0;
	int32 RemainingSequentialLasers = 0;
	int32 SequentialLaserAnchorCursor = 0;

	bool bAttacking = false;
	bool bWindup = false;
	bool bPlayedDeathAnim = false;
	bool bSuspendedForShackles = false;
	bool bPlayingMoveAnim = false;
	bool bPendingConeAfterTeleport = false;
	bool bChasingForCone = false;
	bool bHasPlayedPullVoice = false;

	float PhaseElapsed = 0.0f;
	float CurrentRecoveryDuration = 2.0f;
	float PostTeleportRemaining = 0.0f;
	float ChaseElapsed = 0.0f;
	float EncounterElapsed = 0.0f;
	float NextTeleportTime = 0.0f;
	float NextCataclysmTime = 60.0f;
	float NextShacklesTime = 28.0f;
	float NextShadowLaserTime = 9.0f;
	float NextSoulBoltTime = 0.0f;
	float NextSequentialLaserTimer = 0.0f;
	float ShacklesPulseElapsed = 0.0f;
	float GroundZ = 0.0f;
	FVector PreShacklesGroundLocation = FVector::ZeroVector;
};
