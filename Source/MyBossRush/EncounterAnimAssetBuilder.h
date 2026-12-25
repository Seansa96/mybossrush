// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "EncounterAnimAssetBuilder.generated.h"

UCLASS()
class MYBOSSRUSH_API UEncounterAnimAssetBuilder : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category="Encounter|Editor")
	static bool BuildSwordPreview();
	UFUNCTION(BlueprintCallable, Category = "Encounter|Editor")
	static bool BuildEncounterAnimationAssets();

	UFUNCTION(BlueprintCallable, Category = "Encounter|Editor")
	static bool BuildEncounterBlueprintAndUIAssets();

	/** Creates new commerce layouts only; never rebuilds or replaces existing authored trees. */
	UFUNCTION(BlueprintCallable, Category="Encounter|Editor")
	static bool BuildCommerceUIAssets();

	/** Creates 2D directional locomotion BlendSpace (with backpedal clips) and wires Orientation Warping into ABP_Adventurer without touching sword swing montages. */
	UFUNCTION(BlueprintCallable, Category = "Encounter|Editor")
	static bool BuildAdventurerLocomotionAssets();
};
