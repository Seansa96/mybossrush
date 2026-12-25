# Equipment Icons

Five original generated paintings are imported under /Game/UI/Icons/Equipment and assigned to DA_TrainingSword, DA_IronSword, DA_ChampionBlade, DA_VanguardChest and DA_SwiftBoots.

Source PNGs are retained at D:/GameAssetLibrary/OriginalArt/EquipmentIcons. Override the import source using EQUIPMENT_ICONS. Imported textures use the UI group with a 256-pixel maximum rendered size; full source artwork remains available for later changes.

BuildScripts/InstallEquipmentIcons.py runs inside Unreal Editor. It imports missing textures and changes only missing icons or the original Ravenmore placeholders. Stats, prices, appearance assets, custom icons and existing imported texture settings are preserved.

The inventory, equipment and vendor views read the shared gear icon field. No separate widget icon assignment is needed. The Codex preview refresh now copies missing equipment textures and applies this installer; its stale check detects missing equipment assets. BuildScripts/VerifyPreview.py verifies references after reopening.

The three sword icons share a practical arming-sword family, white contour on black: plain steel/brown grip for Training, all-steel for Iron, gold for Champion. Chest and boots are provisional steel plate designs because their current models are primitive placeholders. They are not exact renderings of finished armor models. No caster items currently exist in this set.

When integrating with main, run the installer against main's existing gear definitions rather than overwriting independently edited DataAssets; this preserves their appearance and gameplay settings.
