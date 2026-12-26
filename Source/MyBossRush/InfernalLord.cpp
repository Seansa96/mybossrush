#include "InfernalLord.h"
#include "AbilityComponent.h"
#include "ActorVoiceComponent.h"
#include "AutoAttackComponent.h"
#include "CombatStatusComponent.h"
#include "CombatTargetingComponent.h"
#include "DodgeComponent.h"
#include "HealthComponent.h"
#include "MyBossRushGameMode.h"
#include "ShadowLaserEyeActor.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "Sound/SoundBase.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "TimerManager.h"

AInfernalLord::AInfernalLord()
{
	BossDisplayName = TEXT("Infernal Demon Lord");
	BossSkeletalMesh = nullptr;
	BossMesh->SetSkeletalMesh(nullptr);
	// infernal_demon_lord.fbx is authored in meters (height ~3.2 units), so 95x scales it to ~304 cm towering boss height.
	MeshRelativeScale = FVector(95.f);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Fire(TEXT("/Game/Effects/Infernal/M_FireWave.M_FireWave"));
	WaveMaterial = Fire.Object;
	MeshRelativeLocation = FVector(0.f, 0.f, -90.f);
	MeshRelativeRotation = FRotator(0.f, -90.f, 0.f);
	BattleMusic = FSoftObjectPath(TEXT("/Game/Audio/Music/InfernalBoss.InfernalBoss"));
}

