// Copyright Epic Games, Inc. All Rights Reserved.

#include "EncounterHUDWidget.h"
#include "AbilityComponent.h"
#include "AbilityDefinition.h"
#include "AdventurerCharacter.h"
#include "CombatStatusComponent.h"
#include "CombatTargetingComponent.h"
#include "DodgeComponent.h"
#include "EncounterVendorActor.h"
#include "MenuEntryWidget.h"
#include "GoldComponent.h"
#include "HealthComponent.h"
#include "MyBossRushGameMode.h"
#include "ResourceComponent.h"
#include "ShacklesRunestoneActor.h"
#include "TestEncounterBoss.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Styling/CoreStyle.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

namespace
{
FString AbbreviateAbilityName(const FString& FullName)
{
	FString Short = FullName;
	Short.ReplaceInline(TEXT("Adventurer's "), TEXT(""));
	if (Short.Len() > 10)
	{
		Short = Short.Left(10);
	}
	return Short;
}
}

FDamageTextRegion::FDamageTextRegion(bool bIncoming)
{
	Font = FCoreStyle::GetDefaultFontStyle("Bold", 22);
	Font.OutlineSettings.OutlineSize = 2;
	Offset = bIncoming ? FVector2D(-230,65) : FVector2D(0,-90);
	if (bIncoming) Color = FLinearColor(1.f,.16f,.12f);
}

bool UEncounterHUDWidget::Initialize()
{
	if (!Super::Initialize()) return false;
	if (IsDesignTime()) return true;
	if (!CombatTextLayer && WidgetTree)
	{
		if (UCanvasPanel* Root = Cast<UCanvasPanel>(WidgetTree->RootWidget))
		{
			CombatTextLayer = WidgetTree->ConstructWidget<UCanvasPanel>();
			auto* LayerSlot = Root->AddChildToCanvas(CombatTextLayer);
			LayerSlot->SetAnchors(FAnchors(0,0,1,1));
			LayerSlot->SetOffsets(FMargin(0));
		}
	}
	if (CombatTextLayer) CombatTextLayer->SetVisibility(ESlateVisibility::HitTestInvisible);
	return true;
}

void UEncounterHUDWidget::RemoveDamageLine(int32 Index)
{
	if (auto* Text = DamageLines[Index].Text.Get()) Text->RemoveFromParent();
	DamageLines.RemoveAt(Index);
}

void UEncounterHUDWidget::ShowDamage(AActor* Target, FVector Location, float Amount)
{
	const bool Incoming = Target == GetObservedPlayer();
	const auto& Region = Incoming ? DamageTaken : DamageDealt;
	if (!CombatTextLayer || !Region.bEnabled || Amount <= 0.f) return;
	if (DamageLines.Num() >= 64) RemoveDamageLine(0);
	auto* Label = WidgetTree->ConstructWidget<UTextBlock>();
	Label->SetFont(Region.Font);
	Label->SetColorAndOpacity(Region.Color);
	Label->SetJustification(ETextJustify::Center);
	FNumberFormattingOptions Format;
	Format.SetMaximumFractionalDigits(Amount < 1.f ? 2 : 1);
	Label->SetText(FText::AsNumber(Incoming ? -Amount : Amount, &Format));
	Label->SetVisibility(ESlateVisibility::Hidden);
	CombatTextLayer->AddChildToCanvas(Label);
	DamageLines.Add(FDamageLine{Label,Target,Location,Incoming,0.f});
}

void UEncounterHUDWidget::UpdateDamageLines(const FGeometry& Geometry, float Delta)
{
	for (int32 I=DamageLines.Num()-1; I>=0; --I)
	{
		auto& Line = DamageLines[I];
		const auto& Region = Line.bIncoming ? DamageTaken : DamageDealt;
		const float Life = FMath::Max(.1f, Region.Lifetime);
		const float Height = FMath::Max(32.f, Region.Font.Size * 2.f);
		const float Travel = FMath::Max(Height, float(Region.Size.Y)-Height);
		Line.Age += Delta;
		// Make room for simultaneous hits on this actor only.
		for (int32 J=I+1; J<DamageLines.Num(); ++J)
		{
			const auto& Next = DamageLines[J];
			if (Next.bIncoming == Line.bIncoming && Next.Target == Line.Target)
			{
				Line.Age = FMath::Max(Line.Age, Next.Age + Life*Height/Travel);
				break;
			}
		}
		auto* Label = Line.Text.Get();
		if (!Label || !Region.bEnabled || Line.Age >= Life) { RemoveDamageLine(I); continue; }
		FVector2D Anchor = Geometry.GetLocalSize()*.5;
		if (!Line.bIncoming)
		{
			if (Line.Target.IsValid()) Line.Location = Line.Target->GetActorLocation();
			if (!GetOwningPlayer() || !UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(GetOwningPlayer(), Line.Location, Anchor, true))
			{
				Label->SetVisibility(ESlateVisibility::Hidden);
				continue;
			}
		}
		const float Progress = Line.Age/Life;
		auto* CanvasSlot = CastChecked<UCanvasPanelSlot>(Label->Slot);
		const float Width = FMath::Max(40.f, float(Region.Size.X));
		CanvasSlot->SetSize(FVector2D(Width,Height));
		CanvasSlot->SetPosition(Anchor + Region.Offset + FVector2D(-Width*.5, Travel*(.5-Progress)-Height*.5));
		Label->SetRenderOpacity(FMath::Min(1.f,(1.f-Progress)*4.f));
		Label->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}

void UEncounterHUDWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	if (bApplyStyleColorsOnConstruct)
	{
		ApplyStyleColors();
	}
}

void UEncounterHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (bApplyStyleColorsOnConstruct)
	{
		ApplyStyleColors();
	}
	RefreshHUD();
}

void UEncounterHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	RefreshHUD();
	UpdateDamageLines(MyGeometry, InDeltaTime);
}

void UEncounterHUDWidget::SetObservedActors(APawn* InPlayer, ATestEncounterBoss* InBoss)
{
	ObservedPlayer = InPlayer;
	ObservedBoss = InBoss;
	BindPlayerHealth();
}

