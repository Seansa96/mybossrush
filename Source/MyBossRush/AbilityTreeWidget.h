// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AbilityTreeWidget.generated.h"

class AAdventurerCharacter;
class UButton;
class UHorizontalBox;
class UMenuActionProxy;
class UScrollBox;
class UTextBlock;

UCLASS(Blueprintable)
class MYBOSSRUSH_API UAbilityTreeWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "UI|AbilityTree")
	void SetObservedCharacter(AAdventurerCharacter* InCharacter);

	UFUNCTION(BlueprintCallable, Category = "UI|AbilityTree")
	void RefreshAbilityTree();

	UPROPERTY(BlueprintReadOnly, Category = "UI|AbilityTree", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> HeaderText;

	UPROPERTY(BlueprintReadOnly, Category = "UI|AbilityTree", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> StatusText;

	UPROPERTY(BlueprintReadOnly, Category = "UI|AbilityTree", meta = (BindWidgetOptional))
	TObjectPtr<UHorizontalBox> ActionSlotBarBox;

	UPROPERTY(BlueprintReadOnly, Category = "UI|AbilityTree", meta = (BindWidgetOptional))
	TObjectPtr<UScrollBox> AbilityNodesBox;

	UPROPERTY(BlueprintReadOnly, Category = "UI|AbilityTree", meta = (BindWidgetOptional))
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

	TWeakObjectPtr<AAdventurerCharacter> ObservedCharacter;
	int32 SelectedActionSlot = 0;
	FString LastStatusMessage;
};
