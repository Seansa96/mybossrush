# Vendor, Inventory and Ability UI

## Scope and Handoff

Source and installers live on `codex`. The primary workspace's Blueprint/UMG assets remain owned by Antigravity. The installer and rendered menus are tested in the ignored `Saved/FreePresentationVerification` project; the primary encounter is not silently updated by Codex.

After merging, close Unreal Editor and run from the primary project:

```powershell
./BuildScripts/SetupCommerceIcons.ps1
./BuildScripts/BuildEncounter.cmd
$root = (Get-Location).Path.Replace('\', '/')
& 'C:/Program Files/Epic Games/UE_5.2/Engine/Binaries/Win64/UnrealEditor-Cmd.exe' `
    "$root/MyBossRush.uproject" "-ExecutePythonScript=$root/BuildScripts/InstallCommerceUI.py" `
    -Unattended -nop4 -nosplash -NullRHI -nosound
```

Review and commit the new, small icon textures and widget Blueprints plus the intended HUD/DataAsset changes. Keep downloaded originals, archives, build artifacts, local saves and the large Sevarog pack out of Git. This installer does not run SetupEncounter, generate audio, change the map, or change combat timings. WoW references are not used.

## Interface

- `WBP_VendorMenu_Grid`: two merchant columns, icon-led rows, name beside icon, gold price beneath name, scrollable stock, Merchant/Buyback tabs, current gold, transaction feedback, and a 30-slot sell bag. Activating a bag item sells it; buyback immediately provides recovery. Invalid/unauthorized actions are revalidated by the vendor rather than trusting the UI.
- `WBP_InventoryMenu_Icons`: exactly 30 fixed slots, equipment rows, selected-item name and Equip/Sell/Delete actions. Detailed gear information appears only on hover. Empty slots keep stable geometry.
- `WBP_AbilityTree_Icons`: names, icons and unlock/assignment state remain visible. Descriptions, Mana costs and cooldown details are hover tooltips, including on locked entries. Locked and unaffordable rows remain hoverable; clicking them cannot bypass validation.
- `WBP_MenuEntry`: shared, editable UMG icon row/slot. Its `UMenuEntryWidget` base supplies the existing Slate tooltip mechanism, viewport-edge placement, wrapped text, and an optional native fallback. No separate tooltip manager or manual cursor tracking is required.
- The combat action bar also displays each ability's icon while preserving cooldown, resource, proc and interrupt alerts.

The original three menu widget trees and the current combat HUD widget tree are preserved. The installer points only stock HUD menu class references at the new layouts. Custom menu classes remain untouched. Icon references are filled only when missing; migration metadata preserves later deliberate clears and custom assignments. Re-running does not rebuild existing layouts or replace edited textures.

## Editor Tuning

Edit layouts directly in the four new `WBP_*` assets. Names must match the optional native bindings (`MerchantGrid`, `BuybackGrid`, `SellInventoryGrid`, `OffersSwitcher`, `MerchantTabButton`, `BuybackTabButton`, etc.). The shared row exposes icon/row dimensions, content alignment/padding, colors and tooltip width/font/padding. Vendor defaults expose offer size, bag size, grid columns and item padding. Inventory exposes slot size/padding. Ability definitions and gear definitions expose an optional `Icon` Texture2D, and the combat HUD exposes ActionBarSlotSize.

The windows use a downscale-only ScaleBox so smaller viewports remain within their margins without changing the underlying grid model. Stock and ability lists scroll instead of growing over the footer. Inventory column count, equipment row/icon dimensions, and ability assignment slot/icon dimensions are also editable. Gold remains the project's existing integer currency; no artificial silver/copper denomination system is added.

## Persistent Buyback

Buyback retains the last **12** items per vendor, newest first, at the exact gold amount earned when sold. Each sale receives a stable GUID, so duplicate gear references are distinct entries and a purchased/stale entry cannot be bought twice. Returning items go to the first empty inventory slot. Full inventory, insufficient gold, null/out-of-range buyers, missing item assets and invalid save configuration fail without spending gold or removing the original item. A sale is canceled if its buyback history cannot be saved. Reentrant vendor transactions are rejected.

