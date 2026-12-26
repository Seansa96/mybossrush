#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "AbilityComponent.h"
#include "AbilityDefinition.h"
#include "AbilityTreeWidget.h"
#include "ActorVoiceComponent.h"
#include "AdventurerAnimInstance.h"
#include "AdventurerCharacter.h"
#include "AutoAttackComponent.h"
#include "CombatStatsComponent.h"
#include "CombatStatusComponent.h"
#include "CombatTargetingComponent.h"
#include "DodgeComponent.h"
#include "EncounterArenaGate.h"
#include "EncounterHUD.h"
#include "EncounterHUDWidget.h"
#include "EncounterVendorActor.h"
#include "EquipmentComponent.h"
#include "EquipmentVisualComponent.h"
#include "GearAppearanceDefinition.h"
#include "GearItemDefinition.h"
#include "GoldComponent.h"
#include "HealthComponent.h"
#include "InventoryComponent.h"
#include "InventoryMenuWidget.h"
#include "MyBossRushGameMode.h"
#include "ResourceComponent.h"
#include "ShacklesRunestoneActor.h"
#include "ShadowLaserEyeActor.h"
#include "TestEncounterBoss.h"
#include "VendorMenuWidget.h"
#include "EngineUtils.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/BlendSpace.h"
#include "Blueprint/UserWidget.h"
#include "Components/BoxComponent.h"
#include "Components/ProgressBar.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/TextBlock.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "Sound/SoundBase.h"
#include "UObject/UObjectIterator.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/WorldSettings.h"

namespace EncounterTests
{
// No project game mode, controller, content assets, or shared editor world.
struct FFixture
{
	UWorld* World = nullptr;
	ACharacter* Player = nullptr;
	ATestEncounterBoss* Boss = nullptr;
	UDodgeComponent* Dodge = nullptr;
	UAbilityComponent* Abilities = nullptr;
	UCombatTargetingComponent* Targeting = nullptr;
	UResourceComponent* Resources = nullptr;
	UHealthComponent* Health = nullptr;

	template <typename T> T* AddComponent()
	{
		T* Component = NewObject<T>(Player);
		Player->AddInstanceComponent(Component);
		Component->RegisterComponent();
		return Component;
	}

	bool Initialize(FAutomationTestBase& Test, bool bEnableFX = false)
	{
		UWorld::InitializationValues Values;
		Values.AllowAudioPlayback(false).CreatePhysicsScene(true).CreateNavigation(false)
			.CreateAISystem(false).ShouldSimulatePhysics(true).CreateFXSystem(bEnableFX);
		World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true,
			ERHIFeatureLevel::Num, &Values);
		if (!Test.TestNotNull(TEXT("Isolated world created"), World)) return false;
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Player = World->SpawnActor<ACharacter>(FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
		Boss = World->SpawnActor<ATestEncounterBoss>(FVector(200, 0, 100), FRotator::ZeroRotator, Spawn);
		if (!Test.TestNotNull(TEXT("Player spawned"), Player) ||
			!Test.TestNotNull(TEXT("Native boss spawned"), Boss)) return false;
		Health = AddComponent<UHealthComponent>();
		Resources = AddComponent<UResourceComponent>();
		Targeting = AddComponent<UCombatTargetingComponent>();
		Dodge = AddComponent<UDodgeComponent>();
		Abilities = AddComponent<UAbilityComponent>();
		for (FResourceData& Resource : Resources->Resources) Resource.bRegeneratesAutomatically = false;
		// Keep the capsule stationary except for swept dodge movement; no floor assets required.
		Player->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
		World->InitializeActorsForPlay(FURL());
		World->BeginPlay();
		// Without a game mode, BeginPlay does not dispatch actor BeginPlay itself.
		World->GetWorldSettings()->NotifyBeginPlay();
		World->GetWorldSettings()->NotifyMatchStarted();
		Player->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
		Boss->SetEncounterActive(false);
		return Test.TestTrue(TEXT("Player BeginPlay dispatched"), Player->HasActorBegunPlay()) &&
			Test.TestTrue(TEXT("Ability dependency caching initialized"), Abilities->HasBegunPlay()) &&
			Test.TestTrue(TEXT("Native target accepted"), Targeting->SetTarget(Boss));
	}

	~FFixture()
	{
		if (World)
		{
			World->DestroyWorld(false);
			GEngine->DestroyWorldContext(World);
		}
	}

	void Advance(float Seconds)
	{
		// Exercise registered component ticks, physics sweeps, and the real timer manager.
		while (Seconds > KINDA_SMALL_NUMBER)
		{
			const float Step = FMath::Min(Seconds, .005f);
			// TimerManager (and tick tasks) gate work on the engine frame, not world time.
			++GFrameCounter;
			World->Tick(LEVELTICK_All, Step);
			Seconds -= Step;
		}
	}

	UAbilityDefinition* Ability(float Damage, float Cost)
	{
		UAbilityDefinition* Result = NewObject<UAbilityDefinition>(Player);
		Result->BaseDamage = Damage;
		Result->ManaCost = Cost;
		Abilities->AddKnownAbility(Result);
		return Result;
	}

