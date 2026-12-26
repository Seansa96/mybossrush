#include "DodgeComponent.h"
#include "AbilityComponent.h"
#include "HealthComponent.h"
#include "TestEncounterBoss.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Particles/ParticleSystemComponent.h"
#include "Sound/SoundBase.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

UDodgeComponent::UDodgeComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UDodgeComponent::BeginPlay()
{
	Super::BeginPlay();
	ResetDodge();
}

void UDodgeComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (bDodging)
	{
		FinishDodge(true);
	}
	StopRollPresentation();
	Super::EndPlay(EndPlayReason);
}

bool UDodgeComponent::TryDodge()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UHealthComponent* Health = GetOwner() ? GetOwner()->FindComponentByClass<UHealthComponent>() : nullptr;
	const UAbilityComponent* Abilities = GetOwner() ? GetOwner()->FindComponentByClass<UAbilityComponent>() : nullptr;
	if (!Character || bDodging || CurrentCharges <= 0 || Character->GetCharacterMovement()->IsFalling() ||
		(Health && Health->IsDead()) || (Abilities && !Abilities->bCombatEnabled)) return false;

	ActiveDuration = FMath::Max(.01f, Duration);
	ActiveDistance = FMath::Max(0.f, Distance);
	ActiveInvulnerabilityStart = FMath::Max(0.f, InvulnerabilityStart);
	ActiveInvulnerabilityDuration = FMath::Max(0.f, InvulnerabilityDuration);

	// Resolve dodge direction from live movement intent/velocity FIRST so target-locked facing never hijacks the roll direction.
	Direction = Character->ConsumeMovementInputVector().GetSafeNormal2D();
	if (Direction.IsNearlyZero())
	{
		if (const APlayerController* PC = Cast<APlayerController>(Character->GetController()))
		{
			const float ForwardAxis = ((PC->IsInputKeyDown(EKeys::W) || PC->IsInputKeyDown(EKeys::Up)) ? 1.0f : 0.0f)
				- ((PC->IsInputKeyDown(EKeys::S) || PC->IsInputKeyDown(EKeys::Down)) ? 1.0f : 0.0f);
			const float RightAxis = ((PC->IsInputKeyDown(EKeys::D) || PC->IsInputKeyDown(EKeys::Right)) ? 1.0f : 0.0f)
				- ((PC->IsInputKeyDown(EKeys::A) || PC->IsInputKeyDown(EKeys::Left)) ? 1.0f : 0.0f);
			if (!FMath::IsNearlyZero(ForwardAxis) || !FMath::IsNearlyZero(RightAxis))
			{
				const FRotator YawRot(0.0f, PC->GetControlRotation().Yaw, 0.0f);
				const FVector CamFwd = FRotationMatrix(YawRot).GetUnitAxis(EAxis::X);
				const FVector CamRight = FRotationMatrix(YawRot).GetUnitAxis(EAxis::Y);
				Direction = (CamFwd * ForwardAxis + CamRight * RightAxis).GetSafeNormal2D();
			}
		}
	}
	if (Direction.IsNearlyZero() && Character->GetCharacterMovement())
	{
		Direction = Character->GetCharacterMovement()->GetCurrentAcceleration().GetSafeNormal2D();
	}
	if (Direction.IsNearlyZero())
	{
		Direction = Character->GetVelocity().GetSafeNormal2D();
	}
	if (Direction.IsNearlyZero())
	{
		Direction = Character->GetLastMovementInputVector().GetSafeNormal2D();
	}
	if (Direction.IsNearlyZero())
	{
		Direction = Character->GetActorForwardVector().GetSafeNormal2D();
	}

	MeshRotation = Character->GetMesh()->GetRelativeRotation();
	MeshLocation = Character->GetMesh()->GetRelativeLocation();
	RollAxis = Character->GetActorQuat().UnrotateVector(FVector::CrossProduct(FVector::UpVector, Direction)).GetSafeNormal();

	// Align authored forward roll presentation with travel direction (forward, backward, or lateral).
	if (RollMontage && !Direction.IsNearlyZero())
	{
		const FRotator CurrentRot = Character->GetActorRotation();
		Character->SetActorRotation(FRotator(CurrentRot.Pitch, Direction.Rotation().Yaw, CurrentRot.Roll));
	}

	Character->GetCharacterMovement()->StopMovementImmediately();
	if (UAbilityComponent* AbilityComp = Character->FindComponentByClass<UAbilityComponent>())
	{
		AbilityComp->HandleDodgeStarted();
	}
	Elapsed = 0.f;
	SlideSide = 0.f;
	bDodging = true;
	--CurrentCharges;

	if (RollMontage)
	{
		const float MontageLen = FMath::Max(.01f, RollMontage->GetPlayLength());
		const float Rate = (MontageLen / FMath::Max(.01f, AnimationDuration)) * FMath::Max(.01f, AnimationPlayRate);
		Character->PlayAnimMontage(RollMontage, Rate);
	}
	StopRollPresentation();
	if (RollSound)
	{
		ActiveRollAudio = UGameplayStatics::SpawnSoundAttached(RollSound, Character->GetRootComponent(), NAME_None,
			FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, true,
			FMath::Max(0.f, RollSoundVolume), FMath::Clamp(RollSoundPitch, .25f, 3.f));
	}
	if (RollEffect)
	{
		// Leave dust at the takeoff point rather than dragging a looping trail through the arena.
		ActiveRollEffect = UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), RollEffect,
			Character->GetActorTransform().TransformPosition(RollEffectOffset),
			(Direction.Rotation().Quaternion() * RollEffectRotation.Quaternion()).Rotator(), FVector(FMath::Max(.01f, RollEffectScale)), true);
	}
	return true;
}