void UEncounterHUDWidget::NativeDestruct()
{
	if (FeedbackHealth.IsValid()) FeedbackHealth->OnDamageDealt.RemoveAll(this);
	if (FeedbackHealth.IsValid())
	{
		FeedbackHealth->OnDamageReceived.RemoveDynamic(this, &UEncounterHUDWidget::HandlePlayerDamage);
		FeedbackHealth->OnHealthReset.RemoveDynamic(this, &UEncounterHUDWidget::HandlePlayerHealthReset);
	}
	FeedbackHealth.Reset();
	ClearDamageFeedback();
	Super::NativeDestruct();
}

void UEncounterHUDWidget::BindPlayerHealth()
{
	APawn* Player = GetObservedPlayer();
	UHealthComponent* Health = Player ? Player->FindComponentByClass<UHealthComponent>() : nullptr;
	if (FeedbackHealth.Get() == Health && !FeedbackHealth.IsStale()) return;
	if (FeedbackHealth.IsValid()) FeedbackHealth->OnDamageDealt.RemoveAll(this);
	if (FeedbackHealth.IsValid())
	{
		FeedbackHealth->OnDamageReceived.RemoveDynamic(this, &UEncounterHUDWidget::HandlePlayerDamage);
		FeedbackHealth->OnHealthReset.RemoveDynamic(this, &UEncounterHUDWidget::HandlePlayerHealthReset);
	}
	ClearDamageFeedback();
	FeedbackHealth = Health;
	if (Health)
	{
		Health->OnDamageReceived.AddUniqueDynamic(this, &UEncounterHUDWidget::HandlePlayerDamage);
		Health->OnDamageDealt.AddUObject(this, &UEncounterHUDWidget::ShowDamage);
		Health->OnHealthReset.AddUniqueDynamic(this, &UEncounterHUDWidget::HandlePlayerHealthReset);
	}
}

float UEncounterHUDWidget::GetDamageFeedbackAlpha() const
{
	return bEnableDamageFeedback && GetWorld() ? FMath::Clamp(
		static_cast<float>((DamageFeedbackEndTime - GetWorld()->GetTimeSeconds()) / FMath::Max(.01f, DamageFeedbackDuration)), 0.f, 1.f) : 0.f;
}

void UEncounterHUDWidget::ClearDamageFeedback()
{
	while (DamageLines.Num()) RemoveDamageLine(DamageLines.Num()-1);
	DamageFeedbackEndTime = -1.0;
	NextHurtSoundTime = 0.0;
	LastHurtSound = nullptr;
	if (IsValid(ActiveHurtAudio)) ActiveHurtAudio->Stop();
	ActiveHurtAudio = nullptr;
	if (DamageFeedbackBorder) DamageFeedbackBorder->SetRenderOpacity(0.f);
	if (PlayerHealthBar && bHasRestingHealthBarColor) PlayerHealthBar->SetFillColorAndOpacity(RestingHealthBarColor);
	bHasRestingHealthBarColor = false;
	if (PlayerHealthText && bHasRestingHealthTextColor) PlayerHealthText->SetColorAndOpacity(RestingHealthTextColor);
	bHasRestingHealthTextColor = false;
}

void UEncounterHUDWidget::HandlePlayerHealthReset(UHealthComponent* Health)
{
	if (Health == FeedbackHealth.Get()) ClearDamageFeedback();
}

void UEncounterHUDWidget::HandlePlayerDamage(UHealthComponent* Health, float HealthDamage, float ShieldDamage)
{
	if (Health != FeedbackHealth.Get() || !GetWorld() || (HealthDamage <= 0.f && ShieldDamage <= 0.f)) return;
	bLastHitAbsorbed = HealthDamage <= 0.f;
	ShowDamage(Health->GetOwner(), FVector::ZeroVector, HealthDamage);
	const double Now = GetWorld()->GetTimeSeconds();
	if (PlayerHealthBar && GetDamageFeedbackAlpha() <= 0.f)
	{
		if (bApplyStyleColorsOnConstruct) RestingHealthBarColor = PlayerHealthColor;
		else if (!bHasRestingHealthBarColor) RestingHealthBarColor = PlayerHealthBar->GetFillColorAndOpacity();
		bHasRestingHealthBarColor = true;
	}
	DamageFeedbackEndTime = Now + FMath::Max(.01f, DamageFeedbackDuration);
	if (PlayerHealthText && !bHasRestingHealthTextColor)
	{
		RestingHealthTextColor = PlayerHealthText->GetColorAndOpacity();
		bHasRestingHealthTextColor = true;
	}
	// Absorbed hits still pulse the HUD, but do not produce a pain grunt.
	if (HealthDamage <= 0.f || PlayerHurtVolume <= 0.f || Now < NextHurtSoundTime) return;
	TArray<USoundBase*> Candidates;
	for (USoundBase* Sound : PlayerHurtSounds) if (IsValid(Sound)) Candidates.AddUnique(Sound);
	if (Candidates.Num() > 1) Candidates.Remove(LastHurtSound.Get());
	if (Candidates.IsEmpty()) return;
	LastHurtSound = Candidates[FMath::RandRange(0, Candidates.Num() - 1)];
	NextHurtSoundTime = Now + FMath::Max(0.f, PlayerHurtMinimumInterval);
	if (IsValid(ActiveHurtAudio)) ActiveHurtAudio->Stop();
	ActiveHurtAudio = UGameplayStatics::SpawnSound2D(this, LastHurtSound, FMath::Clamp(PlayerHurtVolume, 0.f, 2.f));
}

void UEncounterHUDWidget::ApplyStyleColors()
{
	if (BossHealthBar) BossHealthBar->SetFillColorAndOpacity(BossHealthColor);
	if (BossWindupBar) BossWindupBar->SetFillColorAndOpacity(BossWindupColor);
	if (TargetHealthBar) TargetHealthBar->SetFillColorAndOpacity(TargetHealthColor);
	if (PlayerHealthBar) PlayerHealthBar->SetFillColorAndOpacity(PlayerHealthColor);
	if (PlayerManaBar) PlayerManaBar->SetFillColorAndOpacity(PlayerManaColor);
	if (DodgeRechargeBar) DodgeRechargeBar->SetFillColorAndOpacity(DodgeRechargeColor);
}

