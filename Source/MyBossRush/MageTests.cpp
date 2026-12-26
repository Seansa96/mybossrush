// Copyright Epic Games, Inc. All Rights Reserved.

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "AbilityComponent.h"
#include "AbilityDefinition.h"
#include "ArcaneExergyComponent.h"
#include "AutoAttackComponent.h"
#include "CombatStatsComponent.h"
#include "CombatStatusComponent.h"
#include "CombatTargetingComponent.h"
#include "DodgeComponent.h"
#include "EncounterArenaGate.h"
#include "EncounterHUDWidget.h"
#include "HealthComponent.h"
#include "InfernalLord.h"
#include "MageCharacter.h"
#include "MyBossRushGameMode.h"
#include "ResourceComponent.h"
#include "TestEncounterBoss.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"

namespace MageTests
{
struct FMageFixture
{
	UWorld* World = nullptr;
	AMageCharacter* Mage = nullptr;
	ATestEncounterBoss* Boss = nullptr;
	UAbilityComponent* Abilities = nullptr;
	UArcaneExergyComponent* Exergy = nullptr;
	UCombatStatsComponent* Stats = nullptr;
	UCombatStatusComponent* Statuses = nullptr;
	UCombatTargetingComponent* Targeting = nullptr;
	UResourceComponent* Resources = nullptr;
	UHealthComponent* Health = nullptr;
	UDodgeComponent* Dodge = nullptr;