`VendorBuybackSaveGame` stores versioned records containing the GUID, stable vendor ID, gear asset soft path and captured price. Unreal writes them under `Saved/SaveGames`; the default single-player profile slot is `MyBossRush_Buyback_LocalPlayer`, user index 0. Closing the menu, encounter retry, recreating the vendor and restarting the game do not clear history. `PersistentVendorId`, `BuybackSaveSlot`, `SaveUserIndex`, `MaxBuybackItems` and `bPersistBuyback` are editable vendor properties. Give different vendors distinct stable IDs. Use different save slots for different future local profiles; no multiplayer identity system is introduced.

This persists **buyback history only**, not the entire inventory, equipment, gold balance, ability progression or world state. Their existing session behavior is unchanged. A bought-back item becomes ordinary session inventory. Full character progression saving remains a separate task.

Persistent buyback requires authored gear assets with stable paths; transient runtime-only definitions cannot be sold into a persistent ledger. Missing/renamed assets remain visible as unavailable records rather than silently disappearing. Unsupported or unreadable saves are not overwritten by an automatic reset: transactions fail and the buyback panel reports unavailable history. Failed loads are cached so hovering/open UI does not repeatedly read a corrupt file every tick; `ReloadBuybackHistory` provides an explicit retry. The prototype uses synchronous small saves and a single local profile; it does not claim crash-atomic persistence across the unsaved gold/inventory systems.

Inventory-menu sales now route through the same vendor transaction as merchant-window sales, including selling elsewhere in the lobby. A vendor must exist to retain the item's history. Delete remains permanent and never creates a buyback entry. Capacity eviction removes the oldest entry; there is no expiry timer or automatic encounter-reset wipe.

## Assets

Ten 128px PNGs from Ravenmore's free Fantasy Icon Pack provide basic placeholder symbols for eight abilities and current test gear. The raw archive and publisher terms are under `D:/GameAssetLibrary/Licensed/UI/RavenmoreFantasyIcons`; only the selected textures are imported into `/Game/UI/Icons/Ravenmore`. This is the author's custom commercial-project permission, **not CC0**. See Asset_Sources.md for the source, pinned archive hash and restrictions. No Blizzard icons or reference-image graphics are copied.

## Tests and Review

Validated on UE 5.2.1: Development Editor build passed; **22/22** commerce/encounter tests passed (seven with existing asset/import warnings); the four existing installer-policy tests passed. A separate Unreal integration probe verified original widget file hashes, repeat-install preservation of custom style values, and deliberately cleared icons. Rendered vendor, bag, ability, buyback and tooltip previews were inspected; the offscreen D3D12 startup still logs its existing handled swap-chain ensure before automation begins.

Run `Automation RunTests MyBossRush` with a real renderer (e.g. `-RenderOffscreen`) and `-TestExit="Automation Test Queue Empty"`. The commerce tests cover captured prices, zero-value entries, repeated GUIDs, insufficient gold, full inventory, range checks, capacity, vendor isolation, save/load through a fresh vendor instance, invalid save configuration and hover-only descriptions. Test save slots are unique and cleaned up; normal automation does not read or write the real player's buyback slot.

`MyBossRush.Commerce.UI.RenderedMenusAndTooltip` writes actual UMG screenshots under `Saved/Automation/CommercePreviews`: vendor at 960x540, 1280x720 and 1920x1080, inventory, abilities, buyback and an ability tooltip. Inspect icon anchoring, wrapped labels, footer separation and tooltip readability. Manual playtest: buy an item, sell it from each UI, reopen Buyback, restart the game, recover it, then test a full bag and insufficient gold. Confirm the locked ability description appears on hover without becoming inline text.

`BuildScripts/tests/VerifyCommerceUI.py` is a preservation probe for the disposable `FreePresentationVerification` project only; it deliberately changes and restores an icon/style setting and must not be run against the primary user-authored project.

Changed source: `EncounterVendorActor.h/.cpp`, `VendorBuybackSaveGame.h`, `AdventurerCharacter.cpp`, `MenuEntryWidget.h/.cpp`, the three menu widget headers/implementations, `AbilityDefinition.h`, `GearItemDefinition.h`, `EncounterHUDWidget.h/.cpp`, `EncounterAnimAssetBuilder.h/.cpp`, `EncounterTests.cpp`, and `CommerceTests.cpp`. Setup/import scripts and source/license documentation accompany them. No combat rules or primary binary assets are changed in this source commit.
