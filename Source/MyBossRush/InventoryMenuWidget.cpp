// Copyright Epic Games, Inc. All Rights Reserved.

#include "InventoryMenuWidget.h"
#include "AdventurerCharacter.h"
#include "CombatStatsComponent.h"
#include "EquipmentComponent.h"
#include "GearItemDefinition.h"
#include "GoldComponent.h"
#include "InventoryComponent.h"
#include "MenuActionProxy.h"
#include "MenuEntryWidget.h"
#include "WeaponDamageComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

namespace
{
FString GearSlotToString(EGearSlot Slot)
{
	switch (Slot)
	{
	case EGearSlot::Weapon: return TEXT("Weapon");
	case EGearSlot::Helmet: return TEXT("Helmet");
	case EGearSlot::Chest:  return TEXT("Chest");
	case EGearSlot::Boots:  return TEXT("Boots");
	case EGearSlot::Hands:  return TEXT("Hands");
	case EGearSlot::Legs:   return TEXT("Legs");
	default: return TEXT("Gear");
	}
}

}

void UInventoryMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (EquipButton) EquipButton->OnClicked.AddUniqueDynamic(this, &UInventoryMenuWidget::HandleEquipClicked);
	if (SellButton) SellButton->OnClicked.AddUniqueDynamic(this, &UInventoryMenuWidget::HandleSellClicked);
	if (DeleteButton) DeleteButton->OnClicked.AddUniqueDynamic(this, &UInventoryMenuWidget::HandleDeleteClicked);
	if (CloseButton) CloseButton->OnClicked.AddUniqueDynamic(this, &UInventoryMenuWidget::HandleCloseClicked);

	RefreshInventory();
}

void UInventoryMenuWidget::SetObservedCharacter(AAdventurerCharacter* InCharacter)
{
	ObservedCharacter = InCharacter;
}

AAdventurerCharacter* UInventoryMenuWidget::GetObservedCharacter() const
{
	if (ObservedCharacter.IsValid()) return ObservedCharacter.Get();
	return Cast<AAdventurerCharacter>(GetOwningPlayerPawn());
}

void UInventoryMenuWidget::RefreshInventory()
{
	AAdventurerCharacter* Character = GetObservedCharacter();
	if (!Character || !WidgetTree) return;

	ActionProxies.Reset();

	const UGoldComponent* Gold = Character->FindComponentByClass<UGoldComponent>();
	const UInventoryComponent* Inventory = Character->FindComponentByClass<UInventoryComponent>();
	const UEquipmentComponent* Equipment = Character->FindComponentByClass<UEquipmentComponent>();
	const UCombatStatsComponent* Stats = Character->FindComponentByClass<UCombatStatsComponent>();
	const UWeaponDamageComponent* WeaponDmg = Character->FindComponentByClass<UWeaponDamageComponent>();

	if (GoldText && Gold)
	{
		GoldText->SetText(FText::FromString(FString::Printf(TEXT("Gold: %dg"), Gold->CurrentGold)));
	}

	if (StatsText)
	{
		const float MaxHP = Stats ? Stats->GetEffectiveMaxHealth() : 100.0f;
		const float Armor = Stats ? Stats->GetTotalArmor() : 0.0f;
		const float AtkSpdPct = Stats ? Stats->GetBonusAttackSpeedPercent() : 0.0f;
		const float MinDmg = WeaponDmg ? WeaponDmg->GetWeaponMinDamage() : 0.0f;
		const float MaxDmg = WeaponDmg ? WeaponDmg->GetWeaponMaxDamage() : 0.0f;
		StatsText->SetText(FText::FromString(FString::Printf(
			TEXT("Max HP: %.0f  |  Weapon: %.0f-%.0f  |  Attack Speed: +%.0f%%  |  Armor: %.0f"),
			MaxHP, MinDmg, MaxDmg, AtkSpdPct, Armor)));
	}

	if (EquippedSlotsBox && Equipment)
	{
		EquippedSlotsBox->ClearChildren();
		const EGearSlot Slots[] = { EGearSlot::Weapon, EGearSlot::Helmet, EGearSlot::Chest, EGearSlot::Boots, EGearSlot::Hands, EGearSlot::Legs };
		for (int32 i = 0; i < UE_ARRAY_COUNT(Slots); ++i)
		{
			const EGearSlot GearSlot = Slots[i];
			const UGearItemDefinition* Equipped = Equipment->GetEquippedItem(GearSlot);
			UMenuEntryWidget* Btn = WidgetTree->ConstructWidget<UMenuEntryWidget>(EntryWidgetClass ? EntryWidgetClass.Get() : UMenuEntryWidget::StaticClass());
			Btn->RowWidth = EquipmentRowSize.X; Btn->RowHeight = EquipmentRowSize.Y; Btn->IconSize = EquipmentIconSize; Btn->ContentPadding = 5.f;
			Btn->Configure(Equipped ? Equipped->DisplayName : FText::FromString(TEXT("Empty")), FText::FromString(GearSlotToString(GearSlot)),
				Equipped ? Equipped->Icon.Get() : nullptr, UMenuEntryWidget::GearTooltip(Equipped));
			if (!Equipped && Btn->ActionButton) Btn->ActionButton->SetIsEnabled(false);

			UMenuActionProxy* Proxy = NewObject<UMenuActionProxy>(this);
			Proxy->ActionTag = TEXT("Unequip");
			Proxy->Index = static_cast<int32>(GearSlot);
			Proxy->OnTriggered.BindUObject(this, &UInventoryMenuWidget::HandleProxyAction);
			ActionProxies.Add(Proxy);
			Btn->OnActivated.AddDynamic(Proxy, &UMenuActionProxy::HandleClicked);

			if (UVerticalBoxSlot* BoxSlot = EquippedSlotsBox->AddChildToVerticalBox(Btn))
			{
				BoxSlot->SetPadding(FMargin(0.0f, 2.0f));
			}
		}
	}

	if (InventoryGrid && Inventory)
	{
		InventoryGrid->ClearChildren();
		InventoryGrid->SetSlotPadding(FMargin(SlotPadding));
		InventoryGrid->SetMinDesiredSlotWidth(SlotSize);
		InventoryGrid->SetMinDesiredSlotHeight(SlotSize);
		const int32 MaxSize = Inventory->GetMaxInventorySize();
		const int32 Columns = FMath::Clamp(InventoryColumns, 1, 10);
		for (int32 i = 0; i < MaxSize; ++i)
		{
			const UGearItemDefinition* Item = Inventory->GetItemAtIndex(i);
			UMenuEntryWidget* SlotBtn = WidgetTree->ConstructWidget<UMenuEntryWidget>(EntryWidgetClass ? EntryWidgetClass.Get() : UMenuEntryWidget::StaticClass());
			SlotBtn->RowWidth = SlotSize; SlotBtn->RowHeight = SlotSize; SlotBtn->IconSize = FMath::Max(24.f, SlotSize - 12.f); SlotBtn->ContentPadding = 5.f;
			SlotBtn->Configure(Item ? Item->DisplayName : FText::GetEmpty(), FText::GetEmpty(), Item ? Item->Icon.Get() : nullptr,
				UMenuEntryWidget::GearTooltip(Item), true, i == SelectedSlotIndex);

			UMenuActionProxy* Proxy = NewObject<UMenuActionProxy>(this);
			Proxy->ActionTag = TEXT("SelectSlot");
			Proxy->Index = i;
			Proxy->OnTriggered.BindUObject(this, &UInventoryMenuWidget::HandleProxyAction);
			ActionProxies.Add(Proxy);
			SlotBtn->OnActivated.AddDynamic(Proxy, &UMenuActionProxy::HandleClicked);

			if (UUniformGridSlot* GridSlot = InventoryGrid->AddChildToUniformGrid(SlotBtn, i / Columns, i % Columns))
			{
				GridSlot->SetHorizontalAlignment(HAlign_Fill);
				GridSlot->SetVerticalAlignment(VAlign_Fill);
			}
		}
	}

	const UGearItemDefinition* SelectedItem = (Inventory && Inventory->IsValidIndex(SelectedSlotIndex))
		? Inventory->GetItemAtIndex(SelectedSlotIndex)
		: nullptr;

	if (SelectedItemNameText)
	{
		SelectedItemNameText->SetText(SelectedItem ? SelectedItem->DisplayName : FText::GetEmpty());
	}
	if (SelectedItemDetailsText)
	{
		SelectedItemDetailsText->SetText(FText::GetEmpty());
	}
	if (EquipButton) EquipButton->SetIsEnabled(SelectedItem != nullptr);
	if (SellButton) SellButton->SetIsEnabled(SelectedItem != nullptr && Character->CanSellGearNow());
	if (DeleteButton) DeleteButton->SetIsEnabled(SelectedItem != nullptr);
	if (StatusText) StatusText->SetText(FText::FromString(LastStatusMessage));
}

