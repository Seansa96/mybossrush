// Copyright Epic Games, Inc. All Rights Reserved.

#include "ActorVoiceComponent.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

UActorVoiceComponent::UActorVoiceComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UActorVoiceComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopVoice(0.0f);
	Super::EndPlay(EndPlayReason);
}

bool UActorVoiceComponent::HasCueLines(FName CueName) const
{
	const FVoiceCueSet* Existing = VoiceCues.Find(CueName);
	if (!Existing) return false;
	for (const TObjectPtr<USoundBase>& Line : Existing->Lines)
	{
		if (IsValid(Line)) return true;
	}
	return false;
}

void UActorVoiceComponent::EnsureCuePopulated(FName CueName, const FVoiceCueSet& DefaultSet)
{
	if (CueName.IsNone() || DefaultSet.Lines.IsEmpty()) return;
	if (HasCueLines(CueName)) return;

	if (FVoiceCueSet* Existing = VoiceCues.Find(CueName))
	{
		Existing->Lines = DefaultSet.Lines;
	}
	else
	{
		VoiceCues.Add(CueName, DefaultSet);
	}
}

bool UActorVoiceComponent::IsSpeaking() const
{
	if (bHasLiveAudioComponent)
	{
		return IsValid(ActiveVoiceAudio) && ActiveVoiceAudio->IsPlaying();
	}
	const UWorld* World = GetWorld();
	return World != nullptr && SimulatedVoiceEndTime > World->GetTimeSeconds();
}

FName UActorVoiceComponent::GetActiveVoiceCue() const
{
	return IsSpeaking() ? ActiveCueName : NAME_None;
}

void UActorVoiceComponent::StopVoice(float FadeOutDuration)
{
	if (IsValid(ActiveVoiceAudio))
	{
		if (FadeOutDuration > KINDA_SMALL_NUMBER)
		{
			ActiveVoiceAudio->FadeOut(FadeOutDuration, 0.0f);
		}
		else
		{
			ActiveVoiceAudio->Stop();
		}
	}
	ActiveVoiceAudio = nullptr;
	bHasLiveAudioComponent = false;
	ActiveCueName = NAME_None;
	ActiveCuePriority = 0;
	SimulatedVoiceEndTime = -1.0;
}

void UActorVoiceComponent::ResetVoiceState(bool bStopActiveVoice, bool bClearHistory)
{
	if (bStopActiveVoice)
	{
		StopVoice(0.05f);
	}
	if (bClearHistory)
	{
		LastPlayedByCue.Reset();
		LastPlayedSound = nullptr;
		LastPlayedCueName = NAME_None;
		InterruptCutoffCount = 0;
		TotalLinesPlayed = 0;
	}
}

bool UActorVoiceComponent::PlayVoiceCue(FName CueName, bool bForceInterrupt, float OverrideFadeOutSeconds)
{
	if (!bEnableVoice || MasterVolume <= 0.0f || CueName.IsNone())
	{
		return false;
	}

	const FVoiceCueSet* Cue = VoiceCues.Find(CueName);
	if (!Cue || Cue->VolumeMultiplier <= 0.0f)
	{
		return false;
	}

	if (Cue->PlayChance < 1.0f && FMath::FRand() > FMath::Clamp(Cue->PlayChance, 0.0f, 1.0f))
	{
		return false;
	}

	TArray<USoundBase*> Candidates;
	Candidates.Reserve(Cue->Lines.Num());
	for (USoundBase* Line : Cue->Lines)
	{
		if (IsValid(Line))
		{
			Candidates.AddUnique(Line);
		}
	}
	if (Candidates.IsEmpty())
	{
		return false;
	}

	if (IsSpeaking())
	{
		const bool bCanPreempt = bForceInterrupt || (Cue->bInterruptCurrentVoice && Cue->Priority >= ActiveCuePriority);
		if (!bCanPreempt)
		{
			return false;
		}
		const float FadeOut = (OverrideFadeOutSeconds >= 0.0f)
			? OverrideFadeOutSeconds
			: FMath::Max(0.0f, Cue->FadeOutPreviousDuration);
		StopVoice(FadeOut);
		++InterruptCutoffCount;
	}
	else if (IsValid(ActiveVoiceAudio))
	{
		ActiveVoiceAudio = nullptr;
		bHasLiveAudioComponent = false;
	}

	USoundBase* LastForCue = LastPlayedByCue.FindRef(CueName).Get();
	if (Candidates.Num() > 1 && LastForCue)
	{
		Candidates.Remove(LastForCue);
	}
	USoundBase* Chosen = Candidates[FMath::RandRange(0, Candidates.Num() - 1)];

	const float FinalVolume = FMath::Clamp(MasterVolume * Cue->VolumeMultiplier, 0.0f, 2.0f);
	const float MinP = FMath::Clamp(FMath::Min(Cue->PitchMin, Cue->PitchMax), 0.5f, 2.0f);
	const float MaxP = FMath::Clamp(FMath::Max(Cue->PitchMin, Cue->PitchMax), 0.5f, 2.0f);
	const float FinalPitch = FMath::IsNearlyEqual(MinP, MaxP) ? MinP : FMath::FRandRange(MinP, MaxP);

	UWorld* World = GetWorld();
	UAudioComponent* SpawnedAudio = nullptr;
	if (World)
	{
		if (bPlayAs2D || !GetOwner() || !GetOwner()->GetRootComponent())
		{
			SpawnedAudio = UGameplayStatics::SpawnSound2D(
				World,
				Chosen,
				FinalVolume,
				FinalPitch,
				0.0f,
				nullptr,
				false,
				true);
		}
		else
		{
			SpawnedAudio = UGameplayStatics::SpawnSoundAttached(
				Chosen,
				GetOwner()->GetRootComponent(),
				NAME_None,
				FVector::ZeroVector,
				FRotator::ZeroRotator,
				EAttachLocation::KeepRelativeOffset,
				true,
				FinalVolume,
				FinalPitch,
				0.0f,
				AttenuationSettings.Get(),
				nullptr,
				true);
		}
	}

	ActiveVoiceAudio = SpawnedAudio;
	bHasLiveAudioComponent = IsValid(SpawnedAudio);
	ActiveCueName = CueName;
	ActiveCuePriority = Cue->Priority;
	LastPlayedCueName = CueName;
	LastPlayedSound = Chosen;
	LastPlayedByCue.Add(CueName, Chosen);
	++TotalLinesPlayed;

	const float RawDuration = Chosen->GetDuration();
	const float EffectiveDuration = (RawDuration > 0.01f && RawDuration < INDEFINITELY_LOOPING_DURATION)
		? (RawDuration / FMath::Max(0.1f, FinalPitch))
		: 2.0f;
	SimulatedVoiceEndTime = World ? (World->GetTimeSeconds() + EffectiveDuration) : -1.0;

	return true;
}
