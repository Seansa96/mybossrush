// Copyright Epic Games, Inc. All Rights Reserved.

#include "EquipmentVisualComponent.h"

#include "AdventurerCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EquipmentComponent.h"
#include "GameFramework/Character.h"
#include "GearAppearanceDefinition.h"
#include "Materials/MaterialInterface.h"

namespace
{
constexpr EGearSlot AllGearSlots[] = {
	EGearSlot::Weapon,
	EGearSlot::Helmet,
	EGearSlot::Chest,
	EGearSlot::Boots,
	EGearSlot::Hands,
	EGearSlot::Legs
};
}

UEquipmentVisualComponent::UEquipmentVisualComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UEquipmentVisualComponent::BeginPlay()
{
	Super::BeginPlay();

	if (UEquipmentComponent* EquipComp = ResolveEquipmentComponent())
	{
		BoundEquipmentComponent = EquipComp;
		EquipComp->OnEquipmentChanged.AddUniqueDynamic(this, &UEquipmentVisualComponent::HandleEquipmentChanged);
	}

	RefreshAllSlotVisuals();
}

void UEquipmentVisualComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (BoundEquipmentComponent.IsValid())
	{
		BoundEquipmentComponent->OnEquipmentChanged.RemoveDynamic(this, &UEquipmentVisualComponent::HandleEquipmentChanged);
	}
	BoundEquipmentComponent.Reset();
	ClearAllMeshes();
	Super::EndPlay(EndPlayReason);
}

void UEquipmentVisualComponent::HandleEquipmentChanged(UEquipmentComponent* InEquipmentComponent)
{
	RefreshAllSlotVisuals();
}

USkeletalMeshComponent* UEquipmentVisualComponent::ResolveTargetMesh() const
{
	if (const ACharacter* OwnerChar = Cast<ACharacter>(GetOwner()))
	{
		return OwnerChar->GetMesh();
	}
	return GetOwner() ? GetOwner()->FindComponentByClass<USkeletalMeshComponent>() : nullptr;
}

UEquipmentComponent* UEquipmentVisualComponent::ResolveEquipmentComponent() const
{
	if (BoundEquipmentComponent.IsValid())
	{
		return BoundEquipmentComponent.Get();
	}
	return GetOwner() ? GetOwner()->FindComponentByClass<UEquipmentComponent>() : nullptr;
}

UGearAppearanceDefinition* UEquipmentVisualComponent::ResolveAppearanceForSlot(EGearSlot Slot) const
{
	const UWorld* World = GetWorld();
	const bool bIsGameWorld = World && World->IsGameWorld();

	if (bIsGameWorld)
	{
		if (const UEquipmentComponent* EquipComp = ResolveEquipmentComponent())
		{
			return EquipComp->GetEffectiveAppearance(Slot);
		}
		return nullptr;
	}

	// Editor viewport preview (non-game world)
	if (const TObjectPtr<UGearAppearanceDefinition>* Preview = PreviewAppearances.Find(Slot))
	{
		return Preview->Get();
	}
	return nullptr;
}

void UEquipmentVisualComponent::ClearSlotMeshes(EGearSlot Slot)
{
	if (FSpawnedSlotMeshes* Found = ActiveSlotMeshes.Find(Slot))
	{
		for (TObjectPtr<UStaticMeshComponent>& MeshComp : Found->Components)
		{
			if (IsValid(MeshComp))
			{
				MeshComp->DestroyComponent();
			}
		}
		Found->Components.Reset();
	}
}

void UEquipmentVisualComponent::ClearAllMeshes()
{
	for (EGearSlot Slot : AllGearSlots)
	{
		ClearSlotMeshes(Slot);
	}
	ActiveSlotMeshes.Reset();
}