void UInventoryMenuWidget::HandleProxyAction(FName ActionTag, int32 Index)
{
	AAdventurerCharacter* Character = GetObservedCharacter();
	if (!Character) return;

	if (ActionTag == TEXT("SelectSlot"))
	{
		SelectedSlotIndex = Index;
		LastStatusMessage.Empty();
	}
	else if (ActionTag == TEXT("Unequip"))
	{
		const EGearSlot GearSlot = static_cast<EGearSlot>(Index);
		LastStatusMessage = Character->UnequipToInventory(GearSlot)
			? FString::Printf(TEXT("Unequipped %s"), *GearSlotToString(GearSlot))
			: TEXT("Inventory full - could not unequip");
	}
	RefreshInventory();
}

void UInventoryMenuWidget::HandleEquipClicked()
{
	AAdventurerCharacter* Character = GetObservedCharacter();
	if (!Character || SelectedSlotIndex == INDEX_NONE) return;
	LastStatusMessage = Character->EquipFromInventory(SelectedSlotIndex) ? TEXT("Equipped item") : TEXT("Cannot equip selected slot");
	RefreshInventory();
}

void UInventoryMenuWidget::HandleSellClicked()
{
	AAdventurerCharacter* Character = GetObservedCharacter();
	if (!Character || SelectedSlotIndex == INDEX_NONE) return;
	int32 Earned = 0;
	FString Reason;
	Character->SellInventoryItem(SelectedSlotIndex, Earned, Reason);
	LastStatusMessage = Reason;
	RefreshInventory();
}

void UInventoryMenuWidget::HandleDeleteClicked()
{
	AAdventurerCharacter* Character = GetObservedCharacter();
	if (!Character || SelectedSlotIndex == INDEX_NONE) return;
	if (UInventoryComponent* Inv = Character->FindComponentByClass<UInventoryComponent>())
	{
		LastStatusMessage = Inv->DeleteItemAtIndex(SelectedSlotIndex) ? TEXT("Deleted item") : TEXT("Slot already empty");
	}
	RefreshInventory();
}

void UInventoryMenuWidget::HandleCloseClicked()
{
	if (AAdventurerCharacter* Character = GetObservedCharacter())
	{
		Character->CloseAllMenus();
	}
}
