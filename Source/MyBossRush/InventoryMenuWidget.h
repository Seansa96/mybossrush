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
class UMenuEntryWidget;

UCLASS(Blueprintable)
class MYBOSSRUSH_API UInventoryMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "UI|Inventory")
	void RefreshInventory();

	UFUNCTION(BlueprintCallable, Category = "UI|Inventory")
	void SetObservedCharacter(AAdventurerCharacter* InCharacter);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="UI|Inventory|Style") TSubclassOf<UMenuEntryWidget> EntryWidgetClass;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="UI|Inventory|Style", meta=(ClampMin="40", UIMin="48", UIMax="96")) float SlotSize = 60.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="UI|Inventory|Style", meta=(ClampMin="0", UIMin="0", UIMax="20")) float SlotPadding = 4.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="UI|Inventory|Style", meta=(ClampMin="1", ClampMax="10", UIMin="4", UIMax="8")) int32 InventoryColumns = 6;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="UI|Inventory|Style", meta=(ClampMin="40", UIMin="50", UIMax="400")) FVector2D EquipmentRowSize = FVector2D(300.f, 54.f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="UI|Inventory|Style", meta=(ClampMin="16", UIMin="24", UIMax="80")) float EquipmentIconSize = 40.f;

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
