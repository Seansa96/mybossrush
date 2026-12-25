// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GearItemDefinition.h"
#include "EquipmentComponent.generated.h"

class UEquipmentComponent;
class UGearAppearanceDefinition;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FEquipmentChangedSignature, UEquipmentComponent*, EquipmentComponent);

UCLASS(ClassGroup=(Equipment), meta=(BlueprintSpawnableComponent))
class MYBOSSRUSH_API UEquipmentComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UEquipmentComponent();

	UPROPERTY(BlueprintAssignable, Category = "Equipment")
	FEquipmentChangedSignature OnEquipmentChanged;

	UFUNCTION(BlueprintCallable, Category = "Equipment")
	UGearItemDefinition* EquipItem(UGearItemDefinition* ItemDefinition);

	UFUNCTION(BlueprintCallable, Category = "Equipment")
	UGearItemDefinition* EquipItemToSlot(UGearItemDefinition* ItemDefinition, EGearSlot Slot);

	UFUNCTION(BlueprintCallable, Category = "Equipment")
	UGearItemDefinition* UnequipSlot(EGearSlot Slot);

	UFUNCTION(BlueprintPure, Category = "Equipment")
	UGearItemDefinition* GetEquippedItem(EGearSlot Slot) const;

	UFUNCTION(BlueprintPure, Category = "Equipment")
	bool IsSlotOccupied(EGearSlot Slot) const;

	UFUNCTION(BlueprintPure, Category = "Equipment")
	bool CanEquipItem(UGearItemDefinition* ItemDefinition) const;

	/** Sets a cosmetic transmog appearance override for a slot (must match Slot). Only displays while an item is equipped in that slot. */
	UFUNCTION(BlueprintCallable, Category = "Equipment|Transmog")
	bool SetTransmogOverride(EGearSlot Slot, UGearAppearanceDefinition* Appearance);

	/** Removes any transmog override on Slot so it falls back to the equipped item's own Appearance. */
	UFUNCTION(BlueprintCallable, Category = "Equipment|Transmog")
	void ClearTransmogOverride(EGearSlot Slot);

	UFUNCTION(BlueprintPure, Category = "Equipment|Transmog")
	UGearAppearanceDefinition* GetTransmogOverride(EGearSlot Slot) const;

	/** Hides or shows visuals for a specific slot (e.g. Hide Helmet) without affecting item stats. */
	UFUNCTION(BlueprintCallable, Category = "Equipment|Transmog")
	void SetSlotVisualHidden(EGearSlot Slot, bool bHidden);

	UFUNCTION(BlueprintPure, Category = "Equipment|Transmog")
	bool IsSlotVisualHidden(EGearSlot Slot) const;

	/** Resolves the active visual appearance for Slot: null if empty or hidden, else TransmogOverride, else EquippedItem->Appearance. */
	UFUNCTION(BlueprintPure, Category = "Equipment|Transmog")
	UGearAppearanceDefinition* GetEffectiveAppearance(EGearSlot Slot) const;

	/** Optional per-slot cosmetic transmog overrides (editable in Editor for rapid feel-testing). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equipment|Transmog")
	TMap<EGearSlot, TObjectPtr<UGearAppearanceDefinition>> TransmogOverrides;

	/** Slots whose 3D visuals are hidden (e.g. Hide Helmet) while keeping equipped stats active. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equipment|Transmog")
	TSet<EGearSlot> HiddenVisualSlots;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Equipment", meta = (AllowPrivateAccess = "true"))
	TMap<EGearSlot, TObjectPtr<UGearItemDefinition>> EquippedItems;

	void InitializeEquipmentSlots();
	bool IsKnownSlot(EGearSlot Slot) const;
};
