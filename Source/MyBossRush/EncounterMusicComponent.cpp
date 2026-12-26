#include "EncounterMusicComponent.h"
#include "ActorVoiceComponent.h"
#include "MyBossRushGameMode.h"
#include "TestEncounterBoss.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Engine/World.h"

UEncounterMusicComponent::UEncounterMusicComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}
void UEncounterMusicComponent::BeginPlay()
{
	Super::BeginPlay();
	if (auto* Mode = Cast<AMyBossRushGameMode>(GetOwner()))
		Definition = Mode->MusicDefinition.LoadSynchronous();
}
void UEncounterMusicComponent::Stop(UAudioComponent*& Audio, float Fade)
{
	if (IsValid(Audio))
	{
		Audio->OnAudioFinished.RemoveAll(this);
		if (Fade > 0.f) { Audio->bAutoDestroy = true; Audio->FadeOut(Fade,0.f); }
		else { Audio->Stop(); Audio->DestroyComponent(); }
	}
	Audio = nullptr;
}
void UEncounterMusicComponent::StopMusic(float Fade)
{
	auto* Audio = Music.Get();
	Stop(Audio,Fade);
	Music = nullptr;
}
void UEncounterMusicComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	StopMusic(0);
	auto* Audio = Victory.Get();
	Stop(Audio,0);
	Victory = nullptr;
	Super::EndPlay(Reason);
}
USoundBase* UEncounterMusicComponent::PickLobbyTrack(const TArray<TObjectPtr<USoundBase>>& Tracks)
{
	Bag.RemoveAll([&](const auto& Sound) {return !IsValid(Sound) || !Tracks.Contains(Sound);});
	if (Bag.IsEmpty()) for (USoundBase* Sound : Tracks) if (IsValid(Sound)) Bag.AddUnique(Sound);
	if (Bag.IsEmpty()) return nullptr;
	TArray<int32> Eligible;
	for (int32 I=0; I<Bag.Num(); ++I) if (Bag[I]!=LastLobby || Bag.Num()==1) Eligible.Add(I);
	const int32 Index = Eligible[FMath::RandRange(0,Eligible.Num()-1)];
	LastLobby = Bag[Index];
	Bag.RemoveAtSwap(Index);
	return LastLobby;
}
void UEncounterMusicComponent::StartMusic(USoundBase* Sound, float Volume)
{
	if (!Sound) return;
	StopMusic(0);
	Music = UGameplayStatics::CreateSound2D(this,Sound,Volume,1.f,0.f,nullptr,false,false);
	if (Music)
	{
		Music->OnAudioFinished.AddDynamic(this,&UEncounterMusicComponent::TrackFinished);
		Music->FadeIn(FMath::Max(0.f,Definition->FadeDuration),1.f);
	}
}
void UEncounterMusicComponent::TrackFinished()
{
	StopMusic(0);
	NextLobbyTime = GetWorld()->GetTimeSeconds()+FMath::Max(0.f,Definition->LobbyGap);
}
void UEncounterMusicComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* Tick)
{
	Super::TickComponent(DeltaTime,TickType,Tick);
	auto* Mode = Cast<AMyBossRushGameMode>(GetOwner());
	if (!Definition || !Mode || GetWorld()->GetNetMode()==NM_DedicatedServer) return;
	const auto Phase = Mode->GetEncounterPhase();
	if (!Definition->bEnabled)
	{
		StopMusic(0);
		auto* Audio = Victory.Get(); Stop(Audio,0); Victory=nullptr;
		LastPhase=255;
		return;
	}
	if (LastPhase!=static_cast<uint8>(Phase))
	{
		StopMusic(Phase==EEncounterPhase::Victory ? Definition->VictoryMusicFade : Definition->FadeDuration);
		auto* Audio = Victory.Get(); Stop(Audio,Definition->VictoryMusicFade); Victory=nullptr;
		LastPhase=static_cast<uint8>(Phase);
		NextLobbyTime=0;
		if (Phase==EEncounterPhase::Victory && Definition->VictoryCue)
		{
			Victory=UGameplayStatics::CreateSound2D(this,Definition->VictoryCue,Definition->VictoryVolume,1.f,0.f,nullptr,false,false);
			if (Victory) Victory->Play();
		}
	}
	const auto* Voice=IsValid(Mode->Boss) ? Mode->Boss->FindComponentByClass<UActorVoiceComponent>() : nullptr;
	const bool Speaking=Voice && Voice->IsSpeaking();
	const float Duck=Speaking ? FMath::Clamp(Definition->VoiceDucking,0.f,1.f) : 1.f;
	if (Phase==EEncounterPhase::Lobby && !Music && GetWorld()->GetTimeSeconds()>=NextLobbyTime)
		StartMusic(PickLobbyTrack(Definition->LobbyTracks),Definition->LobbyVolume);
	else if (Phase==EEncounterPhase::Active && !Music)
		StartMusic(IsValid(Mode->Boss) && !Mode->Boss->BattleMusic.IsNull()
			? Mode->Boss->BattleMusic.LoadSynchronous() : Definition->BossTrack.Get(),Definition->BossVolume);
	if (Music) Music->SetVolumeMultiplier((Phase==EEncounterPhase::Lobby ? Definition->LobbyVolume : Definition->BossVolume)*Duck);
	if (Victory) Victory->SetVolumeMultiplier(Definition->VictoryVolume*Duck);
}