const AMyBossRushGameMode* UEncounterHUDWidget::GetEncounterGameMode() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetAuthGameMode<AMyBossRushGameMode>() : nullptr;
}

APawn* UEncounterHUDWidget::GetObservedPlayer() const
{
	if (ObservedPlayer.IsValid())
	{
		return ObservedPlayer.Get();
	}
	return GetOwningPlayerPawn();
}

const ATestEncounterBoss* UEncounterHUDWidget::GetObservedBoss() const
{
	if (ObservedBoss.IsValid())
	{
		return ObservedBoss.Get();
	}
	if (const AMyBossRushGameMode* Mode = GetEncounterGameMode())
	{
		return Mode->Boss.Get();
	}
	return nullptr;
}

bool UEncounterHUDWidget::IsBossVisible() const
{
	if (const AMyBossRushGameMode* Mode = GetEncounterGameMode())
	{
		if (Mode->IsInLobby())
		{
			return false;
		}
	}
	return IsValid(GetObservedBoss());
}

FText UEncounterHUDWidget::GetBossDisplayName() const
{
	const ATestEncounterBoss* Boss = GetObservedBoss();
	const FString BaseName = (!IsValid(Boss) || Boss->BossDisplayName.IsEmpty()) ? TEXT("Sevarog") : Boss->BossDisplayName;
	if (IsValid(Boss) && Boss->GetShacklesDamageStacks() > 0)
	{
		const int32 BonusPct = FMath::RoundToInt((Boss->GetBossDamageMultiplier() - 1.0f) * 100.0f);
		return FText::FromString(FString::Printf(TEXT("%s  [+%d%% DMG]"), *BaseName, BonusPct));
	}
	return FText::FromString(BaseName);
}

float UEncounterHUDWidget::GetBossCurrentHealth() const
{
	const ATestEncounterBoss* Boss = GetObservedBoss();
	return (IsValid(Boss) && Boss->Health) ? Boss->Health->CurrentHealth : 0.0f;
}

float UEncounterHUDWidget::GetBossMaxHealth() const
{
	const ATestEncounterBoss* Boss = GetObservedBoss();
	return (IsValid(Boss) && Boss->Health) ? Boss->Health->MaxHealth : 0.0f;
}

float UEncounterHUDWidget::GetBossHealthPercent() const
{
	const float MaxHealth = GetBossMaxHealth();
	return MaxHealth > 0.0f ? FMath::Clamp(GetBossCurrentHealth() / MaxHealth, 0.0f, 1.0f) : 0.0f;
}

bool UEncounterHUDWidget::IsBossWindingUp() const
{
	const ATestEncounterBoss* Boss = GetObservedBoss();
	return IsValid(Boss) && Boss->IsWindingUp();
}

bool UEncounterHUDWidget::IsBossCasting() const
{
	const ATestEncounterBoss* Boss = GetObservedBoss();
	return IsValid(Boss) && Boss->IsCasting();
}

bool UEncounterHUDWidget::IsBossCastInterruptible() const
{
	const ATestEncounterBoss* Boss = GetObservedBoss();
	return IsValid(Boss) && Boss->IsCurrentCastInterruptible();
}

FText UEncounterHUDWidget::GetBossCastName() const
{
	const ATestEncounterBoss* Boss = GetObservedBoss();
	return IsValid(Boss) ? FText::FromString(Boss->GetCurrentCastName()) : FText::GetEmpty();
}

float UEncounterHUDWidget::GetBossWindupProgress() const
{
	const ATestEncounterBoss* Boss = GetObservedBoss();
	return IsValid(Boss) ? Boss->GetCurrentCastProgress() : 0.0f;
}

float UEncounterHUDWidget::GetBossWindupPercent() const
{
	const ATestEncounterBoss* Boss = GetObservedBoss();
	return (IsValid(Boss) && Boss->IsCasting()) ? FMath::Clamp(1.0f - Boss->GetCurrentCastProgress(), 0.0f, 1.0f) : 0.0f;
}

float UEncounterHUDWidget::GetBossWindupRemainingSeconds() const
{
	const ATestEncounterBoss* Boss = GetObservedBoss();
	return (IsValid(Boss) && Boss->IsCasting()) ? Boss->GetCurrentCastRemainingSeconds() : 0.0f;
}

AActor* UEncounterHUDWidget::GetCurrentTargetActor() const
{
	if (const APawn* Player = GetObservedPlayer())
	{
		if (const UCombatTargetingComponent* Targeting = Player->FindComponentByClass<UCombatTargetingComponent>())
		{
			AActor* Target = Targeting->GetCurrentTarget();
			if (IsValid(Target))
			{
				return Target;
			}
		}
	}
	return nullptr;
}

bool UEncounterHUDWidget::HasCurrentTarget() const
{
	return IsValid(GetCurrentTargetActor());
}

FText UEncounterHUDWidget::GetCurrentTargetDisplayName() const
{
	AActor* Target = GetCurrentTargetActor();
	if (!IsValid(Target))
	{
		return FText::FromString(TEXT("No Target  [Tab]"));
	}
	if (const ATestEncounterBoss* Boss = Cast<ATestEncounterBoss>(Target))
	{
		const FString BaseName = Boss->BossDisplayName.IsEmpty() ? TEXT("Sevarog") : Boss->BossDisplayName;
		if (Boss->GetShacklesDamageStacks() > 0)
		{
			const int32 BonusPct = FMath::RoundToInt((Boss->GetBossDamageMultiplier() - 1.0f) * 100.0f);
			return FText::FromString(FString::Printf(TEXT("TARGET: %s [+%d%%]"), *BaseName, BonusPct));
		}
		return FText::FromString(FString::Printf(TEXT("TARGET: %s"), *BaseName));
	}
	if (Cast<AShacklesRunestoneActor>(Target))
	{
		return FText::FromString(TEXT("TARGET: Shackles Runestone"));
	}
	return FText::FromString(FString::Printf(TEXT("TARGET: %s"), *Target->GetName()));
}

