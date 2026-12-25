// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ActorVoiceComponent.generated.h"

class UAudioComponent;
class USoundAttenuation;
class USoundBase;

namespace BossVoiceCues
{
	inline const FName Pull(TEXT("Pull"));
	inline const FName ConeCleave(TEXT("ConeCleave"));
	inline const FName SoulBolt(TEXT("SoulBolt"));
	inline const FName GrandCataclysm(TEXT("GrandCataclysm"));
	inline const FName ShacklesOfNight(TEXT("ShacklesOfNight"));
	inline const FName ShacklesBroken(TEXT("ShacklesBroken"));
	inline const FName ShadowLaser(TEXT("ShadowLaser"));
	inline const FName Interrupted(TEXT("Interrupted"));
	inline const FName Death(TEXT("Death"));
}

namespace VendorVoiceCues
{
	inline const FName Greeting(TEXT("Greeting"));
	inline const FName Farewell(TEXT("Farewell"));
}

USTRUCT(BlueprintType)
struct MYBOSSRUSH_API FVoiceCueSet
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice")
	TArray<TObjectPtr<USoundBase>> Lines;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice", meta=(ClampMin="0.0", ClampMax="2.0", UIMin="0.0", UIMax="1.5"))
	float VolumeMultiplier = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice", meta=(ClampMin="0.5", ClampMax="2.0", UIMin="0.8", UIMax="1.2"))
	float PitchMin = 0.98f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice", meta=(ClampMin="0.5", ClampMax="2.0", UIMin="0.8", UIMax="1.2"))
	float PitchMax = 1.02f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice", meta=(ClampMin="0.0", ClampMax="1.0", UIMin="0.0", UIMax="1.0"))
	float PlayChance = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice", meta=(ClampMin="0", ClampMax="100", UIMin="0", UIMax="100"))
	int32 Priority = 10;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice")
	bool bInterruptCurrentVoice = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice", meta=(ClampMin="0.0", ClampMax="1.0", UIMin="0.0", UIMax="0.3"))
	float FadeOutPreviousDuration = 0.04f;
};

/**
 * Reusable single-channel voice component for bosses and actors.
 * Supports named random voiceline pools (no immediate repeats), priority preemption,
 * and instant mid-sentence cutoffs (e.g., when interrupting a boss cast).
 */
UCLASS(ClassGroup=(Audio), meta=(BlueprintSpawnableComponent))
class MYBOSSRUSH_API UActorVoiceComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UActorVoiceComponent();
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice")
	bool bEnableVoice = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice", meta=(ClampMin="0.0", ClampMax="2.0", UIMin="0.0", UIMax="1.5"))
	float MasterVolume = 1.0f;

	/** True = 2D arena-wide boss yells preserving stereo spectral effects; False = 3D attached audio on owner root. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice")
	bool bPlayAs2D = true;

	/** Optional attenuation used when bPlayAs2D is false. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice")
	TObjectPtr<USoundAttenuation> AttenuationSettings = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Voice")
	TMap<FName, FVoiceCueSet> VoiceCues;

	/** Play a random non-repeating voiceline from the named cue pool. */
	UFUNCTION(BlueprintCallable, Category="Voice")
	bool PlayVoiceCue(FName CueName, bool bForceInterrupt = false, float OverrideFadeOutSeconds = -1.0f);

	/** Stop any currently playing voice line (0.0s = hard instant cutoff). */
	UFUNCTION(BlueprintCallable, Category="Voice")
	void StopVoice(float FadeOutDuration = 0.0f);

	/** Reset transient voice playback state between encounters. */
	UFUNCTION(BlueprintCallable, Category="Voice")
	void ResetVoiceState(bool bStopActiveVoice = true, bool bClearHistory = false);

	UFUNCTION(BlueprintPure, Category="Voice")
	bool IsSpeaking() const;

	UFUNCTION(BlueprintPure, Category="Voice")
	FName GetActiveVoiceCue() const;

	UFUNCTION(BlueprintPure, Category="Voice")
	USoundBase* GetLastPlayedSound() const { return LastPlayedSound.Get(); }

	UFUNCTION(BlueprintPure, Category="Voice")
	FName GetLastPlayedCue() const { return LastPlayedCueName; }

	UFUNCTION(BlueprintPure, Category="Voice")
	int32 GetInterruptCutoffCount() const { return InterruptCutoffCount; }

	UFUNCTION(BlueprintPure, Category="Voice")
	int32 GetTotalLinesPlayed() const { return TotalLinesPlayed; }

	/** Non-destructively populates a cue only if it is missing or has no valid lines. */
	void EnsureCuePopulated(FName CueName, const FVoiceCueSet& DefaultSet);

	bool HasCueLines(FName CueName) const;

private:
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> ActiveVoiceAudio = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> LastPlayedSound = nullptr;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<USoundBase>> LastPlayedByCue;

	FName ActiveCueName = NAME_None;
	FName LastPlayedCueName = NAME_None;
	int32 ActiveCuePriority = 0;
	bool bHasLiveAudioComponent = false;
	double SimulatedVoiceEndTime = -1.0;
	int32 InterruptCutoffCount = 0;
	int32 TotalLinesPlayed = 0;
};
