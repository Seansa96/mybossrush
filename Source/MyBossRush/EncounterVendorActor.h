// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VendorBuybackSaveGame.h"
#include "EncounterVendorActor.generated.h"

class UAbilityDefinition;
class UActorVoiceComponent;
class UCapsuleComponent;
class UGearItemDefinition;
class USphereComponent;
class UStaticMeshComponent;
class UStaticMesh;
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

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Vendor|Buyback") FName PersistentVendorId = TEXT("Quartermaster");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Vendor|Buyback") FString BuybackSaveSlot = TEXT("MyBossRush_Buyback_LocalPlayer");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Vendor|Buyback", meta=(ClampMin="0", UIMin="0", UIMax="8")) int32 SaveUserIndex = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Vendor|Buyback", meta=(ClampMin="1", ClampMax="100", UIMin="1", UIMax="24")) int32 MaxBuybackItems = 12;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Vendor|Buyback") bool bPersistBuyback = true;
	UFUNCTION(BlueprintCallable, Category="Vendor|Buyback") TArray<FVendorBuybackEntry> GetBuybackEntries();
	UFUNCTION(BlueprintCallable, Category="Vendor|Buyback") bool ReloadBuybackHistory();
	UFUNCTION(BlueprintCallable, Category="Vendor|Buyback") bool TryBuybackItem(AActor* Buyer, FGuid EntryId, FString& OutReason);
	UFUNCTION(BlueprintPure, Category="Vendor|Buyback") bool IsBuybackHistoryAvailable() const { return bBuybackHistoryLoaded; }

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Vendor")
	TObjectPtr<UCapsuleComponent> Collision;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Vendor")
	TObjectPtr<UStaticMeshComponent> VendorMesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Vendor|Appearance") TObjectPtr<UStaticMesh> VisualMesh;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Vendor|Appearance") FTransform VisualTransform;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	void ApplyVisual();
	void ApplyDefaultVoiceAssets();

	UFUNCTION(BlueprintCallable, Category = "Vendor|Voice")
	bool PlayGreetingVoice();

	UFUNCTION(BlueprintCallable, Category = "Vendor|Voice")
	bool PlayFarewellVoice();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Vendor|Voice")
	TObjectPtr<UActorVoiceComponent> VoiceComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Vendor")
	TObjectPtr<USphereComponent> InteractSphere;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Vendor")
	TObjectPtr<UTextRenderComponent> OverheadLabel;

private:
	UPROPERTY(Transient) TObjectPtr<UVendorBuybackSaveGame> BuybackHistory;
	bool bTradeInProgress = false;
	bool bBuybackLoadAttempted = false;
	bool bBuybackHistoryLoaded = false;
	bool SaveBuybackEntries(const TArray<FVendorBuybackEntry>& Entries);
};
