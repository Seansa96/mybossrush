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
#include "ArcaneExergyComponent.h"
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
#include "Components/CapsuleComponent.h"
#include "DrawDebugHelpers.h"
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
	CloseAllMenusInternal(false);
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
	CloseAllMenusInternal(true);
}

void AEncounterHUD::CloseAllMenusInternal(bool bPlayVendorFarewell)
{
	const bool bVendorWasOpen = VendorWidgetInstance && VendorWidgetInstance->IsInViewport();
	AEncounterVendorActor* ClosingVendor = ActiveMenuVendor.Get();
	ActiveMenuVendor.Reset();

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
	if (bVendorWasOpen && bPlayVendorFarewell && IsValid(ClosingVendor))
	{
		ClosingVendor->PlayFarewellVoice();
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
	const bool bTogglingSameVendorClosed = bWasOpen && ActiveMenuVendor.Get() == Vendor;
	CloseAllMenusInternal(bTogglingSameVendorClosed);
	if (!bTogglingSameVendorClosed)
	{
		if (!VendorWidgetInstance)
		{
			VendorWidgetInstance = CreateWidget<UVendorMenuWidget>(PlayerOwner, VendorWidgetClass);
		}
		if (VendorWidgetInstance)
		{
			VendorWidgetInstance->AddToViewport(10);
			VendorWidgetInstance->SetVendor(Vendor);
			ActiveMenuVendor = Vendor;
			Vendor->PlayGreetingVoice();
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

	// 3D Ground Target Ring + Tight World Nameplates (Sevarog + Shackles Runestones)
	const UCombatTargetingComponent* Targeting = Player->FindComponentByClass<UCombatTargetingComponent>();
	const AActor* CurrentTarget = Targeting ? Targeting->GetCurrentTarget() : nullptr;

	// Draw crisp WoW-style ground target circle under the currently targeted actor
	if (bShowGroundTargetRing && IsValid(CurrentTarget) && !Mode->IsInLobby())
	{
		const ATestEncounterBoss* TargetBoss = Cast<ATestEncounterBoss>(CurrentTarget);
		const AShacklesRunestoneActor* TargetStone = Cast<AShacklesRunestoneActor>(CurrentTarget);
		const bool bValidCombatTarget = (TargetBoss && TargetBoss->Health && !TargetBoss->Health->IsDead() && !TargetBoss->IsSuspendedInAir())
			|| (TargetStone && TargetStone->IsAlive());
		if (bValidCombatTarget)
		{
			const float RingRadius = TargetBoss ? TargetRingRadiusBoss : TargetRingRadiusRunestone;
			const float RingZ = IsValid(Boss) ? (Boss->GetGroundZ() + 4.0f) : 6.0f;
			const FVector Center(CurrentTarget->GetActorLocation().X, CurrentTarget->GetActorLocation().Y, RingZ);
			const float Pulse = 0.88f + 0.12f * FMath::Sin(GetWorld()->GetTimeSeconds() * 6.0f);
			const FColor OuterCol = TargetRingColor.ToFColor(true);
			const FColor InnerCol = TargetedNameplateBorderColor.ToFColor(true);
			constexpr int32 RingSegments = 36;
			for (int32 Seg = 0; Seg < RingSegments; ++Seg)
			{
				const float A0 = (TWO_PI * Seg) / RingSegments;
				const float A1 = (TWO_PI * (Seg + 1)) / RingSegments;
				const FVector P0 = Center + FVector(FMath::Cos(A0) * RingRadius, FMath::Sin(A0) * RingRadius, 0.0f);
				const FVector P1 = Center + FVector(FMath::Cos(A1) * RingRadius, FMath::Sin(A1) * RingRadius, 0.0f);
				DrawDebugLine(GetWorld(), P0, P1, OuterCol, false, -1.0f, 0, 5.0f);

				const float InnerR = RingRadius * 0.86f * Pulse;
				const FVector I0 = Center + FVector(FMath::Cos(A0) * InnerR, FMath::Sin(A0) * InnerR, 1.0f);
				const FVector I1 = Center + FVector(FMath::Cos(A1) * InnerR, FMath::Sin(A1) * InnerR, 1.0f);
				DrawDebugLine(GetWorld(), I0, I1, InnerCol, false, -1.0f, 0, 2.5f);
			}
		}
	}

	// Draw tight world nameplate + cast bar directly above Sevarog
	if (bShowWorldNameplates && IsValid(Boss) && !Mode->IsInLobby() && Boss->Health && !Boss->Health->IsDead())
	{
		const FVector BossAnchor = Boss->GetActorLocation() + FVector(0.0f, 0.0f, 125.0f + BossNameplateZPadding);
		FVector2D ScreenPos;
		if (PlayerOwner->ProjectWorldLocationToScreen(BossAnchor, ScreenPos, true))
		{
			const bool bTargeted = (CurrentTarget == Boss);
			const float BarW = bTargeted ? 196.0f : 148.0f;
			const float BarH = bTargeted ? 20.0f : 15.0f;
			const float X = ScreenPos.X - BarW * 0.5f;
			const float Y = ScreenPos.Y - BarH;
			const float Alpha = bTargeted ? 1.0f : 0.72f;

			if (bTargeted)
			{
				FLinearColor BorderCol = TargetedNameplateBorderColor;
				BorderCol.A = 0.98f;
				DrawRect(BorderCol, X - 3.0f, Y - 3.0f, BarW + 6.0f, BarH + 6.0f);
			}
			DrawRect(FLinearColor(0.03f, 0.03f, 0.04f, 0.88f * Alpha), X, Y, BarW, BarH);
			const float Pct = Boss->Health->MaxHealth > 0.0f ? FMath::Clamp(Boss->Health->CurrentHealth / Boss->Health->MaxHealth, 0.0f, 1.0f) : 0.0f;
			DrawRect(FLinearColor(0.76f, 0.10f, 0.14f, Alpha), X, Y, BarW * Pct, BarH);

			const FString BossTitle = Boss->BossDisplayName.IsEmpty() ? TEXT("Sevarog") : Boss->BossDisplayName;
			const FString Label = bTargeted
				? FString::Printf(TEXT(">> %s  %.0f%% <<"), *BossTitle, Pct * 100.0f)
				: FString::Printf(TEXT("%s  %.0f%%"), *BossTitle, Pct * 100.0f);
			DrawText(Label, FLinearColor(1.0f, 1.0f, 1.0f, Alpha), X + 5.0f, Y + 2.0f, GEngine->GetSmallFont());

			// Plater-style world nameplate cast bar right under Sevarog's HP bar (BRIGHT RED when interruptible!)
			if (Boss->IsCasting())
			{
				const bool bInterruptible = Boss->IsCurrentCastInterruptible();
				const float CastY = Y + BarH + 5.0f;
				const float CastH = bInterruptible ? 20.0f : 14.0f;
				const float CastFill = FMath::Clamp(1.0f - Boss->GetCurrentCastProgress(), 0.0f, 1.0f);
				if (bInterruptible)
				{
					const float Pulse = 0.55f + 0.45f * FMath::Abs(FMath::Sin(GetWorld()->GetTimeSeconds() * 11.0f));
					FLinearColor FlashCol = FMath::Lerp(NameplateInterruptibleCastColor, FLinearColor::White, 0.45f * Pulse);
					FlashCol.A = 1.0f;
					DrawRect(FlashCol, X - 3.0f, CastY - 3.0f, BarW + 6.0f, CastH + 6.0f);
				}
				DrawRect(FLinearColor(0.04f, 0.02f, 0.03f, 0.92f), X, CastY, BarW, CastH);
				DrawRect(bInterruptible ? NameplateInterruptibleCastColor : NameplateUninterruptibleCastColor, X, CastY, BarW * CastFill, CastH);
				const FString CastText = bInterruptible
					? FString::Printf(TEXT("[INTERRUPT!] %s %.1fs"), *Boss->GetCurrentCastName(), Boss->GetCurrentCastRemainingSeconds())
					: FString::Printf(TEXT("%s %.1fs"), *Boss->GetCurrentCastName(), Boss->GetCurrentCastRemainingSeconds());
				DrawText(CastText, FLinearColor::White, X + 5.0f, CastY + 2.0f, GEngine->GetSmallFont());
			}
		}
	}

	if (bShowWorldNameplates && !Mode->IsInLobby())
	{
		for (TActorIterator<ATestEncounterBoss> It(GetWorld()); It; ++It)
		{
			if (*It == Boss || It->Health->IsDead() || !It->IsCasting()) continue;
			FVector2D P;
			if (!PlayerOwner->ProjectWorldLocationToScreen(It->GetActorLocation()+FVector(0,0,125), P, true)) continue;
			const float X = P.X-70;
			DrawRect(FLinearColor::Black, X-2, P.Y-2, 144, 22);
			DrawRect(CurrentTarget == *It ? FLinearColor::Yellow : FLinearColor::Red,
				X, P.Y, 140*It->Health->CurrentHealth/It->Health->MaxHealth, 11);
			DrawRect(FLinearColor(1,.35,0), X, P.Y+13, 140*It->GetCurrentCastProgress(), 5);
			DrawText(It->BossDisplayName, FLinearColor::White, X, P.Y-20);
		}
	}

	// Draw tight world nameplates anchored snugly to the top of each living Shackles Runestone mesh
	if (bShowWorldNameplates)
	{
		for (TActorIterator<AShacklesRunestoneActor> It(GetWorld()); It; ++It)
		{
			const AShacklesRunestoneActor* Stone = *It;
			if (!IsValid(Stone) || !Stone->IsAlive()) continue;

			// Compute exact visual top of the pillar mesh (falls back to capsule half-height = 110cm)
			float TopZ = Stone->GetActorLocation().Z + 110.0f;
			if (Stone->StoneMesh && Stone->StoneMesh->Bounds.BoxExtent.Z > 1.0f)
			{
				TopZ = Stone->StoneMesh->Bounds.Origin.Z + Stone->StoneMesh->Bounds.BoxExtent.Z;
			}
			const FVector AnchorPos(Stone->GetActorLocation().X, Stone->GetActorLocation().Y, TopZ + RunestoneNameplateZPadding);

			FVector2D ScreenPos;
			if (PlayerOwner->ProjectWorldLocationToScreen(AnchorPos, ScreenPos, true))
			{
				const bool bTargeted = (CurrentTarget == Stone);
				const float BarW = bTargeted ? 176.0f : 138.0f;
				const float BarH = bTargeted ? 20.0f : 15.0f;
				const float X = ScreenPos.X - BarW * 0.5f;
				const float Y = ScreenPos.Y - BarH;
				const float Alpha = bTargeted ? 1.0f : 0.78f;

				if (bTargeted)
				{
					FLinearColor BorderCol = TargetedNameplateBorderColor;
					BorderCol.A = 0.98f;
					DrawRect(BorderCol, X - 3.0f, Y - 3.0f, BarW + 6.0f, BarH + 6.0f);
				}
				DrawRect(FLinearColor(0.04f, 0.02f, 0.06f, 0.90f * Alpha), X, Y, BarW, BarH);
				const float Pct = Stone->Health->MaxHealth > 0.0f ? FMath::Clamp(Stone->Health->CurrentHealth / Stone->Health->MaxHealth, 0.0f, 1.0f) : 0.0f;
				DrawRect(FLinearColor(0.65f, 0.20f, 0.92f, Alpha), X, Y, BarW * Pct, BarH);
				const FString Label = bTargeted
					? FString::Printf(TEXT(">> Runestone %.0f/%.0f <<"), Stone->Health->CurrentHealth, Stone->Health->MaxHealth)
					: FString::Printf(TEXT("Runestone %.0f/%.0f"), Stone->Health->CurrentHealth, Stone->Health->MaxHealth);
				DrawText(Label, FLinearColor(1.0f, 1.0f, 1.0f, Alpha), X + 5.0f, Y + 2.0f, GEngine->GetSmallFont());
			}
		}
	}

	// Player Cast/Channel Bar + Arcane Exergy / Spellsteal HUD overlays (drawn crisply above the bottom action bar)
	if (const UAbilityComponent* PlayerAbilities = Player->FindComponentByClass<UAbilityComponent>())
	{
		const float BarW = 300.0f;
		const float BarX = (Canvas->ClipX - BarW) * 0.5f;
		float OverlayY = Canvas->ClipY - 210.0f;

		if (PlayerAbilities->IsCastingOrChanneling())
		{
			const bool bChannel = PlayerAbilities->IsChanneling();
			const float Fill = PlayerAbilities->GetActiveCastProgress();
			const FLinearColor BarCol = bChannel ? FLinearColor(0.18f, 0.78f, 0.98f, 0.95f) : FLinearColor(0.58f, 0.24f, 0.96f, 0.95f);
			DrawRect(FLinearColor(0.03f, 0.02f, 0.06f, 0.90f), BarX - 2.0f, OverlayY - 2.0f, BarW + 4.0f, 26.0f);
			DrawRect(BarCol, BarX, OverlayY, BarW * Fill, 22.0f);
			const FString CastLabel = FString::Printf(TEXT("%s  %.1fs"), *PlayerAbilities->GetActiveCastDisplayName().ToString(), PlayerAbilities->GetActiveCastRemainingSeconds());
			DrawText(CastLabel, FLinearColor::White, BarX + 8.0f, OverlayY + 3.0f, GEngine->GetSmallFont());
			OverlayY -= 30.0f;
		}

		if (const UArcaneExergyComponent* Exergy = Player->FindComponentByClass<UArcaneExergyComponent>())
		{
			FLinearColor BgCol(0.06f, 0.05f, 0.14f, 0.88f);
			FLinearColor FillCol(0.45f, 0.28f, 0.95f, 0.92f);
			FString Label;
			float FillFrac = FMath::Clamp(static_cast<float>(Exergy->GetExergyStacks()) / 10.0f, 0.0f, 1.0f);
			if (Exergy->IsInverted())
			{
				FillCol = FLinearColor(0.15f, 0.88f, 0.96f, 0.95f);
				FillFrac = Exergy->GetInvertedRemaining() / FMath::Max(0.1f, Exergy->EvocationInvertedDuration);
				Label = FString::Printf(TEXT("EVOCATION INVERTED  %d Stacks (2x Dmg)  %.1fs"), Exergy->GetExergyStacks(), Exergy->GetInvertedRemaining());
			}
			else if (Exergy->IsInRecovery())
			{
				FillCol = FLinearColor(0.18f, 0.62f, 0.98f, 0.92f);
				FillFrac = Exergy->GetRecoveryRemaining() / FMath::Max(0.1f, Exergy->RecoveryDuration);
				Label = FString::Printf(TEXT("EXERGY RECOVERY (+%.0f%% Mana)  %.1fs"), (Exergy->RecoveryManaRegenMultiplier - 1.0f) * 100.0f, Exergy->GetRecoveryRemaining());
			}
			else
			{
				Label = FString::Printf(TEXT("ARCANE EXERGY: %d   (+%.0f%% Dmg | +%.0f%% Cost)%s"),
					Exergy->GetExergyStacks(),
					(Exergy->GetDamageMultiplier() - 1.0f) * 100.0f,
					(Exergy->GetManaCostMultiplier() - 1.0f) * 100.0f,
					Exergy->CanUseEvocation() ? TEXT("  [Evocation Ready]") : TEXT(""));
			}
			DrawRect(BgCol, BarX - 2.0f, OverlayY - 2.0f, BarW + 4.0f, 24.0f);
			DrawRect(FillCol, BarX, OverlayY, BarW * FillFrac, 20.0f);
			DrawText(Label, FLinearColor::White, BarX + 6.0f, OverlayY + 2.0f, GEngine->GetSmallFont());
			OverlayY -= 26.0f;
		}

		if (PlayerAbilities->HasActiveStolenAbility())
		{
			const UAbilityDefinition* Stolen = PlayerAbilities->GetActiveStolenAbility();
			const FString StolenLabel = FString::Printf(TEXT("SPELLSTEAL READY: %s  (%.1fs)"),
				Stolen ? *Stolen->DisplayName.ToString() : TEXT("Stolen Spell"),
				PlayerAbilities->GetStolenAbilityRemainingSeconds());
			DrawRect(FLinearColor(0.22f, 0.04f, 0.34f, 0.92f), BarX - 2.0f, OverlayY - 2.0f, BarW + 4.0f, 22.0f);
			DrawText(StolenLabel, FLinearColor(1.0f, 0.85f, 0.35f, 1.0f), BarX + 8.0f, OverlayY + 2.0f, GEngine->GetSmallFont());
		}
	}

	if (!IsValid(HUDWidgetInstance) && bUseFallbackCanvasHUD)
	{
		DrawFallbackCanvasHUD(Mode, Player, Boss);
	}
}
