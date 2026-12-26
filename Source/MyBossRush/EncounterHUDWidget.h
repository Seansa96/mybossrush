// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CombatStatusComponent.h"
#include "EncounterHUDWidget.generated.h"

class AMyBossRushGameMode;
class APawn;
class ATestEncounterBoss;
class UBorder;
class UHorizontalBox;
class UProgressBar;
class UTextBlock;
class UImage;
class UTexture2D;
class UHealthComponent;
class USoundBase;
class UAudioComponent;

USTRUCT(BlueprintType)
struct FActionBarSlotView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "HUD|ActionBar")
	int32 SlotIndex = 0;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|ActionBar")
	FText HotkeyLabel;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|ActionBar")
	FText AbilityName;
	UPROPERTY(BlueprintReadOnly, Category="HUD|ActionBar") TObjectPtr<UTexture2D> Icon;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|ActionBar")
	bool bHasAbility = false;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|ActionBar")
	bool bIsUsable = false;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|ActionBar")
	bool bIsOnCooldown = false;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|ActionBar")
	bool bIsProcced = false;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|ActionBar")
	bool bInterruptAlertActive = false;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|ActionBar")
	bool bInsufficientMana = false;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|ActionBar")
	float CooldownRemaining = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|ActionBar")
	float CooldownTotal = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|ActionBar")
	int32 ProcStacks = 0;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|ActionBar")
	int32 ProcRequired = 0;
};

USTRUCT(BlueprintType)
struct FDamageTextRegion
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat Text") bool bEnabled = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat Text") FVector2D Offset = FVector2D::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat Text", meta=(ClampMin="40", UIMin="40", UIMax="600")) FVector2D Size = FVector2D(180,160);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat Text") FLinearColor Color = FLinearColor(1.f,.79f,.2f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat Text") FSlateFontInfo Font;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat Text", meta=(ClampMin=".1", UIMin=".3", UIMax="3")) float Lifetime = 1.1f;
	FDamageTextRegion(bool bIncoming = false);
};