float UEncounterHUDWidget::GetCurrentTargetHealth() const
{
	if (const AActor* Target = GetCurrentTargetActor())
	{
		if (const UHealthComponent* Health = Target->FindComponentByClass<UHealthComponent>())
		{
			return Health->CurrentHealth;
		}
	}
	return 0.0f;
}

float UEncounterHUDWidget::GetCurrentTargetMaxHealth() const
{
	if (const AActor* Target = GetCurrentTargetActor())
	{
		if (const UHealthComponent* Health = Target->FindComponentByClass<UHealthComponent>())
		{
			return Health->MaxHealth;
		}
	}
	return 0.0f;
}

float UEncounterHUDWidget::GetCurrentTargetHealthPercent() const
{
	const float MaxHealth = GetCurrentTargetMaxHealth();
	return MaxHealth > 0.0f ? FMath::Clamp(GetCurrentTargetHealth() / MaxHealth, 0.0f, 1.0f) : 0.0f;
}

bool UEncounterHUDWidget::IsCurrentTargetCastingInterruptible() const
{
	if (const ATestEncounterBoss* TargetBoss = Cast<ATestEncounterBoss>(GetCurrentTargetActor()))
	{
		return TargetBoss->IsCurrentCastInterruptible();
	}
	return false;
}

float UEncounterHUDWidget::GetPlayerCurrentHealth() const
{
	if (const APawn* Player = GetObservedPlayer())
	{
		if (const UHealthComponent* Health = Player->FindComponentByClass<UHealthComponent>())
		{
			return Health->CurrentHealth;
		}
	}
	return 0.0f;
}

float UEncounterHUDWidget::GetPlayerMaxHealth() const
{
	if (const APawn* Player = GetObservedPlayer())
	{
		if (const UHealthComponent* Health = Player->FindComponentByClass<UHealthComponent>())
		{
			return Health->MaxHealth;
		}
	}
	return 0.0f;
}

float UEncounterHUDWidget::GetPlayerHealthPercent() const
{
	const float MaxHealth = GetPlayerMaxHealth();
	return MaxHealth > 0.0f ? FMath::Clamp(GetPlayerCurrentHealth() / MaxHealth, 0.0f, 1.0f) : 0.0f;
}

float UEncounterHUDWidget::GetPlayerCurrentMana() const
{
	if (const APawn* Player = GetObservedPlayer())
	{
		if (const UResourceComponent* Resource = Player->FindComponentByClass<UResourceComponent>())
		{
			return Resource->GetCurrentResource(EResourceType::Mana);
		}
	}
	return 0.0f;
}

float UEncounterHUDWidget::GetPlayerMaxMana() const
{
	if (const APawn* Player = GetObservedPlayer())
	{
		if (const UResourceComponent* Resource = Player->FindComponentByClass<UResourceComponent>())
		{
			return Resource->GetMaxResource(EResourceType::Mana);
		}
	}
	return 0.0f;
}

float UEncounterHUDWidget::GetPlayerManaPercent() const
{
	const float MaxMana = GetPlayerMaxMana();
	return MaxMana > 0.0f ? FMath::Clamp(GetPlayerCurrentMana() / MaxMana, 0.0f, 1.0f) : 0.0f;
}

int32 UEncounterHUDWidget::GetDodgeCharges() const
{
	if (const APawn* Player = GetObservedPlayer())
	{
		if (const UDodgeComponent* Dodge = Player->FindComponentByClass<UDodgeComponent>())
		{
			return Dodge->CurrentCharges;
		}
	}
	return 0;
}

int32 UEncounterHUDWidget::GetDodgeMaxCharges() const
{
	if (const APawn* Player = GetObservedPlayer())
	{
		if (const UDodgeComponent* Dodge = Player->FindComponentByClass<UDodgeComponent>())
		{
			return Dodge->MaxCharges;
		}
	}
	return 0;
}

float UEncounterHUDWidget::GetDodgeRechargeProgress() const
{
	if (const APawn* Player = GetObservedPlayer())
	{
		if (const UDodgeComponent* Dodge = Player->FindComponentByClass<UDodgeComponent>())
		{
			return Dodge->GetRechargeProgress();
		}
	}
	return 0.0f;
}

bool UEncounterHUDWidget::IsPlayerDodging() const
{
	if (const APawn* Player = GetObservedPlayer())
	{
		if (const UDodgeComponent* Dodge = Player->FindComponentByClass<UDodgeComponent>())
		{
			return Dodge->IsDodging();
		}
	}
	return false;
}

bool UEncounterHUDWidget::IsPlayerInvulnerable() const
{
	if (const APawn* Player = GetObservedPlayer())
	{
		if (const UDodgeComponent* Dodge = Player->FindComponentByClass<UDodgeComponent>())
		{
			return Dodge->IsInvulnerable();
		}
	}
	return false;
}

FText UEncounterHUDWidget::GetDodgeStatusText() const
{
	const int32 Charges = GetDodgeCharges();
	const int32 MaxCharges = GetDodgeMaxCharges();
	const float RechargePercent = GetDodgeRechargeProgress() * 100.0f;
	const TCHAR* StateLabel = IsPlayerInvulnerable() ? TEXT("INVULNERABLE") : (IsPlayerDodging() ? TEXT("Rolling") : TEXT(""));
	return FText::FromString(FString::Printf(TEXT("Dodge  %d / %d   Recharge %.0f%% %s"), Charges, MaxCharges, RechargePercent, StateLabel));
}

float UEncounterHUDWidget::GetStrikeCooldownRemaining() const
{
	if (const APawn* Player = GetObservedPlayer())
	{
		if (const UAbilityComponent* Ability = Player->FindComponentByClass<UAbilityComponent>())
		{
			return Ability->GetGlobalCooldownRemaining();
		}
	}
	return 0.0f;
}

