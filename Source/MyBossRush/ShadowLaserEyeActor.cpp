// Copyright Epic Games, Inc. All Rights Reserved.

#include "ShadowLaserEyeActor.h"
#include "CombatStatusComponent.h"
#include "DodgeComponent.h"
#include "HealthComponent.h"
#include "TestEncounterBoss.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AShadowLaserEyeActor::AShadowLaserEyeActor()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube"));

	EyeballMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("EyeballMesh"));
	EyeballMesh->SetupAttachment(RootComponent);
	EyeballMesh->SetRelativeScale3D(FVector(1.15f, 1.15f, 1.15f));
	EyeballMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (SphereMesh.Succeeded())
	{
		EyeballMesh->SetStaticMesh(SphereMesh.Object);
	}

	PupilMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PupilMesh"));
	PupilMesh->SetupAttachment(EyeballMesh);
	PupilMesh->SetRelativeLocation(FVector(42.0f, 0.0f, 0.0f));
	PupilMesh->SetRelativeScale3D(FVector(0.32f, 0.48f, 0.48f));
	PupilMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (SphereMesh.Succeeded())
	{
		PupilMesh->SetStaticMesh(SphereMesh.Object);
	}

	BeamMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BeamMesh"));
	BeamMesh->SetupAttachment(RootComponent);
	BeamMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BeamMesh->SetVisibility(false);
	if (CubeMesh.Succeeded())
	{
		BeamMesh->SetStaticMesh(CubeMesh.Object);
	}

	GroundCorridorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GroundCorridorMesh"));
	GroundCorridorMesh->SetupAttachment(RootComponent);
	GroundCorridorMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GroundCorridorMesh->SetVisibility(false);
	if (CubeMesh.Succeeded())
	{
		GroundCorridorMesh->SetStaticMesh(CubeMesh.Object);
	}
}

void AShadowLaserEyeActor::BeginPlay()
{
	Super::BeginPlay();

	if (!LockSound)
	{
		LockSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_Boss_LaserLock.SFX_Boss_LaserLock"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (!FireSound)
	{
		FireSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_Boss_LaserFire.SFX_Boss_LaserFire"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	if (EyeballMesh)
	{
		if (UMaterialInstanceDynamic* MID = EyeballMesh->CreateAndSetMaterialInstanceDynamic(0))
		{
			MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.18f, 0.04f, 0.28f, 1.0f));
		}
	}
	if (PupilMesh)
	{
		if (UMaterialInstanceDynamic* MID = PupilMesh->CreateAndSetMaterialInstanceDynamic(0))
		{
			MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.0f, 0.15f, 0.35f, 1.0f));
		}
	}
	if (BeamMesh)
	{
		BeamMID = BeamMesh->CreateAndSetMaterialInstanceDynamic(0);
	}
	if (GroundCorridorMesh)
	{
		GroundCorridorMID = GroundCorridorMesh->CreateAndSetMaterialInstanceDynamic(0);
	}
}

void AShadowLaserEyeActor::InitializeLaser(
	ATestEncounterBoss* InOwnerBoss,
	APawn* InTargetPlayer,
	float InStartupDelay,
	float InTrackDuration,
	float InFireDelay,
	float InDamage,
	float InBeamHalfWidth,
	float InGroundZ)
{
	OwnerBoss = InOwnerBoss;
	TargetPlayer = InTargetPlayer;
	StartupDelay = FMath::Max(0.0f, InStartupDelay);
	TrackDuration = FMath::Max(0.1f, InTrackDuration);
	FireDelay = FMath::Max(0.1f, InFireDelay);
	Damage = FMath::Max(0.0f, InDamage);
	BeamHalfWidth = FMath::Max(15.0f, InBeamHalfWidth);
	PhaseElapsed = 0.0f;
	bFiredDamage = false;
	BeamOrigin = GetActorLocation();
	GroundZ = InGroundZ;

	Phase = StartupDelay > KINDA_SMALL_NUMBER ? EShadowLaserPhase::StartupDelay : EShadowLaserPhase::Tracking;
	UpdateAimTowardTarget();
	UpdateBeamVisuals();
}

float AShadowLaserEyeActor::GetPhaseProgress() const
{
	switch (Phase)
	{
	case EShadowLaserPhase::Tracking:
		return FMath::Clamp(PhaseElapsed / FMath::Max(0.01f, TrackDuration), 0.0f, 1.0f);
	case EShadowLaserPhase::Locked:
		return FMath::Clamp(PhaseElapsed / FMath::Max(0.01f, FireDelay), 0.0f, 1.0f);
	case EShadowLaserPhase::Firing:
		return FMath::Clamp(PhaseElapsed / FMath::Max(0.01f, FireVisualDuration), 0.0f, 1.0f);
	default:
		return 0.0f;
	}
}

