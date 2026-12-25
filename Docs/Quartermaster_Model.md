# Medieval Merchant Quartermaster

Selected model: [Mint Medieval Merchant](https://mint.gg/free-3d-models/medieval-merchant-character), publisher-declared CC0, commercial use permitted. GLB original and publisher-page snapshot reside in D:/GameAssetLibrary/Licensed/Characters/MintMerchant, outside Git. Original SHA-256: 300653D23AE59A56F06E3B9548B5DEC030C6837E13D46166F6E63BC6922D6EF4.

This is a static textured model, not rigged or animated. Its integrated cobblestone display base is deliberately retained as a small plinth; no destructive mesh cropping was attempted. The uniform scale fits a 180 cm overall height, including that plinth. Inspect facing and foot placement in the lobby before merging.

## Install

1. Run BuildScripts/SetupMerchant.ps1.
2. Run Blender 3.4 in background mode with --python BuildScripts/PrepareMerchant.py. This converts a copy to FBX and extracts original textures on D:; it never edits the GLB.
3. Run BuildScripts/InstallMerchant.py through UnrealEditor-Cmd -ExecutePythonScript against Saved/FreePresentationVerification/MyBossRush.uproject first.
4. Confirm MERCHANT_INSTALLED in the log and launch UserScripts/PreviewCourtyard.cmd.

Import destination: /Game/Characters/Quartermaster, excluded from Git. The installer builds a material from the supplied diffuse/normal/ORM maps and updates BP_EncounterVendor only when it still uses an engine primitive. It clears old placeholder material overrides but retains the native capsule and interaction sphere. Later custom models and transforms are not replaced.

Antigravity should apply the same installer to main only after merging the source scripts. No C++ changes are needed; existing merchant offers, buyback persistence and interaction remain owned by EncounterVendorActor.

Verification: Unreal imported the model, assigned M_Merchant and saved BP_EncounterVendor in the disposable project. A repeated installer run preserved the configured mesh. All three commerce buyback tests passed. Final model facing, scale relative to Quinn and plinth placement still need in-game visual inspection.