bool UEncounterHUDWidget::IsStrikeInsufficientMana() const
{
	if (const APawn* Player = GetObservedPlayer())
	{
		const UAbilityComponent* Ability = Player->FindComponentByClass<UAbilityComponent>();
		const UResourceComponent* Resource = Player->FindComponentByClass<UResourceComponent>();
		const UAbilityDefinition* Strike = (Ability && Ability->KnownAbilities.Num() > 0) ? Ability->KnownAbilities[0].Get() : nullptr;
		const float EffectiveCost = (Ability && Strike) ? Ability->GetEffectiveManaCost(Strike) : 0.0f;
		return Strike && EffectiveCost > 0.0f && (!Resource || !Resource->CanSpendResource(EResourceType::Mana, EffectiveCost));
	}
	return false;
}

FText UEncounterHUDWidget::GetStrikeStatusText() const
{
	if (const APawn* Player = GetObservedPlayer())
	{
		if (const UAbilityComponent* Ability = Player->FindComponentByClass<UAbilityComponent>())
		{
			const float GCD = Ability->GetGlobalCooldownRemaining();
			const bool bInsufficientMana = IsStrikeInsufficientMana();
			const FString Status = !Ability->bCombatEnabled
				? TEXT("Inactive")
				: bInsufficientMana
					? TEXT("Insufficient mana")
					: Ability->GetQueuedAbility()
						? TEXT("Queued")
						: GCD > 0.0f
							? FString::Printf(TEXT("Cooldown %.1fs"), GCD)
							: TEXT("Ready");
			return FText::FromString(TEXT("Strike  ") + Status);
		}
	}
	return FText::FromString(TEXT("Strike  Inactive"));
}

FText UEncounterHUDWidget::GetEncounterMessageText() const
{
	if (const AMyBossRushGameMode* Mode = GetEncounterGameMode())
	{
		return FText::FromString(Mode->EncounterMessage);
	}
	return FText::GetEmpty();
}

FText UEncounterHUDWidget::GetInteractionPromptText() const
{
	const AAdventurerCharacter* Adventurer = Cast<AAdventurerCharacter>(GetObservedPlayer());
	const AMyBossRushGameMode* Mode = GetEncounterGameMode();
	const UGoldComponent* Gold = Adventurer ? Adventurer->FindComponentByClass<UGoldComponent>() : nullptr;
	const int32 GoldAmount = Gold ? Gold->CurrentGold : 0;

	if (Adventurer)
	{
		if (const AEncounterVendorActor* Vendor = Adventurer->FindNearbyVendor())
		{
			return FText::FromString(FString::Printf(TEXT("[E] Talk to %s  |  [I] Inventory  [K] Ability Tree  |  Gold: %dg"), *Vendor->VendorName.ToString(), GoldAmount));
		}
	}
	if (Mode && Mode->IsInLobby())
	{
		return FText::FromString(FString::Printf(TEXT("LOBBY  |  [I] Inventory  [K] Ability Tree  |  Gold: %dg  |  Walk east into the Arena to fight Sevarog"), GoldAmount));
	}
	return FText::GetEmpty();
}

TArray<FActiveStatusView> UEncounterHUDWidget::GetPlayerBuffs() const
{
	TArray<FActiveStatusView> Result;
	if (const APawn* Player = GetObservedPlayer())
	{
		if (const UCombatStatusComponent* Statuses = Player->FindComponentByClass<UCombatStatusComponent>())
		{
			Statuses->GetActiveBuffViews(Result);
		}
	}
	return Result;
}

TArray<FActiveStatusView> UEncounterHUDWidget::GetTargetDebuffs() const
{
	TArray<FActiveStatusView> Result;
	const AActor* StatusTarget = GetCurrentTargetActor();
	if (!IsValid(StatusTarget))
	{
		StatusTarget = GetObservedBoss();
	}
	if (IsValid(StatusTarget))
	{
		if (const UCombatStatusComponent* Statuses = StatusTarget->FindComponentByClass<UCombatStatusComponent>())
		{
			Statuses->GetActiveStatusViews(true, Result);
		}
	}
	return Result;
}

TArray<FActionBarSlotView> UEncounterHUDWidget::GetActionBarSlots() const
{
	TArray<FActionBarSlotView> Slots;
	Slots.Reserve(UAbilityComponent::DefaultActionBarSize);

	const APawn* Player = GetObservedPlayer();
	const UAbilityComponent* Abilities = Player ? Player->FindComponentByClass<UAbilityComponent>() : nullptr;
	const UResourceComponent* Resources = Player ? Player->FindComponentByClass<UResourceComponent>() : nullptr;
	const float GCD = Abilities ? Abilities->GetGlobalCooldownRemaining() : 0.0f;
	const bool bTargetInterruptible = IsCurrentTargetCastingInterruptible() || IsBossCastInterruptible();

	for (int32 i = 0; i < UAbilityComponent::DefaultActionBarSize; ++i)
	{
		FActionBarSlotView View;
		View.SlotIndex = i;
		View.HotkeyLabel = FText::FromString(FString::FromInt(i + 1));
		UAbilityDefinition* Ability = Abilities ? Abilities->GetAbilityInSlot(i) : nullptr;
		if (Ability)
		{
			View.bHasAbility = true;
			View.AbilityName = Ability->DisplayName;
			View.Icon = Ability->Icon;
			const float AbCD = Abilities->GetAbilityCooldownRemaining(Ability);
			const float EffectiveCD = Ability->bTriggersGlobalCooldown ? FMath::Max(AbCD, GCD) : AbCD;
			View.CooldownRemaining = EffectiveCD;
			View.CooldownTotal = AbCD > 0.0f ? Ability->Cooldown : (Ability->bTriggersGlobalCooldown ? 1.0f : 0.0f);
			View.bIsOnCooldown = EffectiveCD > KINDA_SMALL_NUMBER;
			const float Cost = Abilities->GetEffectiveManaCost(Ability);
			View.bInsufficientMana = Cost > 0.0f && (!Resources || !Resources->CanSpendResource(EResourceType::Mana, Cost));
			View.ProcRequired = Ability->RequiredStrikeCount;
			View.ProcStacks = Ability->RequiredStrikeCount > 0 ? FMath::Min(Abilities->GetStrikeProcCount(), Ability->RequiredStrikeCount) : 0;
			View.bIsProcced = Abilities->IsAbilityProcReady(Ability);
			View.bInterruptAlertActive = bTargetInterruptible
				&& Ability->EffectType == EAbilityEffectType::InterruptTargetCast
				&& !View.bIsOnCooldown
				&& !View.bInsufficientMana;
			View.bIsUsable = Abilities->CanUseAbility(Ability);
		}
		Slots.Add(View);
	}
	return Slots;
}

