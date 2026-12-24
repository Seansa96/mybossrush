// Copyright Epic Games, Inc. All Rights Reserved.

#include "EncounterHUD.h"
#include "AbilityTreeWidget.h"
#include "EncounterHUDWidget.h"
#include "EncounterVendorActor.h"
#include "InventoryMenuWidget.h"
#include "VendorMenuWidget.h"
#include "MyBossRushGameMode.h"
#include "TestEncounterBoss.h"
#include "HealthComponent.h"
#include "ResourceComponent.h"
#include "AbilityDefinition.h"
#include "AbilityComponent.h"
#include "CombatTargetingComponent.h"
#include "DodgeComponent.h"
#include "ShacklesRunestoneActor.h"
#include "ShadowLaserEyeActor.h"
#include "Blueprint/UserWidget.h"
#include "EngineUtils.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Texture.h"
#include "CanvasItem.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"

void AEncounterHUD::BeginPlay()
{
	Super::BeginPlay();

	if (!HUDWidgetClass)
	{
		HUDWidgetClass = LoadClass<UEncounterHUDWidget>(nullptr, TEXT("/Game/UI/WBP_EncounterHUD.WBP_EncounterHUD_C"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (!InventoryWidgetClass)
	{
		InventoryWidgetClass = LoadClass<UInventoryMenuWidget>(nullptr, TEXT("/Game/UI/WBP_InventoryMenu.WBP_InventoryMenu_C"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (!VendorWidgetClass)
	{
		VendorWidgetClass = LoadClass<UVendorMenuWidget>(nullptr, TEXT("/Game/UI/WBP_VendorMenu.WBP_VendorMenu_C"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
	if (!AbilityTreeWidgetClass)
	{
		AbilityTreeWidgetClass = LoadClass<UAbilityTreeWidget>(nullptr, TEXT("/Game/UI/WBP_AbilityTree.WBP_AbilityTree_C"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	if (HUDWidgetClass && PlayerOwner && PlayerOwner->IsLocalController())
	{
		HUDWidgetInstance = CreateWidget<UEncounterHUDWidget>(PlayerOwner, HUDWidgetClass);
		if (HUDWidgetInstance)
		{
			HUDWidgetInstance->AddToViewport();
		}
	}
}

void AEncounterHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CloseAllMenus();
	if (HUDWidgetInstance)
	{
		HUDWidgetInstance->RemoveFromParent();
		HUDWidgetInstance = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

bool AEncounterHUD::IsAnyMenuOpen() const
{
	return (InventoryWidgetInstance && InventoryWidgetInstance->IsInViewport())
		|| (VendorWidgetInstance && VendorWidgetInstance->IsInViewport())
		|| (AbilityTreeWidgetInstance && AbilityTreeWidgetInstance->IsInViewport());
}

void AEncounterHUD::UpdateInputModeForMenus()
{
	if (!PlayerOwner || !PlayerOwner->IsLocalController()) return;
	const bool bMenuOpen = IsAnyMenuOpen();
	PlayerOwner->bShowMouseCursor = bMenuOpen;
	PlayerOwner->SetIgnoreLookInput(bMenuOpen);
	if (bMenuOpen)
	{
		FInputModeGameAndUI InputMode;
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		InputMode.SetHideCursorDuringCapture(false);
		PlayerOwner->SetInputMode(InputMode);
	}
	else
	{
		FInputModeGameOnly InputMode;
		PlayerOwner->SetInputMode(InputMode);
	}
}

void AEncounterHUD::CloseAllMenus()
{
	if (InventoryWidgetInstance && InventoryWidgetInstance->IsInViewport())
	{
		InventoryWidgetInstance->RemoveFromParent();
	}
	if (VendorWidgetInstance && VendorWidgetInstance->IsInViewport())
	{
		VendorWidgetInstance->RemoveFromParent();
	}
	if (AbilityTreeWidgetInstance && AbilityTreeWidgetInstance->IsInViewport())
	{
		AbilityTreeWidgetInstance->RemoveFromParent();
	}
	UpdateInputModeForMenus();
}

void AEncounterHUD::ToggleInventoryMenu()
{
	if (!PlayerOwner || !PlayerOwner->IsLocalController() || !InventoryWidgetClass) return;
	const bool bWasOpen = InventoryWidgetInstance && InventoryWidgetInstance->IsInViewport();
	CloseAllMenus();
	if (!bWasOpen)
	{
		if (!InventoryWidgetInstance)
		{
			InventoryWidgetInstance = CreateWidget<UInventoryMenuWidget>(PlayerOwner, InventoryWidgetClass);
		}
		if (InventoryWidgetInstance)
		{
			InventoryWidgetInstance->AddToViewport(10);
			InventoryWidgetInstance->RefreshInventory();
		}
	}
	UpdateInputModeForMenus();
}

void AEncounterHUD::ToggleAbilityTreeMenu()
{
	if (!PlayerOwner || !PlayerOwner->IsLocalController() || !AbilityTreeWidgetClass) return;
	const bool bWasOpen = AbilityTreeWidgetInstance && AbilityTreeWidgetInstance->IsInViewport();
	CloseAllMenus();
	if (!bWasOpen)
	{
		if (!AbilityTreeWidgetInstance)
		{
			AbilityTreeWidgetInstance = CreateWidget<UAbilityTreeWidget>(PlayerOwner, AbilityTreeWidgetClass);
		}
		if (AbilityTreeWidgetInstance)
		{
			AbilityTreeWidgetInstance->AddToViewport(10);
			AbilityTreeWidgetInstance->RefreshAbilityTree();
		}
	}
	UpdateInputModeForMenus();
}

void AEncounterHUD::OpenVendorMenu(AEncounterVendorActor* Vendor)
{
	if (!Vendor || !PlayerOwner || !PlayerOwner->IsLocalController() || !VendorWidgetClass) return;
	const bool bWasOpen = VendorWidgetInstance && VendorWidgetInstance->IsInViewport();
	CloseAllMenus();
	if (!bWasOpen)
	{
		if (!VendorWidgetInstance)
		{
			VendorWidgetInstance = CreateWidget<UVendorMenuWidget>(PlayerOwner, VendorWidgetClass);
		}
		if (VendorWidgetInstance)
		{
			VendorWidgetInstance->AddToViewport(10);
			VendorWidgetInstance->SetVendor(Vendor);
		}
	}
	UpdateInputModeForMenus();
}

void AEncounterHUD::DrawBar(float X, float Y, float Width, const FString& Label, float Value, float Maximum, FLinearColor Color)
{
	DrawRect(FLinearColor(0.02f, 0.02f, 0.02f, 0.85f), X, Y, Width, 26.0f);
	DrawRect(Color, X, Y, Width * FMath::Clamp(Maximum > 0.0f ? Value / Maximum : 0.0f, 0.0f, 1.0f), 26.0f);
	const FString Text = Label == TEXT("Cleave") ? FString::Printf(TEXT("Cleave  %.1fs"), Value) : FString::Printf(TEXT("%s  %.0f / %.0f"), *Label, Value, Maximum);
	DrawText(Text, FLinearColor::White, X + 6, Y + 4, GEngine->GetSmallFont());
}

void AEncounterHUD::DrawFallbackCanvasHUD(const AMyBossRushGameMode* Mode, APawn* Player, const ATestEncounterBoss* Boss)
{
	const float Width = FMath::Min(340.0f, Canvas->ClipX - 32.0f);
	if (IsValid(Boss) && !Mode->IsInLobby())
	{
		const FString BossName = Boss->BossDisplayName.IsEmpty() ? TEXT("Sevarog") : Boss->BossDisplayName;
		DrawBar((Canvas->ClipX - Width) * 0.5f, 20, Width, BossName, Boss->Health->CurrentHealth, Boss->Health->MaxHealth, FLinearColor(0.65f, 0.08f, 0.12f));
		if (Boss->IsWindingUp()) DrawBar((Canvas->ClipX - Width) * 0.5f, 52, Width, TEXT("Cleave"), (1.0f - Boss->GetWindupProgress()) * Boss->GetWindupDuration(), Boss->GetWindupDuration(), FLinearColor(0.9f, 0.35f, 0.05f));
	}
	float Y = Canvas->ClipY - 160.0f;
	if (const auto* Health = Player->FindComponentByClass<UHealthComponent>())
		DrawBar(16, Y, Width, TEXT("Health"), Health->CurrentHealth, Health->MaxHealth, FLinearColor(0.08f, 0.5f, 0.22f));
	Y += 32;
	if (const auto* Resource = Player->FindComponentByClass<UResourceComponent>())
		DrawBar(16, Y, Width, TEXT("Mana"), Resource->GetCurrentResource(EResourceType::Mana), Resource->GetMaxResource(EResourceType::Mana), FLinearColor(0.05f, 0.35f, 0.75f));
	Y = Canvas->ClipY - 66.0f;
	const float CombatX = FMath::Max(16.0f, (Canvas->ClipX - Width) * 0.5f);
	if (const auto* Dodge = Player->FindComponentByClass<UDodgeComponent>())
	{
		DrawText(FString::Printf(TEXT("Dodge  %d / %d   Recharge %.0f%% %s"), Dodge->CurrentCharges, Dodge->MaxCharges, Dodge->GetRechargeProgress() * 100.0f, Dodge->IsInvulnerable() ? TEXT("INVULNERABLE") : (Dodge->IsDodging() ? TEXT("Rolling") : TEXT(""))), FLinearColor::White, CombatX, Y, GEngine->GetSmallFont());
	}
	Y += 24;
	if (const auto* Ability = Player->FindComponentByClass<UAbilityComponent>())
	{
		const float GCD = Ability->GetGlobalCooldownRemaining();
		const auto* Resource = Player->FindComponentByClass<UResourceComponent>();
		const UAbilityDefinition* Strike = Ability->KnownAbilities.Num() > 0 ? Ability->KnownAbilities[0].Get() : nullptr;
		const bool bInsufficientMana = Strike && (!Resource || !Resource->CanSpendResource(EResourceType::Mana, Strike->ManaCost));
		const FString Status = !Ability->bCombatEnabled ? TEXT("Inactive") : bInsufficientMana ? TEXT("Insufficient mana") : Ability->GetQueuedAbility() ? TEXT("Queued") : GCD > 0 ? FString::Printf(TEXT("Cooldown %.1fs"), GCD) : TEXT("Ready");
		DrawText(TEXT("Strike  ") + Status, bInsufficientMana ? FLinearColor::Yellow : FLinearColor::White, CombatX, Y, GEngine->GetSmallFont());
	}
	if (!Mode->EncounterMessage.IsEmpty())
	{
		float TextWidth = 0, TextHeight = 0;
		GetTextSize(Mode->EncounterMessage, TextWidth, TextHeight, GEngine->GetMediumFont());
		DrawText(Mode->EncounterMessage, FLinearColor::White, FMath::Max(8.0f, (Canvas->ClipX - TextWidth) * 0.5f), Canvas->ClipY * 0.3f, GEngine->GetMediumFont());
	}
}

void AEncounterHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas || !PlayerOwner || !GEngine) return;
	const auto* Mode = GetWorld()->GetAuthGameMode<AMyBossRushGameMode>();
	APawn* Player = PlayerOwner->GetPawn();
	if (!Mode || !Player) return;
	const auto* Boss = Mode->Boss.Get();
	if (IsValid(Boss) && Boss->IsWindingUp() && !Boss->Health->IsDead())
	{
		TArray<FVector> Points;
		Boss->GetConeVertices(Points);
		for (int32 Index = 1; Index + 1 < Points.Num(); ++Index)
		{
			FVector2D A, B, C;
			if (PlayerOwner->ProjectWorldLocationToScreen(Points[0], A, true) &&
				PlayerOwner->ProjectWorldLocationToScreen(Points[Index], B, true) &&
				PlayerOwner->ProjectWorldLocationToScreen(Points[Index + 1], C, true))
			{
				FCanvasTriangleItem Triangle(A, B, C, GWhiteTexture);
				FLinearColor Color = FMath::Lerp(ConeStartColor, ConeEndColor, Boss->GetWindupProgress());
				Color.A = ConeFillAlpha;
				Triangle.SetColor(Color);
				Triangle.BlendMode = SE_BLEND_Translucent;
				Canvas->DrawItem(Triangle);
			}
		}
	}

	// Project WoW Fyrakk-style Blaze Line ground corridors for all active Shadow Laser eyeballs.
	// Subdivide along BeamLength so segments remain visible even when the eyeball or far endpoint is behind the camera.
	for (TActorIterator<AShadowLaserEyeActor> It(GetWorld()); It; ++It)
	{
		const AShadowLaserEyeActor* Eye = *It;
		if (!IsValid(Eye)) continue;
		const EShadowLaserPhase LaserPhase = Eye->GetLaserPhase();
		if (LaserPhase != EShadowLaserPhase::Tracking && LaserPhase != EShadowLaserPhase::Locked && LaserPhase != EShadowLaserPhase::Firing)
		{
			continue;
		}
		const FLinearColor FillColor = (LaserPhase == EShadowLaserPhase::Firing)
			? LaserFireColor
			: (LaserPhase == EShadowLaserPhase::Locked ? LaserLockColor : LaserTrackColor);
		constexpr int32 NumSegments = 24;
		TArray<FVector> Quad;
		for (int32 Seg = 0; Seg < NumSegments; ++Seg)
		{
			const float T0 = static_cast<float>(Seg) / static_cast<float>(NumSegments);
			const float T1 = static_cast<float>(Seg + 1) / static_cast<float>(NumSegments);
			Eye->GetBeamGroundSegmentQuad(T0, T1, Quad);
			if (Quad.Num() == 4)
			{
				FVector2D P0, P1, P2, P3;
				if (PlayerOwner->ProjectWorldLocationToScreen(Quad[0], P0, true) &&
					PlayerOwner->ProjectWorldLocationToScreen(Quad[1], P1, true) &&
					PlayerOwner->ProjectWorldLocationToScreen(Quad[2], P2, true) &&
					PlayerOwner->ProjectWorldLocationToScreen(Quad[3], P3, true))
				{
					FCanvasTriangleItem TriA(P0, P1, P2, GWhiteTexture);
					TriA.SetColor(FillColor);
					TriA.BlendMode = SE_BLEND_Translucent;
					Canvas->DrawItem(TriA);

					FCanvasTriangleItem TriB(P0, P2, P3, GWhiteTexture);
					TriB.SetColor(FillColor);
					TriB.BlendMode = SE_BLEND_Translucent;
					Canvas->DrawItem(TriB);
				}
			}
		}
	}

	// Project floating HP bars above living Shackles of Night Runestones
	const UCombatTargetingComponent* Targeting = Player->FindComponentByClass<UCombatTargetingComponent>();
	const AActor* CurrentTarget = Targeting ? Targeting->GetCurrentTarget() : nullptr;
	for (TActorIterator<AShacklesRunestoneActor> It(GetWorld()); It; ++It)
	{
		const AShacklesRunestoneActor* Stone = *It;
		if (!IsValid(Stone) || !Stone->IsAlive()) continue;
		FVector2D ScreenPos;
		if (PlayerOwner->ProjectWorldLocationToScreen(Stone->GetActorLocation() + FVector(0.0f, 0.0f, 165.0f), ScreenPos, true))
		{
			const bool bTargeted = (CurrentTarget == Stone);
			const float BarW = 148.0f;
			const float BarH = 18.0f;
			const float X = ScreenPos.X - BarW * 0.5f;
			const float Y = ScreenPos.Y - BarH;
			if (bTargeted)
			{
				DrawRect(FLinearColor(1.0f, 0.85f, 0.20f, 0.95f), X - 2.0f, Y - 2.0f, BarW + 4.0f, BarH + 4.0f);
			}
			DrawRect(FLinearColor(0.04f, 0.02f, 0.06f, 0.88f), X, Y, BarW, BarH);
			const float Pct = Stone->Health->MaxHealth > 0.0f ? FMath::Clamp(Stone->Health->CurrentHealth / Stone->Health->MaxHealth, 0.0f, 1.0f) : 0.0f;
			DrawRect(FLinearColor(0.65f, 0.20f, 0.92f, 1.0f), X, Y, BarW * Pct, BarH);
			const FString Label = FString::Printf(TEXT("%sRunestone %.0f/%.0f"), bTargeted ? TEXT("[TARGET] ") : TEXT(""), Stone->Health->CurrentHealth, Stone->Health->MaxHealth);
			DrawText(Label, FLinearColor::White, X + 4.0f, Y + 1.0f, GEngine->GetSmallFont());
		}
	}

	if (!IsValid(HUDWidgetInstance) && bUseFallbackCanvasHUD)
	{
		DrawFallbackCanvasHUD(Mode, Player, Boss);
	}
}
