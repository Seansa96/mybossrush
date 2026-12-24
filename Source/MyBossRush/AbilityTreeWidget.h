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
class UMenuEntryWidget;

UCLASS(Blueprintable)
class MYBOSSRUSH_API UAbilityTreeWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "UI|AbilityTree")
	void SetObservedCharacter(AAdventurerCharacter* InCharacter);

	UFUNCTION(BlueprintCallable, Category = "UI|AbilityTree")
	void RefreshAbilityTree();
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="UI|AbilityTree|Style") TSubclassOf<UMenuEntryWidget> EntryWidgetClass;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="UI|AbilityTree|Style", meta=(ClampMin="200", UIMin="300", UIMax="900")) float AbilityRowWidth = 840.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="UI|AbilityTree|Style", meta=(ClampMin="40", UIMin="48", UIMax="120")) FVector2D ActionSlotSize = FVector2D(96.f, 60.f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="UI|AbilityTree|Style", meta=(ClampMin="16", UIMin="24", UIMax="80")) float ActionSlotIconSize = 40.f;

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
