// Copyright Epic Games, Inc. All Rights Reserved.

#include "AbilityTreeWidget.h"
#include "AbilityComponent.h"
#include "AbilityDefinition.h"
#include "AdventurerCharacter.h"
#include "MenuActionProxy.h"
#include "MenuEntryWidget.h"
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
		StatusText->SetText(FText::FromString(LastStatusMessage));
	}

	if (ActionSlotBarBox)
	{
		ActionSlotBarBox->ClearChildren();
		for (int32 SlotIdx = 0; SlotIdx < UAbilityComponent::DefaultActionBarSize; ++SlotIdx)
		{
			UAbilityDefinition* Assigned = Abilities->GetAbilityInSlot(SlotIdx);
			UMenuEntryWidget* SlotBtn = WidgetTree->ConstructWidget<UMenuEntryWidget>(EntryWidgetClass ? EntryWidgetClass.Get() : UMenuEntryWidget::StaticClass());
			SlotBtn->RowWidth = ActionSlotSize.X; SlotBtn->RowHeight = ActionSlotSize.Y; SlotBtn->IconSize = ActionSlotIconSize; SlotBtn->ContentPadding = 5.f;
			SlotBtn->Configure(FText::AsNumber(SlotIdx + 1), FText::GetEmpty(), Assigned ? Assigned->Icon.Get() : nullptr,
				UMenuEntryWidget::AbilityTooltip(Assigned), false, SlotIdx == SelectedActionSlot);

			UMenuActionProxy* Proxy = NewObject<UMenuActionProxy>(this);
			Proxy->ActionTag = TEXT("SelectActionSlot");
			Proxy->Index = SlotIdx;
			Proxy->OnTriggered.BindUObject(this, &UAbilityTreeWidget::HandleProxyAction);
			ActionProxies.Add(Proxy);
			SlotBtn->OnActivated.AddDynamic(Proxy, &UMenuActionProxy::HandleClicked);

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
			const FString SlotLabel = AssignedSlot != INDEX_NONE
				? FString::Printf(TEXT("Action slot %d"), AssignedSlot + 1)
				: (bUnlocked ? TEXT("Unlocked") : TEXT("Locked"));
			UMenuEntryWidget* NodeBtn = WidgetTree->ConstructWidget<UMenuEntryWidget>(EntryWidgetClass ? EntryWidgetClass.Get() : UMenuEntryWidget::StaticClass());
			NodeBtn->RowWidth = AbilityRowWidth;
			NodeBtn->Configure(Ability->DisplayName, FText::FromString(SlotLabel), Ability->Icon, UMenuEntryWidget::AbilityTooltip(Ability));
			if (!bUnlocked) NodeBtn->SetRenderOpacity(.6f);

			UMenuActionProxy* Proxy = NewObject<UMenuActionProxy>(this);
			Proxy->ActionTag = TEXT("AssignAbility");
			Proxy->Index = i;
			Proxy->OnTriggered.BindUObject(this, &UAbilityTreeWidget::HandleProxyAction);
			ActionProxies.Add(Proxy);
			NodeBtn->OnActivated.AddDynamic(Proxy, &UMenuActionProxy::HandleClicked);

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
			LastStatusMessage = TEXT("Ability is locked");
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
