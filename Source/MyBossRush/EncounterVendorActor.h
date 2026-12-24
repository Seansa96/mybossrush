// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EncounterVendorActor.generated.h"

class UAbilityDefinition;
class UCapsuleComponent;
class UGearItemDefinition;
class USphereComponent;
class UStaticMeshComponent;
class UTextRenderComponent;

USTRUCT(BlueprintType)
struct FVendorAbilityOffer
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vendor")
	TObjectPtr<UAbilityDefinition> Ability = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vendor", meta = (ClampMin = "0", UIMin = "0", UIMax = "500"))
	int32 GoldCost = 0;
};

USTRUCT(BlueprintType)
struct FVendorGearOffer
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vendor")
	TObjectPtr<UGearItemDefinition> Item = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vendor", meta = (ClampMin = "0", UIMin = "0", UIMax = "1000"))
	int32 GoldCost = 50;
};

UCLASS(Blueprintable)
class MYBOSSRUSH_API AEncounterVendorActor : public AActor
{
	GENERATED_BODY()

public:
	AEncounterVendorActor();
	virtual void OnConstruction(const FTransform& Transform) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vendor")
	FText VendorName = FText::FromString(TEXT("Quartermaster"));

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vendor", meta = (ClampMin = "50.0", UIMin = "100.0", UIMax = "600.0"))
	float InteractRadius = 280.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vendor|Stock")
	TArray<FVendorAbilityOffer> AbilityOffers;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vendor|Stock")
	TArray<FVendorGearOffer> GearOffers;

	UFUNCTION(BlueprintPure, Category = "Vendor")
	bool IsActorInRange(const AActor* Actor) const;

	UFUNCTION(BlueprintCallable, Category = "Vendor")
	bool TryBuyAbility(AActor* Buyer, int32 OfferIndex, FString& OutReason);

	UFUNCTION(BlueprintCallable, Category = "Vendor")
	bool TryBuyGear(AActor* Buyer, int32 OfferIndex, FString& OutReason);

	UFUNCTION(BlueprintCallable, Category = "Vendor")
	bool TrySellInventorySlot(AActor* Seller, int32 InventorySlotIndex, int32& OutGoldEarned, FString& OutReason);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Vendor")
	TObjectPtr<UCapsuleComponent> Collision;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Vendor")
	TObjectPtr<UStaticMeshComponent> VendorMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Vendor")
	TObjectPtr<USphereComponent> InteractSphere;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Vendor")
	TObjectPtr<UTextRenderComponent> OverheadLabel;
};