void UDodgeComponent::StopRollPresentation()
{
	if (IsValid(ActiveRollAudio)) ActiveRollAudio->Stop();
	if (IsValid(ActiveRollEffect)) ActiveRollEffect->DestroyComponent();
	ActiveRollAudio = nullptr;
	ActiveRollEffect = nullptr;
}

void UDodgeComponent::FinishDodge(bool bImmediateStop)
{
	bDodging = false;
	StopRollPresentation();
	if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		if (USkeletalMeshComponent* Mesh = Character->GetMesh())
		{
			if (!RollMontage)
			{
				Mesh->SetRelativeRotation(MeshRotation);
				Mesh->SetRelativeLocation(MeshLocation);
			}
			if (RollMontage)
			{
				if (UAnimInstance* AnimInstance = Mesh->GetAnimInstance())
				{
					if (AnimInstance->Montage_IsPlaying(RollMontage))
					{
						AnimInstance->Montage_Stop(bImmediateStop ? 0.f : FMath::Max(0.f, RollBlendOutTime), RollMontage);
					}
				}
				else
				{
					Character->StopAnimMontage(RollMontage);
				}
			}
		}
	}
}

void UDodgeComponent::ResetDodge()
{
	StopRollPresentation();
	if (bDodging) FinishDodge(true);
	else if (RollMontage)
	{
		if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
		{
			if (UAnimInstance* AnimInstance = Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr)
			{
				if (AnimInstance->Montage_IsPlaying(RollMontage))
				{
					AnimInstance->Montage_Stop(0.f, RollMontage);
				}
			}
		}
	}
	CurrentCharges = FMath::Max(1, MaxCharges);
	RechargeElapsed = 0.f;
	Elapsed = 0.f;
}

bool UDodgeComponent::IsInvulnerable() const
{
	return bDodging && Elapsed >= ActiveInvulnerabilityStart && Elapsed < ActiveInvulnerabilityStart + ActiveInvulnerabilityDuration;
}

