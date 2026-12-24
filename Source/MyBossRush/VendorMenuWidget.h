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

private:
	AAdventurerCharacter* GetObservedCharacter() const;
	void HandleProxyAction(FName ActionTag, int32 Index);

	UFUNCTION()
	void HandleCloseClicked();

	UPROPERTY()
	TArray<TObjectPtr<UMenuActionProxy>> ActionProxies;

	TWeakObjectPtr<AEncounterVendorActor> ActiveVendor;
	TWeakObjectPtr<AAdventurerCharacter> ObservedCharacter;
	FString LastStatusMessage;
};
