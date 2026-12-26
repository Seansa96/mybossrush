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

	// 1. Opening pull breather: nothing casts before FirstChargeDelay (5s), then Infernal Charge starts at 5s
	TestTrue(TEXT("Boss starts in opening Rest breather"), Boss->Move == M::Rest && !Boss->IsCasting());
	Boss->Tick(4.5f);
	TestTrue(TEXT("Still breathing before 5s"), Boss->Move == M::Rest);
	Boss->Tick(0.6f);
	TestTrue(TEXT("First Infernal Charge starts at 5s"), Boss->Move == M::Track);
	Finish();
	TestEqual(TEXT("Dodge window"), Boss->Duration, .5f);
	Finish();
	Finish();
	TestEqual(TEXT("Charge damage"), HP->CurrentHealth, 4980.f);
	TestTrue(TEXT("Charge release grunt"), Boss->VoiceComponent->GetLastPlayedCue() == FName(TEXT("ChargeRelease")));
	TestTrue(TEXT("Stun"), Boss->StunLeft > 0);
	TestTrue(TEXT("Recovery breather after Charge"), Boss->Move == M::Rest);

	// 2. At 10s+ (after recovery), Fires of Eternal Rage fires (1st priority, interruptible, applies haste if completed)
	Finish();
	TestTrue(TEXT("First Fires of Eternal Rage starts at >= 10s"), Boss->Move == M::Rage);
	TestTrue(TEXT("Rage interruptible"), Boss->IsCurrentCastInterruptible());
	Finish();
	TestTrue(TEXT("Rage reduces recovery via HasteFactor"), Boss->Move == M::Rest && Boss->Duration < Boss->Recovery);

	// 3. At 15s+ (after recovery), Abyssal Rain fires (2nd priority, uninterruptible, 20 meteors)
	Finish();
	TestTrue(TEXT("First Abyssal Rain starts at >= 15s"), Boss->Move == M::Rain);
	TestFalse(TEXT("Rain cannot be interrupted"), Boss->TryInterruptCast());
	Finish();
	TestEqual(TEXT("Impact count"), Boss->Meteors.Num(), 20);
	Finish();

	// 4. At 20s+, Dance of Hell combo starts -> Fast Rain -> Wall of Flame -> Charge -> Exposed (+50% dmg) -> restores normal dmg
	Finish();
	while (Boss->Move == M::Rest && Boss->EncounterElapsed < 25.f) Boss->Tick(0.5f);
	TestTrue(TEXT("Dance of Hell starts around 20s"), Boss->Move == M::Dance);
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
	TestTrue(TEXT("Exposed phase after Dance combo"), Boss->Move == M::Exposed);
	TestEqual(TEXT("Exposed damage"), Boss->Health->ApplyDamage(10), 15.f);
	Finish();
	TestEqual(TEXT("Normal damage restored"), Boss->Health->ApplyDamage(10), 10.f);
	TestFalse(TEXT("Combo flag cleared after Exposed"), Boss->bCombo);

	// 5. Core priority check: when Rage, Rain, and Charge are all off cooldown simultaneously, priority is Rage (1st) > Rain (2nd) > Charge (3rd)
	Boss->EncounterElapsed = 40.f;
	Boss->NextChaosTime = 45.f;
	Boss->NextDanceTime = 60.f;
	Boss->NextRageTime = 35.f;
	Boss->NextRainTime = 35.f;
	Boss->NextChargeTime = 35.f;
	TestEqual(TEXT("Priority 1: Fires of Eternal Rage"), Boss->PickNextScheduledAbility(), M::Rage);
	Boss->NextRageTime = 55.f;
	TestEqual(TEXT("Priority 2: Abyssal Rain"), Boss->PickNextScheduledAbility(), M::Rain);
	Boss->NextRainTime = 50.f;
	TestEqual(TEXT("Priority 3: Infernal Charge"), Boss->PickNextScheduledAbility(), M::Track);

	// 6. At 45s+, Chaos Rain summons 3 Chaos Imps; killing 2 makes 3rd immune and survivor launches 1 wall
	Boss->EncounterElapsed = 45.f;
	Boss->Move = M::Rest;
	Boss->Age = Boss->Duration = 0.01f;
	Boss->Tick(0.02f);
	TestTrue(TEXT("Chaos Rain starts at 45s"), Boss->Move == M::Chaos);
	TestEqual(TEXT("Three imps"), Boss->Imps.Num(), 3);
	if (Boss->Imps.Num() == 3)
	{
		TestTrue(TEXT("Chaos Imps visibly scaled (>= 80 cm)"), Boss->Imps[0]->BossMesh && Boss->Imps[0]->BossMesh->Bounds.BoxExtent.Z * 2.f >= 80.f);
		for (auto Imp : Boss->Imps) Imp->Health->ApplyDamage(200);
		TestEqual(TEXT("Last imp immune immediately"), Boss->Imps[2]->Health->CurrentHealth, 150.f);
	}
	Finish();
	TestEqual(TEXT("Only survivor casts"), Boss->Walls.Num(), 1);

	// 7. At 2 minutes (120s), if mid-cast, finishes current ability then immediately triggers Eruption -> 4 walls -> hard wipe
	Boss->EncounterElapsed = 119.f;
	Boss->Enter(M::Rage, 3.f);
	Boss->Tick(1.5f); // Now at 120.5s, still mid-cast
	TestTrue(TEXT("Still finishes active cast past 120s"), Boss->Move == M::Rage);
	Finish();
	TestTrue(TEXT("Eruption starts immediately after active cast finishes at >= 120s"), Boss->Move == M::Eruption);
	Finish();
	TestEqual(TEXT("Four walls"), Boss->Walls.Num(), 4);
	Boss->Tick(.016f);
	TestEqual(TEXT("All four waves rendered"), Boss->WaveMeshes.Num(), 8);
	HP->SetShield(5000);
	Finish();
	TestTrue(TEXT("Hard wipe"), HP->IsDead());

	// 8. Reset, Interrupt, Music, and Lobby selection
	Boss->ResetEncounter(Player);
	TestTrue(TEXT("Cleanup"), Boss->Walls.IsEmpty() && Boss->Imps.IsEmpty() && !Boss->IsCasting());
	for (UProceduralMeshComponent* Mesh : Boss->WaveMeshes)
		TestFalse(TEXT("No visible fire after reset"), Mesh->IsVisible());
	Boss->SpeedFactor = 1.f;
	Boss->Enter(M::Rage, 3);
	TestTrue(TEXT("Successful interrupt"), Boss->TryInterruptCast());
	TestTrue(TEXT("Interrupt response"), Boss->VoiceComponent->GetLastPlayedCue() == FName(TEXT("Interrupted")));
	TestTrue(TEXT("Interrupt puts Rage on cooldown"), Boss->NextRageTime >= Boss->EncounterElapsed + Boss->RageCooldown - 0.01f);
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