void UEquipmentVisualComponent::UpdateLegacyWeaponMeshVisibility()
{
	AAdventurerCharacter* Adv = Cast<AAdventurerCharacter>(GetOwner());
	if (!Adv || !Adv->WeaponMesh)
	{
		return;
	}

	const UWorld* World = GetWorld();
	const bool bIsGameWorld = World && World->IsGameWorld();

	if (!bEnableVisuals)
	{
		Adv->WeaponMesh->SetVisibility(false, true);
		return;
	}

	if (!bIsGameWorld)
	{
		// In Editor viewport, hide legacy SwordMesh only if PreviewAppearances explicitly previews a Weapon.
		const bool bHasPreviewWeapon = PreviewAppearances.Contains(EGearSlot::Weapon) && PreviewAppearances[EGearSlot::Weapon] != nullptr;
		Adv->WeaponMesh->SetVisibility(!bHasPreviewWeapon, true);
		return;
	}

	// During gameplay: if a weapon is equipped AND has no Appearance AND isn't hidden, fall back to legacy WeaponMesh;
	// otherwise UEquipmentVisualComponent owns Weapon visuals completely (including hiding when unequipped/hidden).
	bool bShowLegacyFallback = false;
	if (const UEquipmentComponent* EquipComp = ResolveEquipmentComponent())
	{
		const UGearItemDefinition* EquippedWeapon = EquipComp->GetEquippedItem(EGearSlot::Weapon);
		const bool bHasEffectiveAppearance = EquipComp->GetEffectiveAppearance(EGearSlot::Weapon) != nullptr;
		const bool bHidden = EquipComp->IsSlotVisualHidden(EGearSlot::Weapon);
		bShowLegacyFallback = (EquippedWeapon != nullptr) && !bHasEffectiveAppearance && !bHidden;
	}
	Adv->WeaponMesh->SetVisibility(bShowLegacyFallback, true);
}

void UEquipmentVisualComponent::RefreshAllSlotVisuals()
{
	for (EGearSlot Slot : AllGearSlots)
	{
		RefreshSlotVisual(Slot);
	}
	UpdateLegacyWeaponMeshVisibility();
}

void UEquipmentVisualComponent::RefreshSlotVisual(EGearSlot Slot)
{
	ClearSlotMeshes(Slot);

	if (!bEnableVisuals)
	{
		if (Slot == EGearSlot::Weapon)
		{
			UpdateLegacyWeaponMeshVisibility();
		}
		return;
	}

	AActor* Owner = GetOwner();
	USkeletalMeshComponent* TargetMesh = ResolveTargetMesh();
	UGearAppearanceDefinition* Appearance = ResolveAppearanceForSlot(Slot);
	if (!Owner || !TargetMesh || !Appearance)
	{
		if (Slot == EGearSlot::Weapon)
		{
			UpdateLegacyWeaponMeshVisibility();
		}
		return;
	}

	const FTransform* SlotAdjust = SlotTransformAdjustments.Find(Slot);
	FSpawnedSlotMeshes& Bucket = ActiveSlotMeshes.FindOrAdd(Slot);

	for (int32 Index = 0; Index < Appearance->Attachments.Num(); ++Index)
	{
		const FGearMeshAttachment& Att = Appearance->Attachments[Index];
		if (!Att.Mesh)
		{
			continue;
		}

		UStaticMeshComponent* MeshComp = NewObject<UStaticMeshComponent>(Owner);
		if (!MeshComp)
		{
			continue;
		}

		MeshComp->SetStaticMesh(Att.Mesh);
		MeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		MeshComp->SetGenerateOverlapEvents(false);
		MeshComp->CastShadow = Att.bCastShadow;

		for (int32 MatIdx = 0; MatIdx < Att.MaterialOverrides.Num(); ++MatIdx)
		{
			if (Att.MaterialOverrides[MatIdx])
			{
				MeshComp->SetMaterial(MatIdx, Att.MaterialOverrides[MatIdx]);
			}
		}

		MeshComp->RegisterComponent();
		MeshComp->AttachToComponent(TargetMesh, FAttachmentTransformRules::KeepRelativeTransform, Att.AttachSocket);

		FVector FinalLoc = Att.RelativeLocation;
		FRotator FinalRot = Att.RelativeRotation;
		FVector FinalScale = Att.RelativeScale;
		if (SlotAdjust)
		{
			FinalLoc += SlotAdjust->GetLocation();
			FinalRot = (SlotAdjust->GetRotation() * FinalRot.Quaternion()).Rotator();
			FinalScale *= SlotAdjust->GetScale3D();
		}

		MeshComp->SetRelativeLocation(FinalLoc);
		MeshComp->SetRelativeRotation(FinalRot);
		MeshComp->SetRelativeScale3D(FinalScale);

		Bucket.Components.Add(MeshComp);
	}

	if (Slot == EGearSlot::Weapon)
	{
		UpdateLegacyWeaponMeshVisibility();
	}
}

TArray<UStaticMeshComponent*> UEquipmentVisualComponent::GetSlotMeshComponents(EGearSlot Slot) const
{
	TArray<UStaticMeshComponent*> Result;
	if (const FSpawnedSlotMeshes* Found = ActiveSlotMeshes.Find(Slot))
	{
		for (const TObjectPtr<UStaticMeshComponent>& Comp : Found->Components)
		{
			if (IsValid(Comp))
			{
				Result.Add(Comp.Get());
			}
		}
	}
	return Result;
}