void UEncounterHUDWidget::RefreshActionBar()
{
	if (!ActionBarBox || !WidgetTree) return;

	if (!bShowActionBar)
	{
		ActionBarBox->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	ActionBarBox->SetVisibility(ESlateVisibility::HitTestInvisible);

	if (ActionBarSlotWidgets.Num() != UAbilityComponent::DefaultActionBarSize)
	{
		ActionBarBox->ClearChildren();
		ActionBarSlotWidgets.Reset();
		for (int32 i = 0; i < UAbilityComponent::DefaultActionBarSize; ++i)
		{
			USizeBox* Sizer = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			Sizer->SetWidthOverride(ActionBarSlotSize);
			Sizer->SetHeightOverride(ActionBarSlotSize);

			UBorder* Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Frame->SetPadding(FMargin(4.0f, 3.0f));
			Frame->SetHorizontalAlignment(HAlign_Center);
			Frame->SetVerticalAlignment(VAlign_Center);

			UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			Label->SetJustification(ETextJustify::Center);
			Label->SetColorAndOpacity(FSlateColor(FLinearColor::White));
			Label->SetShadowOffset(FVector2D(1.0f, 1.0f));
			Label->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.9f));
			FSlateFontInfo Font = Label->GetFont();
			Font.Size = 10;
			Label->SetFont(Font);

			UOverlay* Overlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
			UImage* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			Overlay->AddChildToOverlay(Icon);
			UOverlaySlot* LabelSlot = Overlay->AddChildToOverlay(Label);
			LabelSlot->SetHorizontalAlignment(HAlign_Center);
			LabelSlot->SetVerticalAlignment(VAlign_Bottom);
			UTextBlock* Hotkey = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			Hotkey->SetText(FText::AsNumber(i + 1));
			Hotkey->SetShadowOffset(FVector2D(1.f, 1.f));
			FSlateFontInfo KeyFont = Hotkey->GetFont(); KeyFont.Size = 10; Hotkey->SetFont(KeyFont);
			Overlay->AddChildToOverlay(Hotkey)->SetHorizontalAlignment(HAlign_Left);
			Frame->AddChild(Overlay);
			Sizer->AddChild(Frame);
			if (UHorizontalBoxSlot* HSlot = ActionBarBox->AddChildToHorizontalBox(Sizer))
			{
				HSlot->SetPadding(FMargin(2.0f, 0.0f));
			}

			FActionBarSlotWidgets Entry;
			Entry.Frame = Frame;
			Entry.Label = Label;
			Entry.Hotkey = Hotkey;
			Entry.Icon = Icon;
			ActionBarSlotWidgets.Add(Entry);
		}
	}

	const TArray<FActionBarSlotView> Slots = GetActionBarSlots();
	for (int32 i = 0; i < ActionBarSlotWidgets.Num() && i < Slots.Num(); ++i)
	{
		const FActionBarSlotView& Data = Slots[i];
		FActionBarSlotWidgets& Widgets = ActionBarSlotWidgets[i];
		if (!Widgets.Frame || !Widgets.Label) continue;
		if (Widgets.Icon)
		{
			Widgets.Icon->SetBrushFromTexture(Data.Icon);
			Widgets.Icon->SetVisibility(Data.Icon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
			Widgets.Icon->SetColorAndOpacity(Data.bIsUsable ? FLinearColor::White : FLinearColor(.4f, .4f, .4f, 1.f));
		}

		if (!Data.bHasAbility)
		{
			Widgets.Frame->SetBrushColor(ActionBarEmptyColor);
			Widgets.Label->SetText(FText::FromString(FString::Printf(TEXT("[%d]\n--"), i + 1)));
			Widgets.Label->SetColorAndOpacity(FSlateColor(FLinearColor(0.55f, 0.55f, 0.58f, 0.8f)));
			continue;
		}

		const FString ShortName = AbbreviateAbilityName(Data.AbilityName.ToString());
		FString BottomLine;
		FLinearColor BgColor = ActionBarReadyColor;
		FLinearColor TextColor = FLinearColor::White;

		if (Data.bIsOnCooldown)
		{
			BgColor = ActionBarCooldownColor;
			BottomLine = FString::Printf(TEXT("%.1fs"), Data.CooldownRemaining);
			TextColor = FLinearColor(0.85f, 0.85f, 0.85f, 1.0f);
		}
		else if (Data.bInterruptAlertActive)
		{
			const float Pulse = GetWorld() ? (0.78f + 0.22f * FMath::Abs(FMath::Sin(GetWorld()->GetTimeSeconds() * 10.0f))) : 1.0f;
			BgColor = FLinearColor(
				ActionBarInterruptAlertColor.R * Pulse,
				ActionBarInterruptAlertColor.G * Pulse,
				ActionBarInterruptAlertColor.B * Pulse,
				ActionBarInterruptAlertColor.A);
			BottomLine = TEXT("KICK!");
			TextColor = FLinearColor::White;
		}
		else if (Data.bIsProcced)
		{
			BgColor = ActionBarProcHighlightColor;
			BottomLine = TEXT("READY!");
			TextColor = FLinearColor::White;
		}
		else if (Data.ProcRequired > 0 && Data.ProcStacks < Data.ProcRequired)
		{
			BgColor = ActionBarCooldownColor;
			BottomLine = FString::Printf(TEXT("%d/%d"), Data.ProcStacks, Data.ProcRequired);
			TextColor = FLinearColor(0.70f, 0.70f, 0.74f, 1.0f);
		}
		else if (Data.bInsufficientMana)
		{
			BgColor = ActionBarInsufficientManaColor;
			BottomLine = TEXT("OOM");
			TextColor = FLinearColor(0.65f, 0.82f, 1.0f, 1.0f);
		}
		else
		{
			BottomLine = TEXT("Ready");
		}

		Widgets.Frame->SetBrushColor(BgColor);
		Widgets.Label->SetText(FText::FromString(Data.Icon ? (BottomLine == TEXT("Ready") ? FString() : BottomLine) : ShortName + TEXT("\n") + BottomLine));
		Widgets.Label->SetColorAndOpacity(FSlateColor(TextColor));
	}
}

