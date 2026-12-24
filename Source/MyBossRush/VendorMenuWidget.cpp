// Copyright Epic Games, Inc. All Rights Reserved.

#include "VendorMenuWidget.h"
#include "AbilityComponent.h"
#include "AbilityDefinition.h"
#include "AdventurerCharacter.h"
#include "EncounterVendorActor.h"
#include "GearItemDefinition.h"
#include "GoldComponent.h"
#include "InventoryComponent.h"
#include "MenuActionProxy.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"

void UVendorMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (CloseButton) CloseButton->OnClicked.AddUniqueDynamic(this, &UVendorMenuWidget::HandleCloseClicked);
	RefreshVendor();
}

void UVendorMenuWidget::SetVendor(AEncounterVendorActor* InVendor)
{
	ActiveVendor = InVendor;
	LastStatusMessage.Empty();
	RefreshVendor();
}

void UVendorMenuWidget::SetObservedCharacter(AAdventurerCharacter* InCharacter)
{
	ObservedCharacter = InCharacter;
}

AAdventurerCharacter* UVendorMenuWidget::GetObservedCharacter() const
{
	if (ObservedCharacter.IsValid()) return ObservedCharacter.Get();
	return Cast<AAdventurerCharacter>(GetOwningPlayerPawn());
}

void UVendorMenuWidget::RefreshVendor()
{
	AAdventurerCharacter* Character = GetObservedCharacter();
	AEncounterVendorActor* Vendor = ActiveVendor.Get();
	if (!Character || !WidgetTree) return;

	ActionProxies.Reset();

	const UGoldComponent* Gold = Character->FindComponentByClass<UGoldComponent>();
	const UAbilityComponent* Abilities = Character->FindComponentByClass<UAbilityComponent>();
	const UInventoryComponent* Inventory = Character->FindComponentByClass<UInventoryComponent>();

	if (VendorTitleText)
	{
		VendorTitleText->SetText(Vendor ? Vendor->VendorName : FText::FromString(TEXT("Vendor")));
	}
	if (GoldText && Gold)
	{
		GoldText->SetText(FText::FromString(FString::Printf(TEXT("Your Gold: %dg"), Gold->CurrentGold)));
	}
	if (StatusText)
	{
		StatusText->SetText(FText::FromString(LastStatusMessage));
	}

	if (AbilityOffersBox)
	{
		AbilityOffersBox->ClearChildren();
		if (Vendor)
		{
			for (int32 i = 0; i < Vendor->AbilityOffers.Num(); ++i)
			{
				const FVendorAbilityOffer& Offer = Vendor->AbilityOffers[i];
				if (!Offer.Ability) continue;
				const bool bKnown = Abilities && Abilities->IsAbilityKnown(Offer.Ability);
				UButton* Btn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
				UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
				const FString StatusTag = bKnown ? TEXT("[UNLOCKED]") : FString::Printf(TEXT("[%dg - Click to Unlock]"), Offer.GoldCost);
				Label->SetText(FText::FromString(FString::Printf(TEXT("Tier %d | %s  %s\n%s"),
					Offer.Ability->ProgressionTier,
					*Offer.Ability->DisplayName.ToString(),
					*StatusTag,
					*Offer.Ability->Description.ToString())));
				FSlateFontInfo Font = Label->GetFont();
				Font.Size = 11;
				Label->SetFont(Font);
				Btn->AddChild(Label);
				Btn->SetIsEnabled(!bKnown);
				Btn->SetBackgroundColor(bKnown ? FLinearColor(0.12f, 0.30f, 0.16f, 0.85f) : FLinearColor(0.18f, 0.24f, 0.36f, 1.0f));

				UMenuActionProxy* Proxy = NewObject<UMenuActionProxy>(this);
				Proxy->ActionTag = TEXT("BuyAbility");
				Proxy->Index = i;
				Proxy->OnTriggered.BindUObject(this, &UVendorMenuWidget::HandleProxyAction);
				ActionProxies.Add(Proxy);
				Btn->OnClicked.AddDynamic(Proxy, &UMenuActionProxy::HandleClicked);
				AbilityOffersBox->AddChild(Btn);
			}
		}
	}

	if (GearOffersBox)
	{
		GearOffersBox->ClearChildren();
		if (Vendor)
		{
			for (int32 i = 0; i < Vendor->GearOffers.Num(); ++i)
			{
				const FVendorGearOffer& Offer = Vendor->GearOffers[i];
				if (!Offer.Item) continue;
				UButton* Btn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
				UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
				const bool bCanAfford = Offer.GoldCost == 0 || (Gold && Gold->CanAfford(Offer.GoldCost));
				Label->SetText(FText::FromString(FString::Printf(TEXT("%s  [%dg]\n%s"),
					*Offer.Item->DisplayName.ToString(),
					Offer.GoldCost,
					*Offer.Item->Description.ToString())));
				FSlateFontInfo Font = Label->GetFont();
				Font.Size = 11;
				Label->SetFont(Font);
				Btn->AddChild(Label);
				Btn->SetIsEnabled(bCanAfford && (!Inventory || !Inventory->IsFull()));
				Btn->SetBackgroundColor(bCanAfford ? FLinearColor(0.22f, 0.28f, 0.20f, 1.0f) : FLinearColor(0.25f, 0.14f, 0.14f, 0.85f));

				UMenuActionProxy* Proxy = NewObject<UMenuActionProxy>(this);
				Proxy->ActionTag = TEXT("BuyGear");
				Proxy->Index = i;
				Proxy->OnTriggered.BindUObject(this, &UVendorMenuWidget::HandleProxyAction);
				ActionProxies.Add(Proxy);
				Btn->OnClicked.AddDynamic(Proxy, &UMenuActionProxy::HandleClicked);
				GearOffersBox->AddChild(Btn);
			}
		}
	}

	if (SellInventoryBox && Inventory)
	{
		SellInventoryBox->ClearChildren();
		const int32 MaxSlots = Inventory->GetMaxInventorySize();
		bool bAnyItems = false;
		for (int32 i = 0; i < MaxSlots; ++i)
		{
			const UGearItemDefinition* Item = Inventory->GetItemAtIndex(i);
			if (!Item) continue;
			bAnyItems = true;
			UButton* Btn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
			UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			Label->SetText(FText::FromString(FString::Printf(TEXT("Sell %s (+%dg)"), *Item->DisplayName.ToString(), Item->SellValue)));
			FSlateFontInfo Font = Label->GetFont();
			Font.Size = 11;
			Label->SetFont(Font);
			Btn->AddChild(Label);
			Btn->SetBackgroundColor(FLinearColor(0.32f, 0.24f, 0.14f, 1.0f));

			UMenuActionProxy* Proxy = NewObject<UMenuActionProxy>(this);
			Proxy->ActionTag = TEXT("SellSlot");
			Proxy->Index = i;
			Proxy->OnTriggered.BindUObject(this, &UVendorMenuWidget::HandleProxyAction);
			ActionProxies.Add(Proxy);
			Btn->OnClicked.AddDynamic(Proxy, &UMenuActionProxy::HandleClicked);
			SellInventoryBox->AddChild(Btn);
		}
		if (!bAnyItems)
		{
			UTextBlock* EmptyLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			EmptyLabel->SetText(FText::FromString(TEXT("No gear in inventory to sell.")));
			SellInventoryBox->AddChild(EmptyLabel);
		}
	}
}

void UVendorMenuWidget::HandleProxyAction(FName ActionTag, int32 Index)
{
	AAdventurerCharacter* Character = GetObservedCharacter();
	AEncounterVendorActor* Vendor = ActiveVendor.Get();
	if (!Character || !Vendor) return;

	if (ActionTag == TEXT("BuyAbility"))
	{
		Vendor->TryBuyAbility(Character, Index, LastStatusMessage);
	}
	else if (ActionTag == TEXT("BuyGear"))
	{
		Vendor->TryBuyGear(Character, Index, LastStatusMessage);
	}
	else if (ActionTag == TEXT("SellSlot"))
	{
		int32 Earned = 0;
		Vendor->TrySellInventorySlot(Character, Index, Earned, LastStatusMessage);
	}
	RefreshVendor();
}

void UVendorMenuWidget::HandleCloseClicked()
{
	if (AAdventurerCharacter* Character = GetObservedCharacter())
	{
		Character->CloseAllMenus();
	}
}
