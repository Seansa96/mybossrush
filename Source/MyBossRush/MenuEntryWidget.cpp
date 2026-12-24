#include "MenuEntryWidget.h"
#include "AbilityDefinition.h"
#include "GearItemDefinition.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"

void UMenuEntryWidget::EnsureLayout()
{
	if (!WidgetTree || WidgetTree->RootWidget) return;
	EntrySize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	WidgetTree->RootWidget = EntrySize;
	ActionButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("ActionButton"));
	EntrySize->AddChild(ActionButton);
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	ActionButton->AddChild(Row);
	IconSizer = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	IconImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("IconImage"));
	IconFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("IconFrame"));
	IconFrame->SetPadding(FMargin(2.f)); IconFrame->AddChild(IconImage); IconSizer->AddChild(IconFrame);
	Row->AddChildToHorizontalBox(IconSizer)->SetVerticalAlignment(VAlign_Center);
	UVerticalBox* Text = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	TextContainer = Text;
	UHorizontalBoxSlot* TextSlot = Row->AddChildToHorizontalBox(Text);
	TextSlot->SetPadding(FMargin(12.f, 0.f, 0.f, 0.f));
	TextSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	TextSlot->SetVerticalAlignment(VAlign_Center);
	NameText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("NameText"));
	NameText->SetAutoWrapText(true);
	FSlateFontInfo Font = NameText->GetFont(); Font.Size = 13; NameText->SetFont(Font);
	Text->AddChildToVerticalBox(NameText);
	PriceText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PriceText"));
	Font.Size = 11; PriceText->SetFont(Font);
	Text->AddChildToVerticalBox(PriceText);
}

void UMenuEntryWidget::Configure(FText Name, FText Price, UTexture2D* Icon, FText Tooltip, bool bIconOnly, bool bSelected)
{
	EnsureLayout();
	if (EntrySize) { EntrySize->SetWidthOverride(RowWidth); EntrySize->SetHeightOverride(RowHeight); }
	if (IconSizer) { IconSizer->SetWidthOverride(IconSize); IconSizer->SetHeightOverride(IconSize); }
	if (IconFrame) IconFrame->SetBrushColor(IconBackgroundColor);
	if (IconImage)
	{
		IconImage->SetBrushFromTexture(Icon);
		IconImage->SetVisibility(Icon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
	if (TextContainer) TextContainer->SetVisibility(bIconOnly ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	if (NameText) { NameText->SetText(Name); NameText->SetColorAndOpacity(FSlateColor(TextColor)); }
	if (PriceText) { PriceText->SetText(Price); PriceText->SetColorAndOpacity(FSlateColor(AccentColor)); }
	if (ActionButton)
	{
		if (UWidget* Content = ActionButton->GetContent())
		{
			if (UButtonSlot* ContentSlot = Cast<UButtonSlot>(Content->Slot))
			{
				ContentSlot->SetHorizontalAlignment(ContentHorizontalAlignment);
				ContentSlot->SetVerticalAlignment(VAlign_Center);
			}
		}
		ActionButton->OnClicked.AddUniqueDynamic(this, &UMenuEntryWidget::HandleClicked);
		FButtonStyle Style = ActionButton->GetStyle();
		Style.Normal.TintColor = FSlateColor(bSelected ? FLinearColor(.28f, .23f, .12f) : NormalColor);
		Style.Hovered.TintColor = FSlateColor(FLinearColor(.16f, .20f, .19f));
		Style.Pressed.TintColor = FSlateColor(FLinearColor(.24f, .21f, .12f));
		Style.NormalPadding = FMargin(ContentPadding);
		Style.PressedPadding = Style.NormalPadding;
		ActionButton->SetStyle(Style);
	}
	if (!Tooltip.IsEmpty())
	{
		USizeBox* Width = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Width->SetWidthOverride(TooltipWidth);
		UBorder* Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Frame->SetBrushColor(TooltipBackground);
		Frame->SetPadding(FMargin(TooltipPadding));
		UTextBlock* Content = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Content->SetText(Tooltip); Content->SetAutoWrapText(true);
		FSlateFontInfo Font = Content->GetFont(); Font.Size = TooltipFontSize; Content->SetFont(Font);
		Content->SetColorAndOpacity(FSlateColor(TextColor));
		Frame->AddChild(Content); Width->AddChild(Frame);
		SetToolTip(Width);
	}
	else SetToolTip(nullptr);
}

void UMenuEntryWidget::HandleClicked() { OnActivated.Broadcast(); }

FText UMenuEntryWidget::AbilityTooltip(const UAbilityDefinition* Ability)
{
	if (!Ability) return FText::GetEmpty();
	return FText::FromString(FString::Printf(TEXT("%s\n\n%s\n\nMana: %.0f    Cooldown: %.1fs\n%s"),
		*Ability->DisplayName.ToString(), *Ability->Description.ToString(), Ability->ManaCost, Ability->Cooldown,
		Ability->bTriggersGlobalCooldown ? TEXT("Global cooldown") : TEXT("Off global cooldown")));
}

FText UMenuEntryWidget::GearTooltip(const UGearItemDefinition* Item)
{
	if (!Item) return FText::GetEmpty();
	FString Stats;
	if (Item->GearSlot == EGearSlot::Weapon) Stats += FString::Printf(TEXT("\nWeapon damage: %.0f - %.0f"), Item->WeaponDamageRange.MinDamage, Item->WeaponDamageRange.MaxDamage);
	for (const FGearStatModifier& Mod : Item->StatModifiers)
	{
		Stats += FString::Printf(TEXT("\n%+.0f %s"), Mod.Value, *StaticEnum<EGearStat>()->GetDisplayNameTextByValue(static_cast<int64>(Mod.Stat)).ToString());
	}
	return FText::FromString(FString::Printf(TEXT("%s\n%s\n\n%s%s\n\nSell value: %dg"), *Item->DisplayName.ToString(),
		*StaticEnum<EGearSlot>()->GetDisplayNameTextByValue(static_cast<int64>(Item->GearSlot)).ToString(), *Item->Description.ToString(), *Stats, Item->SellValue));
}
