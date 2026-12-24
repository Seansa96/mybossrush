// Copyright Epic Games, Inc. All Rights Reserved.

#include "EncounterVendorActor.h"
#include "AbilityComponent.h"
#include "AbilityDefinition.h"
#include "GearItemDefinition.h"
#include "GoldComponent.h"
#include "InventoryComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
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
}

void AEncounterVendorActor::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (InteractSphere)
	{
		InteractSphere->SetSphereRadius(InteractRadius);
	}
	if (OverheadLabel)
	{
		OverheadLabel->SetText(FText::FromString(FString::Printf(TEXT("%s [E]"), *VendorName.ToString())));
	}
}

bool AEncounterVendorActor::IsActorInRange(const AActor* Actor) const
{
	return IsValid(Actor) && FVector::Dist2D(GetActorLocation(), Actor->GetActorLocation()) <= InteractRadius;
}

bool AEncounterVendorActor::TryBuyAbility(AActor* Buyer, int32 OfferIndex, FString& OutReason)
{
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

	Inventory->RemoveItemAtIndex(InventorySlotIndex);
	OutGoldEarned = FMath::Max(0, Item->SellValue);
	if (OutGoldEarned > 0)
	{
		GoldComp->AddGold(OutGoldEarned);
	}
	OutReason = FString::Printf(TEXT("Sold %s for %dg"), *Item->DisplayName.ToString(), OutGoldEarned);
	return true;
}
