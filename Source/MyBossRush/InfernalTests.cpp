#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "InfernalLord.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "AdventurerCharacter.h"
#include "EncounterArenaGate.h"
#include "MyBossRushGameMode.h"
#include "HealthComponent.h"
#include "AbilityComponent.h"
#include "ActorVoiceComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInfernalEncounterTest, "MyBossRush.Infernal.Sequence",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FInfernalEncounterTest::RunTest(const FString&)
{
	UWorld::InitializationValues Settings;
	Settings.AllowAudioPlayback(false).CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Settings);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	auto* Player = World->SpawnActor<AAdventurerCharacter>(FVector(0,0,100), FRotator::ZeroRotator);
	auto* Boss = World->SpawnActor<AInfernalLord>(FVector(500,0,100), FRotator::ZeroRotator);
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();
	World->GetWorldSettings()->NotifyBeginPlay();
	World->GetWorldSettings()->NotifyMatchStarted();
	auto* HP = Player->FindComponentByClass<UHealthComponent>();
	HP->MaxHealth = 5000;
	HP->ResetHealth();
	Boss->ResetEncounter(Player);
	TestTrue(TEXT("Imported clips"), Boss->IdleAnimation && Boss->Roar && Boss->ChannelAnimation && Boss->DeathAnimation);
	TestTrue(TEXT("Infernal boss mesh scaled to towering height (>= 200 cm)"), Boss->BossMesh && Boss->BossMesh->Bounds.BoxExtent.Z * 2.f >= 200.f);
	TestTrue(TEXT("Infernal fire VFX defaults loaded"), Boss->BossFireAuraEffect && Boss->MeteorTrailEffect && Boss->FireBurstEffect && Boss->FlameWallEffect && Boss->ImpAuraEffect);
	Boss->SetEncounterActive(true);
	TestTrue(TEXT("Infernal pull"), Boss->VoiceComponent->GetLastPlayedCue() == FName(TEXT("Pull")));
	for (const TCHAR* Cue : {TEXT("Pull"), TEXT("InfernalCharge"), TEXT("ChargeRelease"),
		TEXT("AbyssalRain"), TEXT("ChaosRain"), TEXT("DanceOfHell"), TEXT("FiresOfEternalRage"),
		TEXT("Interrupted"), TEXT("Eruption"), TEXT("Death")})
		TestTrue(FString::Printf(TEXT("Voice pool %s"), Cue), Boss->VoiceComponent->HasCueLines(FName(Cue)));
	using M = AInfernalLord::EMove;
	auto Finish = [Boss]() { Boss->Tick(Boss->Duration+.001f); };
	Finish();
	TestEqual(TEXT("Dodge window"), Boss->Duration, .5f);
	Finish();
	Finish();
	TestEqual(TEXT("Charge damage"), HP->CurrentHealth, 4980.f);
	TestTrue(TEXT("Charge release grunt"), Boss->VoiceComponent->GetLastPlayedCue() == FName(TEXT("ChargeRelease")));
	TestTrue(TEXT("Stun"), Boss->StunLeft > 0);
	Finish();
	TestFalse(TEXT("Rain cannot be interrupted"), Boss->TryInterruptCast());
	Finish();
	TestEqual(TEXT("Impact count"), Boss->Meteors.Num(), 20);
	Finish();
	Finish();
	TestTrue(TEXT("Rage interruptible"), Boss->IsCurrentCastInterruptible());
	Finish();
	TestTrue(TEXT("Rage reduces recovery"), Boss->Duration < Boss->Recovery);
	Finish();
	Finish();
	TestTrue(TEXT("Fast combo rain"), Boss->Move == M::Rain && Boss->Duration < Boss->RainCast);
	Finish();
	Finish();
	TestTrue(TEXT("Combo wall"), Boss->Move == M::Wall);
	Finish();
	TestEqual(TEXT("Wall launched"), Boss->Walls.Num(), 1);
	Boss->Tick(.016f);
	TestNotNull(TEXT("Wave material loaded"), Boss->WaveMaterial.Get());
	TestEqual(TEXT("Two wave segments"), Boss->WaveMeshes.Num(), 2);
	if (Boss->WaveMeshes.Num() == 2)
	{
		auto* Left = Boss->WaveMeshes[0].Get();
		auto* Right = Boss->WaveMeshes[1].Get();
		const float Separation = FVector::Dist(Left->GetComponentLocation(), Right->GetComponentLocation());
		const float Width = Left->GetProcMeshSection(0)->SectionLocalBox.GetSize().Y;
		TestTrue(TEXT("Visual gap matches damage gap"), FMath::IsNearlyEqual(Separation-Width, Boss->GapWidth, .1f));
		TestFalse(TEXT("Wave does not block movement"), Left->IsCollisionEnabled());
		const FVector Crest = Left->GetProcMeshSection(0)->ProcVertexBuffer[5].Position;
		Boss->Tick(.05f);
		TestFalse(TEXT("Crest animates"), Crest.Equals(Left->GetProcMeshSection(0)->ProcVertexBuffer[5].Position));
	}
	Finish();
	Finish();
	Finish();
	TestEqual(TEXT("Exposed damage"), Boss->Health->ApplyDamage(10), 15.f);
	Finish();
	TestEqual(TEXT("Normal damage restored"), Boss->Health->ApplyDamage(10), 10.f);
	TestEqual(TEXT("Three imps"), Boss->Imps.Num(), 3);
	if (Boss->Imps.Num() == 3)
	{
		TestTrue(TEXT("Chaos Imps visibly scaled (>= 80 cm)"), Boss->Imps[0]->BossMesh && Boss->Imps[0]->BossMesh->Bounds.BoxExtent.Z * 2.f >= 80.f);
		for (auto Imp : Boss->Imps) Imp->Health->ApplyDamage(200);
		TestEqual(TEXT("Last imp immune immediately"), Boss->Imps[2]->Health->CurrentHealth, 150.f);
	}
	Finish();
	TestEqual(TEXT("Only survivor casts"), Boss->Walls.Num(), 1);
	Finish();
	Finish();
	TestEqual(TEXT("Four walls"), Boss->Walls.Num(), 4);
	Boss->Tick(.016f);
	TestEqual(TEXT("All four waves rendered"), Boss->WaveMeshes.Num(), 8);
	HP->SetShield(5000);
	Finish();
	TestTrue(TEXT("Hard wipe"), HP->IsDead());
	Boss->ResetEncounter(Player);
	TestTrue(TEXT("Cleanup"), Boss->Walls.IsEmpty() && Boss->Imps.IsEmpty() && !Boss->IsCasting());
	for (UProceduralMeshComponent* Mesh : Boss->WaveMeshes)
		TestFalse(TEXT("No visible fire after reset"), Mesh->IsVisible());
	Boss->Enter(M::Rage, 3);
	TestTrue(TEXT("Successful interrupt"), Boss->TryInterruptCast());
	TestTrue(TEXT("Interrupt response"), Boss->VoiceComponent->GetLastPlayedCue() == FName(TEXT("Interrupted")));
	TestTrue(TEXT("Own boss music"), Boss->BattleMusic.ToSoftObjectPath().ToString().Contains(TEXT("InfernalBoss")));
	TestEqual(TEXT("No haste"), Boss->SpeedFactor, 1.f);
	Boss->Destroy();
	HP->ResetHealth();
	auto* Mode = World->SpawnActor<AMyBossRushGameMode>();
	Mode->EncounterPlayer = Player;
	Mode->ArenaGate = World->SpawnActor<AEncounterArenaGate>(FVector(-1500,0,100), FRotator::ZeroRotator);
	Mode->Marshal = World->SpawnActor<AActor>();
	Mode->bInitialized = Mode->bHasLobbyGate = true;
	Mode->PlayerStartTransform = Player->GetActorTransform();
	TestFalse(TEXT("Closed menu rejects selection"), Mode->ChooseBoss(true));
	Mode->bSelectingBoss = true;
	TestTrue(TEXT("Lobby accepts selection"), Mode->ChooseBoss(true));
	TestTrue(TEXT("Blueprint loaded"), Mode->InfernalClass && Mode->Boss && Mode->Boss->IsA(Mode->InfernalClass));
	Mode->EnterArenaFromLobby();
	TestTrue(TEXT("Choice survives countdown"), Mode->Boss && Mode->Boss->IsA<AInfernalLord>());
	Mode->bSelectingBoss = true;
	TestFalse(TEXT("No swaps during countdown"), Mode->ChooseBoss(false));
	Mode->ReturnToLobby();
	Mode->bSelectingBoss = true;
	TestTrue(TEXT("Can switch back"), Mode->ChooseBoss(false) && !Mode->Boss->IsA<AInfernalLord>());
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}
#endif
