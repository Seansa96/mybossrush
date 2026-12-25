// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "AdventurerAnimInstance.generated.h"

/**
 * AnimInstance base class for BP_Adventurer / ABP_Adventurer.
 * Drives the 2D directional locomotion BlendSpace (Direction [-180..180] x Speed [0..600])
 * and Orientation Warping angle for strafing and backpedaling while facing a combat target.
 */
UCLASS()
class MYBOSSRUSH_API UAdventurerAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	/** Horizontal ground speed (cm/s) used as the BlendSpace vertical (Y) axis. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Locomotion|State")
	float GroundSpeed = 0.0f;

	/** Movement direction relative to actor forward in degrees [-180..180] (0=Fwd, +90=Right, -90=Left, +-180=Back). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Locomotion|State")
	float LocomotionDirection = 0.0f;

	/** True while the character is moving faster than MinMovingSpeedThreshold on the ground. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Locomotion|State")
	bool bIsMoving = false;

	/** True while the character is airborne (hands off to ABP_Quinn Jump/Fall/Land). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Locomotion|State")
	bool bIsFalling = false;

	/** True while the character is actively performing a Dodge Roll. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Locomotion|State")
	bool bIsDodging = false;

	/** Computed yaw twist (degrees) fed into the Orientation Warping node to turn the lower body toward movement while keeping upper body facing the target. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Locomotion|State")
	float OrientationWarpingAngle = 0.0f;

	/** Toggle Orientation Warping for strafing/diagonal locomotion. Turn off if you later drop dedicated 8-way strafe clips into BS_Adventurer_Locomotion. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion|Tuning")
	bool bEnableOrientationWarping = true;

	/** Maximum yaw angle (degrees) applied to the lower body by Orientation Warping when strafing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion|Tuning", meta = (ClampMin = "0.0", ClampMax = "90.0", UIMin = "0.0", UIMax = "90.0"))
	float MaxStrafeWarpDegrees = 65.0f;

	/** Absolute direction angle (degrees) above which locomotion is treated as backpedaling rather than forward/strafing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion|Tuning", meta = (ClampMin = "90.0", ClampMax = "165.0", UIMin = "95.0", UIMax = "150.0"))
	float BackpedalThresholdDegrees = 110.0f;

	/** Horizontal speed threshold (cm/s) below which the character is treated as idle (Direction & Warp reset to 0). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Locomotion|Tuning", meta = (ClampMin = "0.0", ClampMax = "100.0", UIMin = "0.0", UIMax = "50.0"))
	float MinMovingSpeedThreshold = 3.0f;
};