	float Mana() const { return Resources->GetCurrentResource(EResourceType::Mana); }
};

constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEncounterDodgeTest, "MyBossRush.Encounter.Dodge.ChargesTimingDistanceRecharge", EncounterTests::Flags)
bool FEncounterDodgeTest::RunTest(const FString& Parameters)
{
	EncounterTests::FFixture F;
	if (!F.Initialize(*this)) return false;
	F.Boss->SetActorLocation(FVector(2000, 0, 100));
	TestEqual(TEXT("Two default charges"), F.Dodge->CurrentCharges, 2);
	TestEqual(TEXT("Default distance"), F.Dodge->Distance, 400.f);
	TestEqual(TEXT("Default duration"), F.Dodge->Duration, .35f);
	const FVector Start = F.Player->GetActorLocation();
	TestTrue(TEXT("First roll starts"), F.Dodge->TryDodge());
	TestEqual(TEXT("One charge spent immediately"), F.Dodge->CurrentCharges, 1);
	TestFalse(TEXT("Cannot roll again during lockout"), F.Dodge->TryDodge());
	TestTrue(TEXT("Invulnerable immediately"), F.Dodge->IsInvulnerable());
	F.Advance(.19f);
	TestTrue(TEXT("Invulnerable just before 0.2 seconds"), F.Dodge->IsInvulnerable());
	F.Advance(.02f);
	TestFalse(TEXT("Vulnerable after 0.2 seconds"), F.Dodge->IsInvulnerable());
	TestTrue(TEXT("Movement lockout outlasts invulnerability"), F.Dodge->IsDodging());
	F.Advance(.13f);
	TestTrue(TEXT("Still rolling before 0.35 seconds"), F.Dodge->IsDodging());
	F.Advance(.02f);
	TestFalse(TEXT("Roll completes at 0.35 seconds"), F.Dodge->IsDodging());
	TestTrue(TEXT("Unobstructed roll travels 400 cm"), F.Player->GetActorLocation().Equals(Start + FVector(400, 0, 0), .5f));
	TestTrue(TEXT("Second charge usable"), F.Dodge->TryDodge());
	F.Advance(.36f);
	TestEqual(TEXT("Both charges consumed"), F.Dodge->CurrentCharges, 0);
	TestFalse(TEXT("Exhausted dodge rejected"), F.Dodge->TryDodge());
	F.Advance(F.Dodge->RechargeTime - .72f - .02f);
	TestEqual(TEXT("No premature recharge"), F.Dodge->CurrentCharges, 0);
	TestTrue(TEXT("Recharge progress near completion"), F.Dodge->GetRechargeProgress() > .98f);
	F.Advance(.04f);
	TestEqual(TEXT("One charge restored per interval"), F.Dodge->CurrentCharges, 1);
	F.Advance(F.Dodge->RechargeTime);
	TestEqual(TEXT("Second charge restored"), F.Dodge->CurrentCharges, 2);
	F.Advance(F.Dodge->RechargeTime);
	TestEqual(TEXT("Recharge never exceeds capacity"), F.Dodge->CurrentCharges, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEncounterDodgeWallTest, "MyBossRush.Encounter.Dodge.BlockingWall", EncounterTests::Flags)
bool FEncounterDodgeWallTest::RunTest(const FString& Parameters)
{
	EncounterTests::FFixture F;
	if (!F.Initialize(*this)) return false;
	F.Boss->SetActorLocation(FVector(2000, 0, 100));
	AActor* Wall = F.World->SpawnActor<AActor>();
	if (!TestNotNull(TEXT("Wall spawned"), Wall)) return false;
	UBoxComponent* Box = NewObject<UBoxComponent>(Wall);
	Wall->AddInstanceComponent(Box);
	Wall->SetRootComponent(Box);
	Box->SetBoxExtent(FVector(10, 500, 500));
	Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Box->SetCollisionObjectType(ECC_WorldStatic);
	Box->SetCollisionResponseToAllChannels(ECR_Block);
	Box->RegisterComponent();
	Wall->SetActorLocation(FVector(200, 0, 100));
	TestTrue(TEXT("Roll toward wall accepted"), F.Dodge->TryDodge());
	F.Advance(.36f);
	const float X = F.Player->GetActorLocation().X;
	TestTrue(TEXT("Roll moves toward wall"), X > 100.f);
	TestTrue(TEXT("Capsule stops before wall, does not tunnel"), X < 160.f);
	TestFalse(TEXT("Blocked roll still ends its lockout"), F.Dodge->IsDodging());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEncounterQueueTest, "MyBossRush.Encounter.Ability.LatestQueueWaitsForDodgeAndGCD", EncounterTests::Flags)
bool FEncounterQueueTest::RunTest(const FString& Parameters)
{
	EncounterTests::FFixture F;
	if (!F.Initialize(*this)) return false;
	// Separate movement and targeting concerns without replacing either real component.
	F.Abilities->AbilityRange = 2000.f;
	F.Player->SetActorRotation(FRotator(0, 180, 0));
	UAbilityDefinition* First = F.Ability(3.f, 5.f);
	UAbilityDefinition* Replaced = F.Ability(7.f, 11.f);
	UAbilityDefinition* Latest = F.Ability(13.f, 17.f);
	const float InitialHealth = F.Boss->Health->CurrentHealth;
	TestTrue(TEXT("Initial cast starts real GCD"), F.Abilities->UseAbility(First));
	TestTrue(TEXT("Dodge during GCD"), F.Dodge->TryDodge());
	TestTrue(TEXT("First pending ability accepted"), F.Abilities->UseAbility(Replaced));
	TestTrue(TEXT("Latest pending ability accepted"), F.Abilities->UseAbility(Latest));
	TestTrue(TEXT("Only latest retained"), F.Abilities->GetQueuedAbility() == Latest);
	TestEqual(TEXT("Queue spends no mana"), F.Mana(), 95.f);
	F.Advance(.37f);
	TestFalse(TEXT("Dodge lockout expired"), F.Dodge->IsDodging());
	TestTrue(TEXT("GCD still blocks queued cast"), F.Abilities->GetGlobalCooldownRemaining() > 0.f);
	TestEqual(TEXT("No queued mana spent after dodge while on GCD"), F.Mana(), 95.f);
	TestEqual(TEXT("No queued damage before GCD"), F.Boss->Health->CurrentHealth, InitialHealth - 3.f);
	F.Advance(.70f);
	TestNull(TEXT("Queue drained"), F.Abilities->GetQueuedAbility());
	TestEqual(TEXT("Only latest mana cost paid"), F.Mana(), 78.f);
	TestEqual(TEXT("Only latest queued hit executed"), F.Boss->Health->CurrentHealth, InitialHealth - 16.f);
	F.Advance(1.1f);
	TestEqual(TEXT("No repeated execution"), F.Boss->Health->CurrentHealth, InitialHealth - 16.f);
	TestEqual(TEXT("No repeated mana spending"), F.Mana(), 78.f);
	// With GCD absent, dodge alone must defer execution as well.
	F.Abilities->ResetCombatState();
	TestTrue(TEXT("Second dodge starts"), F.Dodge->TryDodge());
	TestTrue(TEXT("Cast queues behind dodge alone"), F.Abilities->UseAbility(First));
	F.Advance(.30f);
	TestEqual(TEXT("No mana spent during dodge-only lockout"), F.Mana(), 78.f);
	F.Advance(.10f);
	TestEqual(TEXT("Cast executes after dodge-only lockout"), F.Mana(), 73.f);
	TestEqual(TEXT("Deferred hit reaches target"), F.Boss->Health->CurrentHealth, InitialHealth - 19.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEncounterQueueValidationTest, "MyBossRush.Encounter.Ability.RevalidatePendingCast", EncounterTests::Flags)
bool FEncounterQueueValidationTest::RunTest(const FString& Parameters)
{
	for (int32 Failure = 0; Failure < 4; ++Failure)
	{
		EncounterTests::FFixture F;
		if (!F.Initialize(*this)) return false;
		F.Abilities->AbilityRange = 2000.f;
		F.Player->SetActorRotation(FRotator(0, 180, 0));
		UAbilityDefinition* Ability = F.Ability(10.f, 20.f);
		TestTrue(TEXT("Dodge starts"), F.Dodge->TryDodge());
		TestTrue(TEXT("Valid cast initially queues"), F.Abilities->UseAbility(Ability));
		if (Failure == 0) F.Targeting->ClearTarget();
		if (Failure == 1) F.Resources->SetResource(EResourceType::Mana, 0.f);
		if (Failure == 2) F.Health->ApplyDamage(10000.f);
		if (Failure == 3) F.Boss->Health->ApplyDamage(10000.f);
		const float Mana = F.Mana();
		const float BossHealth = F.Boss->Health->CurrentHealth;
		F.Advance(.45f);
		const FString Context = FString::Printf(TEXT("Failure case %d (no target/no mana/dead player/dead target)"), Failure);
		TestNull(Context + TEXT(": pending entry consumed"), F.Abilities->GetQueuedAbility());
		TestEqual(Context + TEXT(": no mana spent"), F.Mana(), Mana);
		TestEqual(Context + TEXT(": no damage"), F.Boss->Health->CurrentHealth, BossHealth);
		TestEqual(Context + TEXT(": no GCD started"), F.Abilities->GetGlobalCooldownRemaining(), 0.f);
		TestFalse(Context + TEXT(": immediate cast also rejected"), F.Abilities->UseAbility(Ability));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEncounterConeTest, "MyBossRush.Encounter.Boss.ConeGeometryAndDamage", EncounterTests::Flags)
bool FEncounterConeTest::RunTest(const FString& Parameters)
{
	EncounterTests::FFixture F;
	if (!F.Initialize(*this)) return false;
	F.Boss->SetActorLocation(FVector(1000, 1000, 100));
	F.Boss->SetActorRotation(FRotator(0, 90, 0));
	const FVector Origin = F.Boss->GetActorLocation();
	TestTrue(TEXT("Forward point inside rotated translated cone"), F.Boss->IsInsideCone(Origin + FVector(0, 200, 0)));
	TestTrue(TEXT("Range edge included"), F.Boss->IsInsideCone(Origin + FVector(0, 450, 0)));
	TestFalse(TEXT("Beyond range excluded"), F.Boss->IsInsideCone(Origin + FVector(0, 451, 0)));
	TestTrue(TEXT("Positive angle edge included"), F.Boss->IsInsideCone(Origin + FVector(100, 100, 0)));
	TestTrue(TEXT("Negative angle edge included"), F.Boss->IsInsideCone(Origin + FVector(-100, 100, 0)));
	TestFalse(TEXT("Just outside angle excluded"), F.Boss->IsInsideCone(Origin + FVector(102, 100, 0)));
	TestFalse(TEXT("Behind boss excluded"), F.Boss->IsInsideCone(Origin + FVector(0, -100, 0)));
	TestTrue(TEXT("Cone uses horizontal distance"), F.Boss->IsInsideCone(Origin + FVector(0, 200, 500)));
	// Verify the actual windup/hit path, not just the geometry helper.
	F.Player->SetActorLocation(Origin + FVector(0, 200, 0));
	F.Boss->ResetEncounter(F.Player);
	F.Boss->SetEncounterActive(true);
	const float InitialHealth = F.Health->CurrentHealth;
	F.Advance(F.Boss->WindupDuration - .02f);
	TestEqual(TEXT("Telegraph does not deal early damage"), F.Health->CurrentHealth, InitialHealth);
	F.Advance(.04f);
	TestEqual(TEXT("Cone hit deals configured damage"), F.Health->CurrentHealth, InitialHealth - F.Boss->ConeDamage);
	F.Boss->SetEncounterActive(false);
	F.Health->ResetHealth();
	F.Boss->ResetEncounter(F.Player);
	F.Boss->SetEncounterActive(true);
	F.Player->SetActorLocation(Origin + FVector(200, 0, 0));
	F.Advance(F.Boss->WindupDuration + .02f);
	TestEqual(TEXT("Moving outside telegraphed cone avoids damage"), F.Health->CurrentHealth, InitialHealth);
	F.Boss->SetEncounterActive(false);
	F.Player->SetActorLocation(Origin + FVector(0, 200, 0));
	// Hold position to isolate immunity from escaping the cone through movement.
	F.Dodge->Distance = 0.f;
	F.Dodge->ResetDodge();
	F.Boss->WindupDuration = .10f;
	F.Boss->ResetEncounter(F.Player);
	F.Boss->SetEncounterActive(true);
	TestTrue(TEXT("Invulnerability test dodge starts"), F.Dodge->TryDodge());
	F.Advance(.12f);
	TestEqual(TEXT("Actual cone hit during first 0.2 seconds is prevented"), F.Health->CurrentHealth, InitialHealth);
	F.Boss->SetEncounterActive(false);
	F.Dodge->ResetDodge();
	F.Boss->WindupDuration = .25f;
	F.Boss->ResetEncounter(F.Player);
	F.Boss->SetEncounterActive(true);
	TestTrue(TEXT("Late-hit test dodge starts"), F.Dodge->TryDodge());
	F.Advance(.27f);
	TestTrue(TEXT("Late hit occurs while still dodging"), F.Dodge->IsDodging());
	TestEqual(TEXT("Actual cone hit after immunity expires deals damage"), F.Health->CurrentHealth, InitialHealth - F.Boss->ConeDamage);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEncounterAutoAttackContactTest, "MyBossRush.Encounter.Combat.AutoAttackContactTimingAndCadence", EncounterTests::Flags)
bool FEncounterAutoAttackContactTest::RunTest(const FString& Parameters)
{
	EncounterTests::FFixture F;
	if (!F.Initialize(*this)) return false;
	UAutoAttackComponent* AutoAttack = F.AddComponent<UAutoAttackComponent>();
	AutoAttack->AttackSpeed = 1.0f;
	AutoAttack->AttackRange = 300.f;
	AutoAttack->BaseDamage = 15.f;
	AutoAttack->ContactTime = 0.25f;
	const float InitialHealth = F.Boss->Health->CurrentHealth;

	// First swing starts at t=1.0s; damage must NOT apply before 1.25s.
	F.Advance(1.10f);
	TestEqual(TEXT("No premature auto-attack damage before contact time"), F.Boss->Health->CurrentHealth, InitialHealth);
	TestEqual(TEXT("One pending auto-attack hit in flight"), AutoAttack->GetPendingHitCount(), 1);
	F.Advance(0.20f);
	TestEqual(TEXT("Auto-attack resolves once at contact time"), F.Boss->Health->CurrentHealth, InitialHealth - 15.f);
	TestEqual(TEXT("Pending auto-attack hit cleared after resolution"), AutoAttack->GetPendingHitCount(), 0);

	// Auto-attack continues mechanically during dodge (stay in range with Distance=0).
	F.Dodge->Distance = 0.f;
	F.Advance(0.65f); // t=1.95s
	TestTrue(TEXT("Dodge starts right before next swing"), F.Dodge->TryDodge());
	F.Advance(0.35f); // t=2.30s (swing started at 2.0s during dodge, contact at 2.25s during dodge)
	TestEqual(TEXT("Auto-attack continues and resolves once during dodge"), F.Boss->Health->CurrentHealth, InitialHealth - 30.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEncounterStrikeCommittedAcrossDodgeTest, "MyBossRush.Encounter.Combat.StrikeCommittedAcrossDodge", EncounterTests::Flags)
bool FEncounterStrikeCommittedAcrossDodgeTest::RunTest(const FString& Parameters)
{
	EncounterTests::FFixture F;
	if (!F.Initialize(*this)) return false;
	F.Abilities->AbilityRange = 300.f;
	UAbilityDefinition* Strike = F.Ability(25.f, 10.f);
	Strike->ContactTime = 0.27f;
	const float InitialHealth = F.Boss->Health->CurrentHealth;

	// 1. Start Strike, immediately dodge (staying within range): Mana spent & GCD started immediately, hit resolves once at 0.27s.
	F.Dodge->Distance = 0.f;
	TestTrue(TEXT("Strike executes immediately"), F.Abilities->UseAbility(Strike));
	TestEqual(TEXT("Mana spent on committed execution"), F.Mana(), 90.f);
	TestTrue(TEXT("GCD started immediately"), F.Abilities->GetGlobalCooldownRemaining() > 0.9f);
	TestEqual(TEXT("No premature Strike damage before contact time"), F.Boss->Health->CurrentHealth, InitialHealth);
	TestTrue(TEXT("Dodge interrupts immediately during started Strike"), F.Dodge->TryDodge());
	F.Advance(0.20f);
	TestEqual(TEXT("Still waiting for Strike contact time"), F.Boss->Health->CurrentHealth, InitialHealth);
	F.Advance(0.10f);
	TestEqual(TEXT("Committed Strike resolves exactly once during dodge"), F.Boss->Health->CurrentHealth, InitialHealth - 25.f);
	TestEqual(TEXT("No remaining pending Strike hits"), F.Abilities->GetPendingHitCount(), 0);

	// 2. Changing targets before contact must NOT redirect the committed hit to another actor.
	F.Advance(1.0f);
	F.Dodge->ResetDodge();
	ATestEncounterBoss* SecondBoss = F.World->SpawnActor<ATestEncounterBoss>(FVector(180, 50, 100), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("Second boss spawned"), SecondBoss)) return false;
	SecondBoss->SetEncounterActive(false);
	const float SecondInitial = SecondBoss->Health->CurrentHealth;
	TestTrue(TEXT("Second Strike commits on original boss"), F.Abilities->UseAbility(Strike));
	F.Targeting->SetTarget(SecondBoss);
	F.Advance(0.32f);
	TestEqual(TEXT("Committed Strike hit original captured target"), F.Boss->Health->CurrentHealth, InitialHealth - 50.f);
	TestEqual(TEXT("Target change did not redirect Strike"), SecondBoss->Health->CurrentHealth, SecondInitial);

	// 3. Dodging OUT of range before contact causes committed Strike to miss without refunding or redirecting.
	F.Advance(1.0f);
	F.Dodge->Distance = 400.f;
	F.Dodge->ResetDodge();
	F.Targeting->SetTarget(F.Boss);
	F.Player->SetActorRotation(FRotator(0, 180, 0)); // Roll away from boss
	TestTrue(TEXT("Third Strike commits in range"), F.Abilities->UseAbility(Strike));
	TestTrue(TEXT("Dodge away out of range"), F.Dodge->TryDodge());
	F.Advance(0.36f);
	TestEqual(TEXT("Out-of-range committed Strike misses"), F.Boss->Health->CurrentHealth, InitialHealth - 50.f);
	TestEqual(TEXT("Missed Strike still cleared pending hit"), F.Abilities->GetPendingHitCount(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEncounterCancelAndRetryTest, "MyBossRush.Encounter.Combat.PendingHitsCanceledAcrossThreeResets", EncounterTests::Flags)
bool FEncounterCancelAndRetryTest::RunTest(const FString& Parameters)
{
	EncounterTests::FFixture F;
	if (!F.Initialize(*this)) return false;
	UAutoAttackComponent* AutoAttack = F.AddComponent<UAutoAttackComponent>();
	AutoAttack->AttackSpeed = 10.f;
	AutoAttack->AttackRange = 300.f;
	AutoAttack->BaseDamage = 15.f;
	AutoAttack->ContactTime = 0.25f;
	F.Abilities->AbilityRange = 300.f;
	UAbilityDefinition* Strike = F.Ability(25.f, 10.f);
	Strike->ContactTime = 0.27f;

	// Run 3 consecutive death/reset cycles with in-flight Strike and Auto-Attack hits.
	for (int32 Cycle = 0; Cycle < 3; ++Cycle)
	{
		F.Health->ResetHealth();
		F.Boss->Health->ResetHealth();
		F.Resources->SetResource(EResourceType::Mana, 100.f);
		F.Abilities->bCombatEnabled = true;
		AutoAttack->bCombatEnabled = true;
		F.Abilities->ResetCombatState();
		AutoAttack->ResetAttack();
		F.Dodge->ResetDodge();

		TestTrue(TEXT("Strike schedules pending hit"), F.Abilities->UseAbility(Strike));
		F.Advance(0.12f); // Triggers an in-flight auto-attack hit too
		TestTrue(TEXT("Strike pending hit active before reset"), F.Abilities->GetPendingHitCount() > 0);
		TestTrue(TEXT("Auto-attack pending hit active before reset"), AutoAttack->GetPendingHitCount() > 0);

		if (Cycle == 0)
		{
			// Owner death cancels all pending hits immediately.
			F.Health->ApplyDamage(10000.f);
		}
		else
		{
			// Encounter end / reset cancels all pending hits and queued actions.
			F.Abilities->bCombatEnabled = false;
			AutoAttack->bCombatEnabled = false;
			F.Abilities->ResetCombatState();
			AutoAttack->ResetAttack();
		}

		TestEqual(TEXT("No pending Strike hits after cancel"), F.Abilities->GetPendingHitCount(), 0);
		TestEqual(TEXT("No pending Auto-attack hits after cancel"), AutoAttack->GetPendingHitCount(), 0);

		const float HealthAfterCancel = F.Boss->Health->CurrentHealth;
		F.Advance(0.40f);
		TestEqual(TEXT("No stale pending hit fires after death/reset"), F.Boss->Health->CurrentHealth, HealthAfterCancel);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEncounterDirectionalDodgeTest, "MyBossRush.Encounter.Dodge.DirectionalRollAlignment", EncounterTests::Flags)
bool FEncounterDirectionalDodgeTest::RunTest(const FString& Parameters)
{
	EncounterTests::FFixture F;
	if (!F.Initialize(*this)) return false;
	F.Boss->SetActorLocation(FVector(2000, 0, 100));
	// Assign a dummy montage so authored-roll yaw alignment path executes.
	UAnimMontage* DummyMontage = NewObject<UAnimMontage>(F.Player);
	F.Dodge->RollMontage = DummyMontage;
	F.Dodge->MaxCharges = 4;
	F.Dodge->ResetDodge();

	const FVector Dirs[3] = { FVector(1, 0, 0), FVector(-1, 0, 0), FVector(0, 1, 0) };
	const float ExpectedYaws[3] = { 0.f, 180.f, 90.f };
	for (int32 i = 0; i < 3; ++i)
	{
		F.Player->SetActorLocation(FVector(0, 0, 100));
		F.Player->SetActorRotation(FRotator::ZeroRotator);
		F.Player->AddMovementInput(Dirs[i], 1.f);
		TestTrue(TEXT("Directional dodge starts"), F.Dodge->TryDodge());
		const float YawDelta = FMath::Abs(FMath::FindDeltaAngleDegrees(F.Player->GetActorRotation().Yaw, ExpectedYaws[i]));
		TestTrue(TEXT("Actor aligns to roll travel direction"), YawDelta < 1.0f);
		F.Advance(0.36f);
		TestTrue(TEXT("Directional roll travels 400 cm along travel vector"), F.Player->GetActorLocation().Equals(FVector(0, 0, 100) + Dirs[i] * 400.f, 1.0f));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEncounterAnimationPlaybackTest, "MyBossRush.Encounter.Animation.MontagesDriveQuinnAndSevarog", EncounterTests::Flags)
bool FEncounterAnimationPlaybackTest::RunTest(const FString& Parameters)
{
	UWorld::InitializationValues Values;
	Values.AllowAudioPlayback(false).CreatePhysicsScene(true).CreateNavigation(false)
		.CreateAISystem(false).ShouldSimulatePhysics(true).CreateFXSystem(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	if (!TestNotNull(TEXT("Anim test world created"), World)) return false;
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);

	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AAdventurerCharacter* Adv = World->SpawnActor<AAdventurerCharacter>(FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
	ATestEncounterBoss* Boss = World->SpawnActor<ATestEncounterBoss>(FVector(180, 0, 100), FRotator::ZeroRotator, Spawn);
	if (!TestNotNull(TEXT("Adventurer spawned"), Adv) || !TestNotNull(TEXT("Sevarog boss spawned"), Boss))
	{
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
		return false;
	}

	Adv->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	Adv->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Boss->BossMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();
	World->GetWorldSettings()->NotifyBeginPlay();
	World->GetWorldSettings()->NotifyMatchStarted();
	Adv->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	Adv->FindComponentByClass<UCombatTargetingComponent>()->SetTarget(Boss);
	Boss->ResetEncounter(Adv);

	auto TickWorld = [&](float Seconds)
	{
		while (Seconds > KINDA_SMALL_NUMBER)
		{
			const float Step = FMath::Min(Seconds, 1.f / 60.f);
			++GFrameCounter;
			World->Tick(LEVELTICK_All, Step);
			Seconds -= Step;
		}
	};

	TickWorld(0.1f);
	UAnimInstance* AdvAI = Adv->GetMesh()->GetAnimInstance();
	UAnimInstance* BossAI = Boss->BossMesh->GetAnimInstance();
	AddInfo(FString::Printf(TEXT("AdvAnimInstance=%s BossAnimInstance=%s"),
		AdvAI ? *AdvAI->GetClass()->GetName() : TEXT("NULL"),
		BossAI ? *BossAI->GetClass()->GetName() : TEXT("NULL")));
	TestNotNull(TEXT("Adventurer AnimInstance active"), AdvAI);
	TestNotNull(TEXT("Sevarog AnimInstance active"), BossAI);

	const FVector IdleHandR = Adv->GetMesh()->GetBoneLocation(TEXT("hand_r"), EBoneSpaces::ComponentSpace);
	const FVector IdlePelvis = Adv->GetMesh()->GetBoneLocation(TEXT("pelvis"), EBoneSpaces::ComponentSpace);

	// 1. Test Auto-Attack montage moves hand_r significantly on UpperBody slot
	UAutoAttackComponent* AA = Adv->FindComponentByClass<UAutoAttackComponent>();
	TestNotNull(TEXT("AutoAttack montage loaded"), AA ? AA->AttackMontage.Get() : nullptr);
	const float PlayLenAuto = Adv->PlayAnimMontage(AA->AttackMontage, 1.0f);
	AddInfo(FString::Printf(TEXT("PlayAnimMontage(AM_AutoAttack) returned %.3f isPlaying=%d"), PlayLenAuto, AdvAI->Montage_IsPlaying(AA->AttackMontage)));
	TickWorld(0.25f);
	const FVector AutoHandR = Adv->GetMesh()->GetBoneLocation(TEXT("hand_r"), EBoneSpaces::ComponentSpace);
	const float AutoDelta = FVector::Dist(IdleHandR, AutoHandR);
	AddInfo(FString::Printf(TEXT("AutoAttack hand_r Idle=(%.1f,%.1f,%.1f) -> Contact=(%.1f,%.1f,%.1f) delta=%.1fcm"),
		IdleHandR.X, IdleHandR.Y, IdleHandR.Z, AutoHandR.X, AutoHandR.Y, AutoHandR.Z, AutoDelta));
	TestTrue(TEXT("Auto-attack montage visibly moves right hand"), AutoDelta > 15.f);

	// 2. Test Adventurer's Strike montage moves hand_r distinctly across its swing arc
	TickWorld(0.35f);
	UAbilityComponent* Ab = Adv->FindComponentByClass<UAbilityComponent>();
	TestTrue(TEXT("Strike triggers cleanly"), Adv->FindComponentByClass<UAbilityComponent>()->UseAbility(Ab->KnownAbilities[0]));
	float StrikePeakDelta = 0.f;
	FVector StrikePeakHandR = IdleHandR;
	for (int32 Sample = 0; Sample < 9; ++Sample)
	{
		TickWorld(0.03f);
		const FVector CurHandR = Adv->GetMesh()->GetBoneLocation(TEXT("hand_r"), EBoneSpaces::ComponentSpace);
		const float CurDelta = FVector::Dist(IdleHandR, CurHandR);
		if (CurDelta > StrikePeakDelta)
		{
			StrikePeakDelta = CurDelta;
			StrikePeakHandR = CurHandR;
		}
	}
	const float DistinctDelta = FVector::Dist(AutoHandR, StrikePeakHandR);
	AddInfo(FString::Printf(TEXT("Strike peak hand_r=(%.1f,%.1f,%.1f) deltaFromIdle=%.1fcm distinctFromAuto=%.1fcm"),
		StrikePeakHandR.X, StrikePeakHandR.Y, StrikePeakHandR.Z, StrikePeakDelta, DistinctDelta));
	TestTrue(TEXT("Strike montage visibly moves right hand"), StrikePeakDelta > 20.f);
	TestTrue(TEXT("Strike pose is visibly distinct from Auto-Attack"), DistinctDelta > 15.f);

	// 3. Test Dodge Roll montage takes full-body priority and drops pelvis into roll tuck
	UDodgeComponent* Dodge = Adv->FindComponentByClass<UDodgeComponent>();
	TestNotNull(TEXT("Dodge RollMontage loaded"), Dodge ? Dodge->RollMontage.Get() : nullptr);
	TestTrue(TEXT("Dodge starts during Strike"), Dodge->TryDodge());
	TestTrue(TEXT("Roll montage playing"), AdvAI->Montage_IsPlaying(Dodge->RollMontage));
	TestFalse(TEXT("Dodge interrupts Strike montage visually"), Ab->IsPlayingAbilityMontage());
	TickWorld(0.20f);
	const FVector RollPelvis = Adv->GetMesh()->GetBoneLocation(TEXT("pelvis"), EBoneSpaces::ComponentSpace);
	AddInfo(FString::Printf(TEXT("Dodge Roll pelvis IdleZ=%.1f -> MidRollZ=%.1f"), IdlePelvis.Z, RollPelvis.Z));
	TestTrue(TEXT("Authored dodge roll lowers pelvis cleanly into tuck"), RollPelvis.Z < IdlePelvis.Z - 25.f);

	// 4. Test Sevarog cone attack montage plays and animates weapon_r during windup
	const FVector SevIdleWeapon = Boss->BossMesh->GetBoneLocation(TEXT("weapon_r"), EBoneSpaces::ComponentSpace);
	Boss->SetEncounterActive(true);
	TestTrue(TEXT("Sevarog ConeAttackMontage playing during windup"), BossAI->Montage_IsPlaying(Boss->ConeAttackMontage));
	TickWorld(0.80f);
	const FVector SevWindupWeapon = Boss->BossMesh->GetBoneLocation(TEXT("weapon_r"), EBoneSpaces::ComponentSpace);
	const float SevDelta = FVector::Dist(SevIdleWeapon, SevWindupWeapon);
	AddInfo(FString::Printf(TEXT("Sevarog weapon_r delta=%.1fcm"), SevDelta));
	TestTrue(TEXT("Sevarog attack montage visibly moves weapon"), SevDelta > 25.f);

	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEncounterBlueprintsAndUMGHUDTest, "MyBossRush.Encounter.EditorAssets.BlueprintsAndUMGHUD", EncounterTests::Flags)
bool FEncounterBlueprintsAndUMGHUDTest::RunTest(const FString& Parameters)
{
	// 1. Verify all combat subcomponents are exposed via UPROPERTY on AAdventurerCharacter
	const UClass* AdvNativeClass = AAdventurerCharacter::StaticClass();
	const TCHAR* ExpectedComponentProps[] = {
		TEXT("AutoAttackComponent"),
		TEXT("AbilityComponent"),
		TEXT("HealthComponent"),
		TEXT("ResourceComponent"),
		TEXT("TargetingComponent"),
		TEXT("EquipmentComponent"),
		TEXT("WeaponDamageComponent"),
		TEXT("DodgeComponent"),
		TEXT("WeaponMesh")
	};
	for (const TCHAR* PropName : ExpectedComponentProps)
	{
		FProperty* Prop = AdvNativeClass->FindPropertyByName(FName(PropName));
		TestNotNull(FString::Printf(TEXT("AAdventurerCharacter exposes UPROPERTY %s"), PropName), Prop);
	}

	// 2. Load generated Blueprints and UMG widget and verify wiring
	UClass* AdvBPClass = LoadClass<AAdventurerCharacter>(nullptr, TEXT("/Game/Blueprints/Encounter/BP_Adventurer.BP_Adventurer_C"));
	UClass* BossBPClass = LoadClass<ATestEncounterBoss>(nullptr, TEXT("/Game/Blueprints/Encounter/BP_SevarogBoss.BP_SevarogBoss_C"));
	UClass* HudBPClass = LoadClass<AEncounterHUD>(nullptr, TEXT("/Game/Blueprints/Encounter/BP_EncounterHUD.BP_EncounterHUD_C"));
	UClass* GameModeBPClass = LoadClass<AMyBossRushGameMode>(nullptr, TEXT("/Game/Blueprints/Encounter/BP_EncounterGameMode.BP_EncounterGameMode_C"));
	UClass* WidgetBPClass = LoadClass<UEncounterHUDWidget>(nullptr, TEXT("/Game/UI/WBP_EncounterHUD.WBP_EncounterHUD_C"));

	if (!TestNotNull(TEXT("BP_Adventurer loaded"), AdvBPClass) ||
		!TestNotNull(TEXT("BP_SevarogBoss loaded"), BossBPClass) ||
		!TestNotNull(TEXT("BP_EncounterHUD loaded"), HudBPClass) ||
		!TestNotNull(TEXT("BP_EncounterGameMode loaded"), GameModeBPClass) ||
		!TestNotNull(TEXT("WBP_EncounterHUD loaded"), WidgetBPClass))
	{
		return false;
	}

	const AMyBossRushGameMode* ModeCDO = Cast<AMyBossRushGameMode>(GameModeBPClass->GetDefaultObject());
	const AEncounterHUD* HudCDO = Cast<AEncounterHUD>(HudBPClass->GetDefaultObject());
	const AAdventurerCharacter* AdvCDO = Cast<AAdventurerCharacter>(AdvBPClass->GetDefaultObject());
	const ATestEncounterBoss* BossCDO = Cast<ATestEncounterBoss>(BossBPClass->GetDefaultObject());

	TestTrue(TEXT("BP_EncounterGameMode uses BP_Adventurer"), ModeCDO && ModeCDO->DefaultPawnClass == AdvBPClass);
	TestTrue(TEXT("BP_EncounterGameMode uses BP_EncounterHUD"), ModeCDO && ModeCDO->HUDClass == HudBPClass);
	TestTrue(TEXT("BP_EncounterGameMode uses BP_SevarogBoss"), ModeCDO && ModeCDO->BossClass == BossBPClass);
	TestTrue(TEXT("BP_EncounterHUD uses WBP_EncounterHUD"), HudCDO && HudCDO->HUDWidgetClass == WidgetBPClass);
	TestNotNull(TEXT("BP_Adventurer has AdventurerStrikeDefinition"), AdvCDO ? AdvCDO->AdventurerStrikeDefinition.Get() : nullptr);
	TestNotNull(TEXT("BP_Adventurer has StartingWeapon"), AdvCDO ? AdvCDO->StartingWeapon.Get() : nullptr);
	TestNotNull(TEXT("BP_SevarogBoss has ConeAttackMontage"), BossCDO ? BossCDO->ConeAttackMontage.Get() : nullptr);

	// 3. Instantiate WBP_EncounterHUD in an isolated world and verify all BindWidgetOptional bindings & live refresh
	EncounterTests::FFixture F;
	if (!F.Initialize(*this)) return false;

	UEncounterHUDWidget* HudWidget = CreateWidget<UEncounterHUDWidget>(F.World, WidgetBPClass);
	if (!TestNotNull(TEXT("WBP_EncounterHUD instantiated"), HudWidget)) return false;

	TestNotNull(TEXT("BossNameText bound"), HudWidget->BossNameText.Get());
	TestNotNull(TEXT("BossHealthBar bound"), HudWidget->BossHealthBar.Get());
	TestNotNull(TEXT("BossHealthText bound"), HudWidget->BossHealthText.Get());
	TestNotNull(TEXT("BossWindupBar bound"), HudWidget->BossWindupBar.Get());
	TestNotNull(TEXT("BossWindupText bound"), HudWidget->BossWindupText.Get());
	TestNotNull(TEXT("PlayerHealthBar bound"), HudWidget->PlayerHealthBar.Get());
	TestNotNull(TEXT("PlayerHealthText bound"), HudWidget->PlayerHealthText.Get());
	TestNotNull(TEXT("PlayerManaBar bound"), HudWidget->PlayerManaBar.Get());
	TestNotNull(TEXT("PlayerManaText bound"), HudWidget->PlayerManaText.Get());
	TestNotNull(TEXT("DodgeRechargeBar bound"), HudWidget->DodgeRechargeBar.Get());
	TestNotNull(TEXT("DodgeStatusText bound"), HudWidget->DodgeStatusText.Get());
	TestNotNull(TEXT("StrikeStatusText bound"), HudWidget->StrikeStatusText.Get());
	TestNotNull(TEXT("EncounterMessageText bound"), HudWidget->EncounterMessageText.Get());

	HudWidget->SetObservedActors(F.Player, F.Boss);
	F.Health->ApplyDamage(25.0f);
	F.Resources->SpendResource(EResourceType::Mana, 40.0f);
	F.Boss->Health->ApplyDamage(250.0f);
	HudWidget->RefreshHUD();

	TestEqual(TEXT("PlayerHealthBar reflects 75% HP"), HudWidget->PlayerHealthBar->GetPercent(), 0.75f, 0.01f);
	TestEqual(TEXT("PlayerManaBar reflects 60% Mana"), HudWidget->PlayerManaBar->GetPercent(), 0.60f, 0.01f);
	TestEqual(TEXT("BossHealthBar reflects 75% Boss HP"), HudWidget->BossHealthBar->GetPercent(), 0.75f, 0.01f);
	TestEqual(TEXT("BossWindupBar collapsed when idle"), HudWidget->BossWindupBar->GetVisibility(), ESlateVisibility::Collapsed);

	F.Boss->ResetEncounter(F.Player);
	F.Boss->SetEncounterActive(true);
	HudWidget->RefreshHUD();
	TestEqual(TEXT("BossWindupBar visible during windup"), HudWidget->BossWindupBar->GetVisibility(), ESlateVisibility::HitTestInvisible);
	TestTrue(TEXT("BossWindupPercent > 0 during windup"), HudWidget->GetBossWindupPercent() > 0.5f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEncounterCombatAudioTest, "MyBossRush.Encounter.Audio.AssetsWiredAndCadenceCycles", EncounterTests::Flags)
bool FEncounterCombatAudioTest::RunTest(const FString& Parameters)
{
	// 1. Verify all synthesized combat audio assets exist and load
	const TCHAR* ExpectedSounds[] = {
		TEXT("/Game/Audio/Combat/SFX_AutoAttack_Swing.SFX_AutoAttack_Swing"),
		TEXT("/Game/Audio/Combat/SFX_AutoAttack_Hit.SFX_AutoAttack_Hit"),
		TEXT("/Game/Audio/Combat/SFX_AdventurersStrike_Swing.SFX_AdventurersStrike_Swing"),
		TEXT("/Game/Audio/Combat/SFX_AdventurersStrike_Hit.SFX_AdventurersStrike_Hit"),
		TEXT("/Game/Audio/Combat/SFX_Boss_ConeWindup.SFX_Boss_ConeWindup"),
		TEXT("/Game/Audio/Combat/SFX_Boss_ConeImpact.SFX_Boss_ConeImpact"),
		TEXT("/Game/Audio/Combat/SFX_Boss_PlayerHit.SFX_Boss_PlayerHit")
	};
	for (const TCHAR* SoundPath : ExpectedSounds)
	{
		USoundBase* Sound = LoadObject<USoundBase>(nullptr, SoundPath);
		TestNotNull(FString::Printf(TEXT("Combat audio loaded: %s"), SoundPath), Sound);
	}

	// 2. Verify Blueprints and DataAsset have combat audio wired
	UClass* AdvBPClass = LoadClass<AAdventurerCharacter>(nullptr, TEXT("/Game/Blueprints/Encounter/BP_Adventurer.BP_Adventurer_C"));
	UClass* BossBPClass = LoadClass<ATestEncounterBoss>(nullptr, TEXT("/Game/Blueprints/Encounter/BP_SevarogBoss.BP_SevarogBoss_C"));
	UAbilityDefinition* StrikeDA = LoadObject<UAbilityDefinition>(nullptr, TEXT("/Game/Testing/DA_AdventurersStrike.DA_AdventurersStrike"));
	if (!TestNotNull(TEXT("BP_Adventurer loaded"), AdvBPClass) ||
		!TestNotNull(TEXT("BP_SevarogBoss loaded"), BossBPClass) ||
		!TestNotNull(TEXT("DA_AdventurersStrike loaded"), StrikeDA))
	{
		return false;
	}

	const AAdventurerCharacter* AdvCDO = Cast<AAdventurerCharacter>(AdvBPClass->GetDefaultObject());
	const ATestEncounterBoss* BossCDO = Cast<ATestEncounterBoss>(BossBPClass->GetDefaultObject());
	const UAutoAttackComponent* AutoCDO = AdvCDO ? AdvCDO->FindComponentByClass<UAutoAttackComponent>() : nullptr;

	TestNotNull(TEXT("BP_Adventurer AutoAttack SwingSound wired"), AutoCDO ? AutoCDO->SwingSound.Get() : nullptr);
	TestNotNull(TEXT("BP_Adventurer AutoAttack HitSound wired"), AutoCDO ? AutoCDO->HitSound.Get() : nullptr);
	TestNotNull(TEXT("DA_AdventurersStrike CastSwingSound wired"), StrikeDA->CastSwingSound.Get());
	TestNotNull(TEXT("DA_AdventurersStrike HitImpactSound wired"), StrikeDA->HitImpactSound.Get());
	TestNotNull(TEXT("BP_SevarogBoss ConeWindupSound wired"), BossCDO ? BossCDO->ConeWindupSound.Get() : nullptr);
	TestNotNull(TEXT("BP_SevarogBoss ConeImpactSound wired"), BossCDO ? BossCDO->ConeImpactSound.Get() : nullptr);
	TestNotNull(TEXT("BP_SevarogBoss PlayerHitSound wired"), BossCDO ? BossCDO->PlayerHitSound.Get() : nullptr);

	// 3. Verify AutoAttack rhythmic cadence cycles 0 -> 1 -> 2 -> 0 and resets after CadenceResetWindow
	EncounterTests::FFixture F;
	if (!F.Initialize(*this)) return false;
	UAutoAttackComponent* AutoAttack = F.AddComponent<UAutoAttackComponent>();
	AutoAttack->AttackSpeed = 1.0f;
	AutoAttack->AttackRange = 300.f;
	AutoAttack->ContactTime = 0.1f;
	AutoAttack->CadenceCycleLength = 3;
	AutoAttack->CadenceResetWindow = 1.5f;

	TestEqual(TEXT("Cadence starts at beat 0"), AutoAttack->GetCadenceStepIndex(), 0);
	F.Advance(1.05f);
	TestEqual(TEXT("Cadence advances to beat 1 after swing 1"), AutoAttack->GetCadenceStepIndex(), 1);
	F.Advance(1.00f);
	TestEqual(TEXT("Cadence advances to beat 2 after swing 2"), AutoAttack->GetCadenceStepIndex(), 2);
	F.Advance(1.00f);
	TestEqual(TEXT("Cadence wraps back to beat 0 after swing 3"), AutoAttack->GetCadenceStepIndex(), 0);
	F.Advance(1.00f);
	TestEqual(TEXT("Cadence advances to beat 1 on swing 4"), AutoAttack->GetCadenceStepIndex(), 1);

	// Move out of range longer than CadenceResetWindow; next swing resets to beat 0 and advances to 1.
	F.Boss->SetActorLocation(FVector(2000.f, 0.f, 100.f));
	F.Advance(2.0f);
	F.Boss->SetActorLocation(FVector(200.f, 0.f, 100.f));
	F.Advance(0.05f);
	TestEqual(TEXT("Cadence reset to beat 0 then stepped to 1 after pause"), AutoAttack->GetCadenceStepIndex(), 1);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEncounterHitVFXStopLoopingTest, "MyBossRush.Encounter.VFX.HitImpactStopsLoopingEmitters", EncounterTests::Flags)
bool FEncounterHitVFXStopLoopingTest::RunTest(const FString& Parameters)
{
	UWorld::InitializationValues Values;
	Values.AllowAudioPlayback(false).CreatePhysicsScene(true).CreateNavigation(false)
		.CreateAISystem(false).ShouldSimulatePhysics(true).CreateFXSystem(true);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	if (!TestNotNull(TEXT("FX test world created"), World)) return false;
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);

	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AAdventurerCharacter* Player = World->SpawnActor<AAdventurerCharacter>(FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
	ATestEncounterBoss* Boss = World->SpawnActor<ATestEncounterBoss>(FVector(180, 0, 100), FRotator::ZeroRotator, Spawn);
	if (!TestNotNull(TEXT("Player spawned"), Player) || !TestNotNull(TEXT("Boss spawned"), Boss))
	{
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
		return false;
	}

	Player->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();
	World->GetWorldSettings()->NotifyBeginPlay();
	World->GetWorldSettings()->NotifyMatchStarted();
	Player->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	Player->FindComponentByClass<UCombatTargetingComponent>()->SetTarget(Boss);
	Boss->SetEncounterActive(false);

	UAutoAttackComponent* AutoAttack = Player->FindComponentByClass<UAutoAttackComponent>();
	AutoAttack->AttackSpeed = 1.0f;
	AutoAttack->ContactTime = 0.05f;
	AutoAttack->HitImpactDuration = 0.12f;

	auto TickWorld = [&](float Seconds)
	{
		while (Seconds > KINDA_SMALL_NUMBER)
		{
			const float Step = FMath::Min(Seconds, 0.01f);
			++GFrameCounter;
			World->Tick(LEVELTICK_All, Step);
			Seconds -= Step;
		}
	};

	// Trigger one auto-attack hit at t=1.05s, then advance past HitImpactDuration (0.12s)
	TickWorld(1.08f);
	TickWorld(0.20f);

	int32 StillActiveLooping = 0;
	for (TObjectIterator<UParticleSystemComponent> It; It; ++It)
	{
		UParticleSystemComponent* PSC = *It;
		if (IsValid(PSC) && PSC->GetWorld() == World && PSC->Template && PSC->Template->IsLooping() && !PSC->bWasDeactivated)
		{
			++StillActiveLooping;
		}
	}
	TestEqual(TEXT("No hit-impact looping emitter left spouting indefinitely"), StillActiveLooping, 0);

	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEncounterSlice1LobbyVendorProgressionTest, "MyBossRush.Encounter.Slice1.LobbyVendorInventoryStatsAndTree", EncounterTests::Flags)
bool FEncounterSlice1LobbyVendorProgressionTest::RunTest(const FString& Parameters)
{
	// 1. Verify new components exposed via UPROPERTY on AAdventurerCharacter
	const UClass* AdvClass = AAdventurerCharacter::StaticClass();
	TestNotNull(TEXT("AAdventurerCharacter exposes InventoryComponent"), AdvClass->FindPropertyByName(TEXT("InventoryComponent")));
	TestNotNull(TEXT("AAdventurerCharacter exposes GoldComponent"), AdvClass->FindPropertyByName(TEXT("GoldComponent")));
	TestNotNull(TEXT("AAdventurerCharacter exposes CombatStatsComponent"), AdvClass->FindPropertyByName(TEXT("CombatStatsComponent")));

	// 2. Verify all 8 Adventurer Ability DataAssets and 4 new Test Gear DataAssets load
	const TCHAR* AbilityPaths[] = {
		TEXT("/Game/Testing/DA_AdventurersStrike.DA_AdventurersStrike"),
		TEXT("/Game/Testing/DA_AdventurersFlourish.DA_AdventurersFlourish"),
		TEXT("/Game/Testing/DA_AdventurersRend.DA_AdventurersRend"),
		TEXT("/Game/Testing/DA_AdventurersInterrupt.DA_AdventurersInterrupt"),
		TEXT("/Game/Testing/DA_Dash.DA_Dash"),
		TEXT("/Game/Testing/DA_AdventurersDefense.DA_AdventurersDefense"),
		TEXT("/Game/Testing/DA_AdventurersPoise.DA_AdventurersPoise"),
		TEXT("/Game/Testing/DA_AdventurersRage.DA_AdventurersRage")
	};
	for (const TCHAR* Path : AbilityPaths)
	{
		TestNotNull(FString::Printf(TEXT("Ability DataAsset loaded: %s"), Path), LoadObject<UAbilityDefinition>(nullptr, Path));
	}

	const TCHAR* GearPaths[] = {
		TEXT("/Game/Testing/DA_IronSword.DA_IronSword"),
		TEXT("/Game/Testing/DA_VanguardChest.DA_VanguardChest"),
		TEXT("/Game/Testing/DA_SwiftBoots.DA_SwiftBoots"),
		TEXT("/Game/Testing/DA_ChampionBlade.DA_ChampionBlade")
	};
	for (const TCHAR* Path : GearPaths)
	{
		TestNotNull(FString::Printf(TEXT("Gear DataAsset loaded: %s"), Path), LoadObject<UGearItemDefinition>(nullptr, Path));
	}

	// 3. Load Slice 1 Blueprints & UMG Menus
	UClass* AdvBPClass = LoadClass<AAdventurerCharacter>(nullptr, TEXT("/Game/Blueprints/Encounter/BP_Adventurer.BP_Adventurer_C"));
	UClass* VendorBPClass = LoadClass<AEncounterVendorActor>(nullptr, TEXT("/Game/Blueprints/Encounter/BP_EncounterVendor.BP_EncounterVendor_C"));
	UClass* GateBPClass = LoadClass<AEncounterArenaGate>(nullptr, TEXT("/Game/Blueprints/Encounter/BP_ArenaGate.BP_ArenaGate_C"));
	UClass* HudBPClass = LoadClass<AEncounterHUD>(nullptr, TEXT("/Game/Blueprints/Encounter/BP_EncounterHUD.BP_EncounterHUD_C"));
	UClass* InvWBPClass = LoadClass<UInventoryMenuWidget>(nullptr, TEXT("/Game/UI/WBP_InventoryMenu.WBP_InventoryMenu_C"));
	UClass* VendorWBPClass = LoadClass<UVendorMenuWidget>(nullptr, TEXT("/Game/UI/WBP_VendorMenu.WBP_VendorMenu_C"));
	UClass* TreeWBPClass = LoadClass<UAbilityTreeWidget>(nullptr, TEXT("/Game/UI/WBP_AbilityTree.WBP_AbilityTree_C"));

	if (!TestNotNull(TEXT("BP_Adventurer loaded"), AdvBPClass) ||
		!TestNotNull(TEXT("BP_EncounterVendor loaded"), VendorBPClass) ||
		!TestNotNull(TEXT("BP_ArenaGate loaded"), GateBPClass) ||
		!TestNotNull(TEXT("BP_EncounterHUD loaded"), HudBPClass) ||
		!TestNotNull(TEXT("WBP_InventoryMenu loaded"), InvWBPClass) ||
		!TestNotNull(TEXT("WBP_VendorMenu loaded"), VendorWBPClass) ||
		!TestNotNull(TEXT("WBP_AbilityTree loaded"), TreeWBPClass))
	{
		return false;
	}

	const AEncounterHUD* HudCDO = Cast<AEncounterHUD>(HudBPClass->GetDefaultObject());
	TestTrue(TEXT("BP_EncounterHUD wires an inventory menu"), HudCDO && HudCDO->InventoryWidgetClass && HudCDO->InventoryWidgetClass->IsChildOf(UInventoryMenuWidget::StaticClass()));
	TestTrue(TEXT("BP_EncounterHUD wires a vendor menu"), HudCDO && HudCDO->VendorWidgetClass && HudCDO->VendorWidgetClass->IsChildOf(UVendorMenuWidget::StaticClass()));
	TestTrue(TEXT("BP_EncounterHUD wires an ability menu"), HudCDO && HudCDO->AbilityTreeWidgetClass && HudCDO->AbilityTreeWidgetClass->IsChildOf(UAbilityTreeWidget::StaticClass()));

	// 4. Exercise Vendor purchase/sell, Inventory equip/unequip, CombatStats scaling, Action Bar slots, Gate locking, and all 3 UMG menus
	UWorld::InitializationValues Values;
	Values.AllowAudioPlayback(false).CreatePhysicsScene(true).CreateNavigation(false)
		.CreateAISystem(false).ShouldSimulatePhysics(true).CreateFXSystem(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	if (!TestNotNull(TEXT("Slice 1 test world created"), World)) return false;
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);

	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AAdventurerCharacter* Adv = World->SpawnActor<AAdventurerCharacter>(AdvBPClass, FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
	AEncounterVendorActor* Vendor = World->SpawnActor<AEncounterVendorActor>(VendorBPClass, FVector(120, 0, 100), FRotator::ZeroRotator, Spawn);
	// Automation must never read or mutate the real player's persisted buyback profile.
	if (Vendor) Vendor->bPersistBuyback = false;
	AEncounterArenaGate* Gate = World->SpawnActor<AEncounterArenaGate>(GateBPClass, FVector(500, 0, 100), FRotator::ZeroRotator, Spawn);
	if (!TestNotNull(TEXT("BP_Adventurer spawned"), Adv) ||
		!TestNotNull(TEXT("BP_EncounterVendor spawned"), Vendor) ||
		!TestNotNull(TEXT("BP_ArenaGate spawned"), Gate))
	{
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
		return false;
	}

	Adv->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();
	World->GetWorldSettings()->NotifyBeginPlay();
	World->GetWorldSettings()->NotifyMatchStarted();

	UAbilityComponent* Abilities = Adv->FindComponentByClass<UAbilityComponent>();
	UInventoryComponent* Inventory = Adv->FindComponentByClass<UInventoryComponent>();
	UGoldComponent* Gold = Adv->FindComponentByClass<UGoldComponent>();
	UCombatStatsComponent* Stats = Adv->FindComponentByClass<UCombatStatsComponent>();
	UHealthComponent* Health = Adv->FindComponentByClass<UHealthComponent>();

	TestEqual(TEXT("Starting abilities (Strike + Flourish + Rend + Interrupt) unlocked"), Abilities->KnownAbilities.Num(), 4);
	TestNotNull(TEXT("Action slot 0 populated with Strike"), Abilities->GetAbilityInSlot(0));
	TestNotNull(TEXT("Action slot 1 populated with Flourish"), Abilities->GetAbilityInSlot(1));
	TestNotNull(TEXT("Action slot 2 populated with Rend"), Abilities->GetAbilityInSlot(2));
	TestNotNull(TEXT("Action slot 3 populated with Interrupt"), Abilities->GetAbilityInSlot(3));
	TestEqual(TEXT("Vendor stocks the 4 remaining unlockable abilities"), Vendor->AbilityOffers.Num(), 4);
	TestEqual(TEXT("Vendor stocks 4 test gear items"), Vendor->GearOffers.Num(), 4);
	TestTrue(TEXT("Player detects nearby vendor"), Adv->FindNearbyVendor() == Vendor);

	// Buy first unlockable ability (Dash) from vendor
	FString Reason;
	TestTrue(TEXT("Vendor unlocks first non-baseline ability for 0g"), Vendor->TryBuyAbility(Adv, 0, Reason));
	TestFalse(TEXT("Duplicate ability purchase rejected"), Vendor->TryBuyAbility(Adv, 0, Reason));
	TestEqual(TEXT("5 known abilities after purchase"), Abilities->KnownAbilities.Num(), 5);
	UAbilityDefinition* UnlockedAbility = Abilities->GetAbilityInSlot(4);
	TestNotNull(TEXT("Newly unlocked ability auto-assigned to slot 4"), UnlockedAbility);
	UAbilityDefinition* OriginalSlot0 = Abilities->GetAbilityInSlot(0);
	TestTrue(TEXT("Assigning unlocked ability to slot 0 swaps cleanly"), Abilities->AssignAbilityToSlot(UnlockedAbility, 0));
	TestTrue(TEXT("Slot 0 now holds unlocked ability"), Abilities->GetAbilityInSlot(0) == UnlockedAbility);
	TestTrue(TEXT("Slot 4 now holds swapped Strike"), Abilities->GetAbilityInSlot(4) == OriginalSlot0);

	// Buy Vanguard Chest (offer index 1, 40g) -> equip -> verify MaxHealth & Armor -> unequip -> sell
	TestFalse(TEXT("Gear purchase rejected without gold"), Vendor->TryBuyGear(Adv, 1, Reason));
	Gold->AddGold(50);
	TestTrue(TEXT("Vanguard Chest purchased for 40g"), Vendor->TryBuyGear(Adv, 1, Reason));
	TestEqual(TEXT("10g remaining after 40g purchase"), Gold->CurrentGold, 10);
	TestEqual(TEXT("1 item in inventory"), Inventory->GetCurrentItemCount(), 1);
	TestTrue(TEXT("Equip Vanguard Chest from inventory slot 0"), Adv->EquipFromInventory(0));
	TestEqual(TEXT("MaxHealth scaled to 150 (+50 Stamina)"), Stats->GetEffectiveMaxHealth(), 150.0f);
	TestEqual(TEXT("HealthComponent MaxHealth synced to 150"), Health->MaxHealth, 150.0f);
	TestTrue(TEXT("Armor reduces physical damage multiplier below 1.0"), Stats->GetPhysicalDamageMultiplier() < 0.90f);
	TestTrue(TEXT("Unequip Vanguard Chest back to inventory"), Adv->UnequipToInventory(EGearSlot::Chest));
	TestEqual(TEXT("MaxHealth returns to 100 after unequip"), Stats->GetEffectiveMaxHealth(), 100.0f);
	int32 GoldEarned = 0;
	TestTrue(TEXT("Sell Vanguard Chest at vendor"), Vendor->TrySellInventorySlot(Adv, 0, GoldEarned, Reason));
	TestEqual(TEXT("Earned 20g sell value"), GoldEarned, 20);
	TestEqual(TEXT("Gold updated to 30g"), Gold->CurrentGold, 30);

	// Gate open/lock toggle
	TestFalse(TEXT("Arena gate starts unlocked"), Gate->IsGateLocked());
	Gate->SetGateLocked(true);
	TestTrue(TEXT("Arena gate locks cleanly"), Gate->IsGateLocked());
	Gate->SetGateLocked(false);
	TestFalse(TEXT("Arena gate unlocks cleanly"), Gate->IsGateLocked());

	// Instantiate and refresh all 3 new UMG menus
	UInventoryMenuWidget* InvWidget = CreateWidget<UInventoryMenuWidget>(World, InvWBPClass);
	UVendorMenuWidget* VendorWidget = CreateWidget<UVendorMenuWidget>(World, VendorWBPClass);
	UAbilityTreeWidget* TreeWidget = CreateWidget<UAbilityTreeWidget>(World, TreeWBPClass);
	if (TestNotNull(TEXT("WBP_InventoryMenu instantiated"), InvWidget) &&
		TestNotNull(TEXT("WBP_VendorMenu instantiated"), VendorWidget) &&
		TestNotNull(TEXT("WBP_AbilityTree instantiated"), TreeWidget))
	{
		TestNotNull(TEXT("InventoryGrid bound"), InvWidget->InventoryGrid.Get());
		TestNotNull(TEXT("EquippedSlotsBox bound"), InvWidget->EquippedSlotsBox.Get());
		TestNotNull(TEXT("Vendor AbilityOffersBox bound"), VendorWidget->AbilityOffersBox.Get());
		TestNotNull(TEXT("Vendor GearOffersBox bound"), VendorWidget->GearOffersBox.Get());
		TestNotNull(TEXT("AbilityTree AbilityNodesBox bound"), TreeWidget->AbilityNodesBox.Get());
		TestNotNull(TEXT("AbilityTree ActionSlotBarBox bound"), TreeWidget->ActionSlotBarBox.Get());

		InvWidget->SetObservedCharacter(Adv);
		InvWidget->RefreshInventory();
		VendorWidget->SetObservedCharacter(Adv);
		VendorWidget->SetVendor(Vendor);
		TreeWidget->SetObservedCharacter(Adv);
		TreeWidget->RefreshAbilityTree();
	}

	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEncounterSlice2AbilitiesInterruptAndHUDTest, "MyBossRush.Encounter.Slice2.AllEightAbilitiesBossInterruptAndHUD", EncounterTests::Flags)
bool FEncounterSlice2AbilitiesInterruptAndHUDTest::RunTest(const FString& Parameters)
{
	UClass* AdvBPClass = LoadClass<AAdventurerCharacter>(nullptr, TEXT("/Game/Blueprints/Encounter/BP_Adventurer.BP_Adventurer_C"));
	UClass* BossBPClass = LoadClass<ATestEncounterBoss>(nullptr, TEXT("/Game/Blueprints/Encounter/BP_SevarogBoss.BP_SevarogBoss_C"));
	UClass* HudWBPClass = LoadClass<UEncounterHUDWidget>(nullptr, TEXT("/Game/UI/WBP_EncounterHUD.WBP_EncounterHUD_C"));
	UAbilityDefinition* Strike = LoadObject<UAbilityDefinition>(nullptr, TEXT("/Game/Testing/DA_AdventurersStrike.DA_AdventurersStrike"));
	UAbilityDefinition* Flourish = LoadObject<UAbilityDefinition>(nullptr, TEXT("/Game/Testing/DA_AdventurersFlourish.DA_AdventurersFlourish"));
	UAbilityDefinition* Rend = LoadObject<UAbilityDefinition>(nullptr, TEXT("/Game/Testing/DA_AdventurersRend.DA_AdventurersRend"));
	UAbilityDefinition* Interrupt = LoadObject<UAbilityDefinition>(nullptr, TEXT("/Game/Testing/DA_AdventurersInterrupt.DA_AdventurersInterrupt"));
	UAbilityDefinition* Dash = LoadObject<UAbilityDefinition>(nullptr, TEXT("/Game/Testing/DA_Dash.DA_Dash"));
	UAbilityDefinition* Defense = LoadObject<UAbilityDefinition>(nullptr, TEXT("/Game/Testing/DA_AdventurersDefense.DA_AdventurersDefense"));
	UAbilityDefinition* Poise = LoadObject<UAbilityDefinition>(nullptr, TEXT("/Game/Testing/DA_AdventurersPoise.DA_AdventurersPoise"));
	UAbilityDefinition* Rage = LoadObject<UAbilityDefinition>(nullptr, TEXT("/Game/Testing/DA_AdventurersRage.DA_AdventurersRage"));

	if (!TestNotNull(TEXT("BP_Adventurer"), AdvBPClass) ||
		!TestNotNull(TEXT("BP_SevarogBoss"), BossBPClass) ||
		!TestNotNull(TEXT("WBP_EncounterHUD"), HudWBPClass) ||
		!TestNotNull(TEXT("Strike DA"), Strike) ||
		!TestNotNull(TEXT("Flourish DA"), Flourish) ||
		!TestNotNull(TEXT("Rend DA"), Rend) ||
		!TestNotNull(TEXT("Interrupt DA"), Interrupt) ||
		!TestNotNull(TEXT("Dash DA"), Dash) ||
		!TestNotNull(TEXT("Defense DA"), Defense) ||
		!TestNotNull(TEXT("Poise DA"), Poise) ||
		!TestNotNull(TEXT("Rage DA"), Rage))
	{
		return false;
	}

	UWorld::InitializationValues Values;
	Values.AllowAudioPlayback(false).CreatePhysicsScene(true).CreateNavigation(false)
		.CreateAISystem(false).ShouldSimulatePhysics(true).CreateFXSystem(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	if (!TestNotNull(TEXT("Slice 2 test world"), World)) return false;
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);

	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AAdventurerCharacter* Adv = World->SpawnActor<AAdventurerCharacter>(AdvBPClass, FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
	ATestEncounterBoss* Boss = World->SpawnActor<ATestEncounterBoss>(BossBPClass, FVector(180, 0, 100), FRotator::ZeroRotator, Spawn);
	if (!TestNotNull(TEXT("Adv spawned"), Adv) || !TestNotNull(TEXT("Boss spawned"), Boss))
	{
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
		return false;
	}

	Adv->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();
	World->GetWorldSettings()->NotifyBeginPlay();
	World->GetWorldSettings()->NotifyMatchStarted();
	Adv->GetCharacterMovement()->SetMovementMode(MOVE_Flying);

	UAbilityComponent* Abilities = Adv->FindComponentByClass<UAbilityComponent>();
	UAutoAttackComponent* AutoAttack = Adv->FindComponentByClass<UAutoAttackComponent>();
	UCombatStatusComponent* PlayerStatuses = Adv->FindComponentByClass<UCombatStatusComponent>();
	UResourceComponent* Resources = Adv->FindComponentByClass<UResourceComponent>();
	UHealthComponent* PlayerHealth = Adv->FindComponentByClass<UHealthComponent>();
	Adv->FindComponentByClass<UCombatTargetingComponent>()->SetTarget(Boss);
	Boss->ResetEncounter(Adv);
	Boss->SetEncounterActive(false);

	// Disable auto-attack during isolated ability math checks
	AutoAttack->bCombatEnabled = false;
	for (FResourceData& R : Resources->Resources) R.bRegeneratesAutomatically = false;

	// Unlock all 6 unlockable abilities
	Abilities->AddKnownAbility(Rend);
	Abilities->AddKnownAbility(Interrupt);
	Abilities->AddKnownAbility(Dash);
	Abilities->AddKnownAbility(Defense);
	Abilities->AddKnownAbility(Poise);
	Abilities->AddKnownAbility(Rage);

	auto TickWorld = [&](float Seconds)
	{
		while (Seconds > KINDA_SMALL_NUMBER)
		{
			const float Step = FMath::Min(Seconds, 0.01f);
			++GFrameCounter;
			World->Tick(LEVELTICK_All, Step);
			Seconds -= Step;
		}
	};

	// 1. Flourish 2-Strike Proc & 10s cooldown
	TestFalse(TEXT("Flourish locked before 2 Strikes"), Abilities->CanUseAbility(Flourish));
	TestTrue(TEXT("Strike #1 commits"), Abilities->UseAbility(Strike));
	TestEqual(TEXT("Strike proc count = 1"), Abilities->GetStrikeProcCount(), 1);
	TestFalse(TEXT("Flourish still locked after 1 Strike"), Abilities->CanUseAbility(Flourish));
	TickWorld(1.05f);
	TestTrue(TEXT("Strike #2 commits"), Abilities->UseAbility(Strike));
	TestEqual(TEXT("Strike proc count = 2"), Abilities->GetStrikeProcCount(), 2);
	TestTrue(TEXT("Flourish proc ready after 2 Strikes"), Abilities->IsAbilityProcReady(Flourish));
	TickWorld(1.05f);
	const float BossHPBeforeFlourish = Boss->Health->CurrentHealth;
	const float ManaBeforeFlourish = Resources->GetCurrentResource(EResourceType::Mana);
	TestTrue(TEXT("Flourish executes"), Abilities->UseAbility(Flourish));
	TestEqual(TEXT("Flourish costs 0 Mana"), Resources->GetCurrentResource(EResourceType::Mana), ManaBeforeFlourish);
	TestEqual(TEXT("Flourish resets Strike counter"), Abilities->GetStrikeProcCount(), 0);
	if (Flourish->Cooldown > 0.0f)
	{
		TestTrue(TEXT("Flourish enters configured cooldown"), Abilities->GetAbilityCooldownRemaining(Flourish) > FMath::Max(0.0f, Flourish->Cooldown - 1.0f));
	}
	TickWorld(0.35f);
	TestEqual(TEXT("Flourish deals configured BaseDamage"), Boss->Health->CurrentHealth, BossHPBeforeFlourish - Flourish->BaseDamage, 0.05f);

	// 2. Rend Bleed DoT (configured BaseDamage + DoTTotalDamage over configured EffectDuration)
	TickWorld(1.0f);
	Resources->SetResource(EResourceType::Mana, 100.0f);
	const float BossHPBeforeRend = Boss->Health->CurrentHealth;
	TestTrue(TEXT("Rend executes"), Abilities->UseAbility(Rend));
	TickWorld(FMath::Max(0.25f, Rend->ContactTime + 0.05f));
	TestTrue(TEXT("Boss has Rend Bleed debuff"), Boss->StatusComponent && Boss->StatusComponent->HasStatus(TEXT("Rend")));
	TickWorld(Rend->EffectDuration + 0.25f);
	TestEqual(TEXT("Rend dealt full configured direct + DoT damage"), Boss->Health->CurrentHealth, BossHPBeforeRend - (Rend->BaseDamage + Rend->DoTTotalDamage), 0.1f);
	TestFalse(TEXT("Rend Bleed expired after configured duration"), Boss->StatusComponent->HasStatus(TEXT("Rend")));

	// 3. Dash (+70% Move Speed for 4s)
	const float BaseWalk = Adv->GetCharacterMovement()->MaxWalkSpeed;
	TestTrue(TEXT("Dash executes"), Abilities->UseAbility(Dash));
	TestEqual(TEXT("Dash increases walk speed by +70%"), Adv->GetCharacterMovement()->MaxWalkSpeed, BaseWalk * 1.70f, 1.0f);
	TestTrue(TEXT("Dash buff active"), PlayerStatuses->HasStatus(TEXT("Dash")));
	TickWorld(4.1f);
	TestEqual(TEXT("Walk speed restored after Dash expires"), Adv->GetCharacterMovement()->MaxWalkSpeed, BaseWalk, 1.0f);

	// 4. Defense (50% DR for 6s)
	Resources->SetResource(EResourceType::Mana, 100.0f);
	TestTrue(TEXT("Defense executes"), Abilities->UseAbility(Defense));
	TestEqual(TEXT("Defense sets 0.5x damage taken multiplier"), PlayerStatuses->GetDamageTakenMultiplier(), 0.5f, 0.01f);

	// 5. Poise (+30% AtkSpd + Empower Next Auto +2 on Mana ability)
	TickWorld(1.05f);
	Resources->SetResource(EResourceType::Mana, 100.0f);
	TestTrue(TEXT("Poise executes"), Abilities->UseAbility(Poise));
	TestEqual(TEXT("Poise increases attack speed by +30%"), PlayerStatuses->GetAttackSpeedMultiplier(), 1.30f, 0.01f);
	TickWorld(1.05f);
	TestTrue(TEXT("Strike during Poise empowers next auto"), Abilities->UseAbility(Strike));
	TestTrue(TEXT("PoiseEmpoweredAuto buff granted"), PlayerStatuses->HasStatus(TEXT("PoiseEmpoweredAuto")));
	TestEqual(TEXT("ConsumeNextAutoFlatDamageBonus returns +2"), PlayerStatuses->ConsumeNextAutoFlatDamageBonus(), 2.0f, 0.01f);

	// 6. Rage (15s: +100% AtkSpd, -10 Mana cost >=10, +100% Mana regen, +30% MoveSpd, +50% Ability Dmg, 50% Lifesteal)
	TickWorld(1.05f);
	PlayerHealth->ApplyDamage(40.0f);
	const float HPBeforeRageStrike = PlayerHealth->CurrentHealth;
	TestTrue(TEXT("Rage executes"), Abilities->UseAbility(Rage));
	TestEqual(TEXT("Rage reduces Strike Mana cost from 10 to 0"), Abilities->GetEffectiveManaCost(Strike), 0.0f, 0.01f);
	TestEqual(TEXT("Rage doubles Mana regen multiplier"), PlayerStatuses->GetManaRegenMultiplier(), 2.0f, 0.01f);
	TestEqual(TEXT("Rage grants +50% ability damage"), PlayerStatuses->GetAbilityDamageMultiplier(), 1.5f, 0.01f);
	TestEqual(TEXT("Rage grants 50% attack lifesteal"), PlayerStatuses->GetAttackLifestealFraction(), 0.5f, 0.01f);
	TickWorld(1.05f);
	const float BossHPBeforeRageStrike = Boss->Health->CurrentHealth;
	TestTrue(TEXT("Strike executes during Rage"), Abilities->UseAbility(Strike));
	TickWorld(0.35f);
	TestEqual(TEXT("Rage boosts Strike damage to 7.5"), Boss->Health->CurrentHealth, BossHPBeforeRageStrike - 7.5f, 0.05f);
	TestEqual(TEXT("Rage lifesteal heals 50% of 7.5 = 3.75 HP"), PlayerHealth->CurrentHealth, HPBeforeRageStrike + 3.75f, 0.05f);

	// 7. Sevarog Interruptible Soul Bolt + Off-GCD Adventurer's Interrupt + SoulBoltCooldown
	Boss->WindupDuration = 0.20f;
	Boss->RecoveryDuration = 0.20f;
	Boss->ConeDamage = 0.0f;
	Boss->SoulBoltCastDuration = 1.50f;
	Boss->ConeAttacksBeforeSoulBolt = 1;
	Boss->SoulBoltCooldown = 15.0f;
	Boss->ResetEncounter(Adv);
	Boss->SetEncounterActive(true);
	TickWorld(0.45f); // Cone #1 (0.20s) + Recovery (0.20s) -> enters Soul Bolt cast
	TestTrue(TEXT("Sevarog transitions to Soul Bolt cast"), Boss->IsCasting());
	TestTrue(TEXT("Soul Bolt cast is interruptible"), Boss->IsCurrentCastInterruptible());
	TickWorld(0.65f); // Ensure Strike GCD ready
	TestTrue(TEXT("Strike starts GCD"), Abilities->UseAbility(Strike));
	TestTrue(TEXT("GCD is active"), Abilities->GetGlobalCooldownRemaining() > 0.5f);
	const float HPBeforeInterrupt = PlayerHealth->CurrentHealth;
	TestTrue(TEXT("Off-GCD Interrupt fires immediately during GCD"), Abilities->UseAbility(Interrupt));
	TestFalse(TEXT("Sevarog Soul Bolt was interrupted"), Boss->IsCasting());
	TestTrue(TEXT("Interrupt enters 12s cooldown"), Abilities->GetAbilityCooldownRemaining(Interrupt) > 11.0f);
	TickWorld(0.20f);
	TestEqual(TEXT("Interrupted Soul Bolt dealt 0 damage"), PlayerHealth->CurrentHealth, HPBeforeInterrupt, 0.05f);
	TickWorld(0.45f); // Cone #2 + Recovery: SoulBoltCooldown prevents immediate re-cast
	TestFalse(TEXT("SoulBoltCooldown prevents back-to-back Soul Bolt recast"), Boss->IsCurrentCastInterruptible());
	Boss->SetEncounterActive(false);

	// 8. Verify WBP_EncounterHUD binds ActionBarBox, PlayerBuffsBox, TargetDebuffsBox and exposes live data views
	TickWorld(0.85f);
	Resources->SetResource(EResourceType::Mana, 100.0f);
	Abilities->UseAbility(Rend);
	TickWorld(0.25f);
	UEncounterHUDWidget* HudWidget = CreateWidget<UEncounterHUDWidget>(World, HudWBPClass);
	if (TestNotNull(TEXT("WBP_EncounterHUD created"), HudWidget))
	{
		TestNotNull(TEXT("ActionBarBox bound"), HudWidget->ActionBarBox.Get());
		TestNotNull(TEXT("PlayerBuffsBox bound"), HudWidget->PlayerBuffsBox.Get());
		TestNotNull(TEXT("TargetDebuffsBox bound"), HudWidget->TargetDebuffsBox.Get());
		TestNotNull(TEXT("TargetFrameBorder bound"), HudWidget->TargetFrameBorder.Get());
		TestNotNull(TEXT("TargetNameText bound"), HudWidget->TargetNameText.Get());
		TestNotNull(TEXT("TargetHealthBar bound"), HudWidget->TargetHealthBar.Get());
		TestNotNull(TEXT("TargetHealthText bound"), HudWidget->TargetHealthText.Get());
		TestNotNull(TEXT("BossCastAlertBorder bound"), HudWidget->BossCastAlertBorder.Get());
		TestTrue(TEXT("Interruptible cast bar defaults to Red"), HudWidget->BossInterruptibleCastColor.R > 0.85f && HudWidget->BossInterruptibleCastColor.G < 0.20f);
		HudWidget->SetObservedActors(Adv, Boss);
		HudWidget->RefreshHUD();
		TestTrue(TEXT("HUD reports active current target"), HudWidget->HasCurrentTarget());
		TestTrue(TEXT("Target Unit Frame shows Sevarog"), HudWidget->GetCurrentTargetDisplayName().ToString().Contains(TEXT("Sevarog")));
		TestEqual(TEXT("GetActionBarSlots returns 8 slots"), HudWidget->GetActionBarSlots().Num(), 8);
		TestTrue(TEXT("GetPlayerBuffs reports active player buffs"), HudWidget->GetPlayerBuffs().Num() > 0);
		TestTrue(TEXT("GetTargetDebuffs reports Rend on Sevarog"), HudWidget->GetTargetDebuffs().Num() > 0);
	}

	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEncounterSevarogBossMechanicsTest, "MyBossRush.Encounter.Boss.MovementTeleportCataclysmShacklesAndLasers", EncounterTests::Flags)
bool FEncounterSevarogBossMechanicsTest::RunTest(const FString& Parameters)
{
	UClass* AdvBPClass = LoadClass<AAdventurerCharacter>(nullptr, TEXT("/Game/Blueprints/Encounter/BP_Adventurer.BP_Adventurer_C"));
	UClass* BossBPClass = LoadClass<ATestEncounterBoss>(nullptr, TEXT("/Game/Blueprints/Encounter/BP_SevarogBoss.BP_SevarogBoss_C"));
	UClass* RunestoneBPClass = LoadClass<AShacklesRunestoneActor>(nullptr, TEXT("/Game/Blueprints/Encounter/BP_ShacklesRunestone.BP_ShacklesRunestone_C"));
	UClass* LaserEyeBPClass = LoadClass<AShadowLaserEyeActor>(nullptr, TEXT("/Game/Blueprints/Encounter/BP_ShadowLaserEye.BP_ShadowLaserEye_C"));
	UAbilityDefinition* Defense = LoadObject<UAbilityDefinition>(nullptr, TEXT("/Game/Testing/DA_AdventurersDefense.DA_AdventurersDefense"));

	if (!TestNotNull(TEXT("BP_Adventurer"), AdvBPClass) ||
		!TestNotNull(TEXT("BP_SevarogBoss"), BossBPClass) ||
		!TestNotNull(TEXT("BP_ShacklesRunestone"), RunestoneBPClass) ||
		!TestNotNull(TEXT("BP_ShadowLaserEye"), LaserEyeBPClass) ||
		!TestNotNull(TEXT("Defense DA"), Defense))
	{
		return false;
	}

	UWorld::InitializationValues Values;
	Values.AllowAudioPlayback(false).CreatePhysicsScene(true).CreateNavigation(false)
		.CreateAISystem(false).ShouldSimulatePhysics(true).CreateFXSystem(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	if (!TestNotNull(TEXT("Boss mechanics test world"), World)) return false;
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);

	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AAdventurerCharacter* Adv = World->SpawnActor<AAdventurerCharacter>(AdvBPClass, FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
	ATestEncounterBoss* Boss = World->SpawnActor<ATestEncounterBoss>(BossBPClass, FVector(700, 0, 100), FRotator::ZeroRotator, Spawn);
	if (!TestNotNull(TEXT("Adv spawned"), Adv) || !TestNotNull(TEXT("Boss spawned"), Boss))
	{
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
		return false;
	}

	Adv->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();
	World->GetWorldSettings()->NotifyBeginPlay();
	World->GetWorldSettings()->NotifyMatchStarted();
	Adv->GetCharacterMovement()->SetMovementMode(MOVE_Flying);

	UHealthComponent* PlayerHealth = Adv->FindComponentByClass<UHealthComponent>();
	UAbilityComponent* Abilities = Adv->FindComponentByClass<UAbilityComponent>();
	UAutoAttackComponent* AutoAttack = Adv->FindComponentByClass<UAutoAttackComponent>();
	UCombatTargetingComponent* Targeting = Adv->FindComponentByClass<UCombatTargetingComponent>();
	AutoAttack->bCombatEnabled = false;
	Abilities->AddKnownAbility(Defense);
	Targeting->SetTarget(Boss);

	auto TickWorld = [&](float Seconds)
	{
		while (Seconds > KINDA_SMALL_NUMBER)
		{
			const float Step = FMath::Min(Seconds, 0.02f);
			++GFrameCounter;
			World->Tick(LEVELTICK_All, Step);
			Seconds -= Step;
		}
	};

	// 1. Movement & Teleportation OVER A REAL SOLID FLOOR MESH (prevents floor-sweep snag regression)
	AActor* FloorActor = World->SpawnActor<AActor>(AActor::StaticClass(), FVector(0, 0, -50), FRotator::ZeroRotator, Spawn);
	UBoxComponent* FloorBox = NewObject<UBoxComponent>(FloorActor);
	FloorActor->AddInstanceComponent(FloorBox);
	FloorActor->SetRootComponent(FloorBox);
	FloorBox->SetBoxExtent(FVector(2000.0f, 2000.0f, 50.0f));
	FloorBox->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	FloorBox->SetCollisionObjectType(ECC_WorldStatic);
	FloorBox->SetCollisionResponseToAllChannels(ECR_Block);
	FloorBox->RegisterComponent();

	Boss->bEnableGrandCataclysm = false;
	Boss->bEnableShacklesOfNight = false;
	Boss->bEnableShadowLaser = false;
	Boss->bEnableTeleportForCone = false;
	Boss->WindupDuration = 0.2f;
	Boss->RecoveryDuration = 3.0f;
	Boss->MoveSpeed = 380.0f;
	Boss->PreferredMeleeDistance = 210.0f;
	Boss->ConeEngageDistance = 360.0f;
	Adv->SetActorLocation(FVector(0, 0, 100));
	Boss->SetActorLocation(FVector(900, 0, 100));
	Boss->ResetEncounter(Adv);
	Boss->SetEncounterActive(true);
	const float DistBeforeFloorChase = FVector::Dist2D(Adv->GetActorLocation(), Boss->GetActorLocation());
	TickWorld(1.2f);
	const float DistAfterFloorChase = FVector::Dist2D(Adv->GetActorLocation(), Boss->GetActorLocation());
	TestTrue(TEXT("Sevarog walks smoothly toward player across a solid floor mesh"), DistAfterFloorChase < DistBeforeFloorChase - 300.0f);
	// Continues closing into ConeEngageDistance and starts Cone Cleave
	TickWorld(0.6f);
	TestTrue(TEXT("Sevarog engages Cone Cleave after chasing into range"), Boss->GetActiveAttackType() == EBossAttackType::ConeCleave || FVector::Dist2D(Adv->GetActorLocation(), Boss->GetActorLocation()) <= Boss->ConeEngageDistance + 5.0f);

	Boss->bEnableTeleportForCone = true;
	Boss->SetActorLocation(FVector(1000, 1000, 100));
	Boss->TeleportForConeAttack(true);
	const float DistAfterNearTeleport = FVector::Dist2D(Adv->GetActorLocation(), Boss->GetActorLocation());
	TestTrue(TEXT("Near-player teleport places Sevarog near player"), DistAfterNearTeleport <= Boss->TeleportNearPlayerDistance + 30.0f);

	// 2. Grand Cataclysm (5s channel -> 40 flat dmg, halved to 20 by Adventurer's Defense)
	Boss->ResetEncounter(Adv);
	PlayerHealth->ResetHealth();
	Boss->CataclysmChannelDuration = 5.0f;
	Boss->CataclysmDamage = 40.0f;
	Boss->TriggerGrandCataclysm();
	TestTrue(TEXT("Boss channeling Grand Cataclysm"), Boss->GetActiveAttackType() == EBossAttackType::GrandCataclysm);
	TickWorld(4.8f);
	TestEqual(TEXT("No early Cataclysm damage before 5s"), PlayerHealth->CurrentHealth, 100.0f, 0.05f);
	TickWorld(0.3f);
	TestEqual(TEXT("Grand Cataclysm deals flat 40 damage"), PlayerHealth->CurrentHealth, 60.0f, 0.1f);

	// With Adventurer's Defense (50% DR), Grand Cataclysm deals 20 damage
	Boss->ResetEncounter(Adv);
	PlayerHealth->ResetHealth();
	TestTrue(TEXT("Adventurer activates Defense"), Abilities->UseAbility(Defense));
	Boss->CataclysmChannelDuration = 1.0f;
	Boss->TriggerGrandCataclysm();
	TickWorld(1.1f);
	TestEqual(TEXT("Defense mitigates 40 Cataclysm damage to 20"), PlayerHealth->CurrentHealth, 80.0f, 0.1f);

	// 3. Shackles of Night (ascends high, spawns two 100-HP Runestones, 10s pulse -> +10% permanent dmg + 10 AoE, stops pulsing when both stones die)
	Boss->ResetEncounter(Adv);
	PlayerHealth->ResetHealth();
	if (UCombatStatusComponent* PlayerStatuses = Adv->FindComponentByClass<UCombatStatusComponent>()) PlayerStatuses->ClearAllStatuses();
	Boss->ShacklesPulseInterval = 10.0f;
	Boss->ShacklesPulseDamage = 10.0f;
	Boss->ShacklesDamageBonusPerStackPercent = 10.0f;
	Boss->RunestoneMaxHealth = 100.0f;
	Boss->TriggerShacklesOfNight();
	TestTrue(TEXT("Boss suspended high above arena"), Boss->IsSuspendedInAir() && Boss->GetActorLocation().Z > 500.0f);
	TestEqual(TEXT("Two Runestones spawned"), Boss->GetLivingRunestoneCount(), 2);
	AActor* InitialStoneTarget = Targeting->GetCurrentTarget();
	TestTrue(TEXT("Player target auto-switched to a Runestone"), Cast<AShacklesRunestoneActor>(InitialStoneTarget) != nullptr);
	TestTrue(TEXT("Tab CycleTarget switches to second Runestone"), Adv->CycleTarget());
	TestTrue(TEXT("Target is now the other Runestone"), Cast<AShacklesRunestoneActor>(Targeting->GetCurrentTarget()) != nullptr && Targeting->GetCurrentTarget() != InitialStoneTarget);

	// Wait 10.1s -> 1st pulse fires: +10% permanent boss dmg stack (1.10x) + 10 * 1.10 = 11 unavoidable damage
	TickWorld(10.1f);
	TestEqual(TEXT("Boss gained 1 permanent Shackles damage stack"), Boss->GetShacklesDamageStacks(), 1);
	TestEqual(TEXT("Boss damage multiplier is 1.10x"), Boss->GetBossDamageMultiplier(), 1.10f, 0.01f);
	TestEqual(TEXT("Shackles pulse dealt 11 damage"), PlayerHealth->CurrentHealth, 89.0f, 0.1f);

	// Kill both Runestones -> pulsing stops, boss descends, target returns to boss, permanent +10% dmg stack REMAINS!
	TArray<AShacklesRunestoneActor*> Stones;
	for (TActorIterator<AShacklesRunestoneActor> It(World); It; ++It) Stones.Add(*It);
	TestEqual(TEXT("Found 2 Runestone actors in world"), Stones.Num(), 2);
	for (AShacklesRunestoneActor* Stone : Stones)
	{
		TestEqual(TEXT("Runestone has 100 MaxHealth"), Stone->Health->MaxHealth, 100.0f);
		Stone->Health->ApplyDamage(150.0f);
	}
	TestFalse(TEXT("Boss descended after both Runestones died"), Boss->IsSuspendedInAir());
	TestTrue(TEXT("Target returned to Sevarog"), Targeting->GetCurrentTarget() == Boss);
	TestEqual(TEXT("Permanent Shackles damage stack persists after stones die"), Boss->GetShacklesDamageStacks(), 1);
	const float HPAfterStonesDead = PlayerHealth->CurrentHealth;
	Boss->SetEncounterActive(false);
	TickWorld(10.5f);
	TestEqual(TEXT("No further Shackles AoE pulses after stones die"), PlayerHealth->CurrentHealth, HPAfterStonesDead, 0.05f);

	// 4. Sequential Shadow Laser (4 Eyeballs fire ONE AT A TIME with 1.0s gap, every beam including #3 & #4 is dodgeable, while boss keeps casting abilities concurrently)
	Boss->ResetEncounter(Adv);
	PlayerHealth->ResetHealth();
	Adv->SetActorLocation(FVector(0, 0, 100));
	Boss->SetActorLocation(FVector(250, 0, 100));
	Boss->bEnableGrandCataclysm = false;
	Boss->bEnableShacklesOfNight = false;
	Boss->bEnableShadowLaser = true;
	Boss->bEnableSoulBoltCast = true;
	Boss->bEnableTeleportForCone = false;
	Boss->bShadowLaserSequential = true;
	Boss->ShadowLaserCount = 4;
	Boss->ShadowLaserDelayBetweenBeams = 1.0f;
	Boss->ShadowLaserTrackDuration = 2.0f;
	Boss->ShadowLaserFireDelay = 1.0f;
	Boss->ShadowLaserDamage = 20.0f;
	Boss->ShadowLaserCastDuration = 0.4f;
	Boss->ShadowLaserPostCastRecovery = 0.3f;
	Boss->WindupDuration = 0.6f;
	Boss->SoulBoltCastDuration = 0.6f;
	Boss->RecoveryDuration = 0.5f;
	Boss->ConeDamage = 0.0f;
	Boss->SoulBoltDamage = 0.0f;
	Boss->TriggerShadowLaser();
	TickWorld(0.45f);
	TestEqual(TEXT("Sequential mode spawns only 1 eyeball at a time (no visual clutter)"), Boss->GetActiveLaserCount(), 1);
	TestEqual(TEXT("3 sequential beams remaining in queue"), Boss->GetRemainingSequentialLasers(), 3);

	// Step through ALL 4 sequential beams: verify boss keeps casting abilities concurrently AND every single beam (#1, #2, #3, #4) can be sidestepped cleanly!
	int32 BossCastsObservedDuringLasers = 0;
	EBossAttackType LastObservedAttack = EBossAttackType::None;
	int32 BeamsLockedCount = 0;
	TWeakObjectPtr<AShadowLaserEyeActor> LastSidesteppedEye;

	for (int32 StepIdx = 0; StepIdx < 950; ++StepIdx) // up to 19.0s at 0.02s/step
	{
		TickWorld(0.02f);

		if (Boss->IsCasting() && Boss->GetActiveAttackType() != LastObservedAttack)
		{
			LastObservedAttack = Boss->GetActiveAttackType();
			++BossCastsObservedDuringLasers;
		}
		else if (!Boss->IsCasting())
		{
			LastObservedAttack = EBossAttackType::None;
		}

		// Never more than 1 non-fading active eyeball at a time in sequential mode
		int32 TrackingOrLockedCount = 0;
		for (TActorIterator<AShadowLaserEyeActor> It(World); It; ++It)
		{
			AShadowLaserEyeActor* Eye = *It;
			if (!IsValid(Eye)) continue;
			const EShadowLaserPhase EyePhase = Eye->GetLaserPhase();
			if (EyePhase == EShadowLaserPhase::Tracking || EyePhase == EShadowLaserPhase::Locked)
			{
				++TrackingOrLockedCount;
			}
			// As soon as each beam locks onto the player's position, sidestep 220cm perpendicular to the beam!
			if (EyePhase == EShadowLaserPhase::Locked && LastSidesteppedEye.Get() != Eye)
			{
				LastSidesteppedEye = Eye;
				++BeamsLockedCount;
				const FVector Dir = Eye->GetBeamDirection2D();
				const FVector Side(-Dir.Y, Dir.X, 0.0f);
				Adv->SetActorLocation(Adv->GetActorLocation() + Side * 220.0f);
			}
		}
		TestTrue(TEXT("At most 1 tracking/locked beam active at once in sequential mode"), TrackingOrLockedCount <= 1);

		if (!Boss->IsLaserSequenceActive() && BeamsLockedCount >= 4)
		{
			break;
		}
	}

	TestEqual(TEXT("All 4 sequential Shadow Laser beams spawned, tracked, locked, and fired in sequence"), BeamsLockedCount, 4);
	TestEqual(TEXT("Sidestepping every sequential beam (including #3 and #4) takes 0 damage"), PlayerHealth->CurrentHealth, 100.0f, 0.05f);
	TestTrue(TEXT("Boss continued casting multiple abilities concurrently during the sequential laser wave"), BossCastsObservedDuringLasers >= 4);

	// Also verify direct hit vs sidestep cleanly on isolated eyeballs
	Boss->SetEncounterActive(false);
	AShadowLaserEyeActor* HitEye = World->SpawnActor<AShadowLaserEyeActor>(LaserEyeBPClass, FVector(800, 0, 175), FRotator::ZeroRotator, Spawn);
	AShadowLaserEyeActor* MissEye = World->SpawnActor<AShadowLaserEyeActor>(LaserEyeBPClass, FVector(0, 800, 175), FRotator::ZeroRotator, Spawn);
	Adv->SetActorLocation(FVector(0, 0, 100));
	HitEye->InitializeLaser(Boss, Adv, 0.0f, 2.0f, 1.0f, 20.0f, 65.0f, 3.0f);
	MissEye->InitializeLaser(Boss, Adv, 0.0f, 2.0f, 1.0f, 20.0f, 65.0f, 3.0f);
	TickWorld(2.05f); // Both locked on (0,0,100)
	TestEqual(TEXT("Laser transitions from Tracking to Locked after 2s"), HitEye->GetLaserPhase(), EShadowLaserPhase::Locked);
	// Move along X (+200, 0, 100): STILL inside HitEye's X-axis line, OUTSIDE MissEye's Y-axis line!
	Adv->SetActorLocation(FVector(200, 0, 100));
	PlayerHealth->ResetHealth();
	TickWorld(1.05f); // Both fire after 1s lock
	TestEqual(TEXT("HitEye deals 20 dmg while sidestepped MissEye deals 0"), PlayerHealth->CurrentHealth, 80.0f, 0.1f);

	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEncounterPresentationLifetimeTest, "MyBossRush.Encounter.VFX.DodgeAndConeLifetimePreserveTiming", EncounterTests::Flags | EAutomationTestFlags::NonNullRHI)
bool FEncounterPresentationLifetimeTest::RunTest(const FString& Parameters)
{
	EncounterTests::FFixture F;
	if (!F.Initialize(*this, true)) return false;
	UParticleSystem* Loop = LoadObject<UParticleSystem>(nullptr, TEXT("/Game/StarterContent/Particles/P_Sparks.P_Sparks"));
	if (!TestNotNull(TEXT("Looping test emitter available"), Loop)) return false;
	auto CountEmitters = [&](bool bOnlyActive)
	{
		int32 Count = 0;
		for (TObjectIterator<UParticleSystemComponent> It; It; ++It)
		{
			if (IsValid(*It) && It->GetWorld() == F.World && It->IsRegistered() && It->Template == Loop &&
				(!bOnlyActive || !It->bWasDeactivated)) ++Count;
		}
		return Count;
	};
	F.Boss->bEnableMovement = false;
	F.Boss->bEnableTeleportForCone = false;
	F.Boss->bEnableSoulBoltCast = false;
	F.Boss->bEnableGrandCataclysm = false;
	F.Boss->bEnableShacklesOfNight = false;
	F.Boss->bEnableShadowLaser = false;
	F.Dodge->RollEffect = Loop;
	F.Dodge->RollEffectDuration = .04f;
	F.Dodge->Distance = 0.f;
	TestTrue(TEXT("Dodge with optional effect starts"), F.Dodge->TryDodge());
	TestEqual(TEXT("Exactly one takeoff effect"), CountEmitters(false), 1);
	TestFalse(TEXT("Rejected repeated input does not restart presentation"), F.Dodge->TryDodge());
	TestEqual(TEXT("Rejected input spawns no extra effect"), CountEmitters(false), 1);
	F.Advance(.08f);
	TestEqual(TEXT("Dodge loop deactivated after cosmetic lifetime"), CountEmitters(true), 0);
	TestTrue(TEXT("Short effect does not shorten dodge lockout"), F.Dodge->IsDodging());
	TestTrue(TEXT("Short effect does not shorten immunity"), F.Dodge->IsInvulnerable());
	F.Dodge->ResetDodge();
	TestEqual(TEXT("Reset removes remaining dodge particles"), CountEmitters(false), 0);
	TestTrue(TEXT("Dodge can restart after reset"), F.Dodge->TryDodge());
	F.Health->ApplyDamage(1000.f);
	F.Advance(.01f);
	TestEqual(TEXT("Player death cleans dodge presentation"), CountEmitters(false), 0);
	F.Health->ResetHealth();
	F.Dodge->ResetDodge();

	F.Boss->ConeWindupEffect = Loop;
	F.Boss->ConeImpactEffect = Loop;
	F.Boss->ConeImpactEffectDuration = .1f;
	F.Boss->ResetEncounter(F.Player);
	F.Boss->SetEncounterActive(true);
	TestEqual(TEXT("Cone windup effect starts once"), CountEmitters(false), 1);
	F.Advance(F.Boss->WindupDuration - .02f);
	TestEqual(TEXT("Presentation does not apply early cone damage"), F.Health->CurrentHealth, 100.f);
	F.Advance(.04f);
	TestEqual(TEXT("Cone damage remains at original resolution time"), F.Health->CurrentHealth, 100.f - F.Boss->ConeDamage);
	TestEqual(TEXT("Windup replaced by one impact emitter"), CountEmitters(false), 1);
	F.Advance(.12f);
	TestEqual(TEXT("Impact loop destroyed after its cosmetic lifetime"), CountEmitters(false), 0);
	F.Boss->ResetEncounter(F.Player);
	F.Boss->SetEncounterActive(true);
	TestEqual(TEXT("Next attempt has one fresh windup"), CountEmitters(false), 1);
	F.Boss->SetEncounterActive(false);
	TestEqual(TEXT("Encounter stop cleans windup"), CountEmitters(false), 0);
	F.Boss->SetEncounterActive(true);
	F.Advance(F.Boss->WindupDuration + .02f);
	F.Boss->ResetEncounter(F.Player);
	F.Advance(.15f);
	TestEqual(TEXT("Reset cancels impact timer and removes its emitter"), CountEmitters(false), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEncounterSnappyMovementAndTargetFacingTest, "MyBossRush.Encounter.Movement.SnappyWoWMovementAndTargetFacing", EncounterTests::Flags)
bool FEncounterSnappyMovementAndTargetFacingTest::RunTest(const FString& Parameters)
{
	UClass* AdvBPClass = LoadClass<AAdventurerCharacter>(nullptr, TEXT("/Game/Blueprints/Encounter/BP_Adventurer.BP_Adventurer_C"));
	UClass* BossBPClass = LoadClass<ATestEncounterBoss>(nullptr, TEXT("/Game/Blueprints/Encounter/BP_SevarogBoss.BP_SevarogBoss_C"));
	if (!TestNotNull(TEXT("BP_Adventurer loaded"), AdvBPClass) || !TestNotNull(TEXT("BP_SevarogBoss loaded"), BossBPClass))
	{
		return false;
	}

	UWorld::InitializationValues Values;
	Values.AllowAudioPlayback(false).CreatePhysicsScene(true).CreateNavigation(false)
		.CreateAISystem(false).ShouldSimulatePhysics(true).CreateFXSystem(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	if (!TestNotNull(TEXT("Movement test world created"), World)) return false;
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);

	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AAdventurerCharacter* Adv = World->SpawnActor<AAdventurerCharacter>(AdvBPClass, FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
	ATestEncounterBoss* Boss = World->SpawnActor<ATestEncounterBoss>(BossBPClass, FVector(0, 300, 100), FRotator::ZeroRotator, Spawn);
	if (!TestNotNull(TEXT("Adv spawned"), Adv) || !TestNotNull(TEXT("Boss spawned"), Boss))
	{
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
		return false;
	}

	Adv->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();
	World->GetWorldSettings()->NotifyBeginPlay();
	World->GetWorldSettings()->NotifyMatchStarted();
	Adv->GetCharacterMovement()->SetMovementMode(MOVE_Flying);

	UCharacterMovementComponent* Move = Adv->GetCharacterMovement();
	UAutoAttackComponent* AutoAttack = Adv->FindComponentByClass<UAutoAttackComponent>();
	UDodgeComponent* Dodge = Adv->FindComponentByClass<UDodgeComponent>();
	UCombatTargetingComponent* Targeting = Adv->FindComponentByClass<UCombatTargetingComponent>();

	// 1. Verify WoW snappy movement defaults & +20% auto-attack range (240 cm)
	TestEqual(TEXT("AutoAttackRange increased +20% to 240 cm"), AutoAttack->AttackRange, 240.0f, 0.1f);
	TestTrue(TEXT("Instant ground acceleration configured"), Move->MaxAcceleration >= 50000.0f);
	TestTrue(TEXT("Instant ground braking configured"), Move->BrakingDecelerationWalking >= 50000.0f);
	TestTrue(TEXT("Instant turn-on-a-dime rotation rate configured"), Move->RotationRate.Yaw >= 1800.0f);
	const AAdventurerCharacter* NativeAdvCDO = GetDefault<AAdventurerCharacter>();
	TestEqual(TEXT("Native C++ default AirControl is 0 (BP_Adventurer may freely tune in Editor)"), NativeAdvCDO->GetCharacterMovement()->AirControl, 0.0f, 0.001f);
	TestEqual(TEXT("Zero falling lateral friction (preserves jump momentum)"), Move->FallingLateralFriction, 0.0f, 0.001f);

	auto TickWorld = [&](float Seconds)
	{
		while (Seconds > KINDA_SMALL_NUMBER)
		{
			const float Step = FMath::Min(Seconds, 0.01f);
			++GFrameCounter;
			World->Tick(LEVELTICK_All, Step);
			Seconds -= Step;
		}
	};

	// 2. Verify automatic combat target facing (Boss sits at +Y -> Yaw ~ +90 deg)
	Boss->ResetEncounter(Adv);
	Boss->SetEncounterActive(false);
	AutoAttack->bCombatEnabled = true;
	Targeting->SetTarget(Boss);
	Adv->SetActorRotation(FRotator(0.0f, 0.0f, 0.0f));
	TickWorld(0.15f);
	const float FacingBossDelta = FMath::Abs(FMath::FindDeltaAngleDegrees(Adv->GetActorRotation().Yaw, 90.0f));
	TestTrue(TEXT("Character automatically faces targeted boss (+90 deg)"), FacingBossDelta < 2.0f);

	// 3. Verify Dodge Roll remains completely independent of target facing (-X lateral roll -> Yaw ~ 180 deg)
	Adv->AddMovementInput(FVector(-1.0f, 0.0f, 0.0f), 1.0f);
	TestTrue(TEXT("Lateral dodge roll starts"), Dodge->TryDodge());
	TickWorld(0.15f);
	TestTrue(TEXT("Still mid-dodge"), Dodge->IsDodging());
	const float MidRollDelta = FMath::Abs(FMath::FindDeltaAngleDegrees(Adv->GetActorRotation().Yaw, 180.0f));
	TestTrue(TEXT("Character keeps facing dodge roll direction during roll (independent of target)"), MidRollDelta < 2.0f);

	// 4. After dodge roll finishes, character smoothly returns to facing the target
	TickWorld(0.35f);
	TestFalse(TEXT("Dodge finished"), Dodge->IsDodging());
	const float ExpectedPostRollYaw = (Boss->GetActorLocation() - Adv->GetActorLocation()).Rotation().Yaw;
	const float PostRollDelta = FMath::Abs(FMath::FindDeltaAngleDegrees(Adv->GetActorRotation().Yaw, ExpectedPostRollYaw));
	TestTrue(TEXT("Character resumes facing current target after dodge roll"), PostRollDelta < 2.0f);

	// 5. Verify Dodge Roll follows live movement velocity (e.g. strafing -X) even when no AddMovementInput is queued on the dodge frame
	Dodge->ResetDodge();
	Adv->ConsumeMovementInputVector();
	Adv->SetActorLocation(FVector(0.0f, 0.0f, 100.0f));
	Move->Velocity = FVector(-600.0f, 0.0f, 0.0f);
	TestTrue(TEXT("Velocity-driven lateral dodge starts while facing boss"), Dodge->TryDodge());
	const float VelRollDelta = FMath::Abs(FMath::FindDeltaAngleDegrees(Adv->GetActorRotation().Yaw, 180.0f));
	TestTrue(TEXT("Dodge rolls along live movement velocity (-X), NOT toward targeted boss (+Y)"), VelRollDelta < 2.0f);
	TickWorld(0.36f);
	TestTrue(TEXT("Velocity-driven dodge translated along -X"), Adv->GetActorLocation().X < -300.0f);

	// 6. Regression test: Lethal Bleed DoT killing Sevarog while multiple statuses are active must NOT crash UCombatStatusComponent::TickComponent
	Boss->ResetEncounter(Adv);
	Boss->SetEncounterActive(false);
	if (Boss->StatusComponent)
	{
		FActiveCombatStatus ExtraBuff;
		ExtraBuff.StatusId = TEXT("ShacklesPower");
		ExtraBuff.DisplayName = FText::FromString(TEXT("Shackles +10% DMG"));
		ExtraBuff.bIsDebuff = false;
		ExtraBuff.Duration = 60.0f;
		Boss->StatusComponent->ApplyOrRefreshStatus(ExtraBuff);

		FActiveCombatStatus LethalBleed;
		LethalBleed.StatusId = TEXT("Rend");
		LethalBleed.DisplayName = FText::FromString(TEXT("Rend"));
		LethalBleed.bIsDebuff = true;
		LethalBleed.bIsBleedDoT = true;
		LethalBleed.Duration = 1.0f;
		LethalBleed.DoTTotalDamage = 30.0f;
		LethalBleed.DoTTickInterval = 0.25f;
		LethalBleed.SourceActor = Adv;
		Boss->StatusComponent->ApplyOrRefreshStatus(LethalBleed);
	}
	// Bring Sevarog down to 2 HP so the very next Bleed tick deals the killing blow during StatusComponent::TickComponent
	Boss->Health->ApplyDamage(Boss->Health->CurrentHealth - 2.0f);
	TickWorld(0.50f);
	TestTrue(TEXT("Sevarog cleanly killed by Bleed DoT without crashing"), Boss->Health->IsDead());
	TestFalse(TEXT("All boss statuses cleared on death"), Boss->StatusComponent->HasStatus(TEXT("Rend")) || Boss->StatusComponent->HasStatus(TEXT("ShacklesPower")));

	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEncounterDirectionalLocomotionTest, "MyBossRush.Encounter.Animation.DirectionalStrafeAndBackpedal", EncounterTests::Flags)
bool FEncounterDirectionalLocomotionTest::RunTest(const FString& Parameters)
{
	// 1. Verify 2D BlendSpace, backpedal sequences, and reparented ABP_Adventurer load cleanly
	UBlendSpace* LocomotionBS = LoadObject<UBlendSpace>(nullptr, TEXT("/Game/Animations/Adventurer/BS_Adventurer_Locomotion.BS_Adventurer_Locomotion"));
	UAnimSequence* WalkBwd = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Animations/Adventurer/MF_Walk_Bwd.MF_Walk_Bwd"));
	UAnimSequence* RunBwd = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/Animations/Adventurer/MF_Run_Bwd.MF_Run_Bwd"));
	UClass* AdvAnimClass = LoadClass<UAnimInstance>(nullptr, TEXT("/Game/Animations/Adventurer/ABP_Adventurer.ABP_Adventurer_C"));
	UClass* AdvBPClass = LoadClass<AAdventurerCharacter>(nullptr, TEXT("/Game/Blueprints/Encounter/BP_Adventurer.BP_Adventurer_C"));

	if (!TestNotNull(TEXT("BS_Adventurer_Locomotion loaded"), LocomotionBS) ||
		!TestNotNull(TEXT("MF_Walk_Bwd loaded"), WalkBwd) ||
		!TestNotNull(TEXT("MF_Run_Bwd loaded"), RunBwd) ||
		!TestNotNull(TEXT("ABP_Adventurer_C loaded"), AdvAnimClass) ||
		!TestNotNull(TEXT("BP_Adventurer_C loaded"), AdvBPClass))
	{
		return false;
	}

	TestTrue(TEXT("ABP_Adventurer inherits from UAdventurerAnimInstance"), AdvAnimClass->IsChildOf(UAdventurerAnimInstance::StaticClass()));
	TestTrue(TEXT("MF_Walk_Bwd plays in reverse for backpedaling"), WalkBwd->RateScale < 0.0f);
	TestTrue(TEXT("MF_Run_Bwd plays in reverse for backpedaling"), RunBwd->RateScale < 0.0f);
	TestTrue(TEXT("BS_Adventurer_Locomotion has 2D directional samples"), LocomotionBS->GetBlendSamples().Num() >= 15);
	TestEqual(TEXT("BlendSpace X axis Min is -180"), LocomotionBS->GetBlendParameter(0).Min, -180.0f, 0.01f);
	TestEqual(TEXT("BlendSpace X axis Max is +180"), LocomotionBS->GetBlendParameter(0).Max, 180.0f, 0.01f);
	TestTrue(TEXT("BlendSpace Direction axis wraps seamlessly across +-180"), LocomotionBS->GetBlendParameter(0).bWrapInput);
	TestEqual(TEXT("BlendSpace Y axis Max is 600"), LocomotionBS->GetBlendParameter(1).Max, 600.0f, 0.01f);

	// 2. Spawn BP_Adventurer and verify directional BlendSpace inputs & OrientationWarping pose evaluation
	UWorld::InitializationValues Values;
	Values.AllowAudioPlayback(false).CreatePhysicsScene(true).CreateNavigation(false)
		.CreateAISystem(false).ShouldSimulatePhysics(true).CreateFXSystem(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	if (!TestNotNull(TEXT("Locomotion anim test world created"), World)) return false;
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);

	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AAdventurerCharacter* Adv = World->SpawnActor<AAdventurerCharacter>(AdvBPClass, FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
	if (!TestNotNull(TEXT("BP_Adventurer spawned"), Adv))
	{
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
		return false;
	}

	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();
	World->GetWorldSettings()->NotifyBeginPlay();
	World->GetWorldSettings()->NotifyMatchStarted();

	USkeletalMeshComponent* Mesh = Adv->GetMesh();
	UCharacterMovementComponent* Move = Adv->GetCharacterMovement();
	Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	UAdventurerAnimInstance* AnimInst = Cast<UAdventurerAnimInstance>(Mesh->GetAnimInstance());
	if (!TestNotNull(TEXT("BP_Adventurer runs UAdventurerAnimInstance"), AnimInst))
	{
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
		return false;
	}

	auto StepAnimWithVelocity = [&](const FVector& Vel, EMovementMode Mode, float Seconds)
	{
		Adv->SetActorRotation(FRotator::ZeroRotator);
		Move->SetMovementMode(Mode);
		while (Seconds > KINDA_SMALL_NUMBER)
		{
			const float Step = FMath::Min(Seconds, 0.02f);
			Move->Velocity = Vel;
			Mesh->TickAnimation(Step, false);
			Mesh->RefreshBoneTransforms();
			Seconds -= Step;
		}
	};

	// Forward (+X)
	StepAnimWithVelocity(FVector(600.0f, 0.0f, 0.0f), MOVE_Walking, 0.35f);
	TestTrue(TEXT("Forward movement sets bIsMoving"), AnimInst->bIsMoving);
	TestEqual(TEXT("Forward GroundSpeed is 600"), AnimInst->GroundSpeed, 600.0f, 1.0f);
	TestEqual(TEXT("Forward LocomotionDirection is ~0 deg"), AnimInst->LocomotionDirection, 0.0f, 1.0f);
	TestEqual(TEXT("Forward OrientationWarpingAngle is ~0 deg"), AnimInst->OrientationWarpingAngle, 0.0f, 1.0f);
	const float FwdPelvisYaw = Mesh->GetBoneQuaternion(TEXT("pelvis"), EBoneSpaces::ComponentSpace).Rotator().Yaw;

	// Strafe Right (+Y while facing +X)
	StepAnimWithVelocity(FVector(0.0f, 600.0f, 0.0f), MOVE_Walking, 0.50f);
	TestEqual(TEXT("Strafe Right LocomotionDirection is +90 deg"), AnimInst->LocomotionDirection, 90.0f, 1.0f);
	TestEqual(TEXT("Strafe Right OrientationWarpingAngle clamps to +MaxStrafeWarpDegrees"), AnimInst->OrientationWarpingAngle, AnimInst->MaxStrafeWarpDegrees, 1.0f);
	const float RightPelvisYaw = Mesh->GetBoneQuaternion(TEXT("pelvis"), EBoneSpaces::ComponentSpace).Rotator().Yaw;

	// Strafe Left (-Y while facing +X)
	StepAnimWithVelocity(FVector(0.0f, -600.0f, 0.0f), MOVE_Walking, 0.50f);
	TestEqual(TEXT("Strafe Left LocomotionDirection is -90 deg"), AnimInst->LocomotionDirection, -90.0f, 1.0f);
	TestEqual(TEXT("Strafe Left OrientationWarpingAngle clamps to -MaxStrafeWarpDegrees"), AnimInst->OrientationWarpingAngle, -AnimInst->MaxStrafeWarpDegrees, 1.0f);
	const float LeftPelvisYaw = Mesh->GetBoneQuaternion(TEXT("pelvis"), EBoneSpaces::ComponentSpace).Rotator().Yaw;

	// Verify OrientationWarping actually rotates the lower body (pelvis) in opposite directions for Left vs Right strafe!
	const float RightVsFwdDelta = FMath::FindDeltaAngleDegrees(FwdPelvisYaw, RightPelvisYaw);
	const float LeftVsFwdDelta = FMath::FindDeltaAngleDegrees(FwdPelvisYaw, LeftPelvisYaw);
	TestTrue(TEXT("Strafe Right visibly rotates pelvis positively relative to Forward"), RightVsFwdDelta > 25.0f);
	TestTrue(TEXT("Strafe Left visibly rotates pelvis negatively relative to Forward"), LeftVsFwdDelta < -25.0f);

	// Straight Backpedal (-X while facing +X)
	StepAnimWithVelocity(FVector(-600.0f, 0.0f, 0.0f), MOVE_Walking, 0.35f);
	TestTrue(TEXT("Backpedal LocomotionDirection is ~+-180 deg"), FMath::Abs(AnimInst->LocomotionDirection) > 178.0f);
	TestEqual(TEXT("Straight Backpedal OrientationWarpingAngle is ~0 deg"), AnimInst->OrientationWarpingAngle, 0.0f, 1.0f);

	// Diagonal Back-Right (-X, +Y while facing +X)
	StepAnimWithVelocity(FVector(-424.26f, 424.26f, 0.0f), MOVE_Walking, 0.25f);
	TestEqual(TEXT("Diagonal Back-Right LocomotionDirection is +135 deg"), AnimInst->LocomotionDirection, 135.0f, 1.5f);
	TestEqual(TEXT("Diagonal Back-Right OrientationWarpingAngle is -45 deg"), AnimInst->OrientationWarpingAngle, -45.0f, 1.5f);

	// Airborne (Falling hands off to ABP_Quinn and zeroes warp)
	StepAnimWithVelocity(FVector(0.0f, 600.0f, -100.0f), MOVE_Falling, 0.15f);
	TestTrue(TEXT("Falling sets bIsFalling"), AnimInst->bIsFalling);
	TestEqual(TEXT("Falling zeroes OrientationWarpingAngle"), AnimInst->OrientationWarpingAngle, 0.0f, 0.1f);

	// Idle
	StepAnimWithVelocity(FVector::ZeroVector, MOVE_Walking, 0.15f);
	TestFalse(TEXT("Idle clears bIsMoving"), AnimInst->bIsMoving);
	TestEqual(TEXT("Idle zeroes LocomotionDirection"), AnimInst->LocomotionDirection, 0.0f, 0.1f);
	TestEqual(TEXT("Idle zeroes OrientationWarpingAngle"), AnimInst->OrientationWarpingAngle, 0.0f, 0.1f);

	// 3. Combined check: Codex wide-arc sword swing (AM_OpenArc on UpperBody) blends cleanly over 2D strafing + OrientationWarping
	UAnimMontage* OpenArcMoving = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/Animations/Adventurer/AM_OpenArc.AM_OpenArc"));
	UAnimMontage* OpenArcPlanted = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/Animations/Adventurer/AM_OpenArcPlanted.AM_OpenArcPlanted"));
	if (TestNotNull(TEXT("AM_OpenArc (UpperBody) loaded"), OpenArcMoving) &&
		TestNotNull(TEXT("AM_OpenArcPlanted (DefaultSlot) loaded"), OpenArcPlanted))
	{
		StepAnimWithVelocity(FVector(0.0f, 600.0f, 0.0f), MOVE_Walking, 0.40f);
		const FVector StrafeIdleHandR = Mesh->GetBoneLocation(TEXT("hand_r"), EBoneSpaces::ComponentSpace);
		AnimInst->Montage_Play(OpenArcMoving, 1.0f);
		float PeakHandDelta = 0.0f;
		float SwingPelvisYaw = FwdPelvisYaw;
		for (int32 Sample = 0; Sample < 10; ++Sample)
		{
			StepAnimWithVelocity(FVector(0.0f, 600.0f, 0.0f), MOVE_Walking, 0.04f);
			const float Delta = FVector::Dist(StrafeIdleHandR, Mesh->GetBoneLocation(TEXT("hand_r"), EBoneSpaces::ComponentSpace));
			if (Delta > PeakHandDelta)
			{
				PeakHandDelta = Delta;
				SwingPelvisYaw = Mesh->GetBoneQuaternion(TEXT("pelvis"), EBoneSpaces::ComponentSpace).Rotator().Yaw;
			}
		}
		const float SwingPelvisVsFwd = FMath::FindDeltaAngleDegrees(FwdPelvisYaw, SwingPelvisYaw);
		TestTrue(TEXT("AM_OpenArc UpperBody swing sweeps hand_r cleanly while strafing"), PeakHandDelta > 20.0f);
		TestTrue(TEXT("Lower body preserves OrientationWarping strafe yaw during AM_OpenArc swing"), SwingPelvisVsFwd > 25.0f);
	}

	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEncounterGearVisualsAndTransmogTest, "MyBossRush.Encounter.Gear.VisualAttachmentsAndTransmogFoundation", EncounterTests::Flags)
bool FEncounterGearVisualsAndTransmogTest::RunTest(const FString& Parameters)
{
	// 1. Verify all 5 starter gear DataAssets have valid UGearAppearanceDefinition assets wired
	UGearItemDefinition* TrainingSword = LoadObject<UGearItemDefinition>(nullptr, TEXT("/Game/Testing/DA_TrainingSword.DA_TrainingSword"));
	UGearItemDefinition* IronSword = LoadObject<UGearItemDefinition>(nullptr, TEXT("/Game/Testing/DA_IronSword.DA_IronSword"));
	UGearItemDefinition* ChampionBlade = LoadObject<UGearItemDefinition>(nullptr, TEXT("/Game/Testing/DA_ChampionBlade.DA_ChampionBlade"));
	UGearItemDefinition* VanguardChest = LoadObject<UGearItemDefinition>(nullptr, TEXT("/Game/Testing/DA_VanguardChest.DA_VanguardChest"));
	UGearItemDefinition* SwiftBoots = LoadObject<UGearItemDefinition>(nullptr, TEXT("/Game/Testing/DA_SwiftBoots.DA_SwiftBoots"));
	UClass* AdvBPClass = LoadClass<AAdventurerCharacter>(nullptr, TEXT("/Game/Blueprints/Encounter/BP_Adventurer.BP_Adventurer_C"));

	if (!TestNotNull(TEXT("DA_TrainingSword loaded"), TrainingSword) ||
		!TestNotNull(TEXT("DA_IronSword loaded"), IronSword) ||
		!TestNotNull(TEXT("DA_ChampionBlade loaded"), ChampionBlade) ||
		!TestNotNull(TEXT("DA_VanguardChest loaded"), VanguardChest) ||
		!TestNotNull(TEXT("DA_SwiftBoots loaded"), SwiftBoots) ||
		!TestNotNull(TEXT("BP_Adventurer loaded"), AdvBPClass))
	{
		return false;
	}

	TestNotNull(TEXT("TrainingSword has Appearance"), TrainingSword->Appearance.Get());
	TestNotNull(TEXT("IronSword has Appearance"), IronSword->Appearance.Get());
	TestNotNull(TEXT("ChampionBlade has Appearance"), ChampionBlade->Appearance.Get());
	TestNotNull(TEXT("VanguardChest has Appearance"), VanguardChest->Appearance.Get());
	TestNotNull(TEXT("SwiftBoots has Appearance"), SwiftBoots->Appearance.Get());
	if (!TrainingSword->Appearance || !ChampionBlade->Appearance || !VanguardChest->Appearance || !SwiftBoots->Appearance)
	{
		return false;
	}

	// 2. Spawn BP_Adventurer and verify visual swapping, unequipping, transmog overrides, and hide-slot rules
	UWorld::InitializationValues Values;
	Values.AllowAudioPlayback(false).CreatePhysicsScene(true).CreateNavigation(false)
		.CreateAISystem(false).ShouldSimulatePhysics(true).CreateFXSystem(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	if (!TestNotNull(TEXT("Gear visuals test world created"), World)) return false;
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);

	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AAdventurerCharacter* Adv = World->SpawnActor<AAdventurerCharacter>(AdvBPClass, FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
	if (!TestNotNull(TEXT("BP_Adventurer spawned"), Adv))
	{
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
		return false;
	}

	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();
	World->GetWorldSettings()->NotifyBeginPlay();
	World->GetWorldSettings()->NotifyMatchStarted();

	UEquipmentComponent* Equip = Adv->FindComponentByClass<UEquipmentComponent>();
	UEquipmentVisualComponent* Visuals = Adv->FindComponentByClass<UEquipmentVisualComponent>();
	UCombatStatsComponent* Stats = Adv->FindComponentByClass<UCombatStatsComponent>();
	if (!TestNotNull(TEXT("EquipmentComponent present"), Equip) ||
		!TestNotNull(TEXT("EquipmentVisualComponent present"), Visuals) ||
		!TestNotNull(TEXT("CombatStatsComponent present"), Stats))
	{
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
		return false;
	}

	// Starting weapon (TrainingSword) attaches 1 mesh on hand_r and hides legacy WeaponMesh
	TArray<UStaticMeshComponent*> WeaponComps = Visuals->GetSlotMeshComponents(EGearSlot::Weapon);
	TestEqual(TEXT("TrainingSword spawns 1 weapon visual mesh"), WeaponComps.Num(), 1);
	if (WeaponComps.Num() == 1)
	{
		TestEqual(TEXT("Weapon attaches to hand_r socket"), WeaponComps[0]->GetAttachSocketName(), FName(TEXT("hand_r")));
		TestEqual(TEXT("TrainingSword scale is 0.80"), WeaponComps[0]->GetRelativeScale3D().X, 0.80, 0.01);
	}
	TestFalse(TEXT("Legacy WeaponMesh hidden while EquipmentVisualComponent drives Weapon"), Adv->WeaponMesh->IsVisible());

	// Swap weapon to ChampionBlade -> larger scale (1.14) + gold material override
	Equip->EquipItem(ChampionBlade);
	WeaponComps = Visuals->GetSlotMeshComponents(EGearSlot::Weapon);
	TestEqual(TEXT("ChampionBlade spawns 1 weapon visual mesh"), WeaponComps.Num(), 1);
	if (WeaponComps.Num() == 1)
	{
		TestEqual(TEXT("ChampionBlade scale updated to 1.14"), WeaponComps[0]->GetRelativeScale3D().X, 1.14, 0.01);
		TestNotNull(TEXT("ChampionBlade applies material override"), WeaponComps[0]->GetMaterial(0));
	}

	// Equip Chest & Boots -> Chest attaches on spine_03 (1 mesh), Boots attaches paired on foot_l & foot_r (2 meshes)
	Equip->EquipItem(VanguardChest);
	Equip->EquipItem(SwiftBoots);
	const TArray<UStaticMeshComponent*> ChestComps = Visuals->GetSlotMeshComponents(EGearSlot::Chest);
	const TArray<UStaticMeshComponent*> BootComps = Visuals->GetSlotMeshComponents(EGearSlot::Boots);
	TestEqual(TEXT("VanguardChest attaches 1 mesh"), ChestComps.Num(), 1);
	if (ChestComps.Num() == 1)
	{
		TestEqual(TEXT("VanguardChest attaches to spine_03"), ChestComps[0]->GetAttachSocketName(), FName(TEXT("spine_03")));
	}
	TestEqual(TEXT("SwiftBoots attaches paired 2 meshes"), BootComps.Num(), 2);
	if (BootComps.Num() == 2)
	{
		TestEqual(TEXT("SwiftBoots[0] attaches to foot_l"), BootComps[0]->GetAttachSocketName(), FName(TEXT("foot_l")));
		TestEqual(TEXT("SwiftBoots[1] attaches to foot_r"), BootComps[1]->GetAttachSocketName(), FName(TEXT("foot_r")));
	}

	// Transmog foundation: override TrainingSword visually with ChampionBlade while keeping TrainingSword stats
	Equip->EquipItem(TrainingSword);
	TestFalse(TEXT("Mismatched slot transmog rejected"), Equip->SetTransmogOverride(EGearSlot::Chest, ChampionBlade->Appearance));
	TestTrue(TEXT("Valid Weapon transmog accepted"), Equip->SetTransmogOverride(EGearSlot::Weapon, ChampionBlade->Appearance));
	TestEqual(TEXT("Equipped item remains TrainingSword (stats unchanged)"), Equip->GetEquippedItem(EGearSlot::Weapon), TrainingSword);
	TestEqual(TEXT("Effective appearance resolves to ChampionBlade transmog"), Equip->GetEffectiveAppearance(EGearSlot::Weapon), ChampionBlade->Appearance.Get());
	WeaponComps = Visuals->GetSlotMeshComponents(EGearSlot::Weapon);
	TestTrue(TEXT("Transmogged weapon renders ChampionBlade scale (1.14)"), WeaponComps.Num() == 1 && FMath::IsNearlyEqual(WeaponComps[0]->GetRelativeScale3D().X, 1.14, 0.01));

	// WoW empty-slot rule: unequipping Weapon hides even a transmogged slot; re-equipping restores the transmog
	Equip->UnequipSlot(EGearSlot::Weapon);
	TestNull(TEXT("Empty slot has null effective appearance even with transmog override"), Equip->GetEffectiveAppearance(EGearSlot::Weapon));
	TestEqual(TEXT("Unequipped weapon removes all weapon meshes"), Visuals->GetSlotMeshComponents(EGearSlot::Weapon).Num(), 0);
	TestFalse(TEXT("Unequipped weapon keeps legacy WeaponMesh hidden"), Adv->WeaponMesh->IsVisible());
	Equip->EquipItem(TrainingSword);
	TestEqual(TEXT("Re-equipping weapon restores transmog appearance"), Equip->GetEffectiveAppearance(EGearSlot::Weapon), ChampionBlade->Appearance.Get());

	// Hide Slot toggle (e.g. Hide Chest) hides visuals without removing stats
	const float MaxHealthWithChest = Adv->FindComponentByClass<UHealthComponent>()->MaxHealth;
	Equip->SetSlotVisualHidden(EGearSlot::Chest, true);
	TestNull(TEXT("Hidden Chest slot has null effective appearance"), Equip->GetEffectiveAppearance(EGearSlot::Chest));
	TestEqual(TEXT("Hidden Chest removes chest mesh"), Visuals->GetSlotMeshComponents(EGearSlot::Chest).Num(), 0);
	TestEqual(TEXT("Hidden Chest preserves equipped MaxHealth stats"), Adv->FindComponentByClass<UHealthComponent>()->MaxHealth, MaxHealthWithChest, 0.01f);
	Equip->SetSlotVisualHidden(EGearSlot::Chest, false);
	TestEqual(TEXT("Unhiding Chest restores chest mesh"), Visuals->GetSlotMeshComponents(EGearSlot::Chest).Num(), 1);

	// Unequipping Boots removes both foot meshes cleanly
	Equip->UnequipSlot(EGearSlot::Boots);
	TestEqual(TEXT("Unequipping Boots removes both paired meshes"), Visuals->GetSlotMeshComponents(EGearSlot::Boots).Num(), 0);

	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEncounterSevarogVoiceSystemTest, "MyBossRush.Encounter.Audio.SevarogVoicelinesAndInterruptCutoff", EncounterTests::Flags)
bool FEncounterSevarogVoiceSystemTest::RunTest(const FString& Parameters)
{
	// 1. Verify all 20 processed spectral Sevarog voiceline SoundWaves exist and load
	const TCHAR* ExpectedVoiceAssets[] = {
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_Pull_01.VO_Sevarog_Pull_01"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_Pull_02.VO_Sevarog_Pull_02"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_Pull_03.VO_Sevarog_Pull_03"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_Grunt_01.VO_Sevarog_Grunt_01"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_Grunt_02.VO_Sevarog_Grunt_02"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_Grunt_03.VO_Sevarog_Grunt_03"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_SoulBolt_01.VO_Sevarog_SoulBolt_01"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_SoulBolt_02.VO_Sevarog_SoulBolt_02"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_SoulBolt_03.VO_Sevarog_SoulBolt_03"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_Cataclysm_01.VO_Sevarog_Cataclysm_01"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_Cataclysm_02.VO_Sevarog_Cataclysm_02"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_Shackles_01.VO_Sevarog_Shackles_01"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_Shackles_02.VO_Sevarog_Shackles_02"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_ShacklesBroken_01.VO_Sevarog_ShacklesBroken_01"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_ShacklesBroken_02.VO_Sevarog_ShacklesBroken_02"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_ShacklesBroken_03.VO_Sevarog_ShacklesBroken_03"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_ShadowLaser_01.VO_Sevarog_ShadowLaser_01"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_ShadowLaser_02.VO_Sevarog_ShadowLaser_02"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_ShadowLaser_03.VO_Sevarog_ShadowLaser_03"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_Interrupt_01.VO_Sevarog_Interrupt_01"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_Interrupt_02.VO_Sevarog_Interrupt_02"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_Interrupt_03.VO_Sevarog_Interrupt_03"),
		TEXT("/Game/Audio/Voice/Sevarog/VO_Sevarog_Death_01.VO_Sevarog_Death_01")
	};
	for (const TCHAR* AssetPath : ExpectedVoiceAssets)
	{
		USoundBase* Sound = LoadObject<USoundBase>(nullptr, AssetPath);
		TestNotNull(FString::Printf(TEXT("Sevarog voiceline loaded: %s"), AssetPath), Sound);
	}

	// 2. Verify BP_SevarogBoss CDO has VoiceComponent wired with all 8 cue categories
	UClass* BossBPClass = LoadClass<ATestEncounterBoss>(nullptr, TEXT("/Game/Blueprints/Encounter/BP_SevarogBoss.BP_SevarogBoss_C"));
	if (!TestNotNull(TEXT("BP_SevarogBoss loaded"), BossBPClass)) return false;
	const ATestEncounterBoss* BossCDO = Cast<ATestEncounterBoss>(BossBPClass->GetDefaultObject());
	const UActorVoiceComponent* VoiceCDO = BossCDO ? BossCDO->VoiceComponent.Get() : nullptr;
	if (!TestNotNull(TEXT("BP_SevarogBoss VoiceComponent exists"), VoiceCDO)) return false;

	auto CheckCueCount = [&](FName CueName, int32 ExpectedCount)
	{
		const FVoiceCueSet* Set = VoiceCDO->VoiceCues.Find(CueName);
		TestNotNull(FString::Printf(TEXT("BP_SevarogBoss VoiceCues contains %s"), *CueName.ToString()), Set);
		if (Set)
		{
			TestEqual(FString::Printf(TEXT("BP_SevarogBoss %s line count"), *CueName.ToString()), Set->Lines.Num(), ExpectedCount);
		}
	};
	CheckCueCount(BossVoiceCues::Pull, 3);
	CheckCueCount(BossVoiceCues::ConeCleave, 3);
	CheckCueCount(BossVoiceCues::SoulBolt, 3);
	CheckCueCount(BossVoiceCues::GrandCataclysm, 2);
	CheckCueCount(BossVoiceCues::ShacklesOfNight, 2);
	CheckCueCount(BossVoiceCues::ShacklesBroken, 3);
	CheckCueCount(BossVoiceCues::ShadowLaser, 3);
	CheckCueCount(BossVoiceCues::Interrupted, 3);
	CheckCueCount(BossVoiceCues::Death, 1);
	TestNotNull(TEXT("ShacklesChargeSound loaded"), LoadObject<USoundBase>(nullptr, TEXT("/Game/Audio/Combat/SFX_Boss_ShacklesCharge.SFX_Boss_ShacklesCharge")));
	TestNotNull(TEXT("BP_SevarogBoss ShacklesChargeSound wired"), BossCDO->ShacklesChargeSound.Get());

	// 3. Verify runtime voice triggers, non-repeat selection, mid-sentence Soul Bolt interrupt cutoff, and death line
	EncounterTests::FFixture F;
	if (!F.Initialize(*this)) return false;
	UActorVoiceComponent* Voice = F.Boss->VoiceComponent.Get();
	if (!TestNotNull(TEXT("Spawned boss has VoiceComponent"), Voice)) return false;

	F.Boss->bEnableTeleportForCone = false;
	F.Boss->bEnableGrandCataclysm = false;
	F.Boss->bEnableShacklesOfNight = false;
	F.Boss->bEnableShadowLaser = false;
	F.Boss->bEnableSoulBoltCast = true;
	F.Boss->ConeAttacksBeforeSoulBolt = 1;
	F.Boss->SoulBoltCastDuration = 2.0f;
	F.Boss->SoulBoltCooldown = 1.0f;
	F.Boss->WindupDuration = 0.4f;
	F.Boss->RecoveryDuration = 0.2f;

	// Pull line plays on engagement and is NOT cut off by frame-0 ConeCleave grunt (priority 20 > 10)
	F.Boss->ResetEncounter(F.Player);
	F.Boss->SetEncounterActive(true);
	TestTrue(TEXT("Boss is speaking after pull"), Voice->IsSpeaking());
	TestEqual(TEXT("Pull voice cue plays on pull without frame-0 grunt cutoff"), Voice->GetActiveVoiceCue(), BossVoiceCues::Pull);

	// Clear pull line and verify ConeCleave grunt plays and does not repeat back-to-back
	Voice->StopVoice(0.0f);
	TestTrue(TEXT("ConeCleave cue plays"), Voice->PlayVoiceCue(BossVoiceCues::ConeCleave));
	USoundBase* FirstGrunt = Voice->GetLastPlayedSound();
	TestNotNull(TEXT("First grunt selected"), FirstGrunt);
	TestTrue(TEXT("Second ConeCleave cue plays"), Voice->PlayVoiceCue(BossVoiceCues::ConeCleave, true, 0.0f));
	USoundBase* SecondGrunt = Voice->GetLastPlayedSound();
	TestTrue(TEXT("Consecutive ConeCleave grunts avoid immediate repeat"), FirstGrunt != SecondGrunt);

	// Advance past first Cone Cleave + recovery so Soul Bolt starts casting
	Voice->StopVoice(0.0f);
	F.Advance(0.75f);
	TestTrue(TEXT("Boss entered Soul Bolt cast"), F.Boss->IsCurrentCastInterruptible());
	TestTrue(TEXT("Soul Bolt voiceline is actively speaking"), Voice->IsSpeaking());
	TestEqual(TEXT("Active voice cue is SoulBolt"), Voice->GetActiveVoiceCue(), BossVoiceCues::SoulBolt);
	const FVoiceCueSet* SoulBoltCue = Voice->VoiceCues.Find(BossVoiceCues::SoulBolt);
	TestTrue(TEXT("Played sound belongs to SoulBolt pool"), SoulBoltCue && SoulBoltCue->Lines.Contains(Voice->GetLastPlayedSound()));

	// Interrupt mid-cast while Soul Bolt line is still playing -> comedic hard cutoff into Interrupted line
	const int32 CutoffsBeforeInterrupt = Voice->GetInterruptCutoffCount();
	F.Advance(0.45f);
	TestTrue(TEXT("Soul Bolt line is still speaking at 0.45s into cast"), Voice->IsSpeaking() && Voice->GetActiveVoiceCue() == BossVoiceCues::SoulBolt);
	TestTrue(TEXT("TryInterruptCast succeeds on Soul Bolt"), F.Boss->TryInterruptCast());
	TestEqual(TEXT("Interrupt cut off the active Soul Bolt voiceline"), Voice->GetInterruptCutoffCount(), CutoffsBeforeInterrupt + 1);
	TestTrue(TEXT("Interrupted voiceline is now speaking"), Voice->IsSpeaking());
	TestEqual(TEXT("Active voice cue switched immediately to Interrupted"), Voice->GetActiveVoiceCue(), BossVoiceCues::Interrupted);
	const FVoiceCueSet* InterruptCue = Voice->VoiceCues.Find(BossVoiceCues::Interrupted);
	TestTrue(TEXT("Played sound belongs to Interrupted pool"), InterruptCue && InterruptCue->Lines.Contains(Voice->GetLastPlayedSound()));

	// Lower-priority ConeCleave grunt should not step on an active Interrupted reaction
	TestFalse(TEXT("Lower-priority ConeCleave grunt does not interrupt active Interrupted reaction"), Voice->PlayVoiceCue(BossVoiceCues::ConeCleave));
	TestEqual(TEXT("Interrupted cue remains active"), Voice->GetActiveVoiceCue(), BossVoiceCues::Interrupted);

	// Verify Shadow Laser, Grand Cataclysm, and Shackles of Night voice cues
	F.Boss->TriggerShadowLaser();
	TestEqual(TEXT("Shadow Laser triggers ShadowLaser voice cue"), Voice->GetActiveVoiceCue(), BossVoiceCues::ShadowLaser);

	F.Boss->TriggerGrandCataclysm();
	TestEqual(TEXT("Grand Cataclysm triggers GrandCataclysm voice cue"), Voice->GetActiveVoiceCue(), BossVoiceCues::GrandCataclysm);

	F.Boss->TriggerShacklesOfNight();
	TestEqual(TEXT("Shackles of Night triggers ShacklesOfNight voice cue"), Voice->GetActiveVoiceCue(), BossVoiceCues::ShacklesOfNight);

	// Breaking both runestones ends Shackles and triggers ShacklesBroken voice cue
	TArray<AShacklesRunestoneActor*> SpawnedStones;
	for (TActorIterator<AShacklesRunestoneActor> It(F.World); It; ++It)
	{
		if (IsValid(*It)) SpawnedStones.Add(*It);
	}
	TestEqual(TEXT("Shackles spawned two runestones"), SpawnedStones.Num(), 2);
	for (AShacklesRunestoneActor* Stone : SpawnedStones)
	{
		if (Stone->Health) Stone->Health->ApplyDamage(Stone->Health->MaxHealth + 10.0f);
	}
	F.Advance(0.05f);
	TestFalse(TEXT("Destroying both runestones ends Shackles suspension"), F.Boss->IsSuspendedInAir());
	TestEqual(TEXT("Ending Shackles triggers ShacklesBroken voice cue"), Voice->GetActiveVoiceCue(), BossVoiceCues::ShacklesBroken);
	const FVoiceCueSet* ShacklesBrokenCue = Voice->VoiceCues.Find(BossVoiceCues::ShacklesBroken);
	TestTrue(TEXT("Played sound belongs to ShacklesBroken pool"), ShacklesBrokenCue && ShacklesBrokenCue->Lines.Contains(Voice->GetLastPlayedSound()));

	// Verify Death line cuts off active voice, plays once, and is NOT silenced by SetEncounterActive(false)
	const int32 CutoffsBeforeDeath = Voice->GetInterruptCutoffCount();
	F.Boss->Health->ApplyDamage(F.Boss->Health->MaxHealth + 100.0f);
	F.Boss->SetEncounterActive(false);
	F.Advance(0.10f);
	TestEqual(TEXT("Death cut off active Shackles line"), Voice->GetInterruptCutoffCount(), CutoffsBeforeDeath + 1);
	TestTrue(TEXT("Death voiceline is speaking after SetEncounterActive(false)"), Voice->IsSpeaking());
	TestEqual(TEXT("Active voice cue is Death"), Voice->GetActiveVoiceCue(), BossVoiceCues::Death);
	const int32 TotalAfterDeath = Voice->GetTotalLinesPlayed();
	F.Advance(0.25f);
	TestEqual(TEXT("Death voiceline does not retrigger on subsequent ticks"), Voice->GetTotalLinesPlayed(), TotalAfterDeath);
	TestTrue(TEXT("Death voiceline continues playing cleanly"), Voice->IsSpeaking());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEncounterMerchantVoiceSystemTest, "MyBossRush.Encounter.Audio.MerchantVoicelinesOpenAndClose", EncounterTests::Flags)
bool FEncounterMerchantVoiceSystemTest::RunTest(const FString& Parameters)
{
	// 1. Verify all 15 processed merchant voiceline SoundWaves exist and load
	const TCHAR* ExpectedVoiceAssets[] = {
		TEXT("/Game/Audio/Voice/Merchant/VO_Merchant_Greeting_01.VO_Merchant_Greeting_01"),
		TEXT("/Game/Audio/Voice/Merchant/VO_Merchant_Greeting_02.VO_Merchant_Greeting_02"),
		TEXT("/Game/Audio/Voice/Merchant/VO_Merchant_Greeting_03.VO_Merchant_Greeting_03"),
		TEXT("/Game/Audio/Voice/Merchant/VO_Merchant_Greeting_04.VO_Merchant_Greeting_04"),
		TEXT("/Game/Audio/Voice/Merchant/VO_Merchant_Greeting_05.VO_Merchant_Greeting_05"),
		TEXT("/Game/Audio/Voice/Merchant/VO_Merchant_Greeting_06.VO_Merchant_Greeting_06"),
		TEXT("/Game/Audio/Voice/Merchant/VO_Merchant_Greeting_07.VO_Merchant_Greeting_07"),
		TEXT("/Game/Audio/Voice/Merchant/VO_Merchant_Greeting_08.VO_Merchant_Greeting_08"),
		TEXT("/Game/Audio/Voice/Merchant/VO_Merchant_Greeting_09.VO_Merchant_Greeting_09"),
		TEXT("/Game/Audio/Voice/Merchant/VO_Merchant_Bye_01.VO_Merchant_Bye_01"),
		TEXT("/Game/Audio/Voice/Merchant/VO_Merchant_Bye_02.VO_Merchant_Bye_02"),
		TEXT("/Game/Audio/Voice/Merchant/VO_Merchant_Bye_03.VO_Merchant_Bye_03"),
		TEXT("/Game/Audio/Voice/Merchant/VO_Merchant_Bye_04.VO_Merchant_Bye_04"),
		TEXT("/Game/Audio/Voice/Merchant/VO_Merchant_Bye_05.VO_Merchant_Bye_05"),
		TEXT("/Game/Audio/Voice/Merchant/VO_Merchant_Bye_06.VO_Merchant_Bye_06")
	};
	for (const TCHAR* AssetPath : ExpectedVoiceAssets)
	{
		USoundBase* Sound = LoadObject<USoundBase>(nullptr, AssetPath);
		TestNotNull(FString::Printf(TEXT("Merchant voiceline loaded: %s"), AssetPath), Sound);
	}

	// 2. Verify BP_EncounterVendor CDO has VoiceComponent wired with Greeting (9) and Farewell (6)
	UClass* VendorBPClass = LoadClass<AEncounterVendorActor>(nullptr, TEXT("/Game/Blueprints/Encounter/BP_EncounterVendor.BP_EncounterVendor_C"));
	if (!TestNotNull(TEXT("BP_EncounterVendor loaded"), VendorBPClass)) return false;
	const AEncounterVendorActor* VendorCDO = Cast<AEncounterVendorActor>(VendorBPClass->GetDefaultObject());
	const UActorVoiceComponent* VoiceCDO = VendorCDO ? VendorCDO->VoiceComponent.Get() : nullptr;
	if (!TestNotNull(TEXT("BP_EncounterVendor VoiceComponent exists"), VoiceCDO)) return false;

	const FVoiceCueSet* GreetingSet = VoiceCDO->VoiceCues.Find(VendorVoiceCues::Greeting);
	const FVoiceCueSet* FarewellSet = VoiceCDO->VoiceCues.Find(VendorVoiceCues::Farewell);
	TestNotNull(TEXT("BP_EncounterVendor has Greeting cue"), GreetingSet);
	TestNotNull(TEXT("BP_EncounterVendor has Farewell cue"), FarewellSet);
	if (GreetingSet) TestEqual(TEXT("BP_EncounterVendor Greeting line count"), GreetingSet->Lines.Num(), 9);
	if (FarewellSet) TestEqual(TEXT("BP_EncounterVendor Farewell line count"), FarewellSet->Lines.Num(), 6);

	// 3. Verify runtime greeting, farewell cutoff, and non-repeat behavior
	EncounterTests::FFixture F;
	if (!F.Initialize(*this)) return false;
	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AEncounterVendorActor* Vendor = F.World->SpawnActor<AEncounterVendorActor>(VendorBPClass, FVector(-200, 0, 100), FRotator::ZeroRotator, Spawn);
	if (!TestNotNull(TEXT("Merchant spawned"), Vendor) || !TestNotNull(TEXT("Merchant VoiceComponent"), Vendor->VoiceComponent.Get()))
	{
		return false;
	}
	UActorVoiceComponent* Voice = Vendor->VoiceComponent.Get();

	TestTrue(TEXT("PlayGreetingVoice succeeds"), Vendor->PlayGreetingVoice());
	TestTrue(TEXT("Merchant is speaking greeting"), Voice->IsSpeaking());
	TestEqual(TEXT("Active cue is Greeting"), Voice->GetActiveVoiceCue(), VendorVoiceCues::Greeting);
	USoundBase* FirstGreeting = Voice->GetLastPlayedSound();
	TestTrue(TEXT("First greeting is in Greeting pool"), GreetingSet && GreetingSet->Lines.Contains(FirstGreeting));

	// Closing immediately while greeting is still playing cuts over cleanly to Farewell
	const int32 CutoffsBeforeClose = Voice->GetInterruptCutoffCount();
	F.Advance(0.25f);
	TestTrue(TEXT("PlayFarewellVoice succeeds"), Vendor->PlayFarewellVoice());
	TestEqual(TEXT("Farewell cut over active greeting"), Voice->GetInterruptCutoffCount(), CutoffsBeforeClose + 1);
	TestEqual(TEXT("Active cue is Farewell"), Voice->GetActiveVoiceCue(), VendorVoiceCues::Farewell);
	USoundBase* FirstFarewell = Voice->GetLastPlayedSound();
	TestTrue(TEXT("First farewell is in Farewell pool"), FarewellSet && FarewellSet->Lines.Contains(FirstFarewell));

	// Consecutive interactions avoid repeating the exact same greeting or farewell back-to-back
	TestTrue(TEXT("Second PlayGreetingVoice succeeds"), Vendor->PlayGreetingVoice());
	TestTrue(TEXT("Consecutive greetings avoid immediate repeat"), Voice->GetLastPlayedSound() != FirstGreeting);
	TestTrue(TEXT("Second PlayFarewellVoice succeeds"), Vendor->PlayFarewellVoice());
	TestTrue(TEXT("Consecutive farewells avoid immediate repeat"), Voice->GetLastPlayedSound() != FirstFarewell);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEncounterDoTTickResourceGenerationTest, "MyBossRush.Encounter.Ability.DoTTickResourceGeneration", EncounterTests::Flags)
bool FEncounterDoTTickResourceGenerationTest::RunTest(const FString& Parameters)
{
	UClass* AdvBPClass = LoadClass<AAdventurerCharacter>(nullptr, TEXT("/Game/Blueprints/Encounter/BP_Adventurer.BP_Adventurer_C"));
	UClass* BossBPClass = LoadClass<ATestEncounterBoss>(nullptr, TEXT("/Game/Blueprints/Encounter/BP_SevarogBoss.BP_SevarogBoss_C"));
	UAbilityDefinition* Rend = LoadObject<UAbilityDefinition>(nullptr, TEXT("/Game/Testing/DA_AdventurersRend.DA_AdventurersRend"));
	UAbilityDefinition* Interrupt = LoadObject<UAbilityDefinition>(nullptr, TEXT("/Game/Testing/DA_AdventurersInterrupt.DA_AdventurersInterrupt"));
	if (!TestNotNull(TEXT("BP_Adventurer loaded"), AdvBPClass) ||
		!TestNotNull(TEXT("BP_SevarogBoss loaded"), BossBPClass) ||
		!TestNotNull(TEXT("Rend DA loaded"), Rend) ||
		!TestNotNull(TEXT("Interrupt DA loaded"), Interrupt))
	{
		return false;
	}

	TestTrue(TEXT("Rend is marked as a starting ability"), Rend->bIsStartingAbility);
	TestTrue(TEXT("Interrupt is marked as a starting ability"), Interrupt->bIsStartingAbility);
	TestEqual(TEXT("Rend DoT restores Mana"), Rend->DoTTickResourceType, EResourceType::Mana);
	TestTrue(TEXT("Rend DoT restores > 0 Mana per tick"), Rend->DoTTickResourceGain > 0.0f);

	UWorld::InitializationValues Values;
	Values.AllowAudioPlayback(false).CreatePhysicsScene(true).CreateNavigation(false)
		.CreateAISystem(false).ShouldSimulatePhysics(true).CreateFXSystem(false);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
	if (!TestNotNull(TEXT("DoT resource test world"), World)) return false;
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);

	FActorSpawnParameters Spawn;
	Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AAdventurerCharacter* Adv = World->SpawnActor<AAdventurerCharacter>(AdvBPClass, FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
	ATestEncounterBoss* Boss = World->SpawnActor<ATestEncounterBoss>(BossBPClass, FVector(180, 0, 100), FRotator::ZeroRotator, Spawn);
	if (!TestNotNull(TEXT("Adv spawned"), Adv) || !TestNotNull(TEXT("Boss spawned"), Boss))
	{
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
		return false;
	}

	Adv->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	World->InitializeActorsForPlay(FURL());
	World->BeginPlay();
	World->GetWorldSettings()->NotifyBeginPlay();
	World->GetWorldSettings()->NotifyMatchStarted();
	Adv->GetCharacterMovement()->SetMovementMode(MOVE_Flying);

	UAbilityComponent* Abilities = Adv->FindComponentByClass<UAbilityComponent>();
	UAutoAttackComponent* AutoAttack = Adv->FindComponentByClass<UAutoAttackComponent>();
	UResourceComponent* Resources = Adv->FindComponentByClass<UResourceComponent>();
	Adv->FindComponentByClass<UCombatTargetingComponent>()->SetTarget(Boss);
	Boss->ResetEncounter(Adv);
	Boss->SetEncounterActive(false);

	AutoAttack->bCombatEnabled = false;
	for (FResourceData& R : Resources->Resources) R.bRegeneratesAutomatically = false;

	auto Advance = [&](float Seconds)
	{
		while (Seconds > KINDA_SMALL_NUMBER)
		{
			const float Step = FMath::Min(Seconds, 0.01f);
			++GFrameCounter;
			World->Tick(LEVELTICK_All, Step);
			Seconds -= Step;
		}
	};

	// Baseline starting abilities include Rend and Interrupt without manual AddKnownAbility
	TestTrue(TEXT("Rend is known at BeginPlay"), Abilities->IsAbilityKnown(Rend));
	TestTrue(TEXT("Interrupt is known at BeginPlay"), Abilities->IsAbilityKnown(Interrupt));

	// 1. Cast Rend from low mana and verify exact tick-count Mana restoration
	const float InitialMana = FMath::Max(25.0f, Rend->ManaCost + 10.0f);
	Resources->SetResource(EResourceType::Mana, InitialMana);
	TestTrue(TEXT("Rend executes"), Abilities->UseAbility(Rend));
	const float ManaAfterCast = Resources->GetCurrentResource(EResourceType::Mana);
	const int32 ExpectedTicks = FMath::Max(1, FMath::RoundToInt(Rend->EffectDuration / FMath::Max(0.1f, Rend->DoTTickInterval)));
	const float ExpectedFinalMana = FMath::Min(Resources->GetMaxResource(EResourceType::Mana), ManaAfterCast + ExpectedTicks * Rend->DoTTickResourceGain);

	Advance(Rend->ContactTime + Rend->EffectDuration + 0.25f);
	TestEqual(TEXT("Rend ticks restored exact expected Mana"), Resources->GetCurrentResource(EResourceType::Mana), ExpectedFinalMana, 0.05f);

	// 2. Verify clamping at MaxMana and zero phantom mana after target death
	Resources->SetResource(EResourceType::Mana, 95.0f);
	FActiveCombatStatus ShortBleed;
	ShortBleed.StatusId = TEXT("TestKillBleed");
	ShortBleed.DisplayName = FText::FromString(TEXT("Test Kill Bleed"));
	ShortBleed.bIsDebuff = true;
	ShortBleed.bIsBleedDoT = true;
	ShortBleed.Duration = 6.0f;
	ShortBleed.DoTTotalDamage = 30.0f;
	ShortBleed.DoTTickInterval = 1.0f;
	ShortBleed.DoTTickResourceType = EResourceType::Mana;
	ShortBleed.DoTTickResourceGain = 10.0f;
	ShortBleed.SourceActor = Adv;
	Boss->StatusComponent->ApplyOrRefreshStatus(ShortBleed);
	Advance(1.1f);
	TestEqual(TEXT("DoT resource gain clamps cleanly at MaxMana"), Resources->GetCurrentResource(EResourceType::Mana), Resources->GetMaxResource(EResourceType::Mana), 0.01f);

	// Drain Mana, kill target immediately, and advance -> 0 extra Mana should be granted
	Resources->SetResource(EResourceType::Mana, 10.0f);
	Boss->Health->ApplyDamage(Boss->Health->MaxHealth * 5.0f);
	Advance(5.0f);
	TestEqual(TEXT("Dead target grants 0 phantom DoT Mana"), Resources->GetCurrentResource(EResourceType::Mana), 10.0f, 0.01f);

	// 3. Verify reusability for non-Mana class resources (e.g. Rage)
	Boss->ResetEncounter(Adv);
	Boss->SetEncounterActive(false);
	FResourceData RageData;
	RageData.ResourceType = EResourceType::Rage;
	RageData.CurrentValue = 0.0f;
	RageData.MaxValue = 100.0f;
	RageData.bRegeneratesAutomatically = false;
	Resources->Resources.Add(RageData);

	FActiveCombatStatus RageBleed;
	RageBleed.StatusId = TEXT("TestRageBleed");
	RageBleed.DisplayName = FText::FromString(TEXT("Rage Bleed"));
	RageBleed.bIsDebuff = true;
	RageBleed.bIsBleedDoT = true;
	RageBleed.Duration = 4.0f;
	RageBleed.DoTTotalDamage = 20.0f;
	RageBleed.DoTTickInterval = 1.0f;
	RageBleed.DoTTickResourceType = EResourceType::Rage;
	RageBleed.DoTTickResourceGain = 7.0f;
	RageBleed.SourceActor = Adv;
	Boss->StatusComponent->ApplyOrRefreshStatus(RageBleed);
	Advance(4.2f);
	TestEqual(TEXT("Non-Mana DoT restores exact Rage (4 ticks * 7 = 28)"), Resources->GetCurrentResource(EResourceType::Rage), 28.0f, 0.05f);

	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
