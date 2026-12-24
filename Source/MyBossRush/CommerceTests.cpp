#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "AbilityDefinition.h"
#include "AdventurerCharacter.h"
#include "EncounterVendorActor.h"
#include "GearItemDefinition.h"
#include "GoldComponent.h"
#include "InventoryComponent.h"
#include "MenuEntryWidget.h"
#include "VendorBuybackSaveGame.h"
#include "VendorMenuWidget.h"
#include "InventoryMenuWidget.h"
#include "AbilityTreeWidget.h"
#include "Components/TextBlock.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Blueprint/WidgetTree.h"
#include "Components/UniformGridPanel.h"
#include "Components/Image.h"
#include "Components/CanvasPanelSlot.h"
#include "Engine/TextureRenderTarget2D.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RenderingThread.h"
#include "Serialization/BufferArchive.h"
#include "Slate/WidgetRenderer.h"

namespace CommerceTests
{
constexpr uint32 Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
struct FFixture
{
	UWorld* World = nullptr;
	ACharacter* Player = nullptr;
	AEncounterVendorActor* Vendor = nullptr;
	UInventoryComponent* Inventory = nullptr;
	UGoldComponent* Gold = nullptr;
	FString SaveSlot = TEXT("MyBossRush_Automation_") + FGuid::NewGuid().ToString(EGuidFormats::Digits);
	FFixture()
	{
		UWorld::InitializationValues Values;
		Values.AllowAudioPlayback(false).CreatePhysicsScene(true).CreateNavigation(false).CreateAISystem(false).CreateFXSystem(false);
		World = UWorld::CreateWorld(EWorldType::Game, false, NAME_None, nullptr, true, ERHIFeatureLevel::Num, &Values);
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
		FActorSpawnParameters Spawn; Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Player = World->SpawnActor<ACharacter>(FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
		Vendor = World->SpawnActor<AEncounterVendorActor>(FVector(100, 0, 100), FRotator::ZeroRotator, Spawn);
		Vendor->bPersistBuyback = false; Vendor->BuybackSaveSlot = SaveSlot;
		Inventory = NewObject<UInventoryComponent>(Player); Player->AddInstanceComponent(Inventory); Inventory->RegisterComponent();
		Gold = NewObject<UGoldComponent>(Player); Player->AddInstanceComponent(Gold); Gold->RegisterComponent();
	}
	~FFixture()
	{
		UGameplayStatics::DeleteGameInSlot(SaveSlot, 0);
		World->DestroyWorld(false); GEngine->DestroyWorldContext(World);
	}
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBuybackTransactionTest, "MyBossRush.Commerce.Buyback.TransactionsAndValidation", CommerceTests::Flags)
bool FBuybackTransactionTest::RunTest(const FString& Parameters)
{
	CommerceTests::FFixture F;
	UGearItemDefinition* Item = NewObject<UGearItemDefinition>(F.Player); Item->SellValue = 20;
	FString Reason; int32 Earned = 0;
	F.Inventory->AddItem(Item);
	TestTrue(TEXT("Sale records item"), F.Vendor->TrySellInventorySlot(F.Player, 0, Earned, Reason));
	TestEqual(TEXT("Sale earns 20"), F.Gold->CurrentGold, 20);
	const auto Entries = F.Vendor->GetBuybackEntries();
	if (!TestEqual(TEXT("One buyback entry"), Entries.Num(), 1)) return false;
	Item->SellValue = 200;
	TestEqual(TEXT("Captured price unaffected by definition edits"), Entries[0].GoldPrice, 20);
	TestTrue(TEXT("Buyback restores original reference"), F.Vendor->TryBuybackItem(F.Player, Entries[0].EntryId, Reason));
	TestEqual(TEXT("Price spent once"), F.Gold->CurrentGold, 0);
	TestTrue(TEXT("Original reference restored"), F.Inventory->GetItemAtIndex(0) == Item);
	TestFalse(TEXT("Repeated UUID cannot duplicate item"), F.Vendor->TryBuybackItem(F.Player, Entries[0].EntryId, Reason));
	Item->SellValue = 0;
	TestTrue(TEXT("Zero-value item can be sold"), F.Vendor->TrySellInventorySlot(F.Player, 0, Earned, Reason));
	const FGuid FreeId = F.Vendor->GetBuybackEntries()[0].EntryId;
	TestTrue(TEXT("Zero-value buyback succeeds with zero gold"), F.Vendor->TryBuybackItem(F.Player, FreeId, Reason));
	Item->SellValue = 10;
	F.Vendor->TrySellInventorySlot(F.Player, 0, Earned, Reason);
	const FGuid PaidId = F.Vendor->GetBuybackEntries()[0].EntryId;
	F.Gold->TrySpendGold(10);
	TestFalse(TEXT("Insufficient funds rejected"), F.Vendor->TryBuybackItem(F.Player, PaidId, Reason));
	F.Gold->AddGold(10);
	for (int32 i = 0; i < 30; ++i) F.Inventory->AddItem(Item);
	TestFalse(TEXT("Full inventory rejected"), F.Vendor->TryBuybackItem(F.Player, PaidId, Reason));
	TestEqual(TEXT("Failed purchase retains gold"), F.Gold->CurrentGold, 10);
	TestEqual(TEXT("Failed purchase retains buyback"), F.Vendor->GetBuybackEntries().Num(), 1);
	F.Player->SetActorLocation(FVector(2000, 0, 100));
	TestFalse(TEXT("Out-of-range purchase rejected"), F.Vendor->TryBuybackItem(F.Player, PaidId, Reason));
	TestFalse(TEXT("Null buyer rejected"), F.Vendor->TryBuybackItem(nullptr, PaidId, Reason));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBuybackPersistenceTest, "MyBossRush.Commerce.Buyback.DiskReloadAndCapturedPrice", CommerceTests::Flags)
bool FBuybackPersistenceTest::RunTest(const FString& Parameters)
{
	CommerceTests::FFixture F;
	UGearItemDefinition* Item = LoadObject<UGearItemDefinition>(nullptr, TEXT("/Game/Testing/DA_TrainingSword.DA_TrainingSword"));
	if (!TestNotNull(TEXT("Authored gear exists"), Item)) return false;
	F.Vendor->bPersistBuyback = true;
	F.Inventory->AddItem(Item);
	int32 Earned = 0; FString Reason;
	TestTrue(TEXT("Persistent sale succeeds"), F.Vendor->TrySellInventorySlot(F.Player, 0, Earned, Reason));
	TestTrue(TEXT("Save exists on disk"), UGameplayStatics::DoesSaveGameExist(F.SaveSlot, 0));
	const auto Entries = F.Vendor->GetBuybackEntries();
	if (!TestEqual(TEXT("One saved entry"), Entries.Num(), 1)) return false;
	AEncounterVendorActor* Reopened = F.World->SpawnActor<AEncounterVendorActor>();
	Reopened->BuybackSaveSlot = F.SaveSlot;
	TestTrue(TEXT("New vendor instance loads disk history"), Reopened->ReloadBuybackHistory());
	const auto Reloaded = Reopened->GetBuybackEntries();
	if (!TestEqual(TEXT("Saved entry survives fresh instance"), Reloaded.Num(), 1)) return false;
	TestEqual(TEXT("Stable transaction ID survives serialization"), Reloaded[0].EntryId, Entries[0].EntryId);
	TestTrue(TEXT("Soft asset path resolves after reload"), Reloaded[0].Item.LoadSynchronous() == Item);
	TestTrue(TEXT("Buyback after reload succeeds"), Reopened->TryBuybackItem(F.Player, Reloaded[0].EntryId, Reason));
	TestTrue(TEXT("First vendor reloads empty persistent ledger"), F.Vendor->ReloadBuybackHistory());
	TestEqual(TEXT("Purchased entry is removed on disk"), F.Vendor->GetBuybackEntries().Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBuybackCapacityTest, "MyBossRush.Commerce.Buyback.CapacityVendorIsolationAndSaveFailure", CommerceTests::Flags)
bool FBuybackCapacityTest::RunTest(const FString& Parameters)
{
	CommerceTests::FFixture F;
	F.Vendor->MaxBuybackItems = 2;
	UGearItemDefinition* Item = NewObject<UGearItemDefinition>(F.Player); Item->SellValue = 1;
	FString Reason; int32 Earned;
	TArray<FGuid> Ids;
	for (int32 i = 0; i < 3; ++i)
	{
		F.Inventory->AddItem(Item); F.Vendor->TrySellInventorySlot(F.Player, 0, Earned, Reason);
		Ids.Add(F.Vendor->GetBuybackEntries()[0].EntryId);
	}
	TestEqual(TEXT("Capacity bounded"), F.Vendor->GetBuybackEntries().Num(), 2);
	TestEqual(TEXT("Newest first"), F.Vendor->GetBuybackEntries()[0].EntryId, Ids[2]);
	TestFalse(TEXT("Oldest evicted"), F.Vendor->TryBuybackItem(F.Player, Ids[0], Reason));
	F.Vendor->PersistentVendorId = TEXT("OtherVendor");
	TestEqual(TEXT("Vendor histories isolated"), F.Vendor->GetBuybackEntries().Num(), 0);
	TestFalse(TEXT("Other vendor cannot claim UUID"), F.Vendor->TryBuybackItem(F.Player, Ids[2], Reason));
	F.Vendor->bPersistBuyback = true;
	F.Vendor->BuybackSaveSlot.Empty();
	F.Inventory->AddItem(Item);
	const int32 GoldBefore = F.Gold->CurrentGold;
	TestFalse(TEXT("Invalid save configuration cancels sale"), F.Vendor->TrySellInventorySlot(F.Player, 0, Earned, Reason));
	TestTrue(TEXT("Failed sale leaves original inventory item"), F.Inventory->GetItemAtIndex(0) == Item);
	TestEqual(TEXT("Failed sale leaves gold unchanged"), F.Gold->CurrentGold, GoldBefore);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommerceTooltipTest, "MyBossRush.Commerce.UI.IconRowsAndHoverOnlyDescriptions", CommerceTests::Flags)
bool FCommerceTooltipTest::RunTest(const FString& Parameters)
{
	CommerceTests::FFixture F;
	UMenuEntryWidget* Row = CreateWidget<UMenuEntryWidget>(F.World);
	UAbilityDefinition* Ability = NewObject<UAbilityDefinition>();
	Ability->DisplayName = FText::FromString(TEXT("Adventurer's Strike"));
	Ability->Description = FText::FromString(TEXT("Test description shown on hover only"));
	Row->Configure(Ability->DisplayName, FText::FromString(TEXT("10g")), nullptr, UMenuEntryWidget::AbilityTooltip(Ability));
	TestTrue(TEXT("Visible row contains only ability name"), Row->NameText->GetText().EqualTo(Ability->DisplayName));
	TestEqual(TEXT("Price is its own second line"), Row->PriceText->GetText().ToString(), FString(TEXT("10g")));
	TestTrue(TEXT("Description exists in tooltip data"), UMenuEntryWidget::AbilityTooltip(Ability).ToString().Contains(Ability->Description.ToString()));
	TestNotNull(TEXT("Hover tooltip widget is supplied"), Row->GetToolTip());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCommerceRenderTest, "MyBossRush.Commerce.UI.RenderedMenusAndTooltip", CommerceTests::Flags | EAutomationTestFlags::NonNullRHI)
bool FCommerceRenderTest::RunTest(const FString& Parameters)
{
	CommerceTests::FFixture F;
	FActorSpawnParameters Spawn; Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AAdventurerCharacter* Adv = F.World->SpawnActor<AAdventurerCharacter>(FVector(0, 0, 100), FRotator::ZeroRotator, Spawn);
	F.World->InitializeActorsForPlay(FURL()); F.World->BeginPlay();
	F.World->GetWorldSettings()->NotifyBeginPlay(); F.World->GetWorldSettings()->NotifyMatchStarted();
	UInventoryComponent* Bag = Adv->FindComponentByClass<UInventoryComponent>();
	Adv->FindComponentByClass<UGoldComponent>()->AddGold(200);
	UClass* VendorClass = LoadClass<AEncounterVendorActor>(nullptr, TEXT("/Game/Blueprints/Encounter/BP_EncounterVendor.BP_EncounterVendor_C"));
	if (!TestNotNull(TEXT("Authored vendor class"), VendorClass)) return false;
	const AEncounterVendorActor* Defaults = Cast<AEncounterVendorActor>(VendorClass->GetDefaultObject());
	F.Vendor->GearOffers = Defaults->GearOffers; F.Vendor->AbilityOffers = Defaults->AbilityOffers;
	for (const FVendorGearOffer& Offer : F.Vendor->GearOffers) if (Offer.Item) Bag->AddItem(Offer.Item);
	int32 Earned = 0; FString Reason; F.Vendor->TrySellInventorySlot(Adv, 0, Earned, Reason);
	const FString Directory = FPaths::ProjectSavedDir() / TEXT("Automation/CommercePreviews");
	IFileManager::Get().MakeDirectory(*Directory, true);
	FWidgetRenderer* Renderer = new FWidgetRenderer(false);
	auto Capture = [&](UWidget* Widget, const TCHAR* Name, FVector2D Size)
	{
		UTextureRenderTarget2D* Target = Renderer->DrawWidget(Widget->TakeWidget(), Size);
		FlushRenderingCommands();
		Renderer->DrawWidget(Target, Widget->TakeWidget(), Size, .016f); FlushRenderingCommands();
		TArray<FColor> Pixels;
		const bool bRead = Target->GameThread_GetRenderTargetResource()->ReadPixels(Pixels);
		// The offscreen Slate target is linear; encode to sRGB once for PNG previews.
		for (FColor& Pixel : Pixels)
		{
			Pixel = FLinearColor(Pixel.R / 255.f, Pixel.G / 255.f, Pixel.B / 255.f, Pixel.A / 255.f).ToFColorSRGB();
		}
		TArray64<uint8> Buffer; FImageUtils::PNGCompressImageArray(Target->SizeX, Target->SizeY, Pixels, Buffer);
		const bool bSaved = bRead && FFileHelper::SaveArrayToFile(Buffer, *(Directory / (FString(Name) + TEXT(".png"))));
		TestTrue(FString::Printf(TEXT("Rendered %s"), Name), bSaved);
	};
	UVendorMenuWidget* Vendor = CreateWidget<UVendorMenuWidget>(F.World, LoadClass<UVendorMenuWidget>(nullptr, TEXT("/Game/UI/WBP_VendorMenu_Grid.WBP_VendorMenu_Grid_C")));
	UInventoryMenuWidget* Inventory = CreateWidget<UInventoryMenuWidget>(F.World, LoadClass<UInventoryMenuWidget>(nullptr, TEXT("/Game/UI/WBP_InventoryMenu_Icons.WBP_InventoryMenu_Icons_C")));
	UAbilityTreeWidget* Abilities = CreateWidget<UAbilityTreeWidget>(F.World, LoadClass<UAbilityTreeWidget>(nullptr, TEXT("/Game/UI/WBP_AbilityTree_Icons.WBP_AbilityTree_Icons_C")));
	if (!TestNotNull(TEXT("New vendor layout"), Vendor) || !TestNotNull(TEXT("New bag layout"), Inventory) || !TestNotNull(TEXT("New ability layout"), Abilities)) { BeginCleanup(Renderer); return false; }
	Vendor->SetObservedCharacter(Adv); Vendor->SetVendor(F.Vendor); Vendor->RefreshVendor();
	Inventory->SetObservedCharacter(Adv); Inventory->RefreshInventory();
	Abilities->SetObservedCharacter(Adv); Abilities->RefreshAbilityTree();
	Capture(Vendor, TEXT("Vendor_1280x720"), FVector2D(1280, 720));
	Capture(Vendor, TEXT("Vendor_960x540"), FVector2D(960, 540));
	Capture(Vendor, TEXT("Vendor_1920x1080"), FVector2D(1920, 1080));
	Capture(Inventory, TEXT("Inventory_1280x720"), FVector2D(1280, 720));
	Capture(Abilities, TEXT("Abilities_1280x720"), FVector2D(1280, 720));
	TestNotNull(TEXT("Ability window close control bound"), Abilities->CloseButton.Get());
	if (Abilities->CloseButton)
	{
		const UCanvasPanelSlot* CloseSlot = Cast<UCanvasPanelSlot>(Abilities->CloseButton->Slot);
		TestTrue(TEXT("Close control is layered above the title"), CloseSlot && CloseSlot->GetZOrder() >= 100);
	}
	TestEqual(TEXT("Bag always has 30 icon slots"), Inventory->InventoryGrid->GetChildrenCount(), 30);
	if (Vendor->MerchantGrid && Vendor->MerchantGrid->GetChildrenCount() > F.Vendor->GearOffers.Num())
	{
		UMenuEntryWidget* AbilityRow = Cast<UMenuEntryWidget>(Vendor->MerchantGrid->GetChildAt(F.Vendor->GearOffers.Num()));
		if (TestNotNull(TEXT("Ability icon row"), AbilityRow))
		{
			TestNotNull(TEXT("Real ability icon assigned"), AbilityRow->IconImage->GetBrush().GetResourceObject());
			if (UWidget* Tooltip = AbilityRow->GetToolTip()) Capture(Tooltip, TEXT("AbilityTooltip"), FVector2D(320, 240));
		}
	}
	Vendor->BuybackTabButton->OnClicked.Broadcast();
	Capture(Vendor, TEXT("Buyback_1280x720"), FVector2D(1280, 720));
	BeginCleanup(Renderer); FlushRenderingCommands();
	return true;
}
#endif
