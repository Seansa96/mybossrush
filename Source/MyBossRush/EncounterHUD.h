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

	// World Nameplates & 3D Target Clarity
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Nameplates")
	bool bShowWorldNameplates = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Nameplates")
	bool bShowGroundTargetRing = true;

	/** Vertical padding (cm) above Sevarog's head for his world nameplate. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Nameplates", meta = (ClampMin = "-100.0", ClampMax = "200.0", UIMin = "-50.0", UIMax = "120.0"))
	float BossNameplateZPadding = 24.0f;

	/** Vertical padding (cm) above each Runestone's mesh top for its world nameplate. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Nameplates", meta = (ClampMin = "-100.0", ClampMax = "200.0", UIMin = "-50.0", UIMax = "100.0"))
	float RunestoneNameplateZPadding = 16.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Nameplates")
	FLinearColor TargetedNameplateBorderColor = FLinearColor(1.0f, 0.88f, 0.22f, 1.0f);

	/** World nameplate cast bar color when the cast CAN be interrupted (Red by default). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Nameplates|Interrupt")
	FLinearColor NameplateInterruptibleCastColor = FLinearColor(0.95f, 0.08f, 0.12f, 1.0f);

	/** World nameplate cast bar color when the cast CANNOT be interrupted. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Nameplates|Interrupt")
	FLinearColor NameplateUninterruptibleCastColor = FLinearColor(0.88f, 0.46f, 0.10f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Targeting")
	FLinearColor TargetRingColor = FLinearColor(1.0f, 0.20f, 0.16f, 0.92f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Targeting", meta = (ClampMin = "30.0", UIMin = "50.0", UIMax = "250.0"))
	float TargetRingRadiusBoss = 115.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HUD|Targeting", meta = (ClampMin = "30.0", UIMin = "40.0", UIMax = "200.0"))
	float TargetRingRadiusRunestone = 80.0f;

	UPROPERTY(BlueprintReadOnly, Transient, Category = "HUD")
	TObjectPtr<UEncounterHUDWidget> HUDWidgetInstance;

	UPROPERTY(BlueprintReadOnly, Transient, Category = "HUD|Menus")
	TObjectPtr<UInventoryMenuWidget> InventoryWidgetInstance;

	UPROPERTY(BlueprintReadOnly, Transient, Category = "HUD|Menus")
	TObjectPtr<UVendorMenuWidget> VendorWidgetInstance;

	UPROPERTY(BlueprintReadOnly, Transient, Category = "HUD|Menus")
	TObjectPtr<UAbilityTreeWidget> AbilityTreeWidgetInstance;

private:
	void CloseAllMenusInternal(bool bPlayVendorFarewell);
	void UpdateInputModeForMenus();
	void DrawBar(float X, float Y, float Width, const FString& Label, float Value, float Maximum, FLinearColor Color);
	void DrawFallbackCanvasHUD(const class AMyBossRushGameMode* Mode, APawn* Player, const class ATestEncounterBoss* Boss);

	TWeakObjectPtr<AEncounterVendorActor> ActiveMenuVendor;
};
