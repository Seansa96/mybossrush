// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AdventurerCharacter.h"
#include "MageCharacter.generated.h"

class UArcaneExergyComponent;

/**
 * First full player class: Arcane Mage.
 * Pure ranged spellcaster (no auto-attack, 2200 cm cast range) driven by Arcane Exergy,
 * planted casts & channels, Blink mobility, Spellsteal interrupts, and Evocation burn windows.
 */
UCLASS(config=Game)
class MYBOSSRUSH_API AMageCharacter : public AAdventurerCharacter
{
	GENERATED_BODY()

public:
	AMageCharacter();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mage")
	TObjectPtr<UArcaneExergyComponent> ArcaneExergyComponent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mage|Abilities")
	TObjectPtr<UAbilityDefinition> ArcaneBlastDefinition;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mage|Abilities")
	TObjectPtr<UAbilityDefinition> ArcaneMissilesDefinition;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mage|Abilities")
	TObjectPtr<UAbilityDefinition> ArcanePulseDefinition;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mage|Abilities")
	TObjectPtr<UAbilityDefinition> ArcaneWrathDefinition;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mage|Abilities")
	TObjectPtr<UAbilityDefinition> SpellstealDefinition;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mage|Abilities")
	TObjectPtr<UAbilityDefinition> BlinkDefinition;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mage|Abilities")
	TObjectPtr<UAbilityDefinition> ArcaneWardDefinition;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mage|Abilities")
	TObjectPtr<UAbilityDefinition> EvocationDefinition;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mage|Spellsteal")
	TObjectPtr<UAbilityDefinition> StolenSoulBoltDefinition;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mage|Spellsteal")
	TObjectPtr<UAbilityDefinition> StolenEternalRageDefinition;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mage|Spellsteal")
	TObjectPtr<UAbilityDefinition> StolenArcaneSurgeDefinition;

protected:
	virtual void InitializeClassLoadout() override;
};
