param(
    [string]$LibraryRoot = 'D:\GameAssetLibrary',
    [string]$SourceProject = 'C:\Users\SeanS\OneDrive\Documents\Unreal Projects\MyBossRush'
)

$ErrorActionPreference = 'Stop'
$selection = Join-Path $LibraryRoot 'Selections/MyBossRush'
New-Item -ItemType Directory -Force -Path "$selection/Audio" | Out-Null
$source = Join-Path $LibraryRoot 'Licensed/Audio/UntamedPixels_GameSFX/Files'
$rows = @(
    @('SFX_AutoAttack_Swing', 'swing_48kHz_16bit_0.15s_04_s35.wav', 'AutoAttackComponent.SwingSound', 'Start of swing'),
    @('SFX_AutoAttack_Hit', 'sword_clash_48kHz_16bit_0.77s_03_s32.wav', 'AutoAttackComponent.HitSound', 'Resolved contact, currently 0.25s'),
    @('SFX_AdventurersStrike_Swing', 'swing_48kHz_16bit_0.36s_03_s37.wav', 'DA_AdventurersStrike.CastSwingSound', 'Start of committed Strike'),
    @('SFX_AdventurersStrike_Hit', 'sword_clash_48kHz_16bit_1.19s_02_s32.wav', 'DA_AdventurersStrike.HitImpactSound', 'Resolved contact, currently 0.27s'),
    @('SFX_Dodge_Movement', 'cloth_heavy_48kHz_16bit_0.37s_01_s35.wav', 'Future dodge presentation hook', 'Once on successful dodge start, not on blocked input'),
    @('SFX_Dodge_Whoosh_Alternate', 'tube_plastic_whoosh_01_48kHz_16bit_0.34s_01_s32.wav', 'Alternate to Dodge_Movement', 'Choose one; avoid layering every time'),
    @('SFX_Boss_ConeWindup', 'magic_48kHz_16bit_1.11s_06_s09.wav', 'BP_SevarogBoss.ConeWindupSound', 'Start of windup; existing duration scaling knob'),
    @('SFX_Boss_ConeImpact', 'explosion_low_48kHz_16bit_1s_02_s15.wav', 'BP_SevarogBoss.ConeImpactSound', 'Cone resolution, not montage start'),
    @('SFX_Boss_PlayerHit', 'heavy_thud_48kHz_16bit_0.51s_01_s12.wav', 'BP_SevarogBoss.PlayerHitSound', 'Only on confirmed player hit')
)
$audio = foreach ($row in $rows) {
    $matches = @(Get-ChildItem $source -Recurse -File -Filter $row[1])
    if ($matches.Count -ne 1) { throw "Expected one source for $($row[1]); found $($matches.Count)" }
    $file = $matches[0]
    $target = "$selection/Audio/$($row[0]).wav"
    if (-not (Test-Path $target)) { Copy-Item -LiteralPath $file.FullName -Destination $target }
    [pscustomobject]@{Name=$row[0]; Source=$file.FullName; StagedFile=$target; License='CC0-1.0';
        Hook=$row[2]; Timing=$row[3]; SHA256=(Get-FileHash $target -Algorithm SHA256).Hash;
        Status='Candidate; technical validation only, listening/in-game approval pending'}
}

# Preserve original package layout and all dependencies; never mirror/delete or overwrite edited files.
$paragonSource = Join-Path $SourceProject 'Content/ParagonSevarog'
$paragonBackup = Join-Path $LibraryRoot 'Licensed/VFX/ParagonSevarog/Content/ParagonSevarog'
if (-not (Test-Path $paragonSource)) { throw 'Install the Sevarog pack via Fab into the source project first.' }
& robocopy $paragonSource $paragonBackup /E /XC /XN /XO /R:1 /W:1 /NFL /NDL /NJH /NJS /NP
if ($LASTEXITCODE -ge 8) { throw "Sevarog backup failed: $LASTEXITCODE" }

$vfx = @(
    @{Action='Sword contact'; Asset='/Game/StarterContent/Particles/P_Sparks'; Use='Keep current small contact sparks; no full-screen flash.'},
    @{Action='Strike contact'; Asset='/Game/ParagonSevarog/FX/Particles/Abilities/Primary/FX/P_Sevarog_Melee_SucessfulImpact'; Use='Audition small scale as a distinct heavier contact; preserve donor asset.'},
    @{Action='Dodge'; Asset='/Game/ParagonSevarog/FX/Particles/Abilities/Relentless/FX/P_Sevarog_Relentless_Dustkick'; Use='One short ground dust burst; no persistent ghost trail.'},
    @{Action='Cone windup'; Asset='/Game/ParagonSevarog/FX/Particles/Abilities/Ultimate/FX/P_UltActivate'; Use='Audition on boss/hammer only; retain existing exact cone warning.'},
    @{Action='Cone impact'; Asset='/Game/ParagonSevarog/FX/Particles/Abilities/Ultimate/FX/P_UltMeshArc_Expanding'; Use='Audition as cosmetic arc at impact; it must not define or obscure the damage footprint.'}
)
foreach ($effect in $vfx) {
    $path = Join-Path $SourceProject ('Content/' + $effect.Asset.Substring(6) + '.uasset')
    if (-not (Test-Path $path)) { throw "Missing selected effect: $path" }
}
$manifest = [ordered]@{
    Audio=$audio; VFX=$vfx; UnrealAudioDestination='/Game/Audio/Combat/FreePackAudition';
    ImportPolicy='Import staged WAVs as NEW SoundWaves; never overwrite existing combat audio or change tuned defaults automatically.';
    PrivateReferences='D:/GameAssetLibrary/PrivateReference/WoW: excluded from licensed selections and all project imports.';
    SevarogSource='https://www.fab.com/listings/a4882b5e-cfad-4830-a3dd-46a6c31a79b2';
    SevarogRestore='Copy the backed-up Content/ParagonSevarog directory to the same path in the project, or reinstall through Fab. Do not import individual uassets or rename donor folders.'
}
$manifest | ConvertTo-Json -Depth 7 | Set-Content "$selection/CombatAssets.json" -Encoding utf8
Copy-Item "$source/LICENSES.txt" "$selection/Audio/LICENSES.txt" -Force
$audio | Format-Table Name, Hook
Write-Output "Selections saved to $selection/CombatAssets.json"
