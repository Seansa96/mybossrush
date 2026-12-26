// Copyright Epic Games, Inc. All Rights Reserved.

#include "ArcaneExergyComponent.h"

UArcaneExergyComponent::UArcaneExergyComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UArcaneExergyComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	bool bChanged = false;
	if (RecoveryRemaining > 0.0f)
	{
		RecoveryRemaining = FMath::Max(0.0f, RecoveryRemaining - DeltaTime);
		if (RecoveryRemaining <= KINDA_SMALL_NUMBER)
		{
			RecoveryRemaining = 0.0f;
			bChanged = true;
		}
	}

	if (InvertedRemaining > 0.0f)
	{
		InvertedRemaining = FMath::Max(0.0f, InvertedRemaining - DeltaTime);
		if (InvertedRemaining <= KINDA_SMALL_NUMBER)
		{
			InvertedRemaining = 0.0f;
			bChanged = true;
		}
	}

	if (bChanged)
	{
		OnExergyChanged.Broadcast(this);
	}
}

int32 UArcaneExergyComponent::AddExergyStacks(int32 BaseStacks)
{
	if (BaseStacks <= 0 || IsInRecovery())
	{
		return 0;
	}

	const int32 Gain = BaseStacks * (IsInverted() ? FMath::Max(1, EvocationStackGainMultiplier) : 1);
	ExergyStacks += Gain;
	OnExergyChanged.Broadcast(this);
	return Gain;
}

int32 UArcaneExergyComponent::DumpExergyStacks()
{
	const int32 Dumped = ExergyStacks;
	ExergyStacks = 0;
	InvertedRemaining = 0.0f;
	bHasDumpedStacks = true;
	RecoveryRemaining = FMath::Max(0.1f, RecoveryDuration);
	OnExergyChanged.Broadcast(this);
	return Dumped;
}

void UArcaneExergyComponent::ActivateEvocationAscendance()
{
	RecoveryRemaining = 0.0f;
	ExergyStacks = FMath::Max(1, EvocationStacksGranted);
	InvertedRemaining = FMath::Max(0.1f, EvocationInvertedDuration);
	OnExergyChanged.Broadcast(this);
}

void UArcaneExergyComponent::ResetExergyState()
{
	ExergyStacks = 0;
	bHasDumpedStacks = false;
	RecoveryRemaining = 0.0f;
	InvertedRemaining = 0.0f;
	OnExergyChanged.Broadcast(this);
}

float UArcaneExergyComponent::GetDamageMultiplier() const
{
	if (ExergyStacks <= 0)
	{
		return 1.0f;
	}
	const float PerStack = DamageBonusPerStackPercent * (IsInverted() ? FMath::Max(1.0f, EvocationDamageBonusMultiplier) : 1.0f);
	return 1.0f + static_cast<float>(ExergyStacks) * PerStack * 0.01f;
}

float UArcaneExergyComponent::GetCastTimeMultiplier() const
{
	if (ExergyStacks <= 0)
	{
		return 1.0f;
	}
	if (IsInverted())
	{
		return FMath::Max(MinCastTimeMultiplier, 1.0f - static_cast<float>(ExergyStacks) * InvertedCastTimeReductionPerStackPercent * 0.01f);
	}
	return 1.0f + static_cast<float>(ExergyStacks) * CastTimePenaltyPerStackPercent * 0.01f;
}

float UArcaneExergyComponent::GetManaCostMultiplier() const
{
	if (ExergyStacks <= 0)
	{
		return 1.0f;
	}
	if (IsInverted())
	{
		return FMath::Max(MinManaCostMultiplier, 1.0f - static_cast<float>(ExergyStacks) * InvertedManaCostReductionPerStackPercent * 0.01f);
	}
	return 1.0f + static_cast<float>(ExergyStacks) * ManaCostPenaltyPerStackPercent * 0.01f;
}

float UArcaneExergyComponent::GetManaRegenMultiplier() const
{
	if (IsInRecovery())
	{
		return FMath::Max(1.0f, RecoveryManaRegenMultiplier);
	}
	if (ExergyStacks <= 0)
	{
		return 1.0f;
	}
	if (IsInverted())
	{
		return 1.0f + static_cast<float>(ExergyStacks) * InvertedManaRegenBonusPerStackPercent * 0.01f;
	}
	return FMath::Max(MinManaRegenMultiplier, 1.0f - static_cast<float>(ExergyStacks) * ManaRegenPenaltyPerStackPercent * 0.01f);
}
