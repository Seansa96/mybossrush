# Courtyard Preview

The Codex launcher checks its source-commit stamp, icon assets and compiled module before playing. A stale copy automatically runs BuildScripts/RefreshPreview.ps1, which builds, syncs binaries, imports missing approved icon textures and reapplies presentation installers without overwriting the map. Close an existing preview before refreshing. Run BuildScripts/VerifyPreview.py in a fresh Unreal process to verify saved icons, persistent vendor/runestone visual overrides and boss effects.

Vendor and runestone visuals are stored as actor-level VisualMesh/VisualTransform properties and applied during construction and BeginPlay. Earlier component-only installer changes did not persist after reopening; an installer success message was insufficient verification.

Verified archive SHA-256: `921F3F73927BB23106CAE34BC21D5AB4B033A9FC120475E96F714A406E3169DF`. Setup retains the publisher page and the pack's included license. Only selected environment assets are imported; large source archives remain external and preview binaries remain under ignored `Saved/`.

```powershell
./BuildScripts/SetupCourtyardAssets.ps1
$editor = 'C:/Program Files/Epic Games/UE_5.2/Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
$project = (Join-Path (Get-Location) 'Saved/FreePresentationVerification/MyBossRush.uproject').Replace('\','/')
$script = (Join-Path (Get-Location) 'BuildScripts/InstallCourtyard.py').Replace('\','/')
& $editor $project "-ExecutePythonScript=$script" -Unattended -nop4 -nosplash -NullRHI -nosound
```

The disposable project must already contain the current encounter assets, required external Sevarog pack and compiled Codex binaries. This script does not create a project or build C++. Confirm `COURTYARD_READY` in the Unreal log, since Python failures may not produce a failing process exit code.

Run `UserScripts/PreviewCourtyard.cmd` to play the isolated Codex project under `Saved/FreePresentationVerification`. Main and its map are not modified.

Source assets: [Kenney Castle Kit](https://kenney.nl/assets/castle-kit), CC0. Full archive and unused models stay in `D:/GameAssetLibrary/Licensed/Environment/KenneyCastle`. Retain the included license. Run `BuildScripts/SetupCourtyardAssets.ps1` to reacquire them. `MYBOSSRUSH_ASSET_LIBRARY` overrides the installer's library root.

The selected walls, towers, banner, trees, rocks and ground hills import into `/Game/Environment/Courtyard` in the preview project. Run `BuildScripts/InstallCourtyard.py` using UnrealEditor-Cmd's `-ExecutePythonScript` against the preview project, never against main without review. Only missing `Courtyard_*` actors and missing imported assets are created. Existing authored transforms and meshes are not overwritten on repeat runs.

Fortifications sit outside the original combat boundaries. The original floor, vendor, gate, boss spawn and telegraph geometry are retained. A broad horizon floor and distant hills hide the disconnected slab. New dressing is grouped under `Courtyard/Dressing`; adjust transforms, materials and lighting in Editor.

Before merging: inspect the gateway clearance, camera against walls, lobby vendor interaction, boss telegraphs, laser attacks, runestone targeting and dodge movement. This is a modular environment foundation, not a finished hand-painted WoW-style texture pass. Training sword and vendor character replacements are not included in this environment pack.

Verification: installer completed and a repeated install preserved named dressing; 18 encounter tests passed (eight tests retained particle warnings). An initial rendered courtyard view was inspected. Later automated camera screenshots crashed in UE 5.2 on both D3D12 and D3D11; final paving scale and live navigation still need normal viewport playtesting. The preview launcher does not invoke the failing screenshot automation.