void UEncounterHUDWidget::RefreshStatusContainer(UHorizontalBox* Container, bool bVisible, const TArray<FActiveStatusView>& Views, TArray<FStatusBadgeWidgets>& Cache)
{
	if (!Container || !WidgetTree) return;

	if (!bVisible || Views.Num() == 0)
	{
		Container->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	Container->SetVisibility(ESlateVisibility::HitTestInvisible);

	bool bNeedsRebuild = (Cache.Num() != Views.Num());
	if (!bNeedsRebuild)
	{
		for (int32 i = 0; i < Views.Num(); ++i)
		{
			if (Cache[i].StatusId != Views[i].StatusId)
			{
				bNeedsRebuild = true;
				break;
			}
		}
	}

	if (bNeedsRebuild)
	{
		Container->ClearChildren();
		Cache.Reset();
		for (const FActiveStatusView& View : Views)
		{
			UBorder* Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Frame->SetPadding(FMargin(8.0f, 4.0f));
			FLinearColor Bg = View.TintColor;
			Bg.A = 0.85f;
			Frame->SetBrushColor(Bg);

			UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			Label->SetColorAndOpacity(FSlateColor(FLinearColor::White));
			Label->SetShadowOffset(FVector2D(1.0f, 1.0f));
			Label->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.9f));
			FSlateFontInfo Font = Label->GetFont();
			Font.Size = 11;
			Label->SetFont(Font);
			Frame->AddChild(Label);

			if (UHorizontalBoxSlot* HSlot = Container->AddChildToHorizontalBox(Frame))
			{
				HSlot->SetPadding(FMargin(3.0f, 0.0f));
			}

			FStatusBadgeWidgets Entry;
			Entry.StatusId = View.StatusId;
			Entry.Frame = Frame;
			Entry.Label = Label;
			Cache.Add(Entry);
		}
	}

	for (int32 i = 0; i < Cache.Num() && i < Views.Num(); ++i)
	{
		const FActiveStatusView& View = Views[i];
		if (Cache[i].Label)
		{
			const FString Short = AbbreviateAbilityName(View.DisplayName.ToString());
			Cache[i].Label->SetText(FText::FromString(FString::Printf(TEXT("%s %.1fs"), *Short, View.RemainingDuration)));
		}
	}
}

