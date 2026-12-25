// Copyright Epic Games, Inc. All Rights Reserved.

#include "AdventurerAnimInstance.h"

#include "DodgeComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "KismetAnimationLibrary.h"

void UAdventurerAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	APawn* OwnerPawn = TryGetPawnOwner();
	if (!OwnerPawn)
	{
		GroundSpeed = 0.0f;
		LocomotionDirection = 0.0f;
		bIsMoving = false;
		bIsFalling = false;
		bIsDodging = false;
		OrientationWarpingAngle = 0.0f;
		return;
	}

	const FVector Velocity = OwnerPawn->GetVelocity();
	GroundSpeed = Velocity.Size2D();
	bIsMoving = GroundSpeed > MinMovingSpeedThreshold;

	bIsFalling = false;
	if (const ACharacter* OwnerCharacter = Cast<ACharacter>(OwnerPawn))
	{
		if (const UCharacterMovementComponent* MoveComp = OwnerCharacter->GetCharacterMovement())
		{
			bIsFalling = MoveComp->IsFalling();
		}
	}

	bIsDodging = false;
	if (const UDodgeComponent* DodgeComp = OwnerPawn->FindComponentByClass<UDodgeComponent>())
	{
		bIsDodging = DodgeComp->IsDodging();
	}

	if (!bIsMoving)
	{
		LocomotionDirection = 0.0f;
		OrientationWarpingAngle = 0.0f;
		return;
	}

	LocomotionDirection = UKismetAnimationLibrary::CalculateDirection(Velocity, OwnerPawn->GetActorRotation());

	if (!bEnableOrientationWarping || bIsFalling || bIsDodging)
	{
		OrientationWarpingAngle = 0.0f;
		return;
	}

	const float AbsDir = FMath::Abs(LocomotionDirection);
	if (AbsDir <= BackpedalThresholdDegrees)
	{
		// Forward & strafe left/right: warp lower body toward travel direction while upper body counter-rotates toward target.
		OrientationWarpingAngle = FMath::Clamp(LocomotionDirection, -MaxStrafeWarpDegrees, MaxStrafeWarpDegrees);
	}
	else
	{
		// Backpedaling (straight back or diagonal back-left/back-right):
		// Backpedal clips already move legs toward -X, so warp only the angular offset from +-180 deg.
		const float BackOffset = (LocomotionDirection >= 0.0f)
			? (LocomotionDirection - 180.0f)
			: (LocomotionDirection + 180.0f);
		OrientationWarpingAngle = FMath::Clamp(BackOffset, -MaxStrafeWarpDegrees, MaxStrafeWarpDegrees);
	}
}