	bool Initialize(FAutomationTestBase& Test)
	{
		UWorld::InitializationValues Values;
		Values.AllowAudioPlayback(false).CreatePhysicsScene(true).CreateNavigation(false)
			.CreateAISystem(false).ShouldSimulatePhysics(true).CreateFXSystem(true);
		World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true,
			ERHIFeatureLevel::Num, &Values);
		if (!Test.TestNotNull(TEXT("Mage test world created"), World)) return false;
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);

		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		Mage = World->SpawnActor<AMageCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator, Spawn);
		Boss = World->SpawnActor<ATestEncounterBoss>(FVector(1200.f, 0.f, 100.f), FRotator(0.f, 180.f, 0.f), Spawn);
		if (!Test.TestNotNull(TEXT("Mage spawned"), Mage) || !Test.TestNotNull(TEXT("Sevarog boss spawned"), Boss))
		{
			return false;
		}

		World->InitializeActorsForPlay(FURL());
		World->BeginPlay();
		World->GetWorldSettings()->NotifyBeginPlay();
		World->GetWorldSettings()->NotifyMatchStarted();

		Mage->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
		Boss->ResetEncounter(Mage);
		Boss->SetEncounterActive(false);

		Abilities = Mage->FindComponentByClass<UAbilityComponent>();
		Exergy = Mage->ArcaneExergyComponent;
		Stats = Mage->FindComponentByClass<UCombatStatsComponent>();
		Statuses = Mage->FindComponentByClass<UCombatStatusComponent>();
		Targeting = Mage->FindComponentByClass<UCombatTargetingComponent>();
		Resources = Mage->FindComponentByClass<UResourceComponent>();
		Health = Mage->FindComponentByClass<UHealthComponent>();
		Dodge = Mage->FindComponentByClass<UDodgeComponent>();

		if (!Test.TestNotNull(TEXT("Mage AbilityComponent"), Abilities) ||
			!Test.TestNotNull(TEXT("Mage ArcaneExergyComponent"), Exergy) ||
			!Test.TestNotNull(TEXT("Mage CombatStatsComponent"), Stats) ||
			!Test.TestNotNull(TEXT("Mage CombatStatusComponent"), Statuses) ||
			!Test.TestNotNull(TEXT("Mage Targeting"), Targeting) ||
			!Test.TestNotNull(TEXT("Mage ResourceComponent"), Resources) ||
			!Test.TestNotNull(TEXT("Mage HealthComponent"), Health) ||
			!Test.TestNotNull(TEXT("Mage DodgeComponent"), Dodge))
		{
			return false;
		}

		// Disable crit randomness by default for deterministic damage assertions (re-enabled in crit check)
		Stats->BaseCritChancePercent = 0.0f;
		// Keep Mana regen controllable in unit checks
		for (FResourceData& R : Resources->Resources)
		{
			R.bRegeneratesAutomatically = false;
			R.MaxValue = 1000.0f;
			R.CurrentValue = 1000.0f;
		}
		Boss->Health->MaxHealth = 5000.0f;
		Boss->Health->ResetHealth();
		Abilities->bCombatEnabled = true;
		return Test.TestTrue(TEXT("Boss targeted at 1200 cm range"), Targeting->SetTarget(Boss));
	}

	void Advance(float Seconds, float Step = 0.01f)
	{
		float Remaining = Seconds;
		while (Remaining > KINDA_SMALL_NUMBER)
		{
			const float Dt = FMath::Min(Step, Remaining);
			++GFrameCounter;
			World->Tick(LEVELTICK_All, Dt);
			Remaining -= Dt;
		}
	}

	~FMageFixture()
	{
		if (World)
		{
			World->DestroyWorld(false);
			GEngine->DestroyWorldContext(World);
		}
	}
};
} // namespace MageTests

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FMageSlice1FoundationTest,
	"MyBossRush.Mage.Slice1.CoreKitExergySpellstealAndClassSwap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FMageSlice1FoundationTest::RunTest(const FString& Parameters)
{
	using namespace MageTests;
	FMageFixture Fix;
	if (!Fix.Initialize(*this))
	{
		return false;
	}

	// 1. Verify Mage baseline identity: no auto-attack, 2200 cm range, 8 baseline spells loaded from DataAssets
	TestFalse(TEXT("Mage disables auto-attack"), Fix.Mage->bUseAutoAttack);
	const UAutoAttackComponent* AutoAttack = Fix.Mage->FindComponentByClass<UAutoAttackComponent>();
	TestFalse(TEXT("Mage AutoAttackComponent combat disabled"), AutoAttack && AutoAttack->bCombatEnabled);
	TestTrue(TEXT("Mage ranged AbilityRange >= 2200 cm"), Fix.Abilities->AbilityRange >= 2200.0f);
	TestEqual(TEXT("Mage starts with 8 baseline abilities"), Fix.Abilities->KnownAbilities.Num(), 8);

	UAbilityDefinition* Blast = Fix.Mage->ArcaneBlastDefinition;
	UAbilityDefinition* Missiles = Fix.Mage->ArcaneMissilesDefinition;
	UAbilityDefinition* Pulse = Fix.Mage->ArcanePulseDefinition;
	UAbilityDefinition* Wrath = Fix.Mage->ArcaneWrathDefinition;
	UAbilityDefinition* Spellsteal = Fix.Mage->SpellstealDefinition;
	UAbilityDefinition* Blink = Fix.Mage->BlinkDefinition;
	UAbilityDefinition* Ward = Fix.Mage->ArcaneWardDefinition;
	UAbilityDefinition* Evocation = Fix.Mage->EvocationDefinition;
	if (!TestNotNull(TEXT("DA_Mage_ArcaneBlast loaded"), Blast) ||
		!TestNotNull(TEXT("DA_Mage_ArcaneMissiles loaded"), Missiles) ||
		!TestNotNull(TEXT("DA_Mage_ArcanePulse loaded"), Pulse) ||
		!TestNotNull(TEXT("DA_Mage_ArcaneWrath loaded"), Wrath) ||
		!TestNotNull(TEXT("DA_Mage_Spellsteal loaded"), Spellsteal) ||
		!TestNotNull(TEXT("DA_Mage_Blink loaded"), Blink) ||
		!TestNotNull(TEXT("DA_Mage_ArcaneWard loaded"), Ward) ||
		!TestNotNull(TEXT("DA_Mage_Evocation loaded"), Evocation))
	{
		return false;
	}

	// 2. Caster stats: Intellect scaling, Haste cast/GCD reduction, and 1.75x Crit multiplier
	const float BaseSpellMult = Fix.Stats->GetSpellDamageMultiplier();
	TestTrue(TEXT("BaseIntellect=10 yields >1.0 spell multiplier"), BaseSpellMult > 1.05f);
	const float BlastCast0 = Fix.Abilities->GetEffectiveCastTime(Blast);
	Fix.Stats->BaseHastePercent = 25.0f;
	const float BlastCastHasted = Fix.Abilities->GetEffectiveCastTime(Blast);
	TestTrue(TEXT("Haste reduces Arcane Blast cast time"), BlastCastHasted < BlastCast0 - 0.1f);
	const float WrathCastHasted = Fix.Abilities->GetEffectiveCastTime(Wrath);
	TestEqual(TEXT("Arcane Wrath cast time stays constant 3.0s despite Haste"), WrathCastHasted, 3.0f, 0.01f);
	Fix.Stats->BaseHastePercent = 0.0f;

	// 3. Planted cast (Arcane Blast): takes cast time, deals Intellect-scaled damage, grants +1 Exergy
	const float BossHP0 = Fix.Boss->Health->CurrentHealth;
	TestTrue(TEXT("Arcane Blast starts casting at 1200 cm range"), Fix.Abilities->UseAbility(Blast));
	TestTrue(TEXT("Mage is actively casting"), Fix.Abilities->IsCastingOrChanneling());
	TestEqual(TEXT("No damage dealt before cast finishes"), Fix.Boss->Health->CurrentHealth, BossHP0, 0.01f);

	// 4. Arcane Ward usable MID-CAST without canceling cast, grants 40% DR for 6s
	TestTrue(TEXT("Arcane Ward usable while casting Arcane Blast"), Fix.Abilities->UseAbility(Ward));
	TestTrue(TEXT("Arcane Blast cast continues after Arcane Ward"), Fix.Abilities->IsCastingOrChanneling());
	TestTrue(TEXT("Arcane Ward grants 40% DR (0.60x damage taken)"), FMath::IsNearlyEqual(Fix.Statuses->GetDamageTakenMultiplier(), 0.60f, 0.01f));
	const float MageHPBeforeHit = Fix.Health->CurrentHealth;
	Fix.Health->ApplyDamage(50.0f * Fix.Statuses->GetDamageTakenMultiplier());
	TestEqual(TEXT("Arcane Ward mitigates 50 raw dmg to 30"), MageHPBeforeHit - Fix.Health->CurrentHealth, 30.0f, 0.5f);

	// Finish Arcane Blast cast
	Fix.Advance(1.65f);
	TestFalse(TEXT("Arcane Blast cast completed"), Fix.Abilities->IsCastingOrChanneling());
	const float FirstBlastDmg = BossHP0 - Fix.Boss->Health->CurrentHealth;
	TestTrue(TEXT("Arcane Blast dealt Intellect-scaled damage"), FirstBlastDmg > Blast->BaseDamage);
	TestEqual(TEXT("Arcane Blast granted 1 Exergy stack"), Fix.Exergy->GetExergyStacks(), 1);

	// 5. Movement & Dodge cancel planted casts
	TestTrue(TEXT("Start 2nd Arcane Blast"), Fix.Abilities->UseAbility(Blast));
	TestTrue(TEXT("Casting before movement"), Fix.Abilities->IsCastingOrChanneling());
	for (int32 StepIdx = 0; StepIdx < 5; ++StepIdx)
	{
		Fix.Mage->AddMovementInput(FVector(1.f, 0.f, 0.f), 1.0f);
		Fix.Advance(0.02f);
	}
	TestFalse(TEXT("Movement cancels planted cast"), Fix.Abilities->IsCastingOrChanneling());
	Fix.Mage->GetCharacterMovement()->StopMovementImmediately();

	Fix.Advance(1.1f); // clear GCD
	TestTrue(TEXT("Start 3rd Arcane Blast"), Fix.Abilities->UseAbility(Blast));
	TestTrue(TEXT("Dodge succeeds during cast"), Fix.Dodge->TryDodge());
	TestFalse(TEXT("Dodge cancels planted cast"), Fix.Abilities->IsCastingOrChanneling());
	Fix.Advance(1.1f);

	// 6. Channeled Arcane Missiles fires 4 ticks and grants +1 Exergy; scales with Exergy
	const float CostAt1 = Fix.Abilities->GetEffectiveManaCost(Blast);
	const float CastAt1 = Fix.Abilities->GetEffectiveCastTime(Blast);
	TestTrue(TEXT("Exergy stack increases Blast Mana cost"), CostAt1 > Blast->ManaCost);
	TestTrue(TEXT("Exergy stack increases Blast cast time"), CastAt1 > Blast->CastTime);

	const float BossHPBeforeMissiles = Fix.Boss->Health->CurrentHealth;
	TestTrue(TEXT("Arcane Missiles starts channeling"), Fix.Abilities->UseAbility(Missiles));
	TestTrue(TEXT("IsChanneling true during Arcane Missiles"), Fix.Abilities->IsChanneling());
	const float MissilesDur = Fix.Abilities->GetEffectiveCastTime(Missiles);
	Fix.Advance(MissilesDur + 0.15f);
	TestFalse(TEXT("Arcane Missiles channel finished"), Fix.Abilities->IsCastingOrChanneling());
	TestTrue(TEXT("Arcane Missiles dealt multi-tick damage"), Fix.Boss->Health->CurrentHealth < BossHPBeforeMissiles - 25.0f);
	TestEqual(TEXT("Arcane Missiles granted +1 Exergy (now 2)"), Fix.Exergy->GetExergyStacks(), 2);

	// 7. Instant filler Arcane Pulse grants +1 Exergy (now 3) and rolls 1.75x Crit at 100% crit
	Fix.Advance(1.1f);
	Fix.Stats->BaseCritChancePercent = 100.0f;
	const float BossHPBeforePulse = Fix.Boss->Health->CurrentHealth;
	TestTrue(TEXT("Arcane Pulse fires instantly"), Fix.Abilities->UseAbility(Pulse));
	const float PulseCritDmg = BossHPBeforePulse - Fix.Boss->Health->CurrentHealth;
	const float ExpectedPulseNonCrit = Pulse->BaseDamage * Fix.Stats->GetSpellDamageMultiplier() * Fix.Exergy->GetDamageMultiplier();
	// Note: Exergy stack was added AFTER damage calc so Pulse used 2 stacks; verify crit bumped it well above non-crit
	TestTrue(TEXT("100% Crit deals ~1.75x spell damage"), PulseCritDmg > ExpectedPulseNonCrit * 1.4f);
	TestEqual(TEXT("Arcane Pulse granted +1 Exergy (now 3)"), Fix.Exergy->GetExergyStacks(), 3);
	Fix.Stats->BaseCritChancePercent = 0.0f;

	// 8. Evocation blocked while stacks > 0 or before first dump
	Fix.Advance(1.1f);
	TestFalse(TEXT("Evocation blocked before dumping stacks"), Fix.Abilities->CanUseAbility(Evocation));

	// 9. Arcane Wrath: constant 3.0s cast unaffected by 3 Exergy stacks, dumps stacks for BaseDamage * 3, triggers 10s Recovery
	TestEqual(TEXT("Arcane Wrath cast time unaffected by 3 Exergy stacks (still 3.0s)"),
		Fix.Abilities->GetEffectiveCastTime(Wrath), 3.0f, 0.01f);
	const float BossHPBeforeWrath = Fix.Boss->Health->CurrentHealth;
	TestTrue(TEXT("Arcane Wrath starts 3.0s cast"), Fix.Abilities->UseAbility(Wrath));
	Fix.Advance(3.15f);
	const float WrathDmg = BossHPBeforeWrath - Fix.Boss->Health->CurrentHealth;
	const float ExpectedWrath = Wrath->BaseDamage * 3.0f * Fix.Stats->GetSpellDamageMultiplier();
	TestEqual(TEXT("Arcane Wrath deals BaseDamage * DumpedStacks * Intellect"), WrathDmg, ExpectedWrath, 1.0f);
	TestEqual(TEXT("Arcane Wrath dumps Exergy to 0"), Fix.Exergy->GetExergyStacks(), 0);
	TestTrue(TEXT("Arcane Wrath enters 10s Recovery"), Fix.Exergy->IsInRecovery());
	TestTrue(TEXT("Recovery boosts Mana regen multiplier (>= 4x)"), Fix.Exergy->GetManaRegenMultiplier() >= 3.99f);

	// During Recovery, casting Arcane Blast does NOT grant new Exergy stacks
	Fix.Advance(1.1f);
	TestTrue(TEXT("Blast during Recovery still casts"), Fix.Abilities->UseAbility(Blast));
	Fix.Advance(1.65f);
	TestEqual(TEXT("Recovery blocks new Exergy stack gain"), Fix.Exergy->GetExergyStacks(), 0);

	// 10. Evocation now usable at 0 stacks after dump! 5s channel -> 10 stacks + 10s Inverted Exergy
	TestTrue(TEXT("Evocation usable at 0 stacks after dump"), Fix.Abilities->CanUseAbility(Evocation));
	TestTrue(TEXT("Evocation starts 5.0s channel"), Fix.Abilities->UseAbility(Evocation));
	Fix.Advance(5.15f);
	TestFalse(TEXT("Evocation channel finished"), Fix.Abilities->IsCastingOrChanneling());
	TestEqual(TEXT("Evocation grants 10 Exergy stacks"), Fix.Exergy->GetExergyStacks(), 10);
	TestTrue(TEXT("Evocation activates 10s Inverted Exergy"), Fix.Exergy->IsInverted());
	TestTrue(TEXT("Inverted Exergy shortens Blast cast time (< 1.5s)"),
		Fix.Abilities->GetEffectiveCastTime(Blast) < Blast->CastTime);
	TestTrue(TEXT("Inverted Exergy reduces Blast Mana cost (< 12)"),
		Fix.Abilities->GetEffectiveManaCost(Blast) < Blast->ManaCost);
	TestTrue(TEXT("Inverted Exergy boosts Mana regen (> 1.0x)"),
		Fix.Exergy->GetManaRegenMultiplier() > 1.5f);
	TestTrue(TEXT("Inverted Exergy doubles Exergy damage bonus (10 stacks -> >= 3.4x)"),
		Fix.Exergy->GetDamageMultiplier() >= 3.39f);

	// Casting Arcane Blast during Inverted Exergy grants +2 stacks instead of +1 (10 -> 12, uncapped!)
	Fix.Advance(1.1f);
	TestTrue(TEXT("Arcane Blast during Evocation"), Fix.Abilities->UseAbility(Blast));
	Fix.Advance(1.6f);
	TestEqual(TEXT("Inverted Exergy grants +2 stacks/cast (10 -> 12 uncapped)"), Fix.Exergy->GetExergyStacks(), 12);

	// 11. Spellsteal on Sevarog ("Soul Bolt") -> Stolen Soul Bolt in slot 4 (0 Mana, 0 Exergy, 12s CD on Spellsteal, reverts after 1 cast)
	Fix.Boss->SetEncounterActive(true);
	Fix.Boss->BeginSoulBoltCast();
	TestTrue(TEXT("Sevarog casting interruptible Soul Bolt"), Fix.Boss->IsCurrentCastInterruptible());
	const int32 SpellstealSlot = Fix.Abilities->FindSlotForAbility(Spellsteal);
	TestEqual(TEXT("Spellsteal is in action bar slot 4 (hotkey 5)"), SpellstealSlot, 4);
	TestTrue(TEXT("Spellsteal interrupts Soul Bolt"), Fix.Abilities->UseAbilityInSlot(SpellstealSlot));
	TestFalse(TEXT("Sevarog Soul Bolt interrupted"), Fix.Boss->IsCasting());
	TestTrue(TEXT("Spellsteal immediately goes on ~12s cooldown"), Fix.Abilities->GetAbilityCooldownRemaining(Spellsteal) > 10.0f);
	TestTrue(TEXT("Slot 4 temporarily replaced with Stolen Soul Bolt"),
		Fix.Abilities->GetAbilityInSlot(SpellstealSlot) == Fix.Mage->StolenSoulBoltDefinition);

	Fix.Advance(1.1f);
	const int32 ExergyBeforeStolen = Fix.Exergy->GetExergyStacks();
	const float ManaBeforeStolen = Fix.Resources->GetCurrentResource(EResourceType::Mana);
	const float BossHPBeforeStolen = Fix.Boss->Health->CurrentHealth;
	TestTrue(TEXT("Cast Stolen Soul Bolt from slot 4"), Fix.Abilities->UseAbilityInSlot(SpellstealSlot));
	TestTrue(TEXT("Stolen Soul Bolt dealt heavy damage"), Fix.Boss->Health->CurrentHealth < BossHPBeforeStolen - 50.0f);
	TestEqual(TEXT("Stolen Soul Bolt costs 0 Mana"), Fix.Resources->GetCurrentResource(EResourceType::Mana), ManaBeforeStolen, 0.01f);
	TestEqual(TEXT("Stolen Soul Bolt grants 0 Exergy"), Fix.Exergy->GetExergyStacks(), ExergyBeforeStolen);
	TestTrue(TEXT("Slot 4 reverts back to Spellsteal after 1 cast"),
		Fix.Abilities->GetAbilityInSlot(SpellstealSlot) == Spellsteal);
	Fix.Boss->SetEncounterActive(false);

	// 12. Spellsteal on Infernal Demon Lord ("Fires of Eternal Rage") -> Stolen Eternal Rage (+40% Haste)
	Fix.Advance(12.5f); // Wait for Spellsteal cooldown
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AInfernalLord* Infernal = Fix.World->SpawnActor<AInfernalLord>(FVector(1000.f, 200.f, 100.f), FRotator(0.f, 180.f, 0.f), Spawn);
	if (TestNotNull(TEXT("Infernal spawned for Spellsteal test"), Infernal))
	{
		Infernal->BossFireAuraEffect = nullptr;
		Infernal->FireBurstEffect = nullptr;
		Infernal->ResetEncounter(Fix.Mage);
		Infernal->SetEncounterActive(true);
		Infernal->Enter(AInfernalLord::EMove::Rage, Infernal->RageTime);
		Fix.Targeting->SetTarget(Infernal);
		TestTrue(TEXT("Spellsteal interrupts Fires of Eternal Rage"), Fix.Abilities->UseAbilityInSlot(SpellstealSlot));
		TestTrue(TEXT("Slot 4 becomes Stolen Eternal Rage"),
			Fix.Abilities->GetAbilityInSlot(SpellstealSlot) == Fix.Mage->StolenEternalRageDefinition);
		TestTrue(TEXT("Use Stolen Eternal Rage (+40% Haste)"), Fix.Abilities->UseAbilityInSlot(SpellstealSlot));
		TestTrue(TEXT("Stolen Eternal Rage grants +40% Haste"), Fix.Stats->GetTotalHastePercent() >= 39.5f);
		TestTrue(TEXT("Slot 4 reverts to Spellsteal"), Fix.Abilities->GetAbilityInSlot(SpellstealSlot) == Spellsteal);
		Infernal->SetEncounterActive(false);
	}

	// 13. Blink teleports ~900 cm forward, cancels cast baseline (once GCD clears), and stops safely before a wall
	Fix.Targeting->SetTarget(Fix.Boss);
	Fix.Advance(1.1f);
	TestTrue(TEXT("Start Arcane Blast before Blink"), Fix.Abilities->UseAbility(Blast));
	Fix.Advance(1.05f); // Clear GCD while Arcane Blast (>2.5s cast at 12 Exergy) is still actively casting
	TestTrue(TEXT("Arcane Blast still casting after GCD"), Fix.Abilities->IsCastingOrChanneling());
	const FVector PreBlinkLoc = Fix.Mage->GetActorLocation();
	Fix.Mage->SetActorRotation(FRotator(0.f, 90.f, 0.f)); // face +Y open space
	TestTrue(TEXT("Blink succeeds mid-cast"), Fix.Abilities->UseAbility(Blink));
	TestFalse(TEXT("Baseline Blink cancels current cast"), Fix.Abilities->IsCastingOrChanneling());
	const float BlinkMoved = FVector::Dist2D(PreBlinkLoc, Fix.Mage->GetActorLocation());
	TestTrue(TEXT("Blink moved ~900 cm in open space"), BlinkMoved > 750.0f && BlinkMoved <= 920.0f);

	// Place blocking wall 350 cm ahead along +Y and verify Blink stops before it
	Fix.Advance(15.5f);
	const FVector PreWallBlinkLoc = Fix.Mage->GetActorLocation();
	Fix.Mage->SetActorRotation(FRotator(0.f, 90.f, 0.f)); // face +Y directly into the wall
	AStaticMeshActor* Wall = Fix.World->SpawnActor<AStaticMeshActor>(PreWallBlinkLoc + FVector(0.f, 350.f, 0.f), FRotator::ZeroRotator, Spawn);
	if (Wall && Wall->GetStaticMeshComponent())
	{
		Wall->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
		Wall->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		Wall->GetStaticMeshComponent()->SetWorldScale3D(FVector(4.f, 1.f, 4.f));
		Wall->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
	}
	TestTrue(TEXT("Blink toward wall executes safely"), Fix.Abilities->UseAbility(Blink));
	const float WallBlinkDist = FVector::Dist2D(PreWallBlinkLoc, Fix.Mage->GetActorLocation());
	TestTrue(TEXT("Wall sweep clamps Blink before passing through wall"), WallBlinkDist < 340.0f);

	// 14. Lobby Class Swap via AMyBossRushGameMode::ChoosePlayerClass (Adventurer <-> Mage)
	AMyBossRushGameMode* Mode = Fix.World->SpawnActor<AMyBossRushGameMode>(FVector::ZeroVector, FRotator::ZeroRotator, Spawn);
	APlayerController* PC = Fix.World->SpawnActor<APlayerController>(FVector::ZeroVector, FRotator::ZeroRotator, Spawn);
	AEncounterArenaGate* Gate = Fix.World->SpawnActor<AEncounterArenaGate>(FVector(500.f, 0.f, 100.f), FRotator::ZeroRotator, Spawn);
	AStaticMeshActor* MarshalActor = Fix.World->SpawnActor<AStaticMeshActor>(Fix.Mage->GetActorLocation() + FVector(50.f, 0.f, 0.f), FRotator::ZeroRotator, Spawn);
	if (TestNotNull(TEXT("GameMode spawned"), Mode) && TestNotNull(TEXT("PC spawned"), PC) && TestNotNull(TEXT("Gate spawned"), Gate) && TestNotNull(TEXT("Marshal spawned"), MarshalActor))
	{
		Mode->Phase = EEncounterPhase::Lobby;
		Mode->ArenaGate = Gate;
		Mode->Marshal = MarshalActor;
		Mode->EncounterPlayer = Fix.Mage;
		Mode->Boss = Fix.Boss;
		Mode->bMageSelected = true;
		PC->Possess(Fix.Mage);

		Mode->bSelectingBoss = true;
		TestTrue(TEXT("ChoosePlayerClass(false) swaps back to Adventurer"), Mode->ChoosePlayerClass(false));
		TestFalse(TEXT("bMageSelected is false after swapping to Adventurer"), Mode->bMageSelected);
		TestTrue(TEXT("EncounterPlayer is Adventurer (not Mage)"),
			IsValid(Mode->EncounterPlayer) && !Mode->EncounterPlayer->IsA<AMageCharacter>());

		Mode->bSelectingBoss = true;
		TestTrue(TEXT("ChoosePlayerClass(true) swaps to Arcane Mage"), Mode->ChoosePlayerClass(true));
		TestTrue(TEXT("bMageSelected is true after swapping to Mage"), Mode->bMageSelected);
		TestTrue(TEXT("EncounterPlayer is AMageCharacter"),
			IsValid(Mode->EncounterPlayer) && Mode->EncounterPlayer->IsA<AMageCharacter>());
	}

	return true;
}

#endif