void AInfernalLord::ApplyPresentationAssets()
{
	if (!BossSkeletalMesh)
		BossSkeletalMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/InfernalLord/infernal_demon_lord.infernal_demon_lord"));
	auto Clip = [](const TCHAR* Name)
	{
		const FString Asset = FString(TEXT("infernal_demon_lord_Anim_Armature_")) + Name;
		return LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/InfernalLord/%s.%s"), *Asset, *Asset));
	};
	if (!IdleAnimation) IdleAnimation = Clip(TEXT("idle"));
	if (!MoveAnimation) MoveAnimation = Clip(TEXT("run"));
	if (!ChannelAnimation) ChannelAnimation = Clip(TEXT("special_cast"));
	if (!HoverAnimation) HoverAnimation = Clip(TEXT("defeated_standing"));
	if (!DeathAnimation) DeathAnimation = Clip(TEXT("death"));
	if (!Roar) Roar = Clip(TEXT("roar_02"));
	if (!Leap) Leap = Clip(TEXT("jump"));
	struct FPool { const TCHAR* Cue; const TCHAR* Prefix; int32 Count; };
	const FPool Pools[] = {
		{TEXT("Pull"), TEXT("idl_pull"), 3},
		{TEXT("InfernalCharge"), TEXT("idl_charge"), 3},
		{TEXT("ChargeRelease"), TEXT("idl_grunt"), 2},
		{TEXT("AbyssalRain"), TEXT("idl_abyssalrain"), 2},
		{TEXT("ChaosRain"), TEXT("idl_chaosrain"), 3},
		{TEXT("DanceOfHell"), TEXT("idl_dance"), 3},
		{TEXT("FiresOfEternalRage"), TEXT("idl_cast"), 3},
		{TEXT("Interrupted"), TEXT("idl_successfulinterrupt"), 2},
		{TEXT("Eruption"), TEXT("idl_eruption"), 1},
		{TEXT("Death"), TEXT("idl_death"), 1}
	};
	for (const FPool& Pool : Pools)
	{
		FVoiceCueSet Set;
		Set.Priority = 20;
		Set.PitchMin = Set.PitchMax = 1.f;
		for (int32 I=1; I<=Pool.Count; ++I)
		{
			const FString Name = FString::Printf(TEXT("%s_%d"), Pool.Prefix, I);
			if (USoundBase* Sound = LoadObject<USoundBase>(nullptr,
				*FString::Printf(TEXT("/Game/Audio/Voice/Infernal/%s.%s"), *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet))
				Set.Lines.Add(Sound);
		}
		VoiceComponent->EnsureCuePopulated(FName(Pool.Cue), Set);
	}
	if (!BossFireAuraEffect)
		BossFireAuraEffect = LoadObject<UParticleSystem>(nullptr, TEXT("/Game/StarterContent/Particles/P_Fire.P_Fire"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!MeteorTrailEffect)
		MeteorTrailEffect = LoadObject<UParticleSystem>(nullptr, TEXT("/Game/StarterContent/Particles/P_Fire.P_Fire"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!FireBurstEffect)
		FireBurstEffect = LoadObject<UParticleSystem>(nullptr, TEXT("/Game/StarterContent/Particles/P_Explosion.P_Explosion"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!FlameWallEffect)
		FlameWallEffect = LoadObject<UParticleSystem>(nullptr, TEXT("/Game/StarterContent/Particles/P_Fire.P_Fire"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!ImpAuraEffect)
		ImpAuraEffect = LoadObject<UParticleSystem>(nullptr, TEXT("/Game/StarterContent/Particles/P_Fire.P_Fire"), nullptr, LOAD_NoWarn | LOAD_Quiet);

	// Upgrade legacy meter-scale Blueprint CDOs (1,1,1 -> 3.2 cm) automatically so the boss is never microscopic.
	if (BossSkeletalMesh && MeshRelativeScale.GetAbsMax() <= 2.0f)
	{
		const FBoxSphereBounds Bounds = BossSkeletalMesh->GetBounds();
		if (Bounds.BoxExtent.Z > 0.0f && Bounds.BoxExtent.Z < 10.0f)
		{
			MeshRelativeScale = FVector(95.f);
		}
	}

	BossMesh->SetSkeletalMesh(BossSkeletalMesh);
	BossMesh->SetRelativeTransform(FTransform(MeshRelativeRotation, MeshRelativeLocation, MeshRelativeScale));
	PlayClip(IdleAnimation, true);
}

void AInfernalLord::PlayClip(UAnimSequence* Clip, bool bLoop)
{
	if (!Clip) return;
	BossMesh->PlayAnimation(Clip, bLoop);
	BossMesh->SetPlayRate(bLoop || Clip == DeathAnimation ? 1.f : Clip->GetPlayLength() / Duration);
}

void AInfernalLord::ResetEncounter(APawn* Player)
{
	ClearHazards();
	Victim = Player;
	Super::ResetEncounter(Player);
}

void AInfernalLord::ClearFireEmitters()
{
	SetBossFireAuraActive(false);
	for (UParticleSystemComponent* E : FireEmitters)
	{
		if (IsValid(E))
		{
			E->DeactivateSystem();
			E->SetVisibility(false);
		}
	}
	UsedFireEmitters = 0;
	for (const TWeakObjectPtr<UParticleSystemComponent>& WeakPSC : ActiveBurstEmitters)
	{
		if (UParticleSystemComponent* PSC = WeakPSC.Get())
		{
			PSC->DeactivateSystem();
			PSC->DestroyComponent();
		}
	}
	ActiveBurstEmitters.Reset();
}

void AInfernalLord::SetBossFireAuraActive(bool bActive, UParticleSystem* Template, float Scale)
{
	if (!bActive || !Template)
	{
		if (IsValid(BossAuraEmitter))
		{
			BossAuraEmitter->DeactivateSystem();
			BossAuraEmitter->SetVisibility(false);
		}
		return;
	}
	if (!IsValid(BossAuraEmitter))
	{
		BossAuraEmitter = NewObject<UParticleSystemComponent>(this);
		BossAuraEmitter->bAutoActivate = false;
		BossAuraEmitter->SetupAttachment(RootComponent);
		BossAuraEmitter->SetRelativeLocation(FVector(0.f, 0.f, -55.f));
		BossAuraEmitter->RegisterComponent();
	}
	if (BossAuraEmitter->Template != Template)
	{
		BossAuraEmitter->SetTemplate(Template);
	}
	BossAuraEmitter->SetRelativeScale3D(FVector(Scale));
	BossAuraEmitter->SetVisibility(true);
	if (!BossAuraEmitter->IsActive())
	{
		BossAuraEmitter->ActivateSystem(true);
	}
}

void AInfernalLord::PlaceFireEmitter(UParticleSystem* Template, const FVector& Pos, float Scale)
{
	if (!Template) return;
	if (UsedFireEmitters == FireEmitters.Num())
	{
		auto* PSC = NewObject<UParticleSystemComponent>(this);
		PSC->bAutoActivate = false;
		PSC->RegisterComponent();
		FireEmitters.Add(PSC);
	}
	UParticleSystemComponent* PSC = FireEmitters[UsedFireEmitters++].Get();
	if (!IsValid(PSC)) return;
	if (PSC->Template != Template)
	{
		PSC->SetTemplate(Template);
	}
	PSC->SetWorldTransform(FTransform(FRotator::ZeroRotator, Pos, FVector(Scale)));
	PSC->SetVisibility(true);
	if (!PSC->IsActive())
	{
		PSC->ActivateSystem(true);
	}
}

void AInfernalLord::SpawnFireBurst(const FVector& Pos, float ScaleMultiplier)
{
	if (!FireBurstEffect || !GetWorld()) return;
	const float FinalScale = FMath::Max(0.1f, FireBurstScale * ScaleMultiplier);
	if (UParticleSystemComponent* PSC = UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), FireBurstEffect, Pos, FRotator::ZeroRotator, FVector(FinalScale), true))
	{
		ActiveBurstEmitters.RemoveAll([](const TWeakObjectPtr<UParticleSystemComponent>& Item) { return !Item.IsValid(); });
		ActiveBurstEmitters.Add(PSC);
		const float Lifetime = FMath::Max(0.1f, FireBurstLifetime);
		TWeakObjectPtr<UParticleSystemComponent> WeakPSC(PSC);
		FTimerHandle StopHandle;
		GetWorld()->GetTimerManager().SetTimer(StopHandle, [WeakPSC]()
		{
			if (UParticleSystemComponent* Comp = WeakPSC.Get())
			{
				Comp->DeactivateSystem();
				Comp->DestroyComponent();
			}
		}, Lifetime, false);
	}
}

void AInfernalLord::ClearHazards()
{
	if (StunLeft > 0) SetStunned(false);
	for (auto Imp : Imps) if (Imp.IsValid()) Imp->Destroy();
	Imps.Reset();
	Walls.Reset();
	HideWavesFrom(0);
	FlameClock = 0;
	Meteors.Reset();
	for (UStaticMeshComponent* M : Markers) if (IsValid(M)) M->SetVisibility(false);
	ClearFireEmitters();
	SetActorEnableCollision(true);
	Health->IncomingDamageScale = 1;
	Move = EMove::Idle;
}

void AInfernalLord::EndPlay(const EEndPlayReason::Type Reason)
{
	ClearHazards();
	Super::EndPlay(Reason);
}

void AInfernalLord::ResetScheduleTimers()
{
	EncounterElapsed = 0.f;
	NextChargeTime = FirstChargeDelay;
	NextRageTime = FirstRageDelay;
	NextRainTime = FirstRainDelay;
	NextDanceTime = FirstDanceDelay;
	NextChaosTime = FirstChaosDelay;
	bEruptionStarted = false;
}

AInfernalLord::EMove AInfernalLord::PickNextScheduledAbility() const
{
	if (!bEruptionStarted && EncounterElapsed >= EruptionTriggerTime) return EMove::Eruption;
	if (EncounterElapsed >= NextChaosTime) return EMove::Chaos;
	if (EncounterElapsed >= NextDanceTime) return EMove::Dance;
	if (EncounterElapsed >= NextRageTime) return EMove::Rage;
	if (EncounterElapsed >= NextRainTime) return EMove::Rain;
	if (EncounterElapsed >= NextChargeTime) return EMove::Track;
	return EMove::Idle;
}

bool AInfernalLord::TryStartScheduledAbility()
{
	const EMove Chosen = PickNextScheduledAbility();
	switch (Chosen)
	{
	case EMove::Eruption:
		bEruptionStarted = true;
		Enter(EMove::Eruption, EnrageTime);
		return true;
	case EMove::Chaos:
		Enter(EMove::Chaos, ChaosTime);
		return true;
	case EMove::Dance:
		Enter(EMove::Dance, LeapTime / SpeedFactor);
		return true;
	case EMove::Rage:
		Enter(EMove::Rage, RageTime);
		return true;
	case EMove::Rain:
		Enter(EMove::Rain, RainCast / SpeedFactor);
		return true;
	case EMove::Track:
		Enter(EMove::Track, TrackTime / SpeedFactor);
		return true;
	default:
		return false;
	}
}

void AInfernalLord::SetEncounterActive(bool bActive)
{
	ClearHazards();
	ResetScheduleTimers();
	SpeedFactor = 1;
	bCombo = false;
	if (Health->IsDead())
	{
		VoiceComponent->PlayVoiceCue(TEXT("Death"), true);
		PlayClip(DeathAnimation);
	}
	else if (bActive && Victim.IsValid())
	{
		VoiceComponent->ResetVoiceState(true, false);
		VoiceComponent->PlayVoiceCue(TEXT("Pull"), true);
		// Start in Rest with 0 minimum recovery so the first scheduled ability fires right at its configured First*Delay (e.g. 5s).
		Move = EMove::Rest;
		Age = 0.f;
		Duration = 0.f;
		PlayClip(IdleAnimation, true);
		TryStartScheduledAbility();
	}
	else
	{
		VoiceComponent->StopVoice(0.f);
		PlayClip(IdleAnimation, true);
	}
}

bool AInfernalLord::IsCasting() const
{
	return Move != EMove::Idle && Move != EMove::Rest && Move != EMove::Charge;
}

bool AInfernalLord::IsCurrentCastInterruptible() const { return Move == EMove::Rage; }

bool AInfernalLord::TryInterruptCast()
{
	if (!IsCurrentCastInterruptible()) return false;
	VoiceComponent->PlayVoiceCue(TEXT("Interrupted"), true, 0.f);
	NextRageTime = EncounterElapsed + RageCooldown;
	RestAfterAbility();
	return true;
}

float AInfernalLord::GetCurrentCastProgress() const
{
	return FMath::Clamp(Age / Duration, 0.f, 1.f);
}

FString AInfernalLord::GetCurrentCastName() const
{
	switch (Move)
	{
	case EMove::Track: return TEXT("Infernal Charge");
	case EMove::Locked: return TEXT("Charge - LOCKED");
	case EMove::Rain: return TEXT("Abyssal Rain");
	case EMove::Falling: return TEXT("Meteor impact");
	case EMove::Rage: return TEXT("Fires of Eternal Rage");
	case EMove::Dance: return TEXT("Dance of Hell");
	case EMove::Wall: return TEXT("Wall of Flame");
	case EMove::Exposed: return FString::Printf(TEXT("Stunned: +%.0f%% damage"), (ExposedMultiplier-1)*100);
	case EMove::Chaos: return bImp ? TEXT("Wall of Flame") : TEXT("Chaos Rain - kill imps");
	case EMove::Eruption: return TEXT("Eruption");
	case EMove::Collapse: return TEXT("Eruption - wipe");
	default: return {};
	}
}

void AInfernalLord::Aim()
{
	StartPoint = GetActorLocation();
	const FVector Dir = (Victim->GetActorLocation() - StartPoint).GetSafeNormal2D(UE_SMALL_NUMBER, GetActorForwardVector());
	SetActorRotation(Dir.Rotation());
	double Distance = 4000;
	for (int32 I = 0; I < 2; ++I)
		if (FMath::Abs(Dir[I]) > .001)
			Distance = FMath::Min(Distance, ((Dir[I] > 0 ? ArenaBoundsMax[I] : ArenaBoundsMin[I]) - StartPoint[I]) / Dir[I]);
	// Pass the locked target, but leave room to jump back during Dance.
	const double Through = FVector::Dist2D(StartPoint, Victim->GetActorLocation()) + 240;
	EndPoint = StartPoint + Dir * FMath::Clamp(Through, 0., FMath::Max(0., Distance));
}

void AInfernalLord::Enter(EMove NewMove, float Seconds)
{
	Move = NewMove;
	Age = 0;
	Duration = FMath::Max(.01f, Seconds);
	const TCHAR* Cue = nullptr;
	switch (Move)
	{
	case EMove::Track: Cue = TEXT("InfernalCharge"); break;
	case EMove::Charge: Cue = TEXT("ChargeRelease"); break;
	case EMove::Rain: Cue = TEXT("AbyssalRain"); break;
	case EMove::Chaos: Cue = TEXT("ChaosRain"); break;
	case EMove::Dance: Cue = TEXT("DanceOfHell"); break;
	case EMove::Rage: Cue = TEXT("FiresOfEternalRage"); break;
	case EMove::Eruption: Cue = TEXT("Eruption"); break;
	default: break;
	}
	// Let the pull introduction finish; subsequent combat cues may preempt each other.
	if (Cue && !(Move == EMove::Track && VoiceComponent->GetActiveVoiceCue() == FName(TEXT("Pull"))))
		VoiceComponent->PlayVoiceCue(FName(Cue), true);
	switch (Move)
	{
	case EMove::Track:
		Aim();
		PlayClip(Roar);
		SetBossFireAuraActive(true, BossFireAuraEffect, BossFireAuraScale * 0.9f);
		break;
	case EMove::Locked:
		SetBossFireAuraActive(true, BossFireAuraEffect, BossFireAuraScale * 1.15f);
		break;
	case EMove::Charge:
		bHit = false;
		SetActorEnableCollision(false);
		PlayClip(MoveAnimation, true);
		SetBossFireAuraActive(true, BossFireAuraEffect, BossFireAuraScale * 1.35f);
		SpawnFireBurst(GetActorLocation() + FVector(0.f, 0.f, 20.f), 1.0f);
		break;
	case EMove::Dance:
		bCombo = true;
		Aim();
		EndPoint = StartPoint - GetActorForwardVector()*750;
		for (int32 I=0; I<2; ++I) EndPoint[I] = FMath::Clamp(EndPoint[I], ArenaBoundsMin[I], ArenaBoundsMax[I]);
		if (FVector::Dist2D(StartPoint,EndPoint) < 180)
		{
			const FVector Center((ArenaBoundsMin+ArenaBoundsMax)*.5, StartPoint.Z);
			EndPoint = FMath::Lerp(StartPoint, Center, .45);
			SetActorRotation((StartPoint-EndPoint).Rotation());
		}
		PlayClip(Leap);
		SetBossFireAuraActive(true, BossFireAuraEffect, BossFireAuraScale);
		SpawnFireBurst(StartPoint + FVector(0.f, 0.f, 15.f), 1.1f);
		break;
	case EMove::Falling:
		SetBossFireAuraActive(false);
		Meteors.Reset();
		for (int32 I=0; I<MeteorCount; ++I)
		{
			FVector P = Victim->GetActorLocation();
			if (I > 0 && I < MeteorCount*.7f) P += FVector(FMath::RandPointInCircle(520), 0);
			else if (I > 0)
				for (int32 K=0; K<2; ++K) P[K] = FMath::FRandRange(ArenaBoundsMin[K], ArenaBoundsMax[K]);
			for (int32 K=0; K<2; ++K) P[K] = FMath::Clamp(P[K], ArenaBoundsMin[K], ArenaBoundsMax[K]);
			P.Z = GetGroundZ()+4;
			Meteors.Add(P);
		}
		break;
	case EMove::Exposed:
		Health->IncomingDamageScale = ExposedMultiplier;
		PlayClip(HoverAnimation);
		SetBossFireAuraActive(false);
		break;
	case EMove::Rest: PlayClip(IdleAnimation, true); SetBossFireAuraActive(false); break;
	case EMove::Wall: Aim(); PlayClip(ChannelAnimation); SetBossFireAuraActive(true, BossFireAuraEffect, BossFireAuraScale * 1.1f); break;
	case EMove::Chaos: Summon(); PlayClip(ChannelAnimation, true); SetBossFireAuraActive(true, BossFireAuraEffect, BossFireAuraScale * 1.2f); break;
	case EMove::Rain: case EMove::Rage: case EMove::Eruption: PlayClip(ChannelAnimation); SetBossFireAuraActive(true, BossFireAuraEffect, BossFireAuraScale * 1.25f); break;
	default: SetBossFireAuraActive(false); break;
	}
}

void AInfernalLord::RestAfterAbility()
{
	// If the 2-minute Eruption enrage became ready during the cast, launch it immediately after finishing the cast.
	if (!bEruptionStarted && EncounterElapsed >= EruptionTriggerTime)
	{
		bEruptionStarted = true;
		Enter(EMove::Eruption, EnrageTime);
		return;
	}
	Enter(EMove::Rest, FMath::Max(0.01f, Recovery / SpeedFactor));
}

void AInfernalLord::Advance()
{
	switch (Move)
	{
	case EMove::Track: Enter(EMove::Locked, LockTime); break;
	case EMove::Locked: Enter(EMove::Charge, FVector::Dist2D(StartPoint, EndPoint)/ChargeSpeed); break;
	case EMove::Charge:
		SetActorEnableCollision(true);
		if (bCombo)
		{
			Enter(EMove::Exposed, ExposedTime);
		}
		else
		{
			NextChargeTime = EncounterElapsed + ChargeCooldown;
			RestAfterAbility();
		}
		break;
	case EMove::Rest:
		TryStartScheduledAbility();
		break;
	case EMove::Rain: Enter(EMove::Falling, FallDelay); break;
	case EMove::Falling:
		for (int32 I = 0; I < Meteors.Num(); ++I)
		{
			const FVector& P = Meteors[I];
			if (FVector::Dist2D(P, Victim->GetActorLocation()) <= MeteorRadius) Hit(MeteorDamage);
			// Spawn fiery explosion bursts on impact (cap burst count to keep Forward Shading fast).
			if (I < 8 || (I % 2 == 0))
			{
				SpawnFireBurst(P + FVector(0.f, 0.f, 20.f), 0.9f);
			}
		}
		Meteors.Reset();
		if (bCombo)
		{
			Enter(EMove::Wall, WallCast * ComboFactor / SpeedFactor);
		}
		else
		{
			NextRainTime = EncounterElapsed + RainCooldown;
			RestAfterAbility();
		}
		break;
	case EMove::Rage:
		SpeedFactor = HasteFactor;
		NextRageTime = EncounterElapsed + RageCooldown;
		RestAfterAbility();
		break;
	case EMove::Dance: Enter(EMove::Rain, RainCast * ComboFactor / SpeedFactor); break;
	case EMove::Wall:
		Walls.Add(FWall{GetActorLocation(), GetActorForwardVector()});
		Enter(EMove::Track, TrackTime / SpeedFactor);
		break;
	case EMove::Exposed:
		Health->IncomingDamageScale = 1;
		bCombo = false;
		NextDanceTime = EncounterElapsed + DanceCooldown;
		RestAfterAbility();
		break;
	case EMove::Chaos:
		for (auto Imp : Imps)
		{
			if (!Imp.IsValid()) continue;
			if (!Imp->Health->IsDead()) Walls.Add(FWall{Imp->GetActorLocation(), Imp->GetActorForwardVector()});
			Imp->Destroy();
		}
		Imps.Reset();
		if (auto* T = Victim->FindComponentByClass<UCombatTargetingComponent>()) T->SetTarget(this);
		NextChaosTime = EncounterElapsed + ChaosCooldown;
		RestAfterAbility();
		break;
	case EMove::Eruption:
		Walls.Reset();
		for (int32 I=0; I<4; ++I)
		{
			const FVector Dir = FRotator(0,I*90,0).Vector();
			FVector P((ArenaBoundsMax+ArenaBoundsMin)*.5, GetGroundZ());
			P[I%2] = I<2 ? ArenaBoundsMin[I%2] : ArenaBoundsMax[I%2];
			Walls.Add(FWall{P,Dir});
		}
		Health->IncomingDamageScale = 0;
		Enter(EMove::Collapse, 1.2f);
		break;
	case EMove::Collapse:
		if (auto* HP = Victim->FindComponentByClass<UHealthComponent>())
		{
			const bool bProtected = HP->bHasDeathProtection;
			HP->bHasDeathProtection = false;
			HP->ApplyDamage(HP->CurrentHealth + 1, true);
			HP->bHasDeathProtection = bProtected;
		}
		break;
	default: break;
	}
}

void AInfernalLord::Summon()
{
	const FVector Center((ArenaBoundsMax+ArenaBoundsMin)*.5, GetActorLocation().Z);
	for (int32 I=0; I<3; ++I)
	{
		const FVector P = Center + FRotator(0,120*I,0).Vector()*480;
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		auto* Imp = GetWorld()->SpawnActor<AInfernalLord>(GetClass(), P, (Center-P).Rotation(), Params);
		if (!Imp) continue;
		Imps.Add(Imp);
		Imp->bImp = true;
		Imp->BossDisplayName = TEXT("Chaos Imp");
		Imp->Health->MaxHealth = ImpHealth;
		Imp->Health->ResetHealth();
		Imp->Health->OnHealthComponentDepleted.AddDynamic(this, &AInfernalLord::ImpDied);
		Imp->MeshRelativeScale = MeshRelativeScale * ImpMeshScaleMultiplier;
		Imp->BossMesh->SetRelativeScale3D(Imp->MeshRelativeScale);
		Imp->SetBossFireAuraActive(true, ImpAuraEffect, ImpAuraScale);
		SpawnFireBurst(P + FVector(0.f, 0.f, 25.f), 0.85f);
		Imp->Move = EMove::Chaos;
		Imp->Duration = Duration;
		Imp->PlayClip(ChannelAnimation, true);
	}
}

void AInfernalLord::ImpDied(UHealthComponent* Dead)
{
	auto* Fallen = CastChecked<AInfernalLord>(Dead->GetOwner());
	Fallen->SetActorEnableCollision(false);
	Fallen->SetBossFireAuraActive(false);
	SpawnFireBurst(Fallen->GetActorLocation() + FVector(0.f, 0.f, 25.f), 0.95f);
	Fallen->Move = EMove::Idle;
	Fallen->PlayClip(DeathAnimation);
	AInfernalLord* Survivor = nullptr;
	int32 Count = 0;
	for (auto Imp : Imps)
		if (Imp.IsValid() && !Imp->Health->IsDead()) { ++Count; Survivor = Imp.Get(); }
	if (Count == 1)
	{
		Survivor->Health->IncomingDamageScale = 0;
		Survivor->BossDisplayName = TEXT("Chaos Imp (Immune)");
	}
	if (Victim.IsValid())
		if (auto* T = Victim->FindComponentByClass<UCombatTargetingComponent>())
			if (T->GetCurrentTarget() == Fallen)
				T->SetTarget(Count == 1 ? this : Survivor);
}

void AInfernalLord::SetStunned(bool bValue)
{
	StunLeft = bValue ? StunTime : 0;
	auto* Character = Cast<ACharacter>(Victim.Get());
	if (!Character) return;
	auto* Mode = GetWorld()->GetAuthGameMode<AMyBossRushGameMode>();
	if (!bValue && Mode && !Mode->bEncounterActive)
	{
		if (Mode->Phase == EEncounterPhase::Victory)
			Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		return;
	}
	if (bValue) Character->GetCharacterMovement()->DisableMovement();
	else Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	if (auto* Abilities = Character->FindComponentByClass<UAbilityComponent>()) Abilities->bCombatEnabled = !bValue;
	if (auto* Attack = Character->FindComponentByClass<UAutoAttackComponent>()) Attack->bCombatEnabled = !bValue;
}

bool AInfernalLord::Hit(float Amount)
{
	auto* HP = Victim->FindComponentByClass<UHealthComponent>();
	auto* Dodge = Victim->FindComponentByClass<UDodgeComponent>();
	if (!HP || HP->IsDead() || (Dodge && Dodge->IsInvulnerable())) return false;
	if (auto* Status = Victim->FindComponentByClass<UCombatStatusComponent>()) Amount *= Status->GetDamageTakenMultiplier();
	HP->ApplyDamage(Amount);
	return true;
}

// Reuse non-colliding world meshes so warnings also render outside development builds.
void AInfernalLord::Marker(const TCHAR* Shape, FVector Pos, FVector Size, FRotator Rot, FLinearColor Color)
{
	if (Used == Markers.Num())
	{
		auto* M = NewObject<UStaticMeshComponent>(this);
		M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		M->SetCastShadow(false);
		M->RegisterComponent();
		Markers.Add(M);
	}
	auto* M = Markers[Used++].Get();
	if (!M->GetStaticMesh() || M->GetStaticMesh()->GetFName() != FName(Shape))
	{
		M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Shape, Shape)));
		M->CreateDynamicMaterialInstance(0);
	}
	M->SetVectorParameterValueOnMaterials(TEXT("Color"), FVector(Color.R,Color.G,Color.B));
	M->SetWorldTransform(FTransform(Rot, Pos, Size/100));
	M->SetVisibility(true);
}

