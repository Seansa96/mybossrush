// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "VendorMenuWidget.generated.h"

class AAdventurerCharacter;
class AEncounterVendorActor;
class UButton;
class UMenuActionProxy;
class UScrollBox;
class UTextBlock;
class UMenuEntryWidget;
class UUniformGridPanel;
class UWidgetSwitcher;

UCLASS(Blueprintable)
class MYBOSSRUSH_API UVendorMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "UI|Vendor")
	void SetVendor(AEncounterVendorActor* InVendor);

	UFUNCTION(BlueprintCallable, Category = "UI|Vendor")
	void SetObservedCharacter(AAdventurerCharacter* InCharacter);

	UFUNCTION(BlueprintCallable, Category = "UI|Vendor")
	void RefreshVendor();
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="UI|Vendor|Style") TSubclassOf<UMenuEntryWidget> EntryWidgetClass;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="UI|Vendor|Style", meta=(ClampMin="180", UIMin="220", UIMax="400")) float OfferWidth = 280.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="UI|Vendor|Style", meta=(ClampMin="48", UIMin="64", UIMax="120")) float OfferHeight = 78.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="UI|Vendor|Style", meta=(ClampMin="32", UIMin="40", UIMax="80")) float BagSlotSize = 54.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="UI|Vendor|Style", meta=(ClampMin="0", UIMin="0", UIMax="24")) float ItemPadding = 6.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="UI|Vendor|Style", meta=(ClampMin="1", ClampMax="4", UIMin="1", UIMax="4")) int32 MerchantColumns = 2;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="UI|Vendor|Style", meta=(ClampMin="1", ClampMax="10", UIMin="3", UIMax="6")) int32 BagColumns = 5;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidgetOptional)) TObjectPtr<UUniformGridPanel> MerchantGrid;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidgetOptional)) TObjectPtr<UUniformGridPanel> BuybackGrid;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidgetOptional)) TObjectPtr<UUniformGridPanel> SellInventoryGrid;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidgetOptional)) TObjectPtr<UWidgetSwitcher> OffersSwitcher;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidgetOptional)) TObjectPtr<UButton> MerchantTabButton;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidgetOptional)) TObjectPtr<UButton> BuybackTabButton;

	UPROPERTY(BlueprintReadOnly, Category = "UI|Vendor", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> VendorTitleText;

	UPROPERTY(BlueprintReadOnly, Category = "UI|Vendor", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> GoldText;

	UPROPERTY(BlueprintReadOnly, Category = "UI|Vendor", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> StatusText;

	UPROPERTY(BlueprintReadOnly, Category = "UI|Vendor", meta = (BindWidgetOptional))
	TObjectPtr<UScrollBox> AbilityOffersBox;

	UPROPERTY(BlueprintReadOnly, Category = "UI|Vendor", meta = (BindWidgetOptional))
	TObjectPtr<UScrollBox> GearOffersBox;

	UPROPERTY(BlueprintReadOnly, Category = "UI|Vendor", meta = (BindWidgetOptional))
	TObjectPtr<UScrollBox> SellInventoryBox;

	UPROPERTY(BlueprintReadOnly, Category = "UI|Vendor", meta = (BindWidgetOptional))
	TObjectPtr<UButton> CloseButton;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	AAdventurerCharacter* GetObservedCharacter() const;
	void HandleProxyAction(FName ActionTag, int32 Index);

	UFUNCTION()
	void HandleCloseClicked();
	UFUNCTION() void HandleMerchantClicked();
	UFUNCTION() void HandleBuybackClicked();
	uint32 GetModelHash() const;
	uint32 LastModelHash = 0;
	bool bShowingBuyback = false;
	TArray<FGuid> BuybackEntryIds;

	UPROPERTY()
	TArray<TObjectPtr<UMenuActionProxy>> ActionProxies;

	TWeakObjectPtr<AEncounterVendorActor> ActiveVendor;
	TWeakObjectPtr<AAdventurerCharacter> ObservedCharacter;
	FString LastStatusMessage;
};
