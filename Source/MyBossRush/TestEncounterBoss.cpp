// Copyright Epic Games, Inc. All Rights Reserved.

#include "TestEncounterBoss.h"
#include "ActorVoiceComponent.h"
#include "CombatStatsComponent.h"
#include "CombatStatusComponent.h"
#include "CombatTargetingComponent.h"
#include "DodgeComponent.h"
#include "HealthComponent.h"
#include "ShacklesRunestoneActor.h"
#include "ShadowLaserEyeActor.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "Particles/ParticleSystemComponent.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

ATestEncounterBoss::ATestEncounterBoss()
{
	PrimaryActorTick.bCanEverTick = true;
	Collision = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Collision"));
	Collision->InitCapsuleSize(50.0f, 90.0f);
	Collision->SetCollisionProfileName(TEXT("Pawn"));
	RootComponent = Collision;

	BossMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("BossMesh"));
	BossMesh->SetupAttachment(RootComponent);
	BossMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BossMesh->SetGenerateOverlapEvents(false);
	BossMesh->SetRelativeLocation(MeshRelativeLocation);
	BossMesh->SetRelativeRotation(MeshRelativeRotation);
	BossMesh->SetRelativeScale3D(MeshRelativeScale);

	CataclysmHazeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CataclysmHazeMesh"));
	CataclysmHazeMesh->SetupAttachment(RootComponent);
	CataclysmHazeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CataclysmHazeMesh->SetVisibility(false);
	CataclysmHazeMesh->SetRelativeScale3D(FVector(2.5f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere"));
	if (SphereMesh.Succeeded())
	{
		CataclysmHazeMesh->SetStaticMesh(SphereMesh.Object);
	}

	static ConstructorHelpers::FObjectFinder<USkeletalMesh> SevarogMesh(TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Meshes/Sevarog"));
	if (SevarogMesh.Succeeded())
	{
		BossSkeletalMesh = SevarogMesh.Object;
		BossMesh->SetSkeletalMesh(BossSkeletalMesh);
	}

	Health = CreateDefaultSubobject<UHealthComponent>(TEXT("Health"));
	Health->MaxHealth = 1000.0f;
	Health->CurrentHealth = 1000.0f;

	StatusComponent = CreateDefaultSubobject<UCombatStatusComponent>(TEXT("StatusComponent"));
	VoiceComponent = CreateDefaultSubobject<UActorVoiceComponent>(TEXT("VoiceComponent"));

	RunestoneClass = AShacklesRunestoneActor::StaticClass();
	ShadowLaserEyeClass = AShadowLaserEyeActor::StaticClass();

	// Predetermined arena teleport anchors
	TeleportAnchors = {
		FVector(0.0f, 0.0f, 100.0f),
		FVector(650.0f, 650.0f, 100.0f),
		FVector(650.0f, -650.0f, 100.0f),
		FVector(-650.0f, 650.0f, 100.0f),
		FVector(-650.0f, -650.0f, 100.0f)
	};

	// Two arena corners for Shackles of Night Runestones
	RunestoneCornerLocations = {
		FVector(1050.0f, 1050.0f, 110.0f),
		FVector(1050.0f, -1050.0f, 110.0f)
	};

	// Perimeter eyeball positions for Shadow Laser (Blaze lines)
	ShadowLaserPerimeterAnchors = {
		FVector(1280.0f, 750.0f, 175.0f),
		FVector(1280.0f, -750.0f, 175.0f),
		FVector(-1220.0f, 950.0f, 175.0f),
		FVector(-1220.0f, -950.0f, 175.0f),
		FVector(0.0f, 1280.0f, 175.0f),
		FVector(0.0f, -1280.0f, 175.0f),
		FVector(750.0f, 1280.0f, 175.0f),
		FVector(-750.0f, -1280.0f, 175.0f)
	};
}

void ATestEncounterBoss::BeginPlay()
{
	Super::BeginPlay();
	ApplyPresentationAssets();
}

void ATestEncounterBoss::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CleanupSpawnedEncounterActors();
	StopWindupSound();
	if (VoiceComponent)
	{
		VoiceComponent->StopVoice(0.0f);
	}
	Super::EndPlay(EndPlayReason);
}

void ATestEncounterBoss::CleanupSpawnedEncounterActors()
{
	for (auto& Effect : SpellEffects) if (Effect.Particle.IsValid()) Effect.Particle->DestroyComponent();
	SpellEffects.Reset();
	StopConeImpactPresentation();
	for (const TWeakObjectPtr<AShacklesRunestoneActor>& WeakStone : ActiveRunestones)
	{
		if (AShacklesRunestoneActor* Stone = WeakStone.Get())
		{
			Stone->Destroy();
		}
	}
	ActiveRunestones.Reset();

	for (const TWeakObjectPtr<AShadowLaserEyeActor>& WeakEye : ActiveLaserEyes)
	{
		if (AShadowLaserEyeActor* Eye = WeakEye.Get())
		{
			Eye->Destroy();
		}
	}
	ActiveLaserEyes.Reset();
	ActiveSequentialLaser = nullptr;
	RemainingSequentialLasers = 0;
	NextSequentialLaserTimer = 0.0f;
}

FString ATestEncounterBoss::GetCurrentCastName() const
{
	if (!IsCasting()) return FString();
	switch (ActiveAttackType)
	{
	case EBossAttackType::ConeCleave:
		return TEXT("Cleave");
	case EBossAttackType::SoulBolt:
		return SoulBoltDisplayName.IsEmpty() ? TEXT("Soul Bolt") : SoulBoltDisplayName;
	case EBossAttackType::GrandCataclysm:
		return TEXT("Grand Cataclysm");
	case EBossAttackType::ShacklesOfNight:
		return FString::Printf(TEXT("Shackles of Night (%d Stones)"), GetLivingRunestoneCount());
	case EBossAttackType::ShadowLaser:
		return TEXT("Shadow Laser");
	default:
		return FString();
	}
}

float ATestEncounterBoss::GetCurrentCastDuration() const
{
	switch (ActiveAttackType)
	{
	case EBossAttackType::SoulBolt:
		return FMath::Max(0.01f, SoulBoltCastDuration);
	case EBossAttackType::GrandCataclysm:
		return FMath::Max(0.01f, CataclysmChannelDuration);
	case EBossAttackType::ShacklesOfNight:
		return FMath::Max(0.01f, ShacklesPulseInterval);
	case EBossAttackType::ShadowLaser:
		return FMath::Max(0.01f, ShadowLaserCastDuration);
	case EBossAttackType::ConeCleave:
	default:
		return FMath::Max(0.01f, WindupDuration);
	}
}

float ATestEncounterBoss::GetCurrentCastProgress() const
{
	if (!IsCasting()) return 0.0f;
	if (ActiveAttackType == EBossAttackType::ShacklesOfNight)
	{
		return FMath::Clamp(ShacklesPulseElapsed / FMath::Max(0.01f, ShacklesPulseInterval), 0.0f, 1.0f);
	}
	return FMath::Clamp(PhaseElapsed / GetCurrentCastDuration(), 0.0f, 1.0f);
}

float ATestEncounterBoss::GetCurrentCastRemainingSeconds() const
{
	if (!IsCasting()) return 0.0f;
	if (ActiveAttackType == EBossAttackType::ShacklesOfNight)
	{
		return FMath::Max(0.0f, ShacklesPulseInterval - ShacklesPulseElapsed);
	}
	return FMath::Max(0.0f, GetCurrentCastDuration() - PhaseElapsed);
}

int32 ATestEncounterBoss::GetLivingRunestoneCount() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<AShacklesRunestoneActor>& WeakStone : ActiveRunestones)
	{
		if (const AShacklesRunestoneActor* Stone = WeakStone.Get())
		{
			if (Stone->IsAlive()) ++Count;
		}
	}
	return Count;
}

float ATestEncounterBoss::GetShacklesNextPulseRemaining() const
{
	return bSuspendedForShackles ? FMath::Max(0.0f, ShacklesPulseInterval - ShacklesPulseElapsed) : 0.0f;
}

int32 ATestEncounterBoss::GetActiveLaserCount() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<AShadowLaserEyeActor>& WeakEye : ActiveLaserEyes)
	{
		if (WeakEye.IsValid()) ++Count;
	}
	return Count;
}

