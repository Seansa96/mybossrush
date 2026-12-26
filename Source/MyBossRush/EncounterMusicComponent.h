#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/DataAsset.h"
#include "EncounterMusicComponent.generated.h"

class USoundBase;
class UAudioComponent;

UCLASS(BlueprintType)
class MYBOSSRUSH_API UEncounterMusicDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Music") TArray<TObjectPtr<USoundBase>> LobbyTracks;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Music") TObjectPtr<USoundBase> BossTrack;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Music") TObjectPtr<USoundBase> VictoryCue;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Music") bool bEnabled = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Music", meta=(ClampMin="0", ClampMax="1", UIMin="0", UIMax="1")) float LobbyVolume = .22f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Music", meta=(ClampMin="0", ClampMax="1", UIMin="0", UIMax="1")) float BossVolume = .28f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Music", meta=(ClampMin="0", ClampMax="1", UIMin="0", UIMax="1")) float VictoryVolume = .12f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Music", meta=(ClampMin="0", ClampMax="1", UIMin="0", UIMax="1")) float VoiceDucking = .25f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Music", meta=(ClampMin="0", UIMin="0", UIMax="3")) float FadeDuration = .6f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Music", meta=(ClampMin="0", UIMin="0", UIMax="1")) float VictoryMusicFade = .12f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Music", meta=(ClampMin="0", UIMin="0", UIMax="15")) float LobbyGap = 2.5f;
};

UCLASS(ClassGroup=(Audio), meta=(BlueprintSpawnableComponent))
class MYBOSSRUSH_API UEncounterMusicComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UEncounterMusicComponent();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick) override;
	USoundBase* PickLobbyTrack(const TArray<TObjectPtr<USoundBase>>& Tracks);
private:
	UPROPERTY(Transient) TObjectPtr<UEncounterMusicDefinition> Definition;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Music;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> Victory;
	UPROPERTY(Transient) TArray<TObjectPtr<USoundBase>> Bag;
	UPROPERTY(Transient) TObjectPtr<USoundBase> LastLobby;
	uint8 LastPhase = 255;
	double NextLobbyTime = 0;
	void Stop(UAudioComponent*& Audio, float Fade);
	void StopMusic(float Fade);
	void StartMusic(USoundBase* Sound, float Volume);
	UFUNCTION() void TrackFinished();
};