void AInfernalLord::UpdateWalls(float Delta)
{
	const bool Wipe = Move == EMove::Collapse;
	int32 WaveIndex = 0;
	FlameClock += Delta * FlameSpeed;
	const float Span = (ArenaBoundsMax-ArenaBoundsMin).Size();
	for (int32 I=Walls.Num()-1; I>=0; --I)
	{
		auto& Wall = Walls[I];
		const float Previous = Wall.Distance;
		Wall.Distance += Delta * (Wipe ? Span / Duration : WallSpeed);
		const FVector Side(-Wall.Forward.Y,Wall.Forward.X,0);
		const FVector Offset = Victim->GetActorLocation()-Wall.Origin;
		const float Along = Offset | Wall.Forward;
		const float Gap = Wipe ? 0 : GapWidth*.5f;
		if (!Wipe && !Wall.bTouched && Along >= Previous-30 && Along <= Wall.Distance+30 &&
			FMath::Abs((Offset | Side)-175) >= Gap)
		{
			Wall.bTouched = true;
			Hit(WallDamage);
		}
		for (int Sign : {-1,1})
		{
			FVector P = Wall.Origin + Wall.Forward*Wall.Distance + Side*(175+Sign*(Span+Gap)*.5);
			P.Z = GetGroundZ();
			if (Wall.Distance <= Span) DrawWave(WaveIndex++, P, Wall.Forward.Rotation(), Span-Gap);

			// Place roaring fire emitters along the visible arena portion of each flame wall segment.
			const int32 FireCount = FMath::Clamp(FlameWallEmittersPerSide, 1, 8);
			const float VisibleSideSpan = FMath::Min(Span - Gap, 1200.f);
			for (int32 FIdx = 0; FIdx < FireCount; ++FIdx)
			{
				const float Alpha = (FIdx + 0.5f) / static_cast<float>(FireCount);
				const float SideDist = Gap + Alpha * VisibleSideSpan;
				FVector FirePos = Wall.Origin + Wall.Forward * Wall.Distance + Side * (175.f + Sign * SideDist);
				FirePos.Z = GetGroundZ() + 10.f;
				if (FirePos.X >= ArenaBoundsMin.X - 100.f && FirePos.X <= ArenaBoundsMax.X + 100.f &&
					FirePos.Y >= ArenaBoundsMin.Y - 100.f && FirePos.Y <= ArenaBoundsMax.Y + 100.f)
				{
					PlaceFireEmitter(FlameWallEffect, FirePos, FlameWallEffectScale);
				}
			}
		}
		if (Wall.Distance > Span) Walls.RemoveAtSwap(I);
	}
	HideWavesFrom(WaveIndex);
}

