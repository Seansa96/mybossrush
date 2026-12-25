#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "DodgeComponent.h"
#include "EncounterHUDWidget.h"
#include "HealthComponent.h"
#include "TestEncounterBoss.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/ProgressBar.h"
#include "Components/CanvasPanel.h"
#include "Components/TextBlock.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/WorldSettings.h"
#include "Sound/SoundWave.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"

namespace MovementFeedbackTests
{
constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

struct FFixture
{
	UWorld* World = nullptr;
	ACharacter* Player = nullptr;
	ATestEncounterBoss* Boss = nullptr;
	UDodgeComponent* Dodge = nullptr;
	UHealthComponent* Health = nullptr;

	bool Initialize(FAutomationTestBase& Test)
	{
		UWorld::InitializationValues Values;
		Values.AllowAudioPlayback(false).CreatePhysicsScene(true).CreateNavigation(false)
			.CreateAISystem(false).ShouldSimulatePhysics(true).CreateFXSystem(false);
		World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
		if (!Test.TestNotNull(TEXT("Isolated movement world"), World)) return false;
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Player = World->SpawnActor<ACharacter>(FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
		Boss = World->SpawnActor<ATestEncounterBoss>(FVector(200, 0, 100), FRotator::ZeroRotator, Spawn);
		if (!Test.TestNotNull(TEXT("Player"), Player) || !Test.TestNotNull(TEXT("Boss"), Boss)) return false;
		Health = NewObject<UHealthComponent>(Player);
		Player->AddInstanceComponent(Health);
		Health->RegisterComponent();
		Dodge = NewObject<UDodgeComponent>(Player);
		Player->AddInstanceComponent(Dodge);
		Dodge->RegisterComponent();
		World->InitializeActorsForPlay(FURL());
		World->BeginPlay();
		World->GetWorldSettings()->NotifyBeginPlay();
		World->GetWorldSettings()->NotifyMatchStarted();
		Player->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
		Boss->SetEncounterActive(false);
		return true;
	}

	void Advance(float Seconds, float StepSize = .005f)
	{
		while (Seconds > KINDA_SMALL_NUMBER)
		{
			const float Step = FMath::Min(Seconds, StepSize);
			++GFrameCounter;
			World->Tick(LEVELTICK_All, Step);
			Seconds -= Step;
		}
	}

	void Wall(const FVector& Position, const FVector& Extent)
	{
		AActor* Wall = World->SpawnActor<AActor>();
		UBoxComponent* Box = NewObject<UBoxComponent>(Wall);
		Wall->SetRootComponent(Box);
		Box->SetBoxExtent(Extent);
		Box->SetCollisionProfileName(TEXT("BlockAll"));
		Box->RegisterComponent();
		Wall->SetActorLocation(Position);
	}

	~FFixture()
	{
		if (World)
		{
			World->DestroyWorld(false);
			GEngine->DestroyWorldContext(World);
		}
	}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDodgeBossSlideTest, "MyBossRush.Feedback.Dodge.BossSlide", MovementFeedbackTests::Flags)
bool FDodgeBossSlideTest::RunTest(const FString& Parameters)
{
	for (float Offset : { 0.f, 30.f, -30.f })
	{
		MovementFeedbackTests::FFixture F;
		if (!F.Initialize(*this)) return false;
		F.Player->SetActorLocation(FVector(0, Offset, 100));
		TestTrue(TEXT("Dodge starts"), F.Dodge->TryDodge());
		float PathLength = 0.f;
		const float MinSeparation = F.Player->GetCapsuleComponent()->GetScaledCapsuleRadius() + CastChecked<UCapsuleComponent>(F.Boss->GetRootComponent())->GetScaledCapsuleRadius();
		for (int32 Frame = 0; Frame < 70; ++Frame)
		{
			const FVector Before = F.Player->GetActorLocation();
			F.Advance(.005f);
			PathLength += FVector::Dist(Before, F.Player->GetActorLocation());
			TestTrue(TEXT("Swept movement does not penetrate the boss"), FVector::Dist2D(F.Player->GetActorLocation(), F.Boss->GetActorLocation()) >= MinSeparation - .2f);
		}
		const FVector End = F.Player->GetActorLocation();
		TestTrue(TEXT("Dodge goes past the boss instead of stalling"), End.X > 220.f);
		TestTrue(TEXT("Dodge slides sideways"), FMath::Abs(End.Y - Offset) > 50.f);
		if (Offset != 0.f) TestTrue(TEXT("Slide follows lateral intent"), End.Y * Offset > 0.f);
		TestEqual(TEXT("No vertical shove"), End.Z, 100.0, .1);
		TestTrue(TEXT("Slide does not increase travel budget"), PathLength <= 400.5f);
		F.Advance(.01f);
		TestFalse(TEXT("Original dodge duration retained"), F.Dodge->IsDodging());
		TestEqual(TEXT("Original charge cost retained"), F.Dodge->CurrentCharges, 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDodgeSlideWallTest, "MyBossRush.Feedback.Dodge.WallsAndTuning", MovementFeedbackTests::Flags)
bool FDodgeSlideWallTest::RunTest(const FString& Parameters)
{
	MovementFeedbackTests::FFixture F;
	if (!F.Initialize(*this)) return false;
	F.Dodge->bSlideAlongBosses = false;
	F.Dodge->TryDodge();
	F.Advance(.36f);
	TestTrue(TEXT("Editor toggle restores blocking boss behavior"), F.Player->GetActorLocation().X < 130.f);
	TestEqual(TEXT("Disabled slide has no lateral displacement"), F.Player->GetActorLocation().Y, 0.0, .1);
	F.Dodge->ResetDodge();
	F.Player->SetActorLocation(FVector(0, 0, 100));
	F.Dodge->bSlideAlongBosses = true;
	F.Wall(FVector(70, 0, 100), FVector(10, 500, 500));
	F.Dodge->TryDodge();
	F.Advance(.36f);
	TestTrue(TEXT("World wall still blocks"), F.Player->GetActorLocation().X < 60.f);
	TestEqual(TEXT("Wall does not redirect a head-on dodge"), F.Player->GetActorLocation().Y, 0.0, .1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerDamageFeedbackTest, "MyBossRush.Feedback.HUD.DamageShieldReset", MovementFeedbackTests::Flags)
bool FPlayerDamageFeedbackTest::RunTest(const FString& Parameters)
{
	MovementFeedbackTests::FFixture F;
	if (!F.Initialize(*this)) return false;
	TStrongObjectPtr<UEncounterHUDWidget> HUD(CreateWidget<UEncounterHUDWidget>(F.World, UEncounterHUDWidget::StaticClass()));
	if (!TestNotNull(TEXT("Native HUD"), HUD.Get())) return false;
	HUD->PlayerHealthBar = NewObject<UProgressBar>(HUD.Get());
	HUD->PlayerHealthText = NewObject<UTextBlock>(HUD.Get());
	HUD->PlayerHealthText->SetColorAndOpacity(FLinearColor::White);
	HUD->SetObservedActors(F.Player, F.Boss);
	HUD->RefreshHUD();
	TestEqual(TEXT("No feedback before a hit"), HUD->GetDamageFeedbackAlpha(), 0.f);
	TestEqual(TEXT("Damage calculation unchanged"), F.Health->ApplyDamage(10.f), 10.f);
	TestEqual(TEXT("Actual health hit triggers feedback"), HUD->GetDamageFeedbackAlpha(), 1.f, .001f);
	HUD->RefreshHUD();
	TestTrue(TEXT("Health bar gains a red hit tint"), HUD->PlayerHealthBar->GetFillColorAndOpacity().R > HUD->PlayerHealthColor.R);
	F.Advance(.4f);
	HUD->RefreshHUD();
	TestEqual(TEXT("Pulse fades away"), HUD->GetDamageFeedbackAlpha(), 0.f);
	TestTrue(TEXT("Health bar color restored"), HUD->PlayerHealthBar->GetFillColorAndOpacity().Equals(HUD->PlayerHealthColor));
	F.Health->ApplyDamage(0.f);
	F.Health->ApplyHealing(5.f);
	TestEqual(TEXT("Zero damage and healing do not trigger feedback"), HUD->GetDamageFeedbackAlpha(), 0.f);
	HUD->bApplyStyleColorsOnConstruct = false;
	const FLinearColor CustomHealthColor(.3f, .8f, .4f, 1.f);
	HUD->PlayerHealthBar->SetFillColorAndOpacity(CustomHealthColor);
	F.Health->ApplyDamage(1.f);
	HUD->RefreshHUD();
	F.Advance(.4f);
	HUD->RefreshHUD();
	TestTrue(TEXT("Custom UMG health color restored after pulse"), HUD->PlayerHealthBar->GetFillColorAndOpacity().Equals(CustomHealthColor));
	HUD->bApplyStyleColorsOnConstruct = true;
	HUD->PlayerHealthBar->SetFillColorAndOpacity(HUD->PlayerHealthColor);
	F.Health->SetShield(10.f);
	TestEqual(TEXT("Shield still absorbs damage"), F.Health->ApplyDamage(5.f), 0.f);
	HUD->RefreshHUD();
	TestTrue(TEXT("Shield-only hit has its own feedback color"), HUD->PlayerHealthBar->GetFillColorAndOpacity().B > HUD->PlayerHealthColor.B);
	F.Health->ResetHealth();
	TestEqual(TEXT("Reset clears stale hit feedback"), HUD->GetDamageFeedbackAlpha(), 0.f);
	TestTrue(TEXT("Reset restores the health bar immediately"), HUD->PlayerHealthBar->GetFillColorAndOpacity().Equals(HUD->PlayerHealthColor));
	HUD->SetObservedActors(nullptr, nullptr);
	F.Health->ApplyDamage(10.f);
	TestEqual(TEXT("Old player's damage no longer notifies HUD"), HUD->GetDamageFeedbackAlpha(), 0.f);
	HUD->SetObservedActors(F.Player, F.Boss);
	F.Health->ApplyDamage(1000.f);
	HUD->RefreshHUD();
	TestTrue(TEXT("Fatal hit still gives feedback"), HUD->GetDamageFeedbackAlpha() > 0.f);
	TestTrue(TEXT("Fatal feedback remains visible in health text with an empty bar"), HUD->PlayerHealthText->GetColorAndOpacity().GetSpecifiedColor().G < .8f);
	F.Advance(.4f);
	F.Health->ApplyDamage(10.f);
	TestEqual(TEXT("Post-death damage does not replay feedback"), HUD->GetDamageFeedbackAlpha(), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDodgeCoarseSlideTest, "MyBossRush.Feedback.Dodge.CoarseFramesAndCorner", MovementFeedbackTests::Flags)
bool FDodgeCoarseSlideTest::RunTest(const FString& Parameters)
{
	FVector FineEnd;
	{
		MovementFeedbackTests::FFixture F;
		if (!F.Initialize(*this)) return false;
		F.Dodge->TryDodge();
		F.Advance(.36f);
		FineEnd = F.Player->GetActorLocation();
	}
	{
		MovementFeedbackTests::FFixture F;
		if (!F.Initialize(*this)) return false;
		F.Dodge->TryDodge();
		F.Advance(.36f, .05f);
		TestTrue(TEXT("Coarse frames still slide past the boss"), F.Player->GetActorLocation().X > 220.f);
		TestTrue(TEXT("Coarse frames follow the same side and similar path"), FVector::Dist(FineEnd, F.Player->GetActorLocation()) < 35.f);
	}
	{
		MovementFeedbackTests::FFixture F;
		if (!F.Initialize(*this)) return false;
		F.Wall(FVector(200, -100, 100), FVector(500, 10, 500));
		F.Dodge->TryDodge();
		F.Advance(.36f);
		const float WallLimit = -90.f + F.Player->GetCapsuleComponent()->GetScaledCapsuleRadius();
		TestTrue(TEXT("Boss sliding cannot cross an adjacent wall"), F.Player->GetActorLocation().Y >= WallLimit - .2f);
		TestTrue(TEXT("An impassable boss/wall corner remains blocked"), F.Player->GetActorLocation().X < 200.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerGruntSelectionTest, "MyBossRush.Feedback.Audio.RandomSelectionAndThrottle", MovementFeedbackTests::Flags)
bool FPlayerGruntSelectionTest::RunTest(const FString& Parameters)
{
	MovementFeedbackTests::FFixture F;
	if (!F.Initialize(*this)) return false;
	TStrongObjectPtr<UEncounterHUDWidget> HUD(CreateWidget<UEncounterHUDWidget>(F.World, UEncounterHUDWidget::StaticClass()));
	if (!TestNotNull(TEXT("Native feedback HUD"), HUD.Get())) return false;
	HUD->SetObservedActors(F.Player, F.Boss);
	USoundWave* First = NewObject<USoundWave>(HUD.Get());
	USoundWave* Second = NewObject<USoundWave>(HUD.Get());
	HUD->PlayerHurtSounds = { nullptr, First, First, Second };
	const FObjectProperty* LastSound = FindFProperty<FObjectProperty>(UEncounterHUDWidget::StaticClass(), TEXT("LastHurtSound"));
	if (!TestNotNull(TEXT("Last cosmetic sound tracked for cleanup"), LastSound)) return false;
	F.Health->ApplyDamage(1.f);
	UObject* Chosen = LastSound->GetObjectPropertyValue_InContainer(HUD.Get());
	TestTrue(TEXT("Random sound is valid despite null and duplicate entries"), Chosen == First || Chosen == Second);
	F.Health->ApplyDamage(1.f);
	TestTrue(TEXT("Rapid damage does not choose overlapping grunts"), LastSound->GetObjectPropertyValue_InContainer(HUD.Get()) == Chosen);
	F.Advance(.51f);
	F.Health->ApplyDamage(1.f);
	UObject* Next = LastSound->GetObjectPropertyValue_InContainer(HUD.Get());
	TestTrue(TEXT("Next grunt avoids immediate repetition"), Next && Next != Chosen);
	F.Advance(.51f);
	F.Health->SetShield(10.f);
	F.Health->ApplyDamage(1.f);
	TestTrue(TEXT("Shield absorption does not grunt"), LastSound->GetObjectPropertyValue_InContainer(HUD.Get()) == Next);
	F.Health->ResetHealth();
	TestNull(TEXT("Reset clears the last sound"), LastSound->GetObjectPropertyValue_InContainer(HUD.Get()));
	HUD->PlayerHurtSounds.Empty();
	F.Health->ApplyDamage(1.f);
	TestNull(TEXT("Missing audio remains a safe silent fallback"), LastSound->GetObjectPropertyValue_InContainer(HUD.Get()));
	TestTrue(TEXT("Missing audio does not suppress visual feedback"), HUD->GetDamageFeedbackAlpha() > 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatTextTest, "MyBossRush.Feedback.CombatText", MovementFeedbackTests::Flags)
bool FCombatTextTest::RunTest(const FString& Parameters)
{
	MovementFeedbackTests::FFixture F;
	if (!F.Initialize(*this)) return false;
	auto* Class = LoadClass<UEncounterHUDWidget>(nullptr, TEXT("/Game/UI/WBP_EncounterHUD.WBP_EncounterHUD_C"));
	if (!TestNotNull(TEXT("Encounter HUD class"), Class)) return false;
	auto* HUD = CreateWidget<UEncounterHUDWidget>(F.World, Class);
	if (!TestNotNull(TEXT("HUD"), HUD)) return false;
	HUD->SetObservedActors(F.Player, F.Boss);
	HUD->PlayerHurtSounds.Empty();
	auto* Layer = HUD->CombatTextLayer.Get();
	if (!TestNotNull(TEXT("Combat text canvas"), Layer)) return false;
	F.Health->SetShield(5.f);
	F.Health->ApplyDamage(5.f);
	TestEqual(TEXT("No HP lost"), Layer->GetChildrenCount(), 0);
	F.Health->ApplyDamage(7.f);
	F.Boss->Health->ApplyDamageFrom(F.Player, 15.f);
	TestEqual(TEXT("Incoming and outgoing lines"), Layer->GetChildrenCount(), 2);
	F.Health->ResetHealth();
	TestEqual(TEXT("Rematch clears both"), Layer->GetChildrenCount(), 0);
	return true;
}

#endif