bool ATestEncounterBoss::TryInterruptCast()
{
	if (!IsCurrentCastInterruptible())
	{
		return false;
	}

	StopWindupSound();
	StopAllBossAnimations();
	bWindup = false;
	bChasingForCone = false;
	ActiveAttackType = EBossAttackType::None;
	PhaseElapsed = 0.0f;
	CurrentRecoveryDuration = RecoveryDuration;

	if (CastInterruptedSound && GetWorld())
	{
		UGameplayStatics::PlaySoundAtLocation(GetWorld(), CastInterruptedSound, GetActorLocation(), 1.0f, 1.0f);
	}
	if (VoiceComponent)
	{
		VoiceComponent->PlayVoiceCue(BossVoiceCues::Interrupted, true, 0.0f);
	}
	return true;
}

FVector ATestEncounterBoss::ClampToArena(const FVector& Pos, float Z) const
{
	return FVector(
		FMath::Clamp(Pos.X, ArenaBoundsMin.X, ArenaBoundsMax.X),
		FMath::Clamp(Pos.Y, ArenaBoundsMin.Y, ArenaBoundsMax.Y),
		Z);
}

void ATestEncounterBoss::ApplyPresentationAssets()
{
	if (!BossMesh) return;

	if (!BossSkeletalMesh)
	{
		BossSkeletalMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Meshes/Sevarog.Sevarog"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (BossSkeletalMesh && BossMesh->GetSkeletalMeshAsset() != BossSkeletalMesh)
	{
		BossMesh->SetSkeletalMesh(BossSkeletalMesh);
	}
	BossMesh->SetRelativeLocation(MeshRelativeLocation);
	BossMesh->SetRelativeRotation(MeshRelativeRotation);
	BossMesh->SetRelativeScale3D(MeshRelativeScale);

	if (!BossAnimClass)
	{
		BossAnimClass = LoadClass<UAnimInstance>(nullptr, TEXT("/Game/Animations/Boss/ABP_SevarogBoss.ABP_SevarogBoss_C"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (!ConeAttackMontage)
	{
		ConeAttackMontage = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/Animations/Boss/AM_SevarogConeAttack.AM_SevarogConeAttack"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (!IdleAnimation)
	{
		IdleAnimation = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Animations/Idle.Idle"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (!MoveAnimation)
	{
		MoveAnimation = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Animations/Jog_Fwd.Jog_Fwd"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (!ChannelAnimation)
	{
		ChannelAnimation = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Animations/Subjugation.Subjugation"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (!HoverAnimation)
	{
		HoverAnimation = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Animations/Jump_Fall_Loop.Jump_Fall_Loop"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (!DeathAnimation)
	{
		DeathAnimation = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/ParagonSevarog/Characters/Heroes/Sevarog/Animations/Death_front.Death_front"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (!ConeWindupSound)
	{
		ConeWindupSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_Boss_ConeWindup.SFX_Boss_ConeWindup"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (!ConeImpactSound)
	{
		ConeImpactSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_Boss_ConeImpact.SFX_Boss_ConeImpact"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (!PlayerHitSound)
	{
		PlayerHitSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_Boss_PlayerHit.SFX_Boss_PlayerHit"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (!SoulBoltCastSound)
	{
		SoulBoltCastSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_Boss_SoulBoltCast.SFX_Boss_SoulBoltCast"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (!SoulBoltImpactSound)
	{
		SoulBoltImpactSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_Boss_ConeImpact.SFX_Boss_ConeImpact"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (!CastInterruptedSound)
	{
		CastInterruptedSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_Ability_Interrupt.SFX_Ability_Interrupt"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (!TeleportSound)
	{
		TeleportSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_Boss_Teleport.SFX_Boss_Teleport"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (!CataclysmChannelSound)
	{
		CataclysmChannelSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_Boss_CataclysmChannel.SFX_Boss_CataclysmChannel"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (!CataclysmBlastSound)
	{
		CataclysmBlastSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_Boss_CataclysmBlast.SFX_Boss_CataclysmBlast"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (!ShacklesPulseSound)
	{
		ShacklesPulseSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_Boss_ShacklesPulse.SFX_Boss_ShacklesPulse"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (!ShacklesChargeSound)
	{
		ShacklesChargeSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_Boss_ShacklesCharge.SFX_Boss_ShacklesCharge"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	if (CataclysmHazeMesh)
	{
		if (UMaterialInstanceDynamic* MID = CataclysmHazeMesh->CreateAndSetMaterialInstanceDynamic(0))
		{
			MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.42f, 0.06f, 0.72f, 0.35f));
		}
	}

	if (BossAnimClass)
	{
		BossMesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		BossMesh->SetAnimInstanceClass(BossAnimClass);
	}
	else if (IdleAnimation)
	{
		BossMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		BossMesh->PlayAnimation(IdleAnimation, true);
	}

	ApplyDefaultVoiceAssets();
}

void ATestEncounterBoss::ApplyDefaultVoiceAssets()
{
	if (!VoiceComponent) return;

	auto PopulateCue = [this](FName CueName, std::initializer_list<const TCHAR*> AssetPaths, float Volume, int32 Priority, float FadeOutSeconds)
	{
		if (VoiceComponent->HasCueLines(CueName)) return;
		FVoiceCueSet CueSet;
		CueSet.VolumeMultiplier = Volume;
		CueSet.Priority = Priority;
		CueSet.FadeOutPreviousDuration = FadeOutSeconds;
		for (const TCHAR* AssetPath : AssetPaths)
		{
			if (USoundBase* Loaded = LoadObject<USoundBase>(nullptr, AssetPath, nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				CueSet.Lines.Add(Loaded);
			}
		}
		if (!CueSet.Lines.IsEmpty())
		{
			VoiceComponent->EnsureCuePopulated(CueName, CueSet);
		}
	};

	PopulateCue(BossVoiceCues::Pull, {
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_Pull_01.VO_Sevarog_Pull_01"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_Pull_02.VO_Sevarog_Pull_02"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_Pull_03.VO_Sevarog_Pull_03")
	}, 1.0f, 20, 0.05f);

	PopulateCue(BossVoiceCues::ConeCleave, {
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_Grunt_01.VO_Sevarog_Grunt_01"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_Grunt_02.VO_Sevarog_Grunt_02"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_Grunt_03.VO_Sevarog_Grunt_03")
	}, 0.92f, 10, 0.03f);

	PopulateCue(BossVoiceCues::SoulBolt, {
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_SoulBolt_01.VO_Sevarog_SoulBolt_01"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_SoulBolt_02.VO_Sevarog_SoulBolt_02"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_SoulBolt_03.VO_Sevarog_SoulBolt_03")
	}, 1.0f, 20, 0.04f);

	PopulateCue(BossVoiceCues::GrandCataclysm, {
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_Cataclysm_01.VO_Sevarog_Cataclysm_01"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_Cataclysm_02.VO_Sevarog_Cataclysm_02")
	}, 1.08f, 25, 0.05f);

	PopulateCue(BossVoiceCues::ShacklesOfNight, {
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_Shackles_01.VO_Sevarog_Shackles_01"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_Shackles_02.VO_Sevarog_Shackles_02")
	}, 1.05f, 25, 0.05f);

	PopulateCue(BossVoiceCues::ShacklesBroken, {
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_ShacklesBroken_01.VO_Sevarog_ShacklesBroken_01"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_ShacklesBroken_02.VO_Sevarog_ShacklesBroken_02"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_ShacklesBroken_03.VO_Sevarog_ShacklesBroken_03")
	}, 1.05f, 25, 0.04f);

	PopulateCue(BossVoiceCues::ShadowLaser, {
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_ShadowLaser_01.VO_Sevarog_ShadowLaser_01"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_ShadowLaser_02.VO_Sevarog_ShadowLaser_02"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_ShadowLaser_03.VO_Sevarog_ShadowLaser_03")
	}, 1.0f, 20, 0.04f);

	PopulateCue(BossVoiceCues::Interrupted, {
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_Interrupt_01.VO_Sevarog_Interrupt_01"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_Interrupt_02.VO_Sevarog_Interrupt_02"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_Interrupt_03.VO_Sevarog_Interrupt_03")
	}, 1.08f, 20, 0.0f);

	PopulateCue(BossVoiceCues::Death, {
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_Death_01.VO_Sevarog_Death_01")
	}, 1.10f, 100, 0.04f);
}

void ATestEncounterBoss::SpawnSpellEffect(const FSevarogEffectStyle& Style, AActor* At, bool bChannel)
{
	if (!Style.Particle || !IsValid(At) || !GetWorld()) return;
	auto* Effect = bChannel
		? UGameplayStatics::SpawnEmitterAttached(Style.Particle, At->GetRootComponent(), NAME_None,
			Style.Offset, FRotator::ZeroRotator, FVector(FMath::Max(.01f,Style.Scale)), EAttachLocation::KeepRelativeOffset, true)
		: UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), Style.Particle, At->GetActorLocation()+Style.Offset,
			FRotator::ZeroRotator, FVector(FMath::Max(.01f,Style.Scale)), true);
	if (!Effect) return;
	if (bChannel) SpellChannel = Effect;
	else SpellEffects.Add({Effect,GetWorld()->GetTimeSeconds()+FMath::Max(.05f,Style.Lifetime)});
}

void ATestEncounterBoss::StopWindupSound()
{
	if (SpellChannel.IsValid()) SpellChannel->DestroyComponent();
	SpellChannel.Reset();
	if (IsValid(ActiveConeWindupEffect)) ActiveConeWindupEffect->DestroyComponent();
	ActiveConeWindupEffect = nullptr;
	if (ActiveWindupAudio)
	{
		ActiveWindupAudio->Stop();
		ActiveWindupAudio = nullptr;
	}
}

void ATestEncounterBoss::StartShacklesChargeSound()
{
	StopWindupSound();
	if (ShacklesChargeSound && GetWorld() && ShacklesChargeSoundVolume > 0.0f)
	{
		const float RawDuration = ShacklesChargeSound->GetDuration();
		const float Pitch = (bScaleShacklesChargeSoundToInterval && RawDuration > 0.1f && RawDuration < INDEFINITELY_LOOPING_DURATION)
			? FMath::Clamp(RawDuration / FMath::Max(0.5f, ShacklesPulseInterval), 0.25f, 3.0f)
			: 1.0f;
		ActiveWindupAudio = UGameplayStatics::SpawnSoundAttached(
			ShacklesChargeSound, RootComponent, NAME_None, FVector::ZeroVector,
			EAttachLocation::KeepRelativeOffset, true, FMath::Clamp(ShacklesChargeSoundVolume, 0.0f, 2.0f), Pitch);
	}
}

void ATestEncounterBoss::StopConeImpactPresentation()
{
	if (GetWorld()) GetWorld()->GetTimerManager().ClearTimer(ConeImpactEffectTimer);
	if (IsValid(ActiveConeImpactEffect)) ActiveConeImpactEffect->DestroyComponent();
	if (IsValid(ActiveConeImpactAudio)) ActiveConeImpactAudio->Stop();
	ActiveConeImpactEffect = nullptr;
	ActiveConeImpactAudio = nullptr;
}

void ATestEncounterBoss::StopAllBossAnimations()
{
	StopWindupSound();
	bPlayingMoveAnim = false;
	UpdateCataclysmHazeVisuals(false, 0.0f);
	if (!BossMesh) return;
	if (BossAnimClass)
	{
		if (BossMesh->GetAnimationMode() != EAnimationMode::AnimationBlueprint)
		{
			BossMesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
			BossMesh->SetAnimInstanceClass(BossAnimClass);
		}
		if (UAnimInstance* AnimInstance = BossMesh->GetAnimInstance())
		{
			AnimInstance->StopAllMontages(0.0f);
		}
	}
	else if (IdleAnimation)
	{
		BossMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		BossMesh->PlayAnimation(IdleAnimation, true);
	}
}

void ATestEncounterBoss::PlayLoopingSequenceOrAnimBP(UAnimSequence* Seq)
{
	if (!BossMesh || !Seq) return;
	BossMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	BossMesh->PlayAnimation(Seq, true);
}

void ATestEncounterBoss::PlayConeAttackAnimation()
{
	if (!BossMesh || !ConeAttackMontage) return;
	bPlayingMoveAnim = false;
	if (BossAnimClass && BossMesh->GetAnimationMode() != EAnimationMode::AnimationBlueprint)
	{
		BossMesh->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		BossMesh->SetAnimInstanceClass(BossAnimClass);
	}
	if (UAnimInstance* AnimInstance = BossMesh->GetAnimInstance())
	{
		const float Impact = FMath::Clamp(AttackImpactTime, 0.05f, FMath::Max(0.05f, ConeAttackMontage->GetPlayLength()));
		const float WindupRate = Impact / FMath::Max(0.05f, WindupDuration);
		AnimInstance->Montage_Play(ConeAttackMontage, WindupRate);
	}
}

void ATestEncounterBoss::TransitionToRecoveryPlayRate()
{
	if (!BossMesh || !ConeAttackMontage) return;
	if (UAnimInstance* AnimInstance = BossMesh->GetAnimInstance())
	{
		if (AnimInstance->Montage_IsPlaying(ConeAttackMontage))
		{
			const float RemainingClip = FMath::Max(0.05f, ConeAttackMontage->GetPlayLength() - AnimInstance->Montage_GetPosition(ConeAttackMontage));
			const float DesiredRate = FMath::Max(MinRecoveryPlayRate, RemainingClip / FMath::Max(0.2f, RecoveryDuration * 0.9f));
			AnimInstance->Montage_SetPlayRate(ConeAttackMontage, DesiredRate);
		}
	}
}

void ATestEncounterBoss::PlayDeathAnimation()
{
	if (bPlayedDeathAnim) return;
	bPlayedDeathAnim = true;
	StopWindupSound();
	UpdateCataclysmHazeVisuals(false, 0.0f);
	CleanupSpawnedEncounterActors();
	if (VoiceComponent)
	{
		VoiceComponent->PlayVoiceCue(BossVoiceCues::Death, true, 0.04f);
	}
	if (!BossMesh) return;
	if (UAnimInstance* AnimInstance = BossMesh->GetAnimInstance())
	{
		AnimInstance->StopAllMontages(0.0f);
	}
	if (DeathAnimation)
	{
		BossMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		BossMesh->PlayAnimation(DeathAnimation, false);
	}
}

void ATestEncounterBoss::UpdateCataclysmHazeVisuals(bool bVisible, float Progress)
{
	if (CataclysmHazeMesh)
	{
		CataclysmHazeMesh->SetVisibility(bVisible);
		if (bVisible)
		{
			// Coalescing purple haze grows denser and pulses inward toward detonation
			const float Pulse = 1.0f + 0.14f * FMath::Sin(Progress * 28.0f);
			const float Scale = FMath::Lerp(1.6f, 4.4f, Progress) * Pulse;
			CataclysmHazeMesh->SetRelativeScale3D(FVector(Scale));
		}
	}

	if (bVisible && GetWorld())
	{
		const FVector Center = GetActorLocation() + FVector(0.0f, 0.0f, 40.0f);
		const float OuterRadius = FMath::Lerp(520.0f, 160.0f, Progress);
		const FColor HazeColor = FMath::Lerp(FLinearColor(0.55f, 0.12f, 0.95f), FLinearColor(0.95f, 0.25f, 1.0f), Progress).ToFColor(true);
		for (int32 i = 0; i < 8; ++i)
		{
			const float Angle = Progress * 6.0f + (TWO_PI * i / 8.0f);
			const FVector Edge = Center + FVector(FMath::Cos(Angle) * OuterRadius, FMath::Sin(Angle) * OuterRadius, FMath::Sin(Angle * 2.0f) * 70.0f);
			DrawDebugLine(GetWorld(), Edge, Center, HazeColor, false, -1.0f, 0, 5.0f);
		}
	}
}

void ATestEncounterBoss::ResetEncounter(APawn* Player)
{
	TargetPlayer = Player;
	Health->ResetHealth();
	if (StatusComponent) StatusComponent->ClearAllStatuses();
	CleanupSpawnedEncounterActors();

	ConesCompletedSinceSoulBolt = 0;
	TotalConesStarted = 0;
	ShacklesDamageStacks = 0;
	bSuspendedForShackles = false;
	bPendingConeAfterTeleport = false;
	bChasingForCone = false;
	PostTeleportRemaining = 0.0f;
	ChaseElapsed = 0.0f;
	CurrentRecoveryDuration = RecoveryDuration;
	EncounterElapsed = 0.0f;
	NextTeleportTime = bTeleportBeforeFirstCone ? 0.0f : FMath::Max(0.0f, TeleportCooldown * 0.5f);
	NextCataclysmTime = FirstCataclysmDelay;
	NextShacklesTime = FirstShacklesDelay;
	NextShadowLaserTime = FirstShadowLaserDelay;
	NextSoulBoltTime = 0.0f;
	RemainingSequentialLasers = 0;
	NextSequentialLaserTimer = 0.0f;
	ActiveSequentialLaser = nullptr;
	ShacklesPulseElapsed = 0.0f;
	ActiveAttackType = EBossAttackType::None;
	bPlayedDeathAnim = false;
	bHasPlayedPullVoice = false;
	if (VoiceComponent)
	{
		VoiceComponent->ResetVoiceState(true, false);
	}

	SetEncounterActive(false);
	ApplyPresentationAssets();
	StopAllBossAnimations();

	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(EncounterGround), false, this);
	Params.AddIgnoredActor(Player);
	const FVector Origin = GetActorLocation();
	GroundZ = Origin.Z - Collision->GetScaledCapsuleHalfHeight() + 3.0f;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Origin + FVector(0, 0, 100), Origin - FVector(0, 0, 1000), ECC_Visibility, Params))
	{
		GroundZ = Hit.ImpactPoint.Z + 3.0f;
		SetActorLocation(FVector(Origin.X, Origin.Y, Hit.ImpactPoint.Z + Collision->GetScaledCapsuleHalfHeight()));
	}
	PreShacklesGroundLocation = GetActorLocation();
}

void ATestEncounterBoss::SetEncounterActive(bool bActive)
{
	const bool bWasAttacking = bAttacking;
	bAttacking = bActive && !Health->IsDead();
	bWindup = false;
	bPendingConeAfterTeleport = false;
	bChasingForCone = false;
	PostTeleportRemaining = 0.0f;
	ChaseElapsed = 0.0f;
	CurrentRecoveryDuration = RecoveryDuration;
	ActiveAttackType = EBossAttackType::None;
	PhaseElapsed = 0.0f;
	if (bAttacking)
	{
		if (!bWasAttacking && !bHasPlayedPullVoice)
		{
			bHasPlayedPullVoice = true;
			if (VoiceComponent)
			{
				VoiceComponent->PlayVoiceCue(BossVoiceCues::Pull);
			}
		}
		BeginNextAttack();
	}
	else
	{
		CleanupSpawnedEncounterActors();
		if (bSuspendedForShackles)
		{
			bSuspendedForShackles = false;
			SetActorLocation(PreShacklesGroundLocation);
		}
		if (!Health->IsDead())
		{
			StopAllBossAnimations();
		}
		else
		{
			StopWindupSound();
		}
	}
}

void ATestEncounterBoss::TeleportForConeAttack(bool bForceNearPlayer)
{
	if (!IsValid(TargetPlayer)) return;

	NextTeleportTime = EncounterElapsed + FMath::Max(0.0f, TeleportCooldown);
	const float GroundActorZ = GroundZ + Collision->GetScaledCapsuleHalfHeight() - 3.0f;
	FVector Dest = GetActorLocation();
	const bool bUseNearPlayer = bForceNearPlayer || TeleportAnchors.Num() == 0 || FMath::FRand() <= TeleportNearPlayerChance;

	if (bUseNearPlayer)
	{
		const float Angle = FMath::FRandRange(0.0f, TWO_PI);
		const FVector Offset(FMath::Cos(Angle) * TeleportNearPlayerDistance, FMath::Sin(Angle) * TeleportNearPlayerDistance, 0.0f);
		Dest = ClampToArena(TargetPlayer->GetActorLocation() + Offset, GroundActorZ);
	}
	else
	{
		const FVector Anchor = TeleportAnchors[NextAnchorIndex % TeleportAnchors.Num()];
		++NextAnchorIndex;
		Dest = ClampToArena(Anchor, GroundActorZ);
	}

	SetActorLocation(Dest, false, nullptr, ETeleportType::TeleportPhysics);
	const FVector ToPlayer = TargetPlayer->GetActorLocation() - Dest;
	SetActorRotation(FRotator(0.0f, ToPlayer.Rotation().Yaw, 0.0f));

	if (TeleportSound && GetWorld())
	{
		UGameplayStatics::PlaySoundAtLocation(GetWorld(), TeleportSound, Dest, 0.90f, 1.0f);
	}
}

void ATestEncounterBoss::TriggerGrandCataclysm()
{
	if (Health->IsDead() || bSuspendedForShackles) return;
	bAttacking = true;
	BeginGrandCataclysm();
}

void ATestEncounterBoss::TriggerShacklesOfNight()
{
	if (Health->IsDead() || bSuspendedForShackles) return;
	bAttacking = true;
	BeginShacklesOfNight();
}

void ATestEncounterBoss::TriggerShadowLaser()
{
	if (Health->IsDead() || bSuspendedForShackles) return;
	bAttacking = true;
	BeginShadowLaserCast();
}

bool ATestEncounterBoss::TryStartPriorityScheduledAbility()
{
	if (bSuspendedForShackles) return false;

	// Priority 1: Grand Cataclysm every ~60s (soft enrage / defensive CD check)
	if (bEnableGrandCataclysm && EncounterElapsed >= NextCataclysmTime)
	{
		bChasingForCone = false;
		BeginGrandCataclysm();
		return true;
	}

	// Priority 2: Shackles of Night (boss ascends + 2 Runestones; optionally defers until active lasers finish)
	const bool bBlockedByLasers = bDeferShacklesWhileLasersActive && IsLaserSequenceActive();
	if (bEnableShacklesOfNight && !bBlockedByLasers && EncounterElapsed >= NextShacklesTime)
	{
		bChasingForCone = false;
		BeginShacklesOfNight();
		return true;
	}

	// Priority 3: Shadow Laser (spawns Blaze-line Eyeballs sequentially, then resumes normal abilities concurrently)
	if (bEnableShadowLaser && EncounterElapsed >= NextShadowLaserTime && !IsLaserSequenceActive())
	{
		bChasingForCone = false;
		BeginShadowLaserCast();
		return true;
	}

	// Priority 4: Interruptible Soul Bolt after configured Cone attacks
	if (bEnableSoulBoltCast && EncounterElapsed >= NextSoulBoltTime && ConesCompletedSinceSoulBolt >= FMath::Max(1, ConeAttacksBeforeSoulBolt))
	{
		bChasingForCone = false;
		BeginSoulBoltCast();
		return true;
	}

	return false;
}

void ATestEncounterBoss::BeginNextAttack()
{
	if (bSuspendedForShackles) return;

	if (TryStartPriorityScheduledAbility())
	{
		return;
	}

	// Default: Cone Cleave — either teleport (when teleport is off cooldown) OR chase on foot into ConeEngageDistance
	const bool bTeleportReady = bEnableTeleportForCone
		&& (TotalConesStarted > 0 || bTeleportBeforeFirstCone)
		&& (EncounterElapsed >= NextTeleportTime);
	if (bTeleportReady)
	{
		bChasingForCone = false;
		TeleportForConeAttack(false);
		if (PostTeleportConeDelay > KINDA_SMALL_NUMBER)
		{
			bPendingConeAfterTeleport = true;
			PostTeleportRemaining = PostTeleportConeDelay;
			bWindup = false;
			ActiveAttackType = EBossAttackType::None;
			PhaseElapsed = 0.0f;
			return;
		}
		BeginWindup();
		return;
	}

	if (bEnableMovement && MoveSpeed > 0.0f && IsValid(TargetPlayer))
	{
		const float DistToPlayer = FVector::Dist2D(GetActorLocation(), TargetPlayer->GetActorLocation());
		if (DistToPlayer > ConeEngageDistance)
		{
			bChasingForCone = true;
			ChaseElapsed = 0.0f;
			bWindup = false;
			ActiveAttackType = EBossAttackType::None;
			PhaseElapsed = 0.0f;
			return;
		}
	}

	bChasingForCone = false;
	BeginWindup();
}

void ATestEncounterBoss::BeginWindup()
{
	if (!IsValid(TargetPlayer)) return;
	const FVector Direction = TargetPlayer->GetActorLocation() - GetActorLocation();
	SetActorRotation(FRotator(0.0f, Direction.Rotation().Yaw, 0.0f));
	ActiveAttackType = EBossAttackType::ConeCleave;
	bWindup = true;
	PhaseElapsed = 0.0f;
	++TotalConesStarted;
	PlayConeAttackAnimation();
	StopWindupSound();
	if (ConeWindupEffect)
	{
		ActiveConeWindupEffect = UGameplayStatics::SpawnEmitterAttached(ConeWindupEffect, RootComponent, NAME_None,
			ConeWindupEffectOffset, ConeWindupEffectRotation, FVector(FMath::Max(.01f, ConeWindupEffectScale)),
			EAttachLocation::KeepRelativeOffset, true);
	}
	if (ConeWindupSound && GetWorld())
	{
		const float DurationScale = bScaleWindupSoundToDuration
			? FMath::Clamp(WindupSoundReferenceDuration / FMath::Max(0.1f, WindupDuration), 0.4f, 2.5f)
			: 1.0f;
		const float FinalPitch = FMath::Clamp(ConeWindupSoundPitch * DurationScale, 0.25f, 3.0f);
		ActiveWindupAudio = UGameplayStatics::SpawnSoundAttached(
			ConeWindupSound, RootComponent, NAME_None, FVector::ZeroVector,
			EAttachLocation::KeepRelativeOffset, true, ConeWindupSoundVolume, FinalPitch);
	}
	if (VoiceComponent)
	{
		VoiceComponent->PlayVoiceCue(BossVoiceCues::ConeCleave);
	}
}

void ATestEncounterBoss::BeginSoulBoltCast()
{
	if (!IsValid(TargetPlayer)) return;
	NextSoulBoltTime = EncounterElapsed + FMath::Max(1.0f, SoulBoltCooldown);
	const FVector Direction = TargetPlayer->GetActorLocation() - GetActorLocation();
	SetActorRotation(FRotator(0.0f, Direction.Rotation().Yaw, 0.0f));
	ActiveAttackType = EBossAttackType::SoulBolt;
	bWindup = true;
	PhaseElapsed = 0.0f;
	ConesCompletedSinceSoulBolt = 0;
	bPlayingMoveAnim = false;
	if (ChannelAnimation) PlayLoopingSequenceOrAnimBP(ChannelAnimation);
	StopWindupSound();
	SpawnSpellEffect(SoulCastEffect, this, true);
	if (SoulBoltCastSound && GetWorld())
	{
		const float DurationScale = bScaleWindupSoundToDuration
			? FMath::Clamp(SoulBoltCastSound->GetDuration() / FMath::Max(0.2f, SoulBoltCastDuration), 0.1f, 4.f)
			: 1.0f;
		ActiveWindupAudio = UGameplayStatics::SpawnSoundAttached(
			SoulBoltCastSound, RootComponent, NAME_None, FVector::ZeroVector,
			EAttachLocation::KeepRelativeOffset, true, ConeWindupSoundVolume, DurationScale);
	}
	if (VoiceComponent)
	{
		VoiceComponent->PlayVoiceCue(BossVoiceCues::SoulBolt);
	}
}

void ATestEncounterBoss::BeginGrandCataclysm()
{
	NextCataclysmTime = EncounterElapsed + FMath::Max(5.0f, CataclysmCooldown);
	ActiveAttackType = EBossAttackType::GrandCataclysm;
	bWindup = true;
	PhaseElapsed = 0.0f;
	bPlayingMoveAnim = false;
	if (ChannelAnimation) PlayLoopingSequenceOrAnimBP(ChannelAnimation);
	StopWindupSound();
	UpdateCataclysmHazeVisuals(true, 0.0f);
	SpawnSpellEffect(CataclysmChannelEffect, this, true);
	if (CataclysmChannelSound && GetWorld())
	{
		const float Pitch = FMath::Clamp(CataclysmChannelSound->GetDuration() / FMath::Max(0.5f, CataclysmChannelDuration), 0.1f, 4.f);
		ActiveWindupAudio = UGameplayStatics::SpawnSoundAttached(
			CataclysmChannelSound, RootComponent, NAME_None, FVector::ZeroVector,
			EAttachLocation::KeepRelativeOffset, true, 0.95f, Pitch);
	}
	if (VoiceComponent)
	{
		VoiceComponent->PlayVoiceCue(BossVoiceCues::GrandCataclysm);
	}
}

void ATestEncounterBoss::BeginShacklesOfNight()
{
	NextShacklesTime = EncounterElapsed + FMath::Max(10.0f, ShacklesCooldown);
	ActiveAttackType = EBossAttackType::ShacklesOfNight;
	bWindup = true;
	bSuspendedForShackles = true;
	PhaseElapsed = 0.0f;
	ShacklesPulseElapsed = 0.0f;
	bPlayingMoveAnim = false;
	StopWindupSound();

	PreShacklesGroundLocation = GetActorLocation();
	const FVector HoverBase = IsValid(TargetPlayer) ? TargetPlayer->GetActorLocation() : PreShacklesGroundLocation;
	const FVector HoverLoc = ClampToArena(HoverBase, GroundZ + ShacklesHoverHeight);
	SetActorLocation(HoverLoc, false, nullptr, ETeleportType::TeleportPhysics);
	if (HoverAnimation) PlayLoopingSequenceOrAnimBP(HoverAnimation);
	StartShacklesChargeSound();
	if (TeleportSound && GetWorld())
	{
		UGameplayStatics::PlaySoundAtLocation(GetWorld(), TeleportSound, HoverLoc, 0.95f, 0.80f);
	}
	if (VoiceComponent)
	{
		VoiceComponent->PlayVoiceCue(BossVoiceCues::ShacklesOfNight);
	}

	// Spawn 2 corner Runestones
	ActiveRunestones.Reset();
	UClass* StoneSpawnClass = RunestoneClass ? RunestoneClass.Get() : AShacklesRunestoneActor::StaticClass();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const float StoneZ = GroundZ + 107.0f;

	TArray<FVector> SpawnPoints = RunestoneCornerLocations;
	if (SpawnPoints.Num() < 2)
	{
		SpawnPoints = { FVector(1050.0f, 1050.0f, StoneZ), FVector(1050.0f, -1050.0f, StoneZ) };
	}

	AShacklesRunestoneActor* ClosestStone = nullptr;
	float BestDistSq = FLT_MAX;
	for (int32 i = 0; i < 2; ++i)
	{
		const FVector Loc = ClampToArena(SpawnPoints[i], StoneZ);
		if (AShacklesRunestoneActor* Stone = GetWorld()->SpawnActor<AShacklesRunestoneActor>(StoneSpawnClass, Loc, FRotator::ZeroRotator, Params))
		{
			Stone->InitializeRunestone(this, RunestoneMaxHealth);
			ActiveRunestones.Add(Stone);
			if (IsValid(TargetPlayer))
			{
				const float DistSq = FVector::DistSquared2D(TargetPlayer->GetActorLocation(), Loc);
				if (DistSq < BestDistSq)
				{
					BestDistSq = DistSq;
					ClosestStone = Stone;
				}
			}
		}
	}

	// Auto-switch player's target to the nearest living Runestone so they can immediately cleave it down
	if (IsValid(TargetPlayer) && IsValid(ClosestStone))
	{
		if (UCombatTargetingComponent* Targeting = TargetPlayer->FindComponentByClass<UCombatTargetingComponent>())
		{
			Targeting->SetTarget(ClosestStone);
		}
	}
}

void ATestEncounterBoss::FireShacklesPulse()
{
	SpawnSpellEffect(ShacklesPulseEffect, this);
	++ShacklesDamageStacks;

	if (StatusComponent)
	{
		FActiveCombatStatus StackBuff;
		StackBuff.StatusId = TEXT("ShacklesPower");
		StackBuff.DisplayName = FText::FromString(FString::Printf(TEXT("Shackles +%d%% DMG"), FMath::RoundToInt(ShacklesDamageStacks * ShacklesDamageBonusPerStackPercent)));
		StackBuff.bIsDebuff = false;
		StackBuff.Duration = 9999.0f;
		StackBuff.Stacks = ShacklesDamageStacks;
		StackBuff.BadgeColor = FLinearColor(0.55f, 0.14f, 0.85f, 1.0f);
		StatusComponent->ApplyOrRefreshStatus(StackBuff);
	}

	if (ShacklesPulseSound && GetWorld())
	{
		UGameplayStatics::PlaySoundAtLocation(GetWorld(), ShacklesPulseSound, GetActorLocation(), 1.0f, 1.0f);
	}
	if (bSuspendedForShackles && !Health->IsDead())
	{
		StartShacklesChargeSound();
	}

	if (!IsValid(TargetPlayer)) return;
	if (UHealthComponent* PlayerHealth = TargetPlayer->FindComponentByClass<UHealthComponent>())
	{
		if (!PlayerHealth->IsDead())
		{
			float FinalDamage = ShacklesPulseDamage * GetBossDamageMultiplier();
			if (const UCombatStatusComponent* Statuses = TargetPlayer->FindComponentByClass<UCombatStatusComponent>())
			{
				FinalDamage *= Statuses->GetDamageTakenMultiplier();
			}
			PlayerHealth->ApplyDamage(FinalDamage);
		}
	}
}

void ATestEncounterBoss::NotifyRunestoneDestroyed(AShacklesRunestoneActor* DestroyedStone)
{
	AShacklesRunestoneActor* RemainingStone = nullptr;
	for (const TWeakObjectPtr<AShacklesRunestoneActor>& WeakStone : ActiveRunestones)
	{
		AShacklesRunestoneActor* Candidate = WeakStone.Get();
		if (IsValid(Candidate) && Candidate != DestroyedStone && Candidate->IsAlive())
		{
			RemainingStone = Candidate;
			break;
		}
	}

	if (RemainingStone)
	{
		if (IsValid(TargetPlayer))
		{
			if (UCombatTargetingComponent* Targeting = TargetPlayer->FindComponentByClass<UCombatTargetingComponent>())
			{
				Targeting->SetTarget(RemainingStone);
			}
		}
	}
	else if (bSuspendedForShackles)
	{
		EndShacklesOfNight();
	}
}

void ATestEncounterBoss::EndShacklesOfNight()
{
	bSuspendedForShackles = false;
	bWindup = false;
	bChasingForCone = false;
	ActiveAttackType = EBossAttackType::None;
	PhaseElapsed = 0.0f;
	CurrentRecoveryDuration = RecoveryDuration;
	ShacklesPulseElapsed = 0.0f;
	// Count Shackles cooldown from when the stones actually die so long phases never repeat back-to-back
	NextShacklesTime = EncounterElapsed + FMath::Max(10.0f, ShacklesCooldown);
	ActiveRunestones.Reset();

	const float GroundActorZ = GroundZ + Collision->GetScaledCapsuleHalfHeight() - 3.0f;
	const FVector LandPos = ClampToArena(PreShacklesGroundLocation, GroundActorZ);
	SetActorLocation(LandPos, false, nullptr, ETeleportType::TeleportPhysics);
	StopAllBossAnimations();

	if (TeleportSound && GetWorld())
	{
		UGameplayStatics::PlaySoundAtLocation(GetWorld(), TeleportSound, LandPos, 0.90f, 0.90f);
	}
	if (VoiceComponent)
	{
		VoiceComponent->PlayVoiceCue(BossVoiceCues::ShacklesBroken, true, 0.04f);
	}

	if (IsValid(TargetPlayer))
	{
		if (UCombatTargetingComponent* Targeting = TargetPlayer->FindComponentByClass<UCombatTargetingComponent>())
		{
			Targeting->SetTarget(this);
		}
	}
}

void ATestEncounterBoss::BeginShadowLaserCast()
{
	NextShadowLaserTime = EncounterElapsed + FMath::Max(5.0f, ShadowLaserCooldown);
	ActiveAttackType = EBossAttackType::ShadowLaser;
	bWindup = true;
	PhaseElapsed = 0.0f;
	bPlayingMoveAnim = false;
	if (ChannelAnimation) PlayLoopingSequenceOrAnimBP(ChannelAnimation);
	StopWindupSound();
	if (TeleportSound && GetWorld())
	{
		UGameplayStatics::PlaySoundAtLocation(GetWorld(), TeleportSound, GetActorLocation(), 0.85f, 1.35f);
	}
	if (VoiceComponent)
	{
		VoiceComponent->PlayVoiceCue(BossVoiceCues::ShadowLaser);
	}
}

AShadowLaserEyeActor* ATestEncounterBoss::SpawnSingleShadowLaserEye(int32 AnchorIndex, float StartupDelay)
{
	if (!GetWorld()) return nullptr;

	ActiveLaserEyes.RemoveAll([](const TWeakObjectPtr<AShadowLaserEyeActor>& Item) { return !Item.IsValid(); });

	UClass* EyeClass = ShadowLaserEyeClass ? ShadowLaserEyeClass.Get() : AShadowLaserEyeActor::StaticClass();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	TArray<FVector> Anchors = ShadowLaserPerimeterAnchors;
	if (Anchors.Num() == 0)
	{
		Anchors = {
			FVector(1280.0f, 750.0f, 175.0f),
			FVector(1280.0f, -750.0f, 175.0f),
			FVector(-1220.0f, 950.0f, 175.0f),
			FVector(-1220.0f, -950.0f, 175.0f)
		};
	}

	const int32 SafeIndex = ((AnchorIndex % Anchors.Num()) + Anchors.Num()) % Anchors.Num();
	const FVector SpawnPos = Anchors[SafeIndex];
	if (AShadowLaserEyeActor* Eye = GetWorld()->SpawnActor<AShadowLaserEyeActor>(EyeClass, SpawnPos, FRotator::ZeroRotator, Params))
	{
		Eye->InitializeLaser(
			this,
			TargetPlayer.Get(),
			StartupDelay,
			ShadowLaserTrackDuration,
			ShadowLaserFireDelay,
			ShadowLaserDamage,
			ShadowLaserBeamHalfWidth,
			GroundZ);
		ActiveLaserEyes.Add(Eye);
		return Eye;
	}
	return nullptr;
}

void ATestEncounterBoss::SpawnShadowLaserEyes()
{
	if (!GetWorld()) return;

	const int32 NumBeams = FMath::Max(1, ShadowLaserCount);
	const int32 AnchorCount = FMath::Max(1, ShadowLaserPerimeterAnchors.Num());
	SequentialLaserAnchorCursor = FMath::RandRange(0, AnchorCount - 1);

	if (bShadowLaserSequential)
	{
		// Spawn beam #1 immediately; Tick() spawns beams #2..N sequentially after each fires + ShadowLaserDelayBetweenBeams
		ActiveSequentialLaser = SpawnSingleShadowLaserEye(SequentialLaserAnchorCursor, 0.0f);
		++SequentialLaserAnchorCursor;
		RemainingSequentialLasers = FMath::Max(0, NumBeams - 1);
		NextSequentialLaserTimer = 0.0f;
	}
	else
	{
		RemainingSequentialLasers = 0;
		ActiveSequentialLaser = nullptr;
		NextSequentialLaserTimer = 0.0f;
		for (int32 i = 0; i < NumBeams; ++i)
		{
			SpawnSingleShadowLaserEye(SequentialLaserAnchorCursor + i, ShadowLaserStagger * static_cast<float>(i));
		}
		NextShadowLaserTime = EncounterElapsed + FMath::Max(5.0f, ShadowLaserCooldown);
	}
}

void ATestEncounterBoss::UpdateSequentialShadowLasers(float DeltaSeconds)
{
	ActiveLaserEyes.RemoveAll([](const TWeakObjectPtr<AShadowLaserEyeActor>& Item) { return !Item.IsValid(); });

	if (RemainingSequentialLasers <= 0)
	{
		if (ActiveSequentialLaser.IsValid() && ActiveSequentialLaser->HasFired())
		{
			// Schedule cooldown after the final beam fires so waves never overlap
			NextShadowLaserTime = EncounterElapsed + FMath::Max(5.0f, ShadowLaserCooldown);
			ActiveSequentialLaser = nullptr;
		}
		return;
	}

	// Wait until the current beam has fired (or been destroyed) before starting the inter-beam delay
	AShadowLaserEyeActor* CurrentEye = ActiveSequentialLaser.Get();
	if (IsValid(CurrentEye) && !CurrentEye->HasFired())
	{
		return;
	}

	if (IsValid(CurrentEye) && CurrentEye->HasFired())
	{
		// Detach tracking of the fired beam and begin the clean delay before spawning the next beam
		ActiveSequentialLaser = nullptr;
		NextSequentialLaserTimer = FMath::Max(0.0f, ShadowLaserDelayBetweenBeams);
	}

	NextSequentialLaserTimer -= DeltaSeconds;
	if (NextSequentialLaserTimer <= 0.0f)
	{
		ActiveSequentialLaser = SpawnSingleShadowLaserEye(SequentialLaserAnchorCursor, 0.0f);
		++SequentialLaserAnchorCursor;
		--RemainingSequentialLasers;
		if (RemainingSequentialLasers <= 0)
		{
			NextShadowLaserTime = EncounterElapsed + FMath::Max(5.0f, ShadowLaserCooldown);
		}
	}
}

void ATestEncounterBoss::GetConeVertices(TArray<FVector>& Vertices) const
{
	Vertices.Reset();
	const FVector Origin(GetActorLocation().X, GetActorLocation().Y, GroundZ);
	Vertices.Add(Origin);
	for (int32 Index = 0; Index <= 32; ++Index)
	{
		const float Angle = GetActorRotation().Yaw - ConeAngle * 0.5f + (ConeAngle * Index / 32.0f);
		Vertices.Add(Origin + FRotator(0.0f, Angle, 0.0f).Vector() * ConeRange);
	}
}

bool ATestEncounterBoss::IsInsideCone(const FVector& WorldPosition) const
{
	FVector Offset = WorldPosition - GetActorLocation();
	Offset.Z = 0.0f;
	return Offset.SizeSquared() <= FMath::Square(ConeRange) &&
		(Offset.IsNearlyZero() || FVector::DotProduct(Offset.GetSafeNormal(), GetActorForwardVector()) + KINDA_SMALL_NUMBER >= FMath::Cos(FMath::DegreesToRadians(ConeAngle * 0.5f)));
}

void ATestEncounterBoss::HitPlayer()
{
	StopWindupSound();
	StopConeImpactPresentation();
	if (ConeImpactEffect && GetWorld())
	{
		const FTransform GroundTransform(GetActorRotation(), FVector(GetActorLocation().X, GetActorLocation().Y, GroundZ));
		ActiveConeImpactEffect = UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), ConeImpactEffect,
			GroundTransform.TransformPosition(ConeImpactEffectOffset),
			(GetActorQuat() * ConeImpactEffectRotation.Quaternion()).Rotator(), FVector(FMath::Max(.01f, ConeImpactEffectScale)), true);
		GetWorld()->GetTimerManager().SetTimer(ConeImpactEffectTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			if (IsValid(ActiveConeImpactEffect)) ActiveConeImpactEffect->DestroyComponent();
			ActiveConeImpactEffect = nullptr;
		}), FMath::Max(.01f, ConeImpactEffectDuration), false);
	}
	if (ConeImpactSound && GetWorld())
	{
		ActiveConeImpactAudio = UGameplayStatics::SpawnSoundAtLocation(GetWorld(), ConeImpactSound, GetActorLocation(), FRotator::ZeroRotator,
			ConeImpactSoundVolume, FMath::Clamp(ConeImpactSoundPitch, 0.25f, 3.0f));
	}
	if (!IsValid(TargetPlayer)) return;
	auto* PlayerHealth = TargetPlayer->FindComponentByClass<UHealthComponent>();
	const auto* Dodge = TargetPlayer->FindComponentByClass<UDodgeComponent>();
	if (!PlayerHealth || PlayerHealth->IsDead() || (Dodge && Dodge->IsInvulnerable())) return;
	if (IsInsideCone(TargetPlayer->GetActorLocation()))
	{
		float FinalDamage = ConeDamage * GetBossDamageMultiplier();
		if (const UCombatStatsComponent* Stats = TargetPlayer->FindComponentByClass<UCombatStatsComponent>())
		{
			FinalDamage *= Stats->GetPhysicalDamageMultiplier();
		}
		if (const UCombatStatusComponent* Statuses = TargetPlayer->FindComponentByClass<UCombatStatusComponent>())
		{
			FinalDamage *= Statuses->GetDamageTakenMultiplier();
		}
		PlayerHealth->ApplyDamage(FinalDamage);
		if (PlayerHitSound && GetWorld())
		{
			UGameplayStatics::PlaySoundAtLocation(GetWorld(), PlayerHitSound, TargetPlayer->GetActorLocation(), PlayerHitSoundVolume, FMath::Clamp(PlayerHitSoundPitch, 0.25f, 3.0f));
		}
	}
}

void ATestEncounterBoss::ResolveSoulBolt()
{
	StopWindupSound();
	if (IsValid(TargetPlayer)) SpawnSpellEffect(SoulImpactEffect, TargetPlayer);
	if (SoulBoltImpactSound && GetWorld())
	{
		UGameplayStatics::PlaySoundAtLocation(GetWorld(), SoulBoltImpactSound, GetActorLocation(), ConeImpactSoundVolume, 1.15f);
	}
	if (!IsValid(TargetPlayer)) return;
	auto* PlayerHealth = TargetPlayer->FindComponentByClass<UHealthComponent>();
	const auto* Dodge = TargetPlayer->FindComponentByClass<UDodgeComponent>();
	if (!PlayerHealth || PlayerHealth->IsDead() || (Dodge && Dodge->IsInvulnerable())) return;

	float FinalDamage = SoulBoltDamage * GetBossDamageMultiplier();
	if (const UCombatStatusComponent* Statuses = TargetPlayer->FindComponentByClass<UCombatStatusComponent>())
	{
		FinalDamage *= Statuses->GetDamageTakenMultiplier();
	}
	PlayerHealth->ApplyDamage(FinalDamage);
	if (PlayerHitSound && GetWorld())
	{
		UGameplayStatics::PlaySoundAtLocation(GetWorld(), PlayerHitSound, TargetPlayer->GetActorLocation(), PlayerHitSoundVolume, 1.1f);
	}
}

void ATestEncounterBoss::ResolveGrandCataclysm()
{
	StopWindupSound();
	UpdateCataclysmHazeVisuals(false, 0.0f);
	SpawnSpellEffect(CataclysmBlastEffect, this);
	if (CataclysmBlastSound && GetWorld())
	{
		UGameplayStatics::PlaySoundAtLocation(GetWorld(), CataclysmBlastSound, GetActorLocation(), 1.0f, 1.0f);
	}
	if (!IsValid(TargetPlayer)) return;
	UHealthComponent* PlayerHealth = TargetPlayer->FindComponentByClass<UHealthComponent>();
	if (!PlayerHealth || PlayerHealth->IsDead()) return;

	if (!bCataclysmUnavoidable)
	{
		const UDodgeComponent* Dodge = TargetPlayer->FindComponentByClass<UDodgeComponent>();
		if (Dodge && Dodge->IsInvulnerable()) return;
		if (CataclysmBlastRadius > 0.0f && FVector::Dist2D(GetActorLocation(), TargetPlayer->GetActorLocation()) > CataclysmBlastRadius)
		{
			return;
		}
	}

	float FinalDamage = CataclysmDamage * GetBossDamageMultiplier();
	if (const UCombatStatusComponent* Statuses = TargetPlayer->FindComponentByClass<UCombatStatusComponent>())
	{
		FinalDamage *= Statuses->GetDamageTakenMultiplier();
	}
	PlayerHealth->ApplyDamage(FinalDamage);
	if (PlayerHitSound && GetWorld())
	{
		UGameplayStatics::PlaySoundAtLocation(GetWorld(), PlayerHitSound, TargetPlayer->GetActorLocation(), PlayerHitSoundVolume, 0.85f);
	}
}

void ATestEncounterBoss::UpdateMovementTowardPlayer(float DeltaSeconds)
{
	if (!bEnableMovement || !IsValid(TargetPlayer))
	{
		return;
	}

	const FVector CurrentLoc = GetActorLocation();
	FVector ToPlayer = TargetPlayer->GetActorLocation() - CurrentLoc;
	ToPlayer.Z = 0.0f;
	const float Dist = ToPlayer.Size();

	if (!ToPlayer.IsNearlyZero())
	{
		const FRotator DesiredRot(0.0f, ToPlayer.Rotation().Yaw, 0.0f);
		const FRotator NewRot = FMath::RInterpConstantTo(GetActorRotation(), DesiredRot, DeltaSeconds, FMath::Max(30.0f, TurnSpeed));
		SetActorRotation(NewRot);
	}

	if (MoveSpeed > 0.0f && Dist > PreferredMeleeDistance)
	{
		const FVector Dir = ToPlayer / Dist;
		const float Step = FMath::Min(MoveSpeed * DeltaSeconds, Dist - PreferredMeleeDistance);
		const float GroundActorZ = GroundZ + Collision->GetScaledCapsuleHalfHeight() - 3.0f;
		FVector DesiredLoc = ClampToArena(CurrentLoc + Dir * Step, GroundActorZ);

		// Floor-safe horizontal wall sweep: lift the probe capsule by +12cm and trim its bottom so flat floors never block movement.
		if (UWorld* World = GetWorld())
		{
			const float ProbeRadius = Collision->GetScaledCapsuleRadius();
			const float ProbeHalfHeight = FMath::Max(12.0f, Collision->GetScaledCapsuleHalfHeight() - 12.0f);
			const FVector SweepStart(CurrentLoc.X, CurrentLoc.Y, GroundActorZ + 12.0f);
			const FVector SweepEnd(DesiredLoc.X, DesiredLoc.Y, GroundActorZ + 12.0f);
			FHitResult WallHit;
			FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(BossHorizontalMove), false, this);
			QueryParams.AddIgnoredActor(TargetPlayer);
			if (World->SweepSingleByChannel(
				WallHit,
				SweepStart,
				SweepEnd,
				FQuat::Identity,
				ECC_WorldStatic,
				FCollisionShape::MakeCapsule(ProbeRadius, ProbeHalfHeight),
				QueryParams))
			{
				// Only respect vertical walls/obstacles; ignore walkable floor contacts
				if (WallHit.ImpactNormal.Z <= 0.7f)
				{
					const FVector SafeStop(WallHit.Location.X, WallHit.Location.Y, GroundActorZ);
					const FVector Remaining = FVector(DesiredLoc.X - SafeStop.X, DesiredLoc.Y - SafeStop.Y, 0.0f);
					const FVector Slide = FVector::VectorPlaneProject(Remaining, FVector(WallHit.ImpactNormal.X, WallHit.ImpactNormal.Y, 0.0f).GetSafeNormal());
					DesiredLoc = ClampToArena(SafeStop + Slide, GroundActorZ);
				}
			}
		}

		SetActorLocation(DesiredLoc, false);
		if (!bPlayingMoveAnim && MoveAnimation)
		{
			bPlayingMoveAnim = true;
			PlayLoopingSequenceOrAnimBP(MoveAnimation);
		}
	}
	else if (bPlayingMoveAnim)
	{
		bPlayingMoveAnim = false;
		StopAllBossAnimations();
	}
}

void ATestEncounterBoss::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	for (int32 I=SpellEffects.Num()-1; I>=0; --I)
	{
		if (!SpellEffects[I].Particle.IsValid() || GetWorld()->GetTimeSeconds() >= SpellEffects[I].End)
		{
			if (SpellEffects[I].Particle.IsValid()) SpellEffects[I].Particle->DestroyComponent();
			SpellEffects.RemoveAtSwap(I);
		}
	}
	if (Health->IsDead())
	{
		SetEncounterActive(false);
		PlayDeathAnimation();
		return;
	}
	if (!bAttacking) return;

	EncounterElapsed += DeltaSeconds;

	// Always drive sequential Shadow Laser spawns independently of what Sevarog is currently casting/chasing
	UpdateSequentialShadowLasers(DeltaSeconds);

	if (bPendingConeAfterTeleport)
	{
		PostTeleportRemaining -= DeltaSeconds;
		if (IsValid(TargetPlayer))
		{
			const FVector Dir = TargetPlayer->GetActorLocation() - GetActorLocation();
			SetActorRotation(FRotator(0.0f, Dir.Rotation().Yaw, 0.0f));
		}
		if (PostTeleportRemaining <= 0.0f)
		{
			bPendingConeAfterTeleport = false;
			BeginWindup();
		}
		return;
	}

	if (bChasingForCone)
	{
		ChaseElapsed += DeltaSeconds;
		UpdateMovementTowardPlayer(DeltaSeconds);

		// Interrupt walk-chase immediately if a higher-priority scheduled ability becomes ready
		if (TryStartPriorityScheduledAbility())
		{
			return;
		}

		const float DistToPlayer = IsValid(TargetPlayer)
			? FVector::Dist2D(GetActorLocation(), TargetPlayer->GetActorLocation())
			: 0.0f;
		if (DistToPlayer <= ConeEngageDistance)
		{
			bChasingForCone = false;
			BeginWindup();
		}
		else if (ChaseElapsed >= FMath::Max(0.5f, MaxChaseDurationBeforeCone))
		{
			bChasingForCone = false;
			if (bEnableTeleportForCone && EncounterElapsed >= NextTeleportTime)
			{
				TeleportForConeAttack(true);
				if (PostTeleportConeDelay > KINDA_SMALL_NUMBER)
				{
					bPendingConeAfterTeleport = true;
					PostTeleportRemaining = PostTeleportConeDelay;
					return;
				}
			}
			BeginWindup();
		}
		return;
	}

	PhaseElapsed += DeltaSeconds;

	if (bWindup)
	{
		if (ActiveAttackType == EBossAttackType::ConeCleave)
		{
			TArray<FVector> Vertices;
			GetConeVertices(Vertices);
			const FColor Color = FMath::Lerp(FLinearColor::Yellow, FLinearColor::Red, GetWindupProgress()).ToFColor(true);
			DrawDebugLine(GetWorld(), Vertices[0], Vertices[1], Color, false, -1.0f, 0, 4.0f);
			DrawDebugLine(GetWorld(), Vertices[0], Vertices.Last(), Color, false, -1.0f, 0, 4.0f);
			for (int32 Index = 1; Index + 1 < Vertices.Num(); ++Index)
				DrawDebugLine(GetWorld(), Vertices[Index], Vertices[Index + 1], Color, false, -1.0f, 0, 4.0f);
			if (PhaseElapsed >= WindupDuration)
			{
				HitPlayer();
				++ConesCompletedSinceSoulBolt;
				bWindup = false;
				ActiveAttackType = EBossAttackType::None;
				PhaseElapsed = 0.0f;
				CurrentRecoveryDuration = RecoveryDuration;
				TransitionToRecoveryPlayRate();
			}
		}
		else if (ActiveAttackType == EBossAttackType::SoulBolt)
		{
			if (IsValid(TargetPlayer))
			{
				const FVector Direction = TargetPlayer->GetActorLocation() - GetActorLocation();
				SetActorRotation(FRotator(0.0f, Direction.Rotation().Yaw, 0.0f));
			}
			if (PhaseElapsed >= SoulBoltCastDuration)
			{
				ResolveSoulBolt();
				bWindup = false;
				ActiveAttackType = EBossAttackType::None;
				PhaseElapsed = 0.0f;
				CurrentRecoveryDuration = RecoveryDuration;
				StopAllBossAnimations();
			}
		}
		else if (ActiveAttackType == EBossAttackType::GrandCataclysm)
		{
			UpdateCataclysmHazeVisuals(true, GetCurrentCastProgress());
			if (PhaseElapsed >= CataclysmChannelDuration)
			{
				ResolveGrandCataclysm();
				bWindup = false;
				ActiveAttackType = EBossAttackType::None;
				PhaseElapsed = 0.0f;
				CurrentRecoveryDuration = RecoveryDuration;
				StopAllBossAnimations();
			}
		}
		else if (ActiveAttackType == EBossAttackType::ShacklesOfNight)
		{
			if (GetLivingRunestoneCount() == 0)
			{
				EndShacklesOfNight();
				return;
			}
			ShacklesPulseElapsed += DeltaSeconds;
			if (ShacklesPulseElapsed >= ShacklesPulseInterval)
			{
				ShacklesPulseElapsed -= ShacklesPulseInterval;
				FireShacklesPulse();
			}
		}
		else if (ActiveAttackType == EBossAttackType::ShadowLaser)
		{
			if (PhaseElapsed >= ShadowLaserCastDuration)
			{
				SpawnShadowLaserEyes();
				bWindup = false;
				ActiveAttackType = EBossAttackType::None;
				PhaseElapsed = 0.0f;
				// Short post-cast recovery so Sevarog immediately resumes chasing/casting while sequential lasers fire
				CurrentRecoveryDuration = FMath::Min(RecoveryDuration, ShadowLaserPostCastRecovery);
				StopAllBossAnimations();
			}
		}
		else
		{
			// Safety recovery if ActiveAttackType is unexpectedly None
			bWindup = false;
			PhaseElapsed = 0.0f;
			CurrentRecoveryDuration = RecoveryDuration;
		}
	}
	else
	{
		// Between attacks: chase the player smoothly toward melee range
		UpdateMovementTowardPlayer(DeltaSeconds);
		if (PhaseElapsed >= CurrentRecoveryDuration)
		{
			BeginNextAttack();
		}
	}
}
