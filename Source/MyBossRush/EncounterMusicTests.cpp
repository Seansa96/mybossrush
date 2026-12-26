#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "EncounterMusicComponent.h"
#include "Sound/SoundWave.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMusicShuffleTest,"MyBossRush.Music.Shuffle",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FMusicShuffleTest::RunTest(const FString&)
{
	auto* Music=NewObject<UEncounterMusicComponent>();
	TArray<TObjectPtr<USoundBase>> Tracks;
	for(int32 I=0;I<6;++I) Tracks.Add(NewObject<USoundWave>());
	TSet<USoundBase*> Picked;
	USoundBase* Last=nullptr;
	for(int32 I=0;I<6;++I) {Last=Music->PickLobbyTrack(Tracks);Picked.Add(Last);}
	TestEqual(TEXT("Each track selected once per bag"),Picked.Num(),6);
	TestTrue(TEXT("Cycle boundary does not repeat"),Music->PickLobbyTrack(Tracks)!=Last);
	TArray<TObjectPtr<USoundBase>> Empty;
	TestNull(TEXT("Empty playlist is silent"),Music->PickLobbyTrack(Empty));
	Tracks={nullptr,Last,Last};
	TestTrue(TEXT("Single valid track works"),Music->PickLobbyTrack(Tracks)==Last);
	return true;
}
#endif
