// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShadowLaserEyeActor.generated.h"

class ATestEncounterBoss;
class USceneComponent;
class USoundBase;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EShadowLaserPhase : uint8
{
	StartupDelay,
	Tracking,
	Locked,
	Firing,
	Finished
};

UCLASS(Blueprintable)
class MYBOSSRUSH_API AShadowLaserEyeActor : public AActor
{
	GENERATED_BODY()

public:
	AShadowLaserEyeActor();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintCallable, Category = "Encounter|ShadowLaser")
	void InitializeLaser(
		ATestEncounterBoss* InOwnerBoss,
		APawn* InTargetPlayer,
		float InStartupDelay,
		float InTrackDuration,
		float InFireDelay,
		float InDamage,
		float InBeamHalfWidth,
		float InGroundZ = 6.0f);

	UFUNCTION(BlueprintPure, Category = "Encounter|ShadowLaser")
	EShadowLaserPhase GetLaserPhase() const { return Phase; }

	UFUNCTION(BlueprintPure, Category = "Encounter|ShadowLaser")
	bool HasFired() const { return bFiredDamage; }

	UFUNCTION(BlueprintPure, Category = "Encounter|ShadowLaser")
	FVector GetBeamOrigin() const { return BeamOrigin; }

	UFUNCTION(BlueprintPure, Category = "Encounter|ShadowLaser")
	FVector GetBeamDirection2D() const { return BeamDirection2D; }

	UFUNCTION(BlueprintPure, Category = "Encounter|ShadowLaser")
	float GetGroundZ() const { return GroundZ; }

	UFUNCTION(BlueprintPure, Category = "Encounter|ShadowLaser")
	float GetPhaseProgress() const;

	UFUNCTION(BlueprintPure, Category = "Encounter|ShadowLaser")
	bool IsPointInsideBeam(const FVector& WorldPosition) const;
	static bool InsideLane(FVector BeamOrigin, FVector BeamDirection2D, float BeamLength, float BeamHalfWidth, FVector WorldPosition);

	/** Returns the 4 ground-plane corner vertices (StartLeft, StartRight, EndRight, EndLeft) for HUD Blaze-line projection. */
	void GetBeamGroundQuad(TArray<FVector>& OutCorners) const;

	/** Returns a subdivided segment [StartFraction..EndFraction] of the ground-plane corridor so HUD projection never drops when endpoints go behind the camera. */
	void GetBeamGroundSegmentQuad(float StartFraction, float EndFraction, TArray<FVector>& OutCorners) const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Encounter|ShadowLaser", meta = (ClampMin = "500.0", UIMin = "1000.0", UIMax = "5000.0"))
	float BeamLength = 3400.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Encounter|ShadowLaser", meta = (ClampMin = "15.0", UIMin = "25.0", UIMax = "150.0"))
	float BeamHalfWidth = 65.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Encounter|ShadowLaser", meta = (ClampMin = "0.05", UIMin = "0.1", UIMax = "1.0"))
	float FireVisualDuration = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Encounter|ShadowLaser|Audio")
	TObjectPtr<USoundBase> LockSound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Encounter|ShadowLaser|Audio")
	TObjectPtr<USoundBase> FireSound = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Encounter|ShadowLaser")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Encounter|ShadowLaser")
	TObjectPtr<UStaticMeshComponent> EyeballMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Encounter|ShadowLaser")
	TObjectPtr<UStaticMeshComponent> PupilMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Encounter|ShadowLaser")
	TObjectPtr<UStaticMeshComponent> BeamMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Encounter|ShadowLaser")
	TObjectPtr<UStaticMeshComponent> GroundCorridorMesh;

private:
	void UpdateAimTowardTarget();
	void UpdateBeamVisuals();
	void ExecuteLaserBlast();

	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInstanceDynamic> BeamMID;

	UPROPERTY(Transient)
	TObjectPtr<class UMaterialInstanceDynamic> GroundCorridorMID;

	TWeakObjectPtr<ATestEncounterBoss> OwnerBoss;
	TWeakObjectPtr<APawn> TargetPlayer;

	EShadowLaserPhase Phase = EShadowLaserPhase::StartupDelay;
	float StartupDelay = 0.0f;
	float TrackDuration = 2.0f;
	float FireDelay = 1.0f;
	float Damage = 20.0f;
	float PhaseElapsed = 0.0f;
	float GroundZ = 5.0f;

	FVector BeamOrigin = FVector::ZeroVector;
	FVector BeamDirection2D = FVector::ForwardVector;
	bool bFiredDamage = false;
};
