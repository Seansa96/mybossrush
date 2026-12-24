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

	UPROPERTY(BlueprintReadOnly, Category = "HUD|ActionBar")
	bool bHasAbility = false;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|ActionBar")
	bool bIsUsable = false;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|ActionBar")
	bool bIsOnCooldown = false;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|ActionBar")
	bool bIsProcced = false;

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

UCLASS(Blueprintable)
class MYBOSSRUSH_API UEncounterHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "HUD")
	void RefreshHUD();

	UFUNCTION(BlueprintCallable, Category = "HUD")
	void SetObservedActors(APawn* InPlayer, ATestEncounterBoss* InBoss);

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

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Customization")
	bool bShowPlayerBuffs = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Customization")
	bool bShowTargetDebuffs = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Style")
	bool bApplyStyleColorsOnConstruct = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Style")
	FLinearColor BossHealthColor = FLinearColor(0.65f, 0.08f, 0.12f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Style")
	FLinearColor BossWindupColor = FLinearColor(0.90f, 0.35f, 0.05f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Style")
	FLinearColor BossInterruptibleCastColor = FLinearColor(0.58f, 0.22f, 0.92f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Style")
	FLinearColor BossCataclysmCastColor = FLinearColor(0.45f, 0.06f, 0.72f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Style")
	FLinearColor BossShacklesCastColor = FLinearColor(0.75f, 0.14f, 0.65f, 1.0f);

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
	TObjectPtr<UProgressBar> BossWindupBar;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Widgets", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> BossWindupText;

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
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	struct FActionBarSlotWidgets
	{
		TObjectPtr<UBorder> Frame = nullptr;
		TObjectPtr<UTextBlock> Label = nullptr;
	};

	struct FStatusBadgeWidgets
	{
		FName StatusId = NAME_None;
		TObjectPtr<UBorder> Frame = nullptr;
		TObjectPtr<UTextBlock> Label = nullptr;
	};

	void ApplyStyleColors();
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
