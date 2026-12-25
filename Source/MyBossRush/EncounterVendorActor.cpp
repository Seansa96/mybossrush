// Copyright Epic Games, Inc. All Rights Reserved.

#include "EncounterVendorActor.h"
#include "AbilityComponent.h"
#include "AbilityDefinition.h"
#include "ActorVoiceComponent.h"
#include "GearItemDefinition.h"
#include "GoldComponent.h"
#include "InventoryComponent.h"
#include "MyBossRushGameMode.h"
#include "Kismet/GameplayStatics.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AEncounterVendorActor::AEncounterVendorActor()
{
	PrimaryActorTick.bCanEverTick = false;

	Collision = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Collision"));
	Collision->InitCapsuleSize(42.0f, 90.0f);
	Collision->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	RootComponent = Collision;

	VendorMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VendorMesh"));
	VendorMesh->SetupAttachment(RootComponent);
	VendorMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -90.0f));
	VendorMesh->SetRelativeScale3D(FVector(0.75f, 0.75f, 1.75f));
	VendorMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder"));
	if (CylinderMesh.Succeeded())
	{
		VendorMesh->SetStaticMesh(CylinderMesh.Object);
	}

	InteractSphere = CreateDefaultSubobject<USphereComponent>(TEXT("InteractSphere"));
	InteractSphere->SetupAttachment(RootComponent);
	InteractSphere->SetSphereRadius(InteractRadius);
	InteractSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	InteractSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	InteractSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);

	OverheadLabel = CreateDefaultSubobject<UTextRenderComponent>(TEXT("OverheadLabel"));
	OverheadLabel->SetupAttachment(RootComponent);
	OverheadLabel->SetRelativeLocation(FVector(0.0f, 0.0f, 125.0f));
	OverheadLabel->SetHorizontalAlignment(EHTA_Center);
	OverheadLabel->SetWorldSize(26.0f);
	OverheadLabel->SetTextRenderColor(FColor(255, 224, 120));
	OverheadLabel->SetText(FText::FromString(TEXT("Quartermaster [E]")));

	VoiceComponent = CreateDefaultSubobject<UActorVoiceComponent>(TEXT("VoiceComponent"));
}

void AEncounterVendorActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyVisual();
	if (InteractSphere)
	{
		InteractSphere->SetSphereRadius(InteractRadius);
	}
	if (OverheadLabel)
	{
		OverheadLabel->SetText(FText::FromString(FString::Printf(TEXT("%s [E]"), *VendorName.ToString())));
	}
}

void AEncounterVendorActor::BeginPlay()
{
	Super::BeginPlay();
	ApplyVisual();
	ApplyDefaultVoiceAssets();
}

void AEncounterVendorActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (VoiceComponent)
	{
		VoiceComponent->StopVoice(0.0f);
	}
	Super::EndPlay(EndPlayReason);
}