float UDodgeComponent::GetLockoutRemaining() const
{
	return bDodging ? FMath::Max(0.f, ActiveDuration - Elapsed) : 0.f;
}

float UDodgeComponent::GetRechargeProgress() const
{
	return CurrentCharges >= FMath::Max(1, MaxCharges) ? 1.f : FMath::Clamp(RechargeElapsed / FMath::Max(.01f, RechargeTime), 0.f, 1.f);
}

void UDodgeComponent::MoveDodge(ACharacter* Character, float TravelDistance)
{
	UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
	const float StepDistance = FMath::Clamp(CollisionStepDistance, 1.f, 100.f);
	// Substeps follow curved boss capsules consistently even on a slow frame. Every move remains swept.
	const int32 Steps = FMath::CeilToInt(FMath::Clamp(TravelDistance / StepDistance, 1.f, 128.f));
	const float Step = TravelDistance / Steps;
	for (int32 Index = 0; Index < Steps && Step > KINDA_SMALL_NUMBER; ++Index)
	{
		FHitResult Hit;
		Movement->SafeMoveUpdatedComponent(Direction * Step, Character->GetActorQuat(), true, Hit);
		if (!Hit.IsValidBlockingHit()) continue;
		if (!bSlideAlongBosses || !Cast<ATestEncounterBoss>(Hit.GetActor())) return;

		const FVector Normal = Hit.Normal.GetSafeNormal2D();
		if (Normal.IsNearlyZero()) return;
		FVector Tangent = FVector::CrossProduct(FVector::UpVector, Normal);
		if (SlideSide == 0.f)
		{
			// Preserve the input's lateral intent; choose a stable side for an exactly head-on hit.
			SlideSide = FVector::DotProduct(Direction, Tangent) < 0.f ? -1.f : 1.f;
		}
		Tangent *= SlideSide;
		const float Remaining = Step * (1.f - Hit.Time);
		FHitResult SlideHit;
		Movement->SafeMoveUpdatedComponent(Tangent * Remaining, Character->GetActorQuat(), true, SlideHit);
		if (SlideHit.IsValidBlockingHit()) return;
	}
}

void UDodgeComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const int32 Capacity = FMath::Max(1, MaxCharges);
	CurrentCharges = FMath::Clamp(CurrentCharges, 0, Capacity);
	if (CurrentCharges < Capacity)
	{
		RechargeElapsed += DeltaTime;
		const float Interval = FMath::Max(.01f, RechargeTime);
		while (RechargeElapsed >= Interval && CurrentCharges < Capacity) { ++CurrentCharges; RechargeElapsed -= Interval; }
	}
	if (CurrentCharges == Capacity) RechargeElapsed = 0.f;
	if (!bDodging) return;
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	const UHealthComponent* Health = GetOwner()->FindComponentByClass<UHealthComponent>();
	if (!Character || (Health && Health->IsDead())) { FinishDodge(true); return; }
	const float Previous = Elapsed;
	Elapsed = FMath::Min(ActiveDuration, Elapsed + DeltaTime);
	if (IsValid(ActiveRollEffect) && Elapsed >= FMath::Max(.01f, RollEffectDuration))
	{
		ActiveRollEffect->DeactivateSystem();
	}
	// Integrate an ease-out displacement curve, independent of frame rate.
	const float A = Previous / ActiveDuration, B = Elapsed / ActiveDuration;
	const float Fraction = (2.f * B - B * B) - (2.f * A - A * A);
	MoveDodge(Character, ActiveDistance * Fraction);
	if (!RollMontage)
	{
		const FQuat Roll(RollAxis, 2.f * PI * B);
		Character->GetMesh()->SetRelativeRotation(Roll * MeshRotation.Quaternion());
		Character->GetMesh()->SetRelativeLocation(Roll.RotateVector(MeshLocation));
	}
	if (Elapsed >= ActiveDuration) FinishDodge(false);
}