void AShadowLaserEyeActor::UpdateAimTowardTarget()
{
	if (APawn* Player = TargetPlayer.Get())
	{
		FVector ToPlayer = Player->GetActorLocation() - GetActorLocation();
		ToPlayer.Z = 0.0f;
		if (!ToPlayer.IsNearlyZero())
		{
			BeamDirection2D = ToPlayer.GetSafeNormal();
			SetActorRotation(BeamDirection2D.Rotation());
		}
	}
}

bool AShadowLaserEyeActor::IsPointInsideBeam(const FVector& WorldPosition) const
{
	return InsideLane(BeamOrigin, BeamDirection2D, BeamLength, BeamHalfWidth, WorldPosition);
}

bool AShadowLaserEyeActor::InsideLane(FVector BeamOrigin, FVector BeamDirection2D, float BeamLength, float BeamHalfWidth, FVector WorldPosition)
{
	const FVector2D Origin2D(BeamOrigin.X, BeamOrigin.Y);
	const FVector2D Dir2D(BeamDirection2D.X, BeamDirection2D.Y);
	const FVector2D Point2D(WorldPosition.X, WorldPosition.Y);
	const FVector2D Rel = Point2D - Origin2D;
	const float Along = FVector2D::DotProduct(Rel, Dir2D);
	if (Along < -40.0f || Along > BeamLength)
	{
		return false;
	}
	const FVector2D Closest = Origin2D + Dir2D * FMath::Clamp(Along, 0.0f, BeamLength);
	return FVector2D::Distance(Point2D, Closest) <= BeamHalfWidth;
}

void AShadowLaserEyeActor::GetBeamGroundQuad(TArray<FVector>& OutCorners) const
{
	GetBeamGroundSegmentQuad(0.0f, 1.0f, OutCorners);
}

void AShadowLaserEyeActor::GetBeamGroundSegmentQuad(float StartFraction, float EndFraction, TArray<FVector>& OutCorners) const
{
	OutCorners.Reset();
	const FVector Dir = BeamDirection2D.GetSafeNormal();
	const FVector Side = FVector(-Dir.Y, Dir.X, 0.0f) * BeamHalfWidth;
	const FVector BaseStart(BeamOrigin.X, BeamOrigin.Y, GroundZ);
	const FVector SegStart = BaseStart + Dir * (BeamLength * FMath::Clamp(StartFraction, 0.0f, 1.0f));
	const FVector SegEnd = BaseStart + Dir * (BeamLength * FMath::Clamp(EndFraction, 0.0f, 1.0f));
	OutCorners.Add(SegStart - Side);
	OutCorners.Add(SegStart + Side);
	OutCorners.Add(SegEnd + Side);
	OutCorners.Add(SegEnd - Side);
}

void AShadowLaserEyeActor::UpdateBeamVisuals()
{
	const bool bVisible = (Phase == EShadowLaserPhase::Tracking || Phase == EShadowLaserPhase::Locked || Phase == EShadowLaserPhase::Firing);
	if (EyeballMesh) EyeballMesh->SetVisibility(bVisible);
	if (PupilMesh) PupilMesh->SetVisibility(bVisible);
	if (BeamMesh) BeamMesh->SetVisibility(bVisible);
	if (GroundCorridorMesh) GroundCorridorMesh->SetVisibility(bVisible);
	if (!bVisible) return;

	const FLinearColor PhaseColor = (Phase == EShadowLaserPhase::Firing)
		? FLinearColor(1.0f, 0.86f, 1.0f, 1.0f)
		: (Phase == EShadowLaserPhase::Locked ? FLinearColor(1.0f, 0.14f, 0.24f, 1.0f) : FLinearColor(0.75f, 0.22f, 0.98f, 1.0f));

	if (BeamMesh)
	{
		const float WidthScale = (Phase == EShadowLaserPhase::Firing)
			? (BeamHalfWidth * 2.0f / 100.0f)
			: (Phase == EShadowLaserPhase::Locked ? 0.24f : 0.10f);
		const float HeightScale = (Phase == EShadowLaserPhase::Firing) ? 0.55f : 0.08f;

		BeamMesh->SetRelativeLocation(FVector(BeamLength * 0.5f, 0.0f, -BeamOrigin.Z + GroundZ + 80.0f));
		BeamMesh->SetRelativeScale3D(FVector(BeamLength / 100.0f, WidthScale, HeightScale));
		if (BeamMID)
		{
			BeamMID->SetVectorParameterValue(TEXT("Color"), PhaseColor);
		}
	}

	if (GroundCorridorMesh)
	{
		// Always-visible 3D floor Blaze corridor regardless of camera angle (never drops when eyeball is behind camera)
		const float FloorWidthScale = (Phase == EShadowLaserPhase::Tracking)
			? (BeamHalfWidth * 1.15f / 100.0f)
			: (BeamHalfWidth * 2.0f / 100.0f);
		GroundCorridorMesh->SetRelativeLocation(FVector(BeamLength * 0.5f, 0.0f, -BeamOrigin.Z + GroundZ + 2.0f));
		GroundCorridorMesh->SetRelativeScale3D(FVector(BeamLength / 100.0f, FloorWidthScale, 0.02f));
		if (GroundCorridorMID)
		{
			GroundCorridorMID->SetVectorParameterValue(TEXT("Color"), PhaseColor);
		}
	}

	if (GetWorld())
	{
		const FVector Start(BeamOrigin.X, BeamOrigin.Y, GroundZ + 80.0f);
		const FVector End = Start + BeamDirection2D * BeamLength;
		const FVector Side = FVector(-BeamDirection2D.Y, BeamDirection2D.X, 0.0f) * BeamHalfWidth;
		const FColor LineColor = (Phase == EShadowLaserPhase::Firing)
			? FColor(255, 220, 255)
			: (Phase == EShadowLaserPhase::Locked ? FColor(255, 65, 110) : FColor(215, 95, 255));
		const float Thickness = (Phase == EShadowLaserPhase::Firing) ? 26.0f : (Phase == EShadowLaserPhase::Locked ? 10.0f : 4.5f);

		// Crisp Blaze-line center laser + outer edge rails during Lock/Fire
		DrawDebugLine(GetWorld(), Start, End, LineColor, false, -1.0f, 0, Thickness);
		if (Phase == EShadowLaserPhase::Locked || Phase == EShadowLaserPhase::Firing)
		{
			const FColor RailColor = (Phase == EShadowLaserPhase::Firing) ? FColor(255, 120, 220) : FColor(255, 190, 90);
			DrawDebugLine(GetWorld(), FVector(Start.X, Start.Y, GroundZ + 4.0f) + Side, FVector(End.X, End.Y, GroundZ + 4.0f) + Side, RailColor, false, -1.0f, 0, 4.0f);
			DrawDebugLine(GetWorld(), FVector(Start.X, Start.Y, GroundZ + 4.0f) - Side, FVector(End.X, End.Y, GroundZ + 4.0f) - Side, RailColor, false, -1.0f, 0, 4.0f);
		}
	}
}

