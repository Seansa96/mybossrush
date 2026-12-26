// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GearItemDefinition.h"
#include "MyBossRushCharacter.h"
#include "AdventurerCharacter.generated.h"

class AEncounterVendorActor;
class UAutoAttackComponent;
class UAbilityComponent;
class UAbilityDefinition;
class UCombatStatsComponent;
class UCombatStatusComponent;
class UCombatTargetingComponent;
class UDodgeComponent;
class UEquipmentComponent;
class UEquipmentVisualComponent;
class UGearItemDefinition;
class UGoldComponent;
class UHealthComponent;
class UInventoryComponent;
class UResourceComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UWeaponDamageComponent;

UCLASS(config=Game)
class MYBOSSRUSH_API AAdventurerCharacter : public AMyBossRushCharacter
{
	GENERATED_BODY()

public:
	AAdventurerCharacter();
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	void UseStrike();
	void UseActionSlot(int32 SlotIndex);
	void Roll();
	void Retry();
	void ToggleInventoryMenu();
	void ToggleAbilityTreeMenu();
	void InteractNearby();
	void CloseAllMenus();

	UFUNCTION(BlueprintCallable, Category = "Combat|Targeting")
	bool CycleTarget();

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	bool EquipFromInventory(int32 InventorySlotIndex);

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	bool UnequipToInventory(EGearSlot GearSlot);

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	bool SellInventoryItem(int32 InventorySlotIndex, int32& OutGoldEarned, FString& OutReason);

	UFUNCTION(BlueprintPure, Category = "Inventory")
	bool CanSellGearNow() const;

	UFUNCTION(BlueprintPure, Category = "Vendor")
	AEncounterVendorActor* FindNearbyVendor() const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat|Weapon")
	TObjectPtr<UStaticMeshComponent> WeaponMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Weapon")
	TObjectPtr<UStaticMesh> SwordMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Weapon")
	FName WeaponAttachSocket = TEXT("hand_r");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Weapon")
	FVector SwordRelativeLocation = FVector(-7.5f, 2.5f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Weapon")
	FRotator SwordRelativeRotation = FRotator(-12.0f, 0.0f, 0.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Weapon")
	FVector SwordRelativeScale = FVector(0.85f, 0.85f, 0.85f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Abilities")
	TObjectPtr<UAbilityDefinition> AdventurerStrikeDefinition;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Abilities")
	TObjectPtr<UAbilityDefinition> AdventurerFlourishDefinition;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Gear")
	TObjectPtr<UGearItemDefinition> StartingWeapon;

	/** When true, the character automatically faces their active combat target (independent of camera-relative movement and dodge rolls). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Facing")
	bool bFaceTargetInCombat = true;

	/** Turn speed (deg/s) toward the current target. Set 0 for instant 1-frame snap. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Facing", meta = (ClampMin = "0.0", UIMin = "0.0", UIMax = "7200.0"))
	float TargetFacingTurnSpeed = 2400.0f;

	/** Maximum horizontal distance (cm) at which auto-facing tracks the current target. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Facing", meta = (ClampMin = "100.0", UIMin = "300.0", UIMax = "5000.0"))
	float TargetFacingMaxRange = 2500.0f;

	/** When false (e.g. pure spellcaster classes like Mage), auto-attacks remain disabled during combat. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	bool bUseAutoAttack = true;

protected:
	virtual void BeginPlay() override;
	virtual void InitializeClassLoadout();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UAutoAttackComponent> AutoAttackComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UAbilityComponent> AbilityComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UHealthComponent> HealthComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UResourceComponent> ResourceComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCombatTargetingComponent> TargetingComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UEquipmentComponent> EquipmentComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat|Visuals", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UEquipmentVisualComponent> EquipmentVisualComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UWeaponDamageComponent> WeaponDamageComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UDodgeComponent> DodgeComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Inventory", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UInventoryComponent> InventoryComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Inventory", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UGoldComponent> GoldComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCombatStatsComponent> CombatStatsComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Combat", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCombatStatusComponent> CombatStatusComponent;

private:
	void ApplySwordAttachment();
	bool ShouldFaceCurrentTarget(AActor*& OutTarget) const;
	void UpdateTargetFacing(float DeltaSeconds);
	void UseSlot0() { UseActionSlot(0); }
	void UseSlot1() { UseActionSlot(1); }
	void UseSlot2() { UseActionSlot(2); }
	void UseSlot3() { UseActionSlot(3); }
	void UseSlot4() { UseActionSlot(4); }
	void UseSlot5() { UseActionSlot(5); }
	void UseSlot6() { UseActionSlot(6); }
	void UseSlot7() { UseActionSlot(7); }
	void HandleCycleTargetInput() { CycleTarget(); }
};