UCLASS(Blueprintable)
class MYBOSSRUSH_API UEncounterHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "HUD")
	void RefreshHUD();

	UFUNCTION(BlueprintCallable, Category = "HUD")
	void SetObservedActors(APawn* InPlayer, ATestEncounterBoss* InBoss);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="HUD|Combat Text") FDamageTextRegion DamageDealt;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="HUD|Combat Text") FDamageTextRegion DamageTaken = FDamageTextRegion(true);
	UPROPERTY(BlueprintReadOnly, Category="HUD|Combat Text", meta=(BindWidgetOptional)) TObjectPtr<class UCanvasPanel> CombatTextLayer;

	UFUNCTION(BlueprintPure, Category="HUD|Hit Feedback") float GetDamageFeedbackAlpha() const;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="HUD|Hit Feedback") bool bEnableDamageFeedback = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="HUD|Hit Feedback", meta=(ClampMin="0.01", UIMin="0.1", UIMax="1.0")) float DamageFeedbackDuration = .35f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="HUD|Hit Feedback", meta=(ClampMin="0.0", ClampMax="1.0", UIMin="0.0", UIMax="1.0")) float DamageFeedbackStrength = .65f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="HUD|Hit Feedback") FLinearColor DamageFeedbackColor = FLinearColor(1.f, .12f, .08f, 1.f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="HUD|Hit Feedback") FLinearColor ShieldHitFeedbackColor = FLinearColor(.2f, .7f, 1.f, 1.f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="HUD|Hit Feedback|Audio") TArray<TObjectPtr<USoundBase>> PlayerHurtSounds;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="HUD|Hit Feedback|Audio", meta=(ClampMin="0.0", ClampMax="2.0", UIMin="0.0", UIMax="1.0")) float PlayerHurtVolume = .35f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="HUD|Hit Feedback|Audio", meta=(ClampMin="0.0", UIMin="0.0", UIMax="2.0")) float PlayerHurtMinimumInterval = .5f;
	/** Optional UMG border: use a transparent, hit-test-invisible brush around the player frame. */
	UPROPERTY(BlueprintReadOnly, Category="HUD|Widgets", meta=(BindWidgetOptional)) TObjectPtr<UBorder> DamageFeedbackBorder;

	UFUNCTION(BlueprintPure, Category = "HUD|Boss")
	bool IsBossVisible() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Boss")
	FText GetBossDisplayName() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Boss")
	float GetBossCurrentHealth() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Boss")
	float GetBossMaxHealth() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Boss")
	float GetBossHealthPercent() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Boss")
	bool IsBossWindingUp() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Boss")
	bool IsBossCasting() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Boss")
	bool IsBossCastInterruptible() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Boss")
	FText GetBossCastName() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Boss")
	float GetBossWindupProgress() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Boss")
	float GetBossWindupPercent() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Boss")
	float GetBossWindupRemainingSeconds() const;

	// Current Target Unit Frame getters (tracks CombatTargetingComponent->GetCurrentTarget(): Sevarog, Runestone, or None)
	UFUNCTION(BlueprintPure, Category = "HUD|Target")
	bool HasCurrentTarget() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Target")
	AActor* GetCurrentTargetActor() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Target")
	FText GetCurrentTargetDisplayName() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Target")
	float GetCurrentTargetHealth() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Target")
	float GetCurrentTargetMaxHealth() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Target")
	float GetCurrentTargetHealthPercent() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Target")
	bool IsCurrentTargetCastingInterruptible() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Player")
	float GetPlayerCurrentHealth() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Player")
	float GetPlayerMaxHealth() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Player")
	float GetPlayerHealthPercent() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Player")
	float GetPlayerCurrentMana() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Player")
	float GetPlayerMaxMana() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Player")
	float GetPlayerManaPercent() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Combat")
	int32 GetDodgeCharges() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Combat")
	int32 GetDodgeMaxCharges() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Combat")
	float GetDodgeRechargeProgress() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Combat")
	bool IsPlayerDodging() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Combat")
	bool IsPlayerInvulnerable() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Combat")
	FText GetDodgeStatusText() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Combat")
	float GetStrikeCooldownRemaining() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Combat")
	bool IsStrikeInsufficientMana() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Combat")
	FText GetStrikeStatusText() const;

	// Player Cast/Channel Bar & Arcane Exergy getters (for UMG binding in WBP_EncounterHUD)
	UFUNCTION(BlueprintPure, Category = "HUD|Casting")
	bool IsPlayerCasting() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Casting")
	FText GetPlayerCastName() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Casting")
	float GetPlayerCastProgress() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Casting")
	float GetPlayerCastRemainingSeconds() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Mage")
	bool HasArcaneExergy() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Mage")
	int32 GetExergyStacks() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Mage")
	bool IsExergyInRecovery() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Mage")
	bool IsExergyInverted() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Mage")
	FText GetExergyStatusText() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Encounter")
	FText GetEncounterMessageText() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Encounter")
	FText GetInteractionPromptText() const;

	/** Player-customizable HUD data getters for Buffs, Target Debuffs/DoTs, and WoW Action Bar slots. */
	UFUNCTION(BlueprintPure, Category = "HUD|Customization")
	TArray<FActiveStatusView> GetPlayerBuffs() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Customization")
	TArray<FActiveStatusView> GetTargetDebuffs() const;

	UFUNCTION(BlueprintPure, Category = "HUD|Customization")
	TArray<FActionBarSlotView> GetActionBarSlots() const;

	// Editor & future Player UI Edit Mode customization knobs
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Customization")
	bool bShowActionBar = true;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="HUD|Style|ActionBar", meta=(ClampMin="40", UIMin="48", UIMax="96")) float ActionBarSlotSize = 64.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Customization")
	bool bShowPlayerBuffs = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Customization")
	bool bShowTargetDebuffs = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Style")
	bool bApplyStyleColorsOnConstruct = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Style")
	FLinearColor BossHealthColor = FLinearColor(0.65f, 0.08f, 0.12f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Style")
	FLinearColor BossWindupColor = FLinearColor(0.90f, 0.48f, 0.08f, 1.0f);

	/** Color of the cast bar when the boss/target is casting an INTERRUPTIBLE ability (Red by default; customize anytime in WBP_EncounterHUD). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Style|Interrupt")
	FLinearColor BossInterruptibleCastColor = FLinearColor(0.95f, 0.08f, 0.12f, 1.0f);

	/** Outer glow/border highlight color pulsing around the cast bar during an interruptible cast. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Style|Interrupt")
	FLinearColor BossInterruptibleBorderColor = FLinearColor(1.0f, 0.28f, 0.25f, 1.0f);

	/** Subtle border color around the cast bar for uninterruptible casts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Style|Interrupt")
	FLinearColor BossUninterruptibleBorderColor = FLinearColor(0.16f, 0.16f, 0.20f, 0.92f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Style")
	FLinearColor BossCataclysmCastColor = FLinearColor(0.45f, 0.06f, 0.72f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Style")
	FLinearColor BossShacklesCastColor = FLinearColor(0.46f, 0.28f, 0.62f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Style|Target")
	FLinearColor TargetHealthColor = FLinearColor(0.76f, 0.16f, 0.20f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Style|Target")
	FLinearColor TargetActiveBorderColor = FLinearColor(0.98f, 0.80f, 0.18f, 0.95f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Style|Target")
	FLinearColor TargetNoneBorderColor = FLinearColor(0.18f, 0.18f, 0.22f, 0.65f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Style")
	FLinearColor PlayerHealthColor = FLinearColor(0.08f, 0.50f, 0.22f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Style")
	FLinearColor PlayerManaColor = FLinearColor(0.05f, 0.35f, 0.75f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Style")
	FLinearColor DodgeRechargeColor = FLinearColor(0.85f, 0.72f, 0.20f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Style")
	FLinearColor StrikeReadyColor = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Style")
	FLinearColor StrikeInsufficientManaColor = FLinearColor::Yellow;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Style|ActionBar")
	FLinearColor ActionBarReadyColor = FLinearColor(0.14f, 0.22f, 0.30f, 0.92f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Style|ActionBar")
	FLinearColor ActionBarCooldownColor = FLinearColor(0.08f, 0.08f, 0.10f, 0.90f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Style|ActionBar")
	FLinearColor ActionBarProcHighlightColor = FLinearColor(0.82f, 0.62f, 0.12f, 0.96f);

	/** Action Bar highlight color for your Interrupt key when the target is casting an interruptible spell. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Style|ActionBar")
	FLinearColor ActionBarInterruptAlertColor = FLinearColor(0.92f, 0.10f, 0.14f, 0.98f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Style|ActionBar")
	FLinearColor ActionBarInsufficientManaColor = FLinearColor(0.12f, 0.20f, 0.45f, 0.92f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Style|ActionBar")
	FLinearColor ActionBarEmptyColor = FLinearColor(0.05f, 0.05f, 0.06f, 0.65f);

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Widgets", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> BossNameText;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Widgets", meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> BossHealthBar;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Widgets", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> BossHealthText;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Widgets", meta = (BindWidgetOptional))
	TObjectPtr<UBorder> BossCastAlertBorder;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Widgets", meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> BossWindupBar;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Widgets", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> BossWindupText;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Widgets", meta = (BindWidgetOptional))
	TObjectPtr<UBorder> TargetFrameBorder;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Widgets", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TargetNameText;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Widgets", meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> TargetHealthBar;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Widgets", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TargetHealthText;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Widgets", meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> PlayerHealthBar;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Widgets", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> PlayerHealthText;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Widgets", meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> PlayerManaBar;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Widgets", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> PlayerManaText;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Widgets", meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> DodgeRechargeBar;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Widgets", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> DodgeStatusText;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Widgets", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> StrikeStatusText;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Widgets", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> EncounterMessageText;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Widgets", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> InteractionPromptText;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Widgets", meta = (BindWidgetOptional))
	TObjectPtr<UHorizontalBox> ActionBarBox;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Widgets", meta = (BindWidgetOptional))
	TObjectPtr<UHorizontalBox> PlayerBuffsBox;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Widgets", meta = (BindWidgetOptional))
	TObjectPtr<UHorizontalBox> TargetDebuffsBox;

protected:
	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	struct FActionBarSlotWidgets
	{
		TObjectPtr<UBorder> Frame = nullptr;
		TObjectPtr<UTextBlock> Label = nullptr;
		TObjectPtr<UTextBlock> Hotkey = nullptr;
		TObjectPtr<UImage> Icon = nullptr;
		TObjectPtr<UTexture2D> LastIcon = nullptr;
		FString LastLabel;
		FLinearColor LastFrameColor = FLinearColor(-1.f, -1.f, -1.f, -1.f);
		FLinearColor LastLabelColor = FLinearColor(-1.f, -1.f, -1.f, -1.f);
		FLinearColor LastIconTint = FLinearColor(-1.f, -1.f, -1.f, -1.f);
		ESlateVisibility LastIconVisibility = ESlateVisibility::Visible;
		bool bInitialized = false;
	};

	struct FStatusBadgeWidgets
	{
		FName StatusId = NAME_None;
		TObjectPtr<UBorder> Frame = nullptr;
		TObjectPtr<UTextBlock> Label = nullptr;
		FString LastLabel;
	};

	FString CachedBossName;
	FString CachedBossHealth;
	FString CachedBossWindup;
	FString CachedTargetName;
	FString CachedTargetHealth;
	FString CachedPlayerHealth;
	FString CachedPlayerMana;
	FString CachedDodgeStatus;
	FString CachedStrikeStatus;
	FString CachedEncounterMessage;
	FString CachedInteractionPrompt;

	void ApplyStyleColors();
	void BindPlayerHealth();
	void ClearDamageFeedback();
	struct FDamageLine
	{
		TWeakObjectPtr<UTextBlock> Text;
		TWeakObjectPtr<AActor> Target;
		FVector Location;
		bool bIncoming;
		float Age;
	};
	TArray<FDamageLine> DamageLines;
	void ShowDamage(AActor* Target, FVector Location, float Amount);
	void UpdateDamageLines(const FGeometry& Geometry, float Delta);
	void RemoveDamageLine(int32 Index);
	virtual bool Initialize() override;
	UFUNCTION() void HandlePlayerDamage(UHealthComponent* Health, float HealthDamage, float ShieldDamage);
	UFUNCTION() void HandlePlayerHealthReset(UHealthComponent* Health);
	TWeakObjectPtr<UHealthComponent> FeedbackHealth;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> ActiveHurtAudio;
	UPROPERTY(Transient) TObjectPtr<USoundBase> LastHurtSound;
	double DamageFeedbackEndTime = -1.0;
	double NextHurtSoundTime = 0.0;
	bool bLastHitAbsorbed = false;
	FLinearColor RestingHealthBarColor = FLinearColor::White;
	bool bHasRestingHealthBarColor = false;
	FSlateColor RestingHealthTextColor;
	bool bHasRestingHealthTextColor = false;
	void RefreshActionBar();
	void RefreshStatusContainer(UHorizontalBox* Container, bool bVisible, const TArray<FActiveStatusView>& Views, TArray<FStatusBadgeWidgets>& Cache);
	const AMyBossRushGameMode* GetEncounterGameMode() const;
	APawn* GetObservedPlayer() const;
	const ATestEncounterBoss* GetObservedBoss() const;

	TArray<FActionBarSlotWidgets> ActionBarSlotWidgets;
	TArray<FStatusBadgeWidgets> PlayerBuffBadges;
	TArray<FStatusBadgeWidgets> TargetDebuffBadges;

	TWeakObjectPtr<APawn> ObservedPlayer;
	TWeakObjectPtr<ATestEncounterBoss> ObservedBoss;
};