void AShadowLaserEyeActor::ExecuteLaserBlast()
{
	if (bFiredDamage) return;
	bFiredDamage = true;

	if (FireSound && GetWorld())
	{
		UGameplayStatics::PlaySoundAtLocation(GetWorld(), FireSound, BeamOrigin, 0.95f, 1.0f);
	}

	APawn* Player = TargetPlayer.Get();
	if (!IsValid(Player)) return;

	UHealthComponent* PlayerHealth = Player->FindComponentByClass<UHealthComponent>();
	const UDodgeComponent* Dodge = Player->FindComponentByClass<UDodgeComponent>();
	if (!PlayerHealth || PlayerHealth->IsDead() || (Dodge && Dodge->IsInvulnerable()))
	{
		return;
	}

	if (IsPointInsideBeam(Player->GetActorLocation()))
	{
		float FinalDamage = Damage;
		if (const ATestEncounterBoss* Boss = OwnerBoss.Get())
		{
			FinalDamage *= Boss->GetBossDamageMultiplier();
		}
		if (const UCombatStatusComponent* Statuses = Player->FindComponentByClass<UCombatStatusComponent>())
		{
			FinalDamage *= Statuses->GetDamageTakenMultiplier();
		}
		PlayerHealth->ApplyDamage(FinalDamage);
	}
}

void AShadowLaserEyeActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	PhaseElapsed += DeltaSeconds;

	if (Phase == EShadowLaserPhase::StartupDelay)
	{
		UpdateAimTowardTarget();
		if (PhaseElapsed >= StartupDelay)
		{
			Phase = EShadowLaserPhase::Tracking;
			PhaseElapsed = 0.0f;
		}
	}
	else if (Phase == EShadowLaserPhase::Tracking)
	{
		UpdateAimTowardTarget();
		if (PhaseElapsed >= TrackDuration)
		{
			Phase = EShadowLaserPhase::Locked;
			PhaseElapsed = 0.0f;
			if (LockSound && GetWorld())
			{
				UGameplayStatics::PlaySoundAtLocation(GetWorld(), LockSound, BeamOrigin, 0.85f, 1.0f);
			}
		}
	}
	else if (Phase == EShadowLaserPhase::Locked)
	{
		if (PhaseElapsed >= FireDelay)
		{
			Phase = EShadowLaserPhase::Firing;
			PhaseElapsed = 0.0f;
			ExecuteLaserBlast();
		}
	}
	else if (Phase == EShadowLaserPhase::Firing)
	{
		if (PhaseElapsed >= FireVisualDuration)
		{
			Phase = EShadowLaserPhase::Finished;
			Destroy();
			return;
		}
	}

	UpdateBeamVisuals();
}