void UEncounterHUDWidget::RefreshHUD()
{
	BindPlayerHealth();
	const float HitAlpha = GetDamageFeedbackAlpha();
	const FLinearColor HitColor = bLastHitAbsorbed ? ShieldHitFeedbackColor : DamageFeedbackColor;
	if (PlayerHealthBar && bHasRestingHealthBarColor)
	{
		if (bApplyStyleColorsOnConstruct) RestingHealthBarColor = PlayerHealthColor;
		PlayerHealthBar->SetFillColorAndOpacity(FMath::Lerp(RestingHealthBarColor, HitColor,
			HitAlpha * FMath::Clamp(DamageFeedbackStrength, 0.f, 1.f)));
		if (HitAlpha <= 0.f) bHasRestingHealthBarColor = false;
	}
	if (DamageFeedbackBorder)
	{
		DamageFeedbackBorder->SetBrushColor(HitColor);
		DamageFeedbackBorder->SetRenderOpacity(HitAlpha * FMath::Clamp(DamageFeedbackStrength, 0.f, 1.f));
		DamageFeedbackBorder->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	if (PlayerHealthText && bHasRestingHealthTextColor)
	{
		PlayerHealthText->SetColorAndOpacity(HitAlpha > 0.f ? FSlateColor(FMath::Lerp(
			RestingHealthTextColor.GetSpecifiedColor(), HitColor, HitAlpha * FMath::Clamp(DamageFeedbackStrength, 0.f, 1.f))) : RestingHealthTextColor);
		if (HitAlpha <= 0.f) bHasRestingHealthTextColor = false;
	}
	const bool bHasBoss = IsBossVisible();
	const ESlateVisibility BossVisibility = bHasBoss ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;

	if (BossNameText)
	{
		BossNameText->SetVisibility(BossVisibility);
		if (bHasBoss) BossNameText->SetText(GetBossDisplayName());
	}
	if (BossHealthBar)
	{
		BossHealthBar->SetVisibility(BossVisibility);
		BossHealthBar->SetPercent(GetBossHealthPercent());
	}
	if (BossHealthText)
	{
		BossHealthText->SetVisibility(BossVisibility);
		if (bHasBoss)
		{
			BossHealthText->SetText(FText::FromString(FString::Printf(TEXT("%.0f / %.0f"), GetBossCurrentHealth(), GetBossMaxHealth())));
		}
	}

	const bool bCasting = bHasBoss && IsBossCasting();
	const bool bInterruptible = bCasting && IsBossCastInterruptible();
	const ATestEncounterBoss* Boss = GetObservedBoss();
	const EBossAttackType BossAttack = IsValid(Boss) ? Boss->GetActiveAttackType() : EBossAttackType::None;
	const ESlateVisibility CastVisibility = bCasting ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	if (BossCastAlertBorder)
	{
		BossCastAlertBorder->SetVisibility(CastVisibility);
		if (bCasting)
		{
			if (bInterruptible)
			{
				const float Pulse = GetWorld() ? (0.65f + 0.35f * FMath::Abs(FMath::Sin(GetWorld()->GetTimeSeconds() * 11.0f))) : 1.0f;
				FLinearColor BorderCol = FMath::Lerp(BossInterruptibleCastColor, FLinearColor::White, 0.35f * Pulse);
				BorderCol.A = 0.98f;
				BossCastAlertBorder->SetBrushColor(BorderCol);
			}
			else
			{
				BossCastAlertBorder->SetBrushColor(BossUninterruptibleBorderColor);
			}
		}
	}
	if (BossWindupBar)
	{
		BossWindupBar->SetVisibility(CastVisibility);
		BossWindupBar->SetPercent(GetBossWindupPercent());
		FLinearColor CastColor = BossWindupColor;
		if (bInterruptible) CastColor = BossInterruptibleCastColor;
		else if (BossAttack == EBossAttackType::GrandCataclysm) CastColor = BossCataclysmCastColor;
		else if (BossAttack == EBossAttackType::ShacklesOfNight || BossAttack == EBossAttackType::ShadowLaser) CastColor = BossShacklesCastColor;
		BossWindupBar->SetFillColorAndOpacity(CastColor);
	}
	if (BossWindupText)
	{
		BossWindupText->SetVisibility(CastVisibility);
		if (bCasting)
		{
			const FString CastName = GetBossCastName().ToString();
			const FString Label = bInterruptible
				? FString::Printf(TEXT("[INTERRUPT!]  %s  %.1fs"), *CastName, GetBossWindupRemainingSeconds())
				: FString::Printf(TEXT("%s  %.1fs"), *CastName, GetBossWindupRemainingSeconds());
			BossWindupText->SetText(FText::FromString(Label));
		}
	}

	// Current Target Unit Frame (mirrored opposite Player Frame in WoW style)
	const bool bHasTarget = HasCurrentTarget();
	const bool bShowTargetFrame = bHasBoss || bHasTarget;
	const ESlateVisibility TargetVisibility = bShowTargetFrame ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	if (TargetFrameBorder)
	{
		TargetFrameBorder->SetVisibility(TargetVisibility);
		TargetFrameBorder->SetBrushColor(bHasTarget ? TargetActiveBorderColor : TargetNoneBorderColor);
	}
	if (TargetNameText)
	{
		TargetNameText->SetVisibility(TargetVisibility);
		TargetNameText->SetText(GetCurrentTargetDisplayName());
		TargetNameText->SetColorAndOpacity(FSlateColor(bHasTarget ? FLinearColor(1.0f, 0.95f, 0.65f, 1.0f) : FLinearColor(0.65f, 0.65f, 0.70f, 0.85f)));
	}
	if (TargetHealthBar)
	{
		TargetHealthBar->SetVisibility(TargetVisibility);
		TargetHealthBar->SetPercent(bHasTarget ? GetCurrentTargetHealthPercent() : 0.0f);
		TargetHealthBar->SetFillColorAndOpacity(bHasTarget ? TargetHealthColor : FLinearColor(0.22f, 0.22f, 0.26f, 0.75f));
	}
	if (TargetHealthText)
	{
		TargetHealthText->SetVisibility(TargetVisibility);
		if (bHasTarget)
		{
			const float Pct = GetCurrentTargetHealthPercent() * 100.0f;
			TargetHealthText->SetText(FText::FromString(FString::Printf(TEXT("%.0f / %.0f  |  %.0f%%"), GetCurrentTargetHealth(), GetCurrentTargetMaxHealth(), Pct)));
		}
		else
		{
			TargetHealthText->SetText(FText::FromString(TEXT("No Target")));
		}
	}

	if (PlayerHealthBar)
	{
		PlayerHealthBar->SetPercent(GetPlayerHealthPercent());
	}
	if (PlayerHealthText)
	{
		const float Pct = GetPlayerHealthPercent() * 100.0f;
		PlayerHealthText->SetText(FText::FromString(FString::Printf(TEXT("%.0f / %.0f  |  %.0f%%"), GetPlayerCurrentHealth(), GetPlayerMaxHealth(), Pct)));
	}
	if (PlayerManaBar)
	{
		PlayerManaBar->SetPercent(GetPlayerManaPercent());
	}
	if (PlayerManaText)
	{
		PlayerManaText->SetText(FText::FromString(FString::Printf(TEXT("Mana  %.0f / %.0f"), GetPlayerCurrentMana(), GetPlayerMaxMana())));
	}

	if (DodgeRechargeBar)
	{
		const float BarPercent = (GetDodgeCharges() >= GetDodgeMaxCharges() && GetDodgeMaxCharges() > 0) ? 1.0f : GetDodgeRechargeProgress();
		DodgeRechargeBar->SetPercent(BarPercent);
	}
	if (DodgeStatusText)
	{
		DodgeStatusText->SetText(GetDodgeStatusText());
	}
	if (StrikeStatusText)
	{
		// Hide legacy single-ability Strike text when the WoW-style ActionBarBox is active so the bottom HUD stays clean.
		if (ActionBarBox && bShowActionBar)
		{
			StrikeStatusText->SetVisibility(ESlateVisibility::Collapsed);
		}
		else
		{
			StrikeStatusText->SetVisibility(ESlateVisibility::HitTestInvisible);
			StrikeStatusText->SetText(GetStrikeStatusText());
			StrikeStatusText->SetColorAndOpacity(FSlateColor(IsStrikeInsufficientMana() ? StrikeInsufficientManaColor : StrikeReadyColor));
		}
	}

	if (EncounterMessageText)
	{
		const FText Message = GetEncounterMessageText();
		const bool bHasMessage = !Message.IsEmpty();
		EncounterMessageText->SetVisibility(bHasMessage ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (bHasMessage)
		{
			EncounterMessageText->SetText(Message);
		}
	}

	if (InteractionPromptText)
	{
		const FText Prompt = GetInteractionPromptText();
		const bool bHasPrompt = !Prompt.IsEmpty();
		InteractionPromptText->SetVisibility(bHasPrompt ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (bHasPrompt)
		{
			InteractionPromptText->SetText(Prompt);
		}
	}

	RefreshActionBar();
	RefreshStatusContainer(PlayerBuffsBox, bShowPlayerBuffs, GetPlayerBuffs(), PlayerBuffBadges);
	RefreshStatusContainer(TargetDebuffsBox, bShowTargetDebuffs && bHasBoss, GetTargetDebuffs(), TargetDebuffBadges);
}
