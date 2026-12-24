// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "InventoryMenuWidget.generated.h"

class AAdventurerCharacter;
class UButton;
class UMenuActionProxy;
class UTextBlock;
class UUniformGridPanel;
class UVerticalBox;

UCLASS(Blueprintable)
class MYBOSSRUSH_API UInventoryMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "UI|Inventory")
	void RefreshInventory();

	UFUNCTION(BlueprintCallable, Category = "UI|Inventory")
	void SetObservedCharacter(AAdventurerCharacter* InCharacter);

	UPROPERTY(BlueprintReadOnly, Category = "UI|Inventory", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> GoldText;

	UPROPERTY(BlueprintReadOnly, Category = "UI|Inventory", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> StatsText;

	UPROPERTY(BlueprintReadOnly, Category = "UI|Inventory", meta = (BindWidgetOptional))
	TObjectPtr<UVerticalBox> EquippedSlotsBox;

	UPROPERTY(BlueprintReadOnly, Category = "UI|Inventory", meta = (BindWidgetOptional))
	TObjectPtr<UUniformGridPanel> InventoryGrid;

	UPROPERTY(BlueprintReadOnly, Category = "UI|Inventory", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SelectedItemNameText;

	UPROPERTY(BlueprintReadOnly, Category = "UI|Inventory", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SelectedItemDetailsText;

	UPROPERTY(BlueprintReadOnly, Category = "UI|Inventory", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> StatusText;

	UPROPERTY(BlueprintReadOnly, Category = "UI|Inventory", meta = (BindWidgetOptional))
	TObjectPtr<UButton> EquipButton;

	UPROPERTY(BlueprintReadOnly, Category = "UI|Inventory", meta = (BindWidgetOptional))
	TObjectPtr<UButton> SellButton;

	UPROPERTY(BlueprintReadOnly, Category = "UI|Inventory", meta = (BindWidgetOptional))
	TObjectPtr<UButton> DeleteButton;

	UPROPERTY(BlueprintReadOnly, Category = "UI|Inventory", meta = (BindWidgetOptional))
	TObjectPtr<UButton> CloseButton;

protected:
	virtual void NativeConstruct() override;

private:
	AAdventurerCharacter* GetObservedCharacter() const;
	void HandleProxyAction(FName ActionTag, int32 Index);

	UFUNCTION()
	void HandleEquipClicked();

	UFUNCTION()
	void HandleSellClicked();

	UFUNCTION()
	void HandleDeleteClicked();

	UFUNCTION()
	void HandleCloseClicked();

	UPROPERTY()
	TArray<TObjectPtr<UMenuActionProxy>> ActionProxies;

	TWeakObjectPtr<AAdventurerCharacter> ObservedCharacter;
	int32 SelectedSlotIndex = INDEX_NONE;
	FString LastStatusMessage;
};
