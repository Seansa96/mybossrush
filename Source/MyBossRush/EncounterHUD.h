// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "EncounterHUD.generated.h"

class AEncounterVendorActor;
class UAbilityTreeWidget;
class UEncounterHUDWidget;
class UInventoryMenuWidget;
class UVendorMenuWidget;

UCLASS()
class MYBOSSRUSH_API AEncounterHUD : public AHUD
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void DrawHUD() override;

	UFUNCTION(BlueprintCallable, Category = "HUD|Menus")
	void ToggleInventoryMenu();

	UFUNCTION(BlueprintCallable, Category = "HUD|Menus")
	void ToggleAbilityTreeMenu();

	UFUNCTION(BlueprintCallable, Category = "HUD|Menus")
	void OpenVendorMenu(AEncounterVendorActor* Vendor);

	UFUNCTION(BlueprintCallable, Category = "HUD|Menus")
	void CloseAllMenus();

	UFUNCTION(BlueprintPure, Category = "HUD|Menus")
	bool IsAnyMenuOpen() const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD")
	TSubclassOf<UEncounterHUDWidget> HUDWidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Menus")
	TSubclassOf<UInventoryMenuWidget> InventoryWidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Menus")
	TSubclassOf<UVendorMenuWidget> VendorWidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Menus")
	TSubclassOf<UAbilityTreeWidget> AbilityTreeWidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD")
	bool bUseFallbackCanvasHUD = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Telegraph")
	FLinearColor ConeStartColor = FLinearColor::Yellow;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Telegraph")
	FLinearColor ConeEndColor = FLinearColor::Red;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Telegraph", meta = (ClampMin = "0.0", ClampMax = "1.0", UIMin = "0.0", UIMax = "1.0"))
	float ConeFillAlpha = 0.28f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Telegraph")
	FLinearColor LaserTrackColor = FLinearColor(0.75f, 0.22f, 0.95f, 0.20f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Telegraph")
	FLinearColor LaserLockColor = FLinearColor(1.0f, 0.22f, 0.40f, 0.42f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Telegraph")
	FLinearColor LaserFireColor = FLinearColor(1.0f, 0.85f, 1.0f, 0.78f);

	UPROPERTY(BlueprintReadOnly, Transient, Category = "HUD")
	TObjectPtr<UEncounterHUDWidget> HUDWidgetInstance;

	UPROPERTY(BlueprintReadOnly, Transient, Category = "HUD|Menus")
	TObjectPtr<UInventoryMenuWidget> InventoryWidgetInstance;

	UPROPERTY(BlueprintReadOnly, Transient, Category = "HUD|Menus")
	TObjectPtr<UVendorMenuWidget> VendorWidgetInstance;

	UPROPERTY(BlueprintReadOnly, Transient, Category = "HUD|Menus")
	TObjectPtr<UAbilityTreeWidget> AbilityTreeWidgetInstance;

private:
	void UpdateInputModeForMenus();
	void DrawBar(float X, float Y, float Width, const FString& Label, float Value, float Maximum, FLinearColor Color);
	void DrawFallbackCanvasHUD(const class AMyBossRushGameMode* Mode, APawn* Player, const class ATestEncounterBoss* Boss);
};
