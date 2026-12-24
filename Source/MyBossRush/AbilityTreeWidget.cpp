// Copyright Epic Games, Inc. All Rights Reserved.

#include "AbilityTreeWidget.h"
#include "AbilityComponent.h"
#include "AbilityDefinition.h"
#include "AdventurerCharacter.h"
#include "MenuActionProxy.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"

void UAbilityTreeWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (CloseButton) CloseButton->OnClicked.AddUniqueDynamic(this, &UAbilityTreeWidget::HandleCloseClicked);
	RefreshAbilityTree();
}

void UAbilityTreeWidget::SetObservedCharacter(AAdventurerCharacter* InCharacter)
{
	ObservedCharacter = InCharacter;
}

AAdventurerCharacter* UAbilityTreeWidget::GetObservedCharacter() const
{
	if (ObservedCharacter.IsValid()) return ObservedCharacter.Get();
	return Cast<AAdventurerCharacter>(GetOwningPlayerPawn());
}

void UAbilityTreeWidget::RefreshAbilityTree()
{
	AAdventurerCharacter* Character = GetObservedCharacter();
	if (!Character || !WidgetTree) return;

	UAbilityComponent* Abilities = Character->FindComponentByClass<UAbilityComponent>();
	if (!Abilities) return;

	ActionProxies.Reset();

	if (HeaderText)
	{
		HeaderText->SetText(FText::FromString(FString::Printf(
			TEXT("Adventurer Ability Tree  (%d / %d Unlocked)"),
			Abilities->KnownAbilities.Num(),
			FMath::Max(Abilities->KnownAbilities.Num(), Abilities->AllClassAbilities.Num()))));
	}
	if (StatusText)
	{
		const FString Hint = LastStatusMessage.IsEmpty()
			? FString::Printf(TEXT("Selected Action Bar Slot [%d]. Click any UNLOCKED ability below to assign it."), SelectedActionSlot + 1)
			: LastStatusMessage;
		StatusText->SetText(FText::FromString(Hint));
	}

	if (ActionSlotBarBox)
	{
		ActionSlotBarBox->ClearChildren();
		for (int32 SlotIdx = 0; SlotIdx < UAbilityComponent::DefaultActionBarSize; ++SlotIdx)
		{
			UAbilityDefinition* Assigned = Abilities->GetAbilityInSlot(SlotIdx);
			UButton* SlotBtn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
			UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			const FString Name = Assigned ? Assigned->DisplayName.ToString() : TEXT("Empty");
			Label->SetText(FText::FromString(FString::Printf(TEXT("[%d] %s"), SlotIdx + 1, *Name)));
			FSlateFontInfo Font = Label->GetFont();
			Font.Size = 10;
			Label->SetFont(Font);
			SlotBtn->AddChild(Label);
			SlotBtn->SetBackgroundColor(SlotIdx == SelectedActionSlot
				? FLinearColor(0.85f, 0.65f, 0.15f, 1.0f)
				: FLinearColor(0.16f, 0.20f, 0.28f, 1.0f));

			UMenuActionProxy* Proxy = NewObject<UMenuActionProxy>(this);
			Proxy->ActionTag = TEXT("SelectActionSlot");
			Proxy->Index = SlotIdx;
			Proxy->OnTriggered.BindUObject(this, &UAbilityTreeWidget::HandleProxyAction);
			ActionProxies.Add(Proxy);
			SlotBtn->OnClicked.AddDynamic(Proxy, &UMenuActionProxy::HandleClicked);

			if (UHorizontalBoxSlot* HSlot = ActionSlotBarBox->AddChildToHorizontalBox(SlotBtn))
			{
				HSlot->SetPadding(FMargin(2.0f, 0.0f));
			}
		}
	}

	if (AbilityNodesBox)
	{
		AbilityNodesBox->ClearChildren();
		for (int32 i = 0; i < Abilities->AllClassAbilities.Num(); ++i)
		{
			UAbilityDefinition* Ability = Abilities->AllClassAbilities[i];
			if (!Ability) continue;

			const bool bUnlocked = Abilities->IsAbilityKnown(Ability);
			const int32 AssignedSlot = Abilities->FindSlotForAbility(Ability);
			const FString TierLabel = Ability->bIsStartingAbility
				? TEXT("STARTING")
				: FString::Printf(TEXT("TIER %d"), Ability->ProgressionTier);
			const FString SlotLabel = AssignedSlot != INDEX_NONE
				? FString::Printf(TEXT("  [Bar Slot %d]"), AssignedSlot + 1)
				: (bUnlocked ? TEXT("  [Unlocked - Click to Assign]") : FString::Printf(TEXT("  [LOCKED - %s]"), *Ability->UnlockSourceLabel.ToString()));
			const FString MetaLine = FString::Printf(TEXT("Mana: %.0f  |  Cooldown: %.0fs  |  %s"),
				Ability->ManaCost,
				Ability->Cooldown,
				Ability->bTriggersGlobalCooldown ? TEXT("GCD") : TEXT("Off-GCD"));

			UButton* NodeBtn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
			UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			Label->SetText(FText::FromString(FString::Printf(TEXT("%s  —  %s%s\n%s\n%s"),
				*TierLabel,
				*Ability->DisplayName.ToString(),
				*SlotLabel,
				*MetaLine,
				*Ability->Description.ToString())));
			FSlateFontInfo Font = Label->GetFont();
			Font.Size = 11;
			Label->SetFont(Font);
			NodeBtn->AddChild(Label);
			NodeBtn->SetIsEnabled(bUnlocked);
			NodeBtn->SetBackgroundColor(bUnlocked
				? FLinearColor(0.14f, 0.30f, 0.22f, 1.0f)
				: FLinearColor(0.16f, 0.16f, 0.18f, 0.85f));

			UMenuActionProxy* Proxy = NewObject<UMenuActionProxy>(this);
			Proxy->ActionTag = TEXT("AssignAbility");
			Proxy->Index = i;
			Proxy->OnTriggered.BindUObject(this, &UAbilityTreeWidget::HandleProxyAction);
			ActionProxies.Add(Proxy);
			NodeBtn->OnClicked.AddDynamic(Proxy, &UMenuActionProxy::HandleClicked);

			AbilityNodesBox->AddChild(NodeBtn);
		}
	}
}

void UAbilityTreeWidget::HandleProxyAction(FName ActionTag, int32 Index)
{
	AAdventurerCharacter* Character = GetObservedCharacter();
	if (!Character) return;
	UAbilityComponent* Abilities = Character->FindComponentByClass<UAbilityComponent>();
	if (!Abilities) return;

	if (ActionTag == TEXT("SelectActionSlot"))
	{
		SelectedActionSlot = FMath::Clamp(Index, 0, UAbilityComponent::DefaultActionBarSize - 1);
		LastStatusMessage.Empty();
	}
	else if (ActionTag == TEXT("AssignAbility") && Abilities->AllClassAbilities.IsValidIndex(Index))
	{
		UAbilityDefinition* Ability = Abilities->AllClassAbilities[Index];
		if (Abilities->AssignAbilityToSlot(Ability, SelectedActionSlot))
		{
			LastStatusMessage = FString::Printf(TEXT("Assigned %s to Slot [%d]"), *Ability->DisplayName.ToString(), SelectedActionSlot + 1);
		}
		else
		{
			LastStatusMessage = TEXT("Unlock this ability first (Vendor or Boss kill)");
		}
	}
	RefreshAbilityTree();
}

void UAbilityTreeWidget::HandleCloseClicked()
{
	if (AAdventurerCharacter* Character = GetObservedCharacter())
	{
		Character->CloseAllMenus();
	}
}
