// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GearItemDefinition.h"
#include "EquipmentVisualComponent.generated.h"

class UEquipmentComponent;
class UGearAppearanceDefinition;
class USkeletalMeshComponent;
class UStaticMeshComponent;

/**
 * Attaches and swaps socket-based StaticMesh visuals on the owning character whenever UEquipmentComponent changes
 * (including equip, unequip, transmog override, and hide-slot toggles).
 */
UCLASS(ClassGroup=(Equipment), meta=(BlueprintSpawnableComponent))
class MYBOSSRUSH_API UEquipmentVisualComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UEquipmentVisualComponent();

	/** Master toggle for gear visual attachments. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equipment|Visuals")
	bool bEnableVisuals = true;

	/** Optional Editor-viewport preview appearances (rendered on BP_Adventurer before Play so you can inspect & tune offsets live). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equipment|Visuals|EditorPreview")
	TMap<EGearSlot, TObjectPtr<UGearAppearanceDefinition>> PreviewAppearances;

	/** Optional per-slot fine-tune transform applied on top of each attachment's relative offset/rotation/scale (e.g. per-character tuning). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Equipment|Visuals|Tuning")
	TMap<EGearSlot, FTransform> SlotTransformAdjustments;

	UFUNCTION(BlueprintCallable, Category = "Equipment|Visuals")
	void RefreshAllSlotVisuals();

	UFUNCTION(BlueprintCallable, Category = "Equipment|Visuals")
	void RefreshSlotVisual(EGearSlot Slot);

	UFUNCTION(BlueprintPure, Category = "Equipment|Visuals")
	TArray<UStaticMeshComponent*> GetSlotMeshComponents(EGearSlot Slot) const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleEquipmentChanged(UEquipmentComponent* InEquipmentComponent);

	USkeletalMeshComponent* ResolveTargetMesh() const;
	UEquipmentComponent* ResolveEquipmentComponent() const;
	UGearAppearanceDefinition* ResolveAppearanceForSlot(EGearSlot Slot) const;
	void ClearSlotMeshes(EGearSlot Slot);
	void ClearAllMeshes();
	void UpdateLegacyWeaponMeshVisibility();

	struct FSpawnedSlotMeshes
	{
		TArray<TObjectPtr<UStaticMeshComponent>> Components;
	};

	TMap<EGearSlot, FSpawnedSlotMeshes> ActiveSlotMeshes;
	TWeakObjectPtr<UEquipmentComponent> BoundEquipmentComponent;
};
