// Copyright Epic Games, Inc. All Rights Reserved.

#include "InventoryMenuWidget.h"
#include "AdventurerCharacter.h"
#include "CombatStatsComponent.h"
#include "EquipmentComponent.h"
#include "GearItemDefinition.h"
#include "GoldComponent.h"
#include "InventoryComponent.h"
#include "MenuActionProxy.h"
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

FString FormatGearSummary(const UGearItemDefinition* Item)
{
	if (!Item) return TEXT("Empty");
	TArray<FString> Parts;
	Parts.Add(FString::Printf(TEXT("Slot: %s"), *GearSlotToString(Item->GearSlot)));
	if (Item->WeaponDamageRange.MaxDamage > 0.0f)
	{
		Parts.Add(FString::Printf(TEXT("Weapon Damage: %.0f - %.0f"), Item->WeaponDamageRange.MinDamage, Item->WeaponDamageRange.MaxDamage));
	}
	for (const FGearStatModifier& Mod : Item->StatModifiers)
	{
		const UEnum* StatEnum = StaticEnum<EGearStat>();
		const FString StatName = StatEnum ? StatEnum->GetNameStringByValue(static_cast<int64>(Mod.Stat)) : TEXT("Stat");
		Parts.Add(FString::Printf(TEXT("+%.0f %s"), Mod.Value, *StatName));
	}
	Parts.Add(FString::Printf(TEXT("Sell Value: %dg"), Item->SellValue));
	return FString::Join(Parts, TEXT("\n"));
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
			UButton* Btn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
			UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			const FString ItemLabel = Equipped ? FString::Printf(TEXT("%s: %s [Click Unequip]"), *GearSlotToString(GearSlot), *Equipped->DisplayName.ToString())
				: FString::Printf(TEXT("%s: (Empty)"), *GearSlotToString(GearSlot));
			Label->SetText(FText::FromString(ItemLabel));
			FSlateFontInfo Font = Label->GetFont();
			Font.Size = 11;
			Label->SetFont(Font);
			Btn->AddChild(Label);
			Btn->SetIsEnabled(Equipped != nullptr);

			UMenuActionProxy* Proxy = NewObject<UMenuActionProxy>(this);
			Proxy->ActionTag = TEXT("Unequip");
			Proxy->Index = static_cast<int32>(GearSlot);
			Proxy->OnTriggered.BindUObject(this, &UInventoryMenuWidget::HandleProxyAction);
			ActionProxies.Add(Proxy);
			Btn->OnClicked.AddDynamic(Proxy, &UMenuActionProxy::HandleClicked);

			if (UVerticalBoxSlot* BoxSlot = EquippedSlotsBox->AddChildToVerticalBox(Btn))
			{
				BoxSlot->SetPadding(FMargin(0.0f, 2.0f));
			}
		}
	}

	if (InventoryGrid && Inventory)
	{
		InventoryGrid->ClearChildren();
		const int32 MaxSize = Inventory->GetMaxInventorySize();
		constexpr int32 Columns = 6;
		for (int32 i = 0; i < MaxSize; ++i)
		{
			const UGearItemDefinition* Item = Inventory->GetItemAtIndex(i);
			UButton* SlotBtn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
			UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			const FString Caption = Item ? Item->DisplayName.ToString() : FString::Printf(TEXT("[%d]"), i + 1);
			Label->SetText(FText::FromString(Caption));
			FSlateFontInfo Font = Label->GetFont();
			Font.Size = 10;
			Label->SetFont(Font);
			SlotBtn->AddChild(Label);
			SlotBtn->SetBackgroundColor(i == SelectedSlotIndex
				? FLinearColor(0.85f, 0.65f, 0.15f, 1.0f)
				: (Item ? FLinearColor(0.22f, 0.30f, 0.42f, 1.0f) : FLinearColor(0.10f, 0.10f, 0.12f, 0.85f)));

			UMenuActionProxy* Proxy = NewObject<UMenuActionProxy>(this);
			Proxy->ActionTag = TEXT("SelectSlot");
			Proxy->Index = i;
			Proxy->OnTriggered.BindUObject(this, &UInventoryMenuWidget::HandleProxyAction);
			ActionProxies.Add(Proxy);
			SlotBtn->OnClicked.AddDynamic(Proxy, &UMenuActionProxy::HandleClicked);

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
		SelectedItemNameText->SetText(SelectedItem ? SelectedItem->DisplayName : FText::FromString(TEXT("Select an inventory slot")));
	}
	if (SelectedItemDetailsText)
	{
		SelectedItemDetailsText->SetText(FText::FromString(SelectedItem ? FormatGearSummary(SelectedItem) : TEXT("Click an item slot to inspect, equip, sell, or delete.")));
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