void AInfernalLord::Tick(float Delta)
{
	AActor::Tick(Delta);
	if (Move == EMove::Idle || Health->IsDead()) return;
	Age += Delta;
	if (bImp || !Victim.IsValid()) return;
	EncounterElapsed += Delta;
	if (StunLeft > 0 && (StunLeft -= Delta) <= 0) SetStunned(false);
	const float T = GetCurrentCastProgress();
	Used = 0;
	UsedFireEmitters = 0;
	UpdateWalls(Delta);
	if (Move == EMove::Rest)
	{
		// Face the player while breathing between abilities.
		const FVector ToVictim = (Victim->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		if (!ToVictim.IsNearlyZero())
		{
			SetActorRotation(ToVictim.Rotation());
		}
		// Immediately trigger 2-minute Eruption if idling when enrage arrives.
		if (!bEruptionStarted && EncounterElapsed >= EruptionTriggerTime)
		{
			bEruptionStarted = true;
			Enter(EMove::Eruption, EnrageTime);
			return;
		}
	}
	if (Move == EMove::Track) Aim();
	if (Move == EMove::Locked || Move == EMove::Track)
	{
		FVector P = (StartPoint+EndPoint)*.5;
		P.Z = GetGroundZ()+4;
		Marker(TEXT("Cube"),P,FVector(FVector::Dist2D(StartPoint,EndPoint),LaneRadius*2,5),GetActorRotation(),
			Move == EMove::Locked ? FLinearColor(5,.01,.01) : FLinearColor(3,.65,.02));
	}
	if (Move == EMove::Charge || Move == EMove::Dance)
	{
		const FVector Old = GetActorLocation();
		FVector P = FMath::Lerp(StartPoint,EndPoint,T);
		if (Move == EMove::Dance) P.Z += 210*FMath::Sin(PI*T);
		SetActorLocation(P);
		if (Move == EMove::Charge && !bHit && AShadowLaserEyeActor::InsideLane(Old, GetActorForwardVector(),
			FVector::Dist2D(Old,P), LaneRadius, Victim->GetActorLocation()))
		{
			bHit = true;
			SpawnFireBurst(Victim->GetActorLocation() + FVector(0.f, 0.f, 35.f), 1.15f);
			if (Hit(ChargeDamage)) SetStunned(true);
		}
	}
	for (FVector P : Meteors)
	{
		Marker(TEXT("Cylinder"),P,FVector(MeteorRadius*2,MeteorRadius*2,5),FRotator::ZeroRotator,FLinearColor(2,T*.45,.01));
		P.Z += 45 + 950*(1-T*T);
		Marker(TEXT("Sphere"),P,FVector(87),FRotator::ZeroRotator,FLinearColor(5,.23,.01));
		PlaceFireEmitter(MeteorTrailEffect, P + FVector(0.f, 0.f, 20.f), MeteorTrailScale);
	}
	for (int32 I=Used; I<Markers.Num(); ++I) Markers[I]->SetVisibility(false);
	for (int32 I=UsedFireEmitters; I<FireEmitters.Num(); ++I)
	{
		if (IsValid(FireEmitters[I]))
		{
			FireEmitters[I]->DeactivateSystem();
			FireEmitters[I]->SetVisibility(false);
		}
	}
	if (Age >= Duration) Advance();
}
