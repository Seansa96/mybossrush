#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "MenuEntryWidget.generated.h"

class UAbilityDefinition;
class UGearItemDefinition;
class UImage;
class UBorder;
class USizeBox;
class UTextBlock;
class UTexture2D;

/** Shared icon-led row/slot. Slate's native tooltip placement handles viewport edges. */
UCLASS(Blueprintable)
class MYBOSSRUSH_API UMenuEntryWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Entry|Style", meta=(ClampMin="32", UIMin="48", UIMax="400")) float RowWidth = 292.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Entry|Style", meta=(ClampMin="32", UIMin="48", UIMax="120")) float RowHeight = 76.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Entry|Style", meta=(ClampMin="16", UIMin="24", UIMax="96")) float IconSize = 56.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Entry|Style") TEnumAsByte<EHorizontalAlignment> ContentHorizontalAlignment = HAlign_Fill;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Entry|Style") FLinearColor IconBackgroundColor = FLinearColor(.02f, .025f, .03f, 1.f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Entry|Style", meta=(ClampMin="120", UIMin="200", UIMax="500")) float TooltipWidth = 320.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Entry|Style", meta=(ClampMin="0", UIMin="0", UIMax="24")) float ContentPadding = 8.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Entry|Style") FLinearColor NormalColor = FLinearColor(.055f, .06f, .065f, 1.f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Entry|Style") FLinearColor AccentColor = FLinearColor(.85f, .7f, .32f, 1.f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Entry|Style") FLinearColor TextColor = FLinearColor(.92f, .92f, .87f, 1.f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Entry|Style") FLinearColor TooltipBackground = FLinearColor(.035f, .04f, .045f, .98f);
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Entry|Style", meta=(ClampMin="8", UIMin="10", UIMax="24")) int32 TooltipFontSize = 12;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Entry|Style", meta=(ClampMin="0", UIMin="4", UIMax="24")) float TooltipPadding = 14.f;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidgetOptional)) TObjectPtr<UButton> ActionButton;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidgetOptional)) TObjectPtr<UImage> IconImage;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidgetOptional)) TObjectPtr<UBorder> IconFrame;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> NameText;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidgetOptional)) TObjectPtr<UTextBlock> PriceText;
	UPROPERTY(BlueprintAssignable, Category="Entry") FOnButtonClickedEvent OnActivated;
	UFUNCTION(BlueprintCallable, Category="Entry") void Configure(FText Name, FText Price, UTexture2D* Icon, FText Tooltip, bool bIconOnly = false, bool bSelected = false);
	static FText AbilityTooltip(const UAbilityDefinition* Ability);
	static FText GearTooltip(const UGearItemDefinition* Item);
private:
	void EnsureLayout();
	UFUNCTION() void HandleClicked();
	UPROPERTY(BlueprintReadOnly, meta=(BindWidgetOptional, AllowPrivateAccess="true")) TObjectPtr<USizeBox> EntrySize;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidgetOptional, AllowPrivateAccess="true")) TObjectPtr<USizeBox> IconSizer;
	UPROPERTY(BlueprintReadOnly, meta=(BindWidgetOptional, AllowPrivateAccess="true")) TObjectPtr<UWidget> TextContainer;
};
