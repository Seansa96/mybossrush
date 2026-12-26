#include "VendorMenuWidget.h"
#include "AbilityComponent.h"
#include "AbilityDefinition.h"
#include "AdventurerCharacter.h"
#include "EncounterVendorActor.h"
#include "GearItemDefinition.h"
#include "GoldComponent.h"
#include "InventoryComponent.h"
#include "MenuActionProxy.h"
#include "MenuEntryWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/WidgetSwitcher.h"

void UVendorMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (CloseButton) CloseButton->OnClicked.AddUniqueDynamic(this, &UVendorMenuWidget::HandleCloseClicked);
	if (MerchantTabButton) MerchantTabButton->OnClicked.AddUniqueDynamic(this, &UVendorMenuWidget::HandleMerchantClicked);
	if (BuybackTabButton) BuybackTabButton->OnClicked.AddUniqueDynamic(this, &UVendorMenuWidget::HandleBuybackClicked);
	RefreshVendor();
}
void UVendorMenuWidget::SetVendor(AEncounterVendorActor* InVendor)
{
	if (IsValid(InVendor)) InVendor->ReloadBuybackHistory();
	ActiveVendor = InVendor; LastStatusMessage.Empty(); bShowingBuyback = false; RefreshVendor();
}
void UVendorMenuWidget::SetObservedCharacter(AAdventurerCharacter* InCharacter) { ObservedCharacter = InCharacter; }
AAdventurerCharacter* UVendorMenuWidget::GetObservedCharacter() const
{
	return ObservedCharacter.IsValid() ? ObservedCharacter.Get() : Cast<AAdventurerCharacter>(GetOwningPlayerPawn());
}
uint32 UVendorMenuWidget::GetModelHash() const
{
	const AAdventurerCharacter* Player = GetObservedCharacter();
	if (!Player) return 0;
	const UGoldComponent* Gold = Player->FindComponentByClass<UGoldComponent>();
	const UInventoryComponent* Inventory = Player->FindComponentByClass<UInventoryComponent>();
	const UAbilityComponent* Abilities = Player->FindComponentByClass<UAbilityComponent>();
	uint32 Hash = GetTypeHash(Gold ? Gold->CurrentGold : 0);
	Hash = HashCombine(Hash, GetTypeHash(Abilities ? Abilities->KnownAbilities.Num() : 0));
	if (Inventory) for (int32 i = 0; i < Inventory->GetMaxInventorySize(); ++i) Hash = HashCombine(Hash, GetTypeHash(Inventory->GetItemAtIndex(i)));
	if (ActiveVendor.IsValid()) for (const FVendorBuybackEntry& Entry : ActiveVendor->GetBuybackEntries()) Hash = HashCombine(Hash, GetTypeHash(Entry.EntryId));
	return Hash;
}
void UVendorMenuWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (GetModelHash() != LastModelHash) RefreshVendor();
}
void UVendorMenuWidget::RefreshVendor()
{
	AAdventurerCharacter* Player = GetObservedCharacter();
	AEncounterVendorActor* Vendor = ActiveVendor.Get();
	if (!Player || !WidgetTree) return;
	ActionProxies.Reset(); BuybackEntryIds.Reset();
	const UGoldComponent* Gold = Player->FindComponentByClass<UGoldComponent>();
	const UAbilityComponent* Abilities = Player->FindComponentByClass<UAbilityComponent>();
	const UInventoryComponent* Inventory = Player->FindComponentByClass<UInventoryComponent>();
	if (VendorTitleText) VendorTitleText->SetText(Vendor ? Vendor->VendorName : FText::FromString(TEXT("Merchant")));
	if (GoldText) GoldText->SetText(FText::FromString(FString::Printf(TEXT("%dg"), Gold ? Gold->CurrentGold : 0)));
	if (StatusText) StatusText->SetText(FText::FromString(LastStatusMessage));
	for (UUniformGridPanel* Grid : {MerchantGrid.Get(), BuybackGrid.Get(), SellInventoryGrid.Get()})
		if (Grid) { Grid->ClearChildren(); Grid->SetSlotPadding(FMargin(ItemPadding)); }
	for (UScrollBox* Box : {AbilityOffersBox.Get(), GearOffersBox.Get(), SellInventoryBox.Get()}) if (Box) Box->ClearChildren();
	auto Row = [&](FText Name, FText Price, UTexture2D* Icon, FText Tooltip, FName Action, int32 Index, bool bBagSlot = false)
	{
		UMenuEntryWidget* Entry = WidgetTree->ConstructWidget<UMenuEntryWidget>(EntryWidgetClass ? EntryWidgetClass.Get() : UMenuEntryWidget::StaticClass());
		Entry->RowWidth = bBagSlot ? BagSlotSize : OfferWidth; Entry->RowHeight = bBagSlot ? BagSlotSize : OfferHeight;
		if (bBagSlot) { Entry->IconSize = FMath::Max(16.f, BagSlotSize - 10.f); Entry->ContentPadding = 4.f; }
		Entry->Configure(Name, Price, Icon, Tooltip, bBagSlot);
		UMenuActionProxy* Proxy = NewObject<UMenuActionProxy>(this);
		Proxy->ActionTag = Action; Proxy->Index = Index;
		Proxy->OnTriggered.BindUObject(this, &UVendorMenuWidget::HandleProxyAction); ActionProxies.Add(Proxy);
		Entry->OnActivated.AddDynamic(Proxy, &UMenuActionProxy::HandleClicked);
		return Entry;
	};
	int32 OfferNumber = 0;
	const int32 Columns = FMath::Clamp(MerchantColumns, 1, 4);
	if (Vendor)
	{
		for (int32 i = 0; i < Vendor->GearOffers.Num(); ++i)
		{
			const FVendorGearOffer& Offer = Vendor->GearOffers[i]; if (!Offer.Item) continue;
			UMenuEntryWidget* Entry = Row(Offer.Item->DisplayName, FText::FromString(FString::Printf(TEXT("%dg"), Offer.GoldCost)), Offer.Item->Icon,
				UMenuEntryWidget::GearTooltip(Offer.Item), TEXT("BuyGear"), i);
			if ((Offer.GoldCost > 0 && (!Gold || !Gold->CanAfford(Offer.GoldCost))) || !Inventory || Inventory->IsFull()) Entry->SetRenderOpacity(.55f);
			if (MerchantGrid) MerchantGrid->AddChildToUniformGrid(Entry, OfferNumber / Columns, OfferNumber % Columns);
			else if (GearOffersBox) GearOffersBox->AddChild(Entry);
			++OfferNumber;
		}
		for (int32 i = 0; i < Vendor->AbilityOffers.Num(); ++i)
		{
			const FVendorAbilityOffer& Offer = Vendor->AbilityOffers[i]; if (!Offer.Ability || Offer.Ability->bIsStartingAbility) continue;
			const bool bKnown = Abilities && Abilities->IsAbilityKnown(Offer.Ability);
			UMenuEntryWidget* Entry = Row(Offer.Ability->DisplayName, bKnown ? FText::FromString(TEXT("Unlocked")) : FText::FromString(FString::Printf(TEXT("%dg"), Offer.GoldCost)),
				Offer.Ability->Icon, UMenuEntryWidget::AbilityTooltip(Offer.Ability), TEXT("BuyAbility"), i);
			if (bKnown || (Offer.GoldCost > 0 && (!Gold || !Gold->CanAfford(Offer.GoldCost)))) Entry->SetRenderOpacity(.6f);
			if (MerchantGrid) MerchantGrid->AddChildToUniformGrid(Entry, OfferNumber / Columns, OfferNumber % Columns);
			else if (AbilityOffersBox) AbilityOffersBox->AddChild(Entry);
			++OfferNumber;
		}
		const TArray<FVendorBuybackEntry> Entries = Vendor->GetBuybackEntries();
		for (int32 i = 0; i < Entries.Num(); ++i)
		{
			const FVendorBuybackEntry& Saved = Entries[i]; UGearItemDefinition* Item = Saved.Item.LoadSynchronous();
			BuybackEntryIds.Add(Saved.EntryId); if (!BuybackGrid) continue;
			UMenuEntryWidget* Entry = Row(Item ? Item->DisplayName : FText::FromString(TEXT("Unavailable item")), FText::FromString(FString::Printf(TEXT("%dg"), Saved.GoldPrice)),
				Item ? Item->Icon.Get() : nullptr, Item ? UMenuEntryWidget::GearTooltip(Item) : FText::FromString(TEXT("The saved gear asset is unavailable.")), TEXT("Buyback"), i);
			if (!Item || !Inventory || Inventory->IsFull() || !Gold || !Gold->CanAfford(Saved.GoldPrice)) Entry->SetRenderOpacity(.55f);
			BuybackGrid->AddChildToUniformGrid(Entry, i / Columns, i % Columns);
		}
		if (BuybackGrid && Entries.IsEmpty())
		{
			UTextBlock* Empty = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			Empty->SetText(FText::FromString(Vendor->IsBuybackHistoryAvailable() ? TEXT("No items to buy back") : TEXT("Buyback history unavailable"))); BuybackGrid->AddChildToUniformGrid(Empty, 0, 0);
		}
	}
	if (Inventory)
	{
		for (int32 i = 0; i < Inventory->GetMaxInventorySize(); ++i)
		{
			UGearItemDefinition* Item = Inventory->GetItemAtIndex(i); if (!SellInventoryGrid && !Item) continue;
			UMenuEntryWidget* Entry = Row(Item ? Item->DisplayName : FText::GetEmpty(), FText::GetEmpty(), Item ? Item->Icon.Get() : nullptr,
				UMenuEntryWidget::GearTooltip(Item), TEXT("SellSlot"), i, SellInventoryGrid != nullptr);
			if (!Item && Entry->ActionButton) Entry->ActionButton->SetIsEnabled(false);
			if (SellInventoryGrid) SellInventoryGrid->AddChildToUniformGrid(Entry, i / FMath::Clamp(BagColumns, 1, 10), i % FMath::Clamp(BagColumns, 1, 10));
			else if (SellInventoryBox) SellInventoryBox->AddChild(Entry);
		}
	}
	if (OffersSwitcher) OffersSwitcher->SetActiveWidgetIndex(bShowingBuyback ? 1 : 0);
	if (MerchantTabButton) MerchantTabButton->SetBackgroundColor(bShowingBuyback ? FLinearColor(.13f, .14f, .15f) : FLinearColor(.55f, .43f, .16f));
	if (BuybackTabButton) BuybackTabButton->SetBackgroundColor(bShowingBuyback ? FLinearColor(.55f, .43f, .16f) : FLinearColor(.13f, .14f, .15f));
	LastModelHash = GetModelHash();
}
void UVendorMenuWidget::HandleProxyAction(FName ActionTag, int32 Index)
{
	AAdventurerCharacter* Player = GetObservedCharacter(); AEncounterVendorActor* Vendor = ActiveVendor.Get(); if (!Player || !Vendor) return;
	if (ActionTag == TEXT("BuyAbility")) Vendor->TryBuyAbility(Player, Index, LastStatusMessage);
	else if (ActionTag == TEXT("BuyGear")) Vendor->TryBuyGear(Player, Index, LastStatusMessage);
	else if (ActionTag == TEXT("SellSlot")) { int32 Earned = 0; Vendor->TrySellInventorySlot(Player, Index, Earned, LastStatusMessage); }
	else if (ActionTag == TEXT("Buyback") && BuybackEntryIds.IsValidIndex(Index)) Vendor->TryBuybackItem(Player, BuybackEntryIds[Index], LastStatusMessage);
	RefreshVendor();
}
void UVendorMenuWidget::HandleMerchantClicked() { bShowingBuyback = false; RefreshVendor(); }
void UVendorMenuWidget::HandleBuybackClicked() { bShowingBuyback = true; RefreshVendor(); }
void UVendorMenuWidget::HandleCloseClicked() { if (AAdventurerCharacter* Player = GetObservedCharacter()) Player->CloseAllMenus(); }