void AEncounterVendorActor::ApplyDefaultVoiceAssets()
{
	if (!VoiceComponent) return;

	auto PopulateCue = [this](FName CueName, std::initializer_list<const TCHAR*> AssetPaths, float Volume, int32 Priority, float FadeOutSeconds)
	{
		if (VoiceComponent->HasCueLines(CueName)) return;
		FVoiceCueSet CueSet;
		CueSet.VolumeMultiplier = Volume;
		CueSet.Priority = Priority;
		CueSet.FadeOutPreviousDuration = FadeOutSeconds;
		for (const TCHAR* AssetPath : AssetPaths)
		{
			if (USoundBase* Loaded = LoadObject<USoundBase>(nullptr, AssetPath, nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				CueSet.Lines.Add(Loaded);
			}
		}
		if (!CueSet.Lines.IsEmpty())
		{
			VoiceComponent->EnsureCuePopulated(CueName, CueSet);
		}
	};

	PopulateCue(VendorVoiceCues::Greeting, {
		TEXT("/Game/Audio/Voice/Merchant/VO_Merchant_Greeting_01.VO_Merchant_Greeting_01"),
		TEXT("/Game/Audio/Voice/Merchant/VO_Merchant_Greeting_02.VO_Merchant_Greeting_02"),
		TEXT("/Game/Audio/Voice/Merchant/VO_Merchant_Greeting_03.VO_Merchant_Greeting_03"),
		TEXT("/Game/Audio/Voice/Merchant/VO_Merchant_Greeting_04.VO_Merchant_Greeting_04"),
		TEXT("/Game/Audio/Voice/Merchant/VO_Merchant_Greeting_05.VO_Merchant_Greeting_05"),
		TEXT("/Game/Audio/Voice/Merchant/VO_Merchant_Greeting_06.VO_Merchant_Greeting_06"),
		TEXT("/Game/Audio/Voice/Merchant/VO_Merchant_Greeting_07.VO_Merchant_Greeting_07"),
		TEXT("/Game/Audio/Voice/Merchant/VO_Merchant_Greeting_08.VO_Merchant_Greeting_08"),
		TEXT("/Game/Audio/Voice/Merchant/VO_Merchant_Greeting_09.VO_Merchant_Greeting_09")
	}, 1.0f, 10, 0.05f);

	PopulateCue(VendorVoiceCues::Farewell, {
		TEXT("/Game/Audio/Voice/Merchant/VO_Merchant_Bye_01.VO_Merchant_Bye_01"),
		TEXT("/Game/Audio/Voice/Merchant/VO_Merchant_Bye_02.VO_Merchant_Bye_02"),
		TEXT("/Game/Audio/Voice/Merchant/VO_Merchant_Bye_03.VO_Merchant_Bye_03"),
		TEXT("/Game/Audio/Voice/Merchant/VO_Merchant_Bye_04.VO_Merchant_Bye_04"),
		TEXT("/Game/Audio/Voice/Merchant/VO_Merchant_Bye_05.VO_Merchant_Bye_05"),
		TEXT("/Game/Audio/Voice/Merchant/VO_Merchant_Bye_06.VO_Merchant_Bye_06")
	}, 1.0f, 10, 0.05f);
}

bool AEncounterVendorActor::PlayGreetingVoice()
{
	return VoiceComponent != nullptr && VoiceComponent->PlayVoiceCue(VendorVoiceCues::Greeting, true, 0.05f);
}

bool AEncounterVendorActor::PlayFarewellVoice()
{
	return VoiceComponent != nullptr && VoiceComponent->PlayVoiceCue(VendorVoiceCues::Farewell, true, 0.05f);
}

void AEncounterVendorActor::ApplyVisual()
{
	if (VendorMesh && VisualMesh)
	{
		VendorMesh->SetStaticMesh(VisualMesh);
		VendorMesh->SetRelativeTransform(VisualTransform);
		VendorMesh->EmptyOverrideMaterials();
	}
}

bool AEncounterVendorActor::IsActorInRange(const AActor* Actor) const
{
	return IsValid(Actor) && FVector::Dist2D(GetActorLocation(), Actor->GetActorLocation()) <= InteractRadius;
}

bool AEncounterVendorActor::TryBuyAbility(AActor* Buyer, int32 OfferIndex, FString& OutReason)
{
	if (bTradeInProgress || !IsActorInRange(Buyer)) { OutReason = TEXT("Vendor is out of range or busy"); return false; }
	TGuardValue<bool> TradeGuard(bTradeInProgress, true);
	if (!IsValid(Buyer))
	{
		OutReason = TEXT("Invalid buyer");
		return false;
	}
	if (!AbilityOffers.IsValidIndex(OfferIndex) || !AbilityOffers[OfferIndex].Ability)
	{
		OutReason = TEXT("Invalid ability offer");
		return false;
	}

	const FVendorAbilityOffer& Offer = AbilityOffers[OfferIndex];
	UAbilityComponent* AbilityComp = Buyer->FindComponentByClass<UAbilityComponent>();
	UGoldComponent* GoldComp = Buyer->FindComponentByClass<UGoldComponent>();
	if (!AbilityComp)
	{
		OutReason = TEXT("Missing AbilityComponent");
		return false;
	}
	if (AbilityComp->IsAbilityKnown(Offer.Ability))
	{
		OutReason = TEXT("Already unlocked");
		return false;
	}
	if (Offer.GoldCost > 0)
	{
		if (!GoldComp || !GoldComp->CanAfford(Offer.GoldCost))
		{
			OutReason = TEXT("Not enough gold");
			return false;
		}
		if (!GoldComp->TrySpendGold(Offer.GoldCost))
		{
			OutReason = TEXT("Failed to spend gold");
			return false;
		}
	}

	AbilityComp->AddKnownAbility(Offer.Ability);
	OutReason = FString::Printf(TEXT("Unlocked %s"), *Offer.Ability->DisplayName.ToString());
	return true;
}

bool AEncounterVendorActor::TryBuyGear(AActor* Buyer, int32 OfferIndex, FString& OutReason)
{
	if (bTradeInProgress || !IsActorInRange(Buyer)) { OutReason = TEXT("Vendor is out of range or busy"); return false; }
	TGuardValue<bool> TradeGuard(bTradeInProgress, true);
	if (!IsValid(Buyer))
	{
		OutReason = TEXT("Invalid buyer");
		return false;
	}
	if (!GearOffers.IsValidIndex(OfferIndex) || !GearOffers[OfferIndex].Item)
	{
		OutReason = TEXT("Invalid gear offer");
		return false;
	}

	const FVendorGearOffer& Offer = GearOffers[OfferIndex];
	UInventoryComponent* Inventory = Buyer->FindComponentByClass<UInventoryComponent>();
	UGoldComponent* GoldComp = Buyer->FindComponentByClass<UGoldComponent>();
	if (!Inventory)
	{
		OutReason = TEXT("Missing InventoryComponent");
		return false;
	}
	if (Inventory->IsFull())
	{
		OutReason = TEXT("Inventory is full");
		return false;
	}
	if (Offer.GoldCost > 0)
	{
		if (!GoldComp || !GoldComp->CanAfford(Offer.GoldCost))
		{
			OutReason = TEXT("Not enough gold");
			return false;
		}
		if (!GoldComp->TrySpendGold(Offer.GoldCost))
		{
			OutReason = TEXT("Failed to spend gold");
			return false;
		}
	}

	if (!Inventory->AddItem(Offer.Item))
	{
		if (Offer.GoldCost > 0 && GoldComp)
		{
			GoldComp->AddGold(Offer.GoldCost);
		}
		OutReason = TEXT("Could not add item to inventory");
		return false;
	}

	OutReason = FString::Printf(TEXT("Purchased %s"), *Offer.Item->DisplayName.ToString());
	return true;
}

bool AEncounterVendorActor::TrySellInventorySlot(AActor* Seller, int32 InventorySlotIndex, int32& OutGoldEarned, FString& OutReason)
{
	OutGoldEarned = 0;
	const AMyBossRushGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<AMyBossRushGameMode>() : nullptr;
	if (bTradeInProgress || (!IsActorInRange(Seller) && !(Mode && Mode->IsInLobby())))
	{
		OutReason = TEXT("Return to the lobby or vendor to sell gear"); return false;
	}
	TGuardValue<bool> TradeGuard(bTradeInProgress, true);
	if (!IsValid(Seller))
	{
		OutReason = TEXT("Invalid seller");
		return false;
	}
	UInventoryComponent* Inventory = Seller->FindComponentByClass<UInventoryComponent>();
	UGoldComponent* GoldComp = Seller->FindComponentByClass<UGoldComponent>();
	if (!Inventory || !GoldComp)
	{
		OutReason = TEXT("Missing Inventory or Gold component");
		return false;
	}
	UGearItemDefinition* Item = Inventory->GetItemAtIndex(InventorySlotIndex);
	if (!Item)
	{
		OutReason = TEXT("Slot is empty");
		return false;
	}

	const int32 Price = FMath::Max(0, Item->SellValue);
	if (static_cast<int64>(GoldComp->CurrentGold) + Price > MAX_int32)
	{
		OutReason = TEXT("Gold limit reached"); return false;
	}
	if (!ReloadBuybackHistory()) { OutReason = TEXT("Buyback history could not be loaded; sale canceled"); return false; }
	if (bPersistBuyback && !Item->IsAsset()) { OutReason = TEXT("Only saved gear assets support persistent buyback"); return false; }
	TArray<FVendorBuybackEntry> Updated = BuybackHistory->Entries;
	FVendorBuybackEntry Entry;
	Entry.EntryId = FGuid::NewGuid(); Entry.VendorId = PersistentVendorId; Entry.Item = Item; Entry.GoldPrice = Price;
	Updated.Insert(Entry, 0);
	int32 Kept = 0;
	Updated.RemoveAll([&](const FVendorBuybackEntry& Existing) { return Existing.VendorId == PersistentVendorId && ++Kept > FMath::Clamp(MaxBuybackItems, 1, 100); });
	// Persist before destructive inventory changes. A failed write must leave the sale untouched.
	if (!SaveBuybackEntries(Updated)) { OutReason = TEXT("Buyback could not be saved; sale canceled"); return false; }
	Inventory->RemoveItemAtIndex(InventorySlotIndex);
	OutGoldEarned = Price;
	if (OutGoldEarned > 0)
	{
		GoldComp->AddGold(OutGoldEarned);
	}
	OutReason = FString::Printf(TEXT("Sold %s for %dg"), *Item->DisplayName.ToString(), OutGoldEarned);
	return true;
}

bool AEncounterVendorActor::ReloadBuybackHistory()
{
	bBuybackLoadAttempted = true;
	bBuybackHistoryLoaded = false;
	if (!bPersistBuyback)
	{
		if (!BuybackHistory) BuybackHistory = NewObject<UVendorBuybackSaveGame>(this);
		bBuybackHistoryLoaded = true;
		return true;
	}
	if (PersistentVendorId.IsNone() || BuybackSaveSlot.IsEmpty() || SaveUserIndex < 0) return false;
	if (UGameplayStatics::DoesSaveGameExist(BuybackSaveSlot, SaveUserIndex))
	{
		UVendorBuybackSaveGame* Loaded = Cast<UVendorBuybackSaveGame>(UGameplayStatics::LoadGameFromSlot(BuybackSaveSlot, SaveUserIndex));
		if (!Loaded || Loaded->Version != 1) return false;
		BuybackHistory = Loaded;
	}
	else BuybackHistory = NewObject<UVendorBuybackSaveGame>(this);
	bBuybackHistoryLoaded = true;
	return true;
}

bool AEncounterVendorActor::SaveBuybackEntries(const TArray<FVendorBuybackEntry>& Entries)
{
	UVendorBuybackSaveGame* Updated = NewObject<UVendorBuybackSaveGame>(this);
	Updated->Entries = Entries;
	if (bPersistBuyback && !UGameplayStatics::SaveGameToSlot(Updated, BuybackSaveSlot, SaveUserIndex)) return false;
	BuybackHistory = Updated;
	bBuybackHistoryLoaded = true;
	bBuybackLoadAttempted = true;
	return true;
}

TArray<FVendorBuybackEntry> AEncounterVendorActor::GetBuybackEntries()
{
	TArray<FVendorBuybackEntry> Result;
	if (!bBuybackLoadAttempted) ReloadBuybackHistory();
	if (!bBuybackHistoryLoaded || !BuybackHistory) return Result;
	for (const FVendorBuybackEntry& Entry : BuybackHistory->Entries)
	{
		if (Entry.VendorId == PersistentVendorId) Result.Add(Entry);
	}
	return Result;
}

bool AEncounterVendorActor::TryBuybackItem(AActor* Buyer, FGuid EntryId, FString& OutReason)
{
	if (bTradeInProgress || !IsActorInRange(Buyer)) { OutReason = TEXT("Vendor is out of range or busy"); return false; }
	TGuardValue<bool> TradeGuard(bTradeInProgress, true);
	UInventoryComponent* Inventory = Buyer->FindComponentByClass<UInventoryComponent>();
	UGoldComponent* Gold = Buyer->FindComponentByClass<UGoldComponent>();
	if (!Inventory || !Gold) { OutReason = TEXT("Missing Inventory or Gold component"); return false; }
	if (Inventory->IsFull()) { OutReason = TEXT("Inventory is full"); return false; }
	if (!ReloadBuybackHistory()) { OutReason = TEXT("Buyback history could not be loaded"); return false; }
	const int32 Index = BuybackHistory->Entries.IndexOfByPredicate([&](const FVendorBuybackEntry& Entry)
	{ return Entry.EntryId == EntryId && Entry.VendorId == PersistentVendorId; });
	if (Index == INDEX_NONE) { OutReason = TEXT("Buyback item is no longer available"); return false; }
	const FVendorBuybackEntry Entry = BuybackHistory->Entries[Index];
	UGearItemDefinition* Item = Entry.Item.LoadSynchronous();
	if (!Item || Entry.GoldPrice < 0) { OutReason = TEXT("Buyback item asset is unavailable"); return false; }
	if (!Gold->CanAfford(Entry.GoldPrice)) { OutReason = TEXT("Not enough gold"); return false; }
	const TArray<FVendorBuybackEntry> Original = BuybackHistory->Entries;
	TArray<FVendorBuybackEntry> Updated = Original;
	Updated.RemoveAt(Index);
	if (!SaveBuybackEntries(Updated)) { OutReason = TEXT("Buyback could not be saved; purchase canceled"); return false; }
	const bool bPaid = Entry.GoldPrice == 0 || Gold->TrySpendGold(Entry.GoldPrice);
	if (!bPaid || !Inventory->AddItem(Item))
	{
		if (bPaid && Entry.GoldPrice > 0) Gold->AddGold(Entry.GoldPrice);
		const bool bRestored = SaveBuybackEntries(Original);
		OutReason = bRestored ? TEXT("Purchase canceled") : TEXT("Buyback restore failed; check save storage");
		return false;
	}
	OutReason = FString::Printf(TEXT("Bought back %s"), *Item->DisplayName.ToString());
	return true;
}
