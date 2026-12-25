param(
    [string]$LibraryRoot = 'D:\GameAssetLibrary',
    [string]$GameRoot = 'D:\Program Files(x86)\World of Warcraft',
    [string]$Product = 'wow_classic',
    [switch]$CreateWavPreviews
)

$ErrorActionPreference = 'Stop'
$tool = Join-Path $LibraryRoot 'Tools/CASCConsole'
$index = Join-Path $LibraryRoot 'Tools/community-listfile.csv'
$destination = Join-Path $LibraryRoot 'PrivateReference/WoW'
if (-not (Test-Path "$GameRoot/.build.info")) { throw 'Local WoW installation not found.' }
if (-not (Test-Path "$tool/CASCConsole.exe") -or -not (Test-Path $index)) {
    throw 'Run SetupAssetLibrary.ps1 -IncludeWoWTools first.'
}

# Exact old combat assets: no music, dialogue, broad archive dump, or remote game storage.
$names = @(
    'sound/item/weapons/weaponswings/mwooshsmall1.ogg',
    'sound/item/weapons/weaponswings/mwooshsmall2.ogg',
    'sound/item/weapons/weaponswings/mwooshmedium1.ogg',
    'sound/item/weapons/weaponswings/mwooshmedium2.ogg',
    'sound/item/weapons/sword1h/m1hswordhitplate1a.ogg',
    'sound/item/weapons/sword1h/m1hswordhitchain1a.ogg',
    'sound/item/weapons/sword1h/m1hswordhitplatecrit.ogg',
    'sound/spells/cleavetarget.ogg',
    'sound/spells/whirlwindshort.ogg',
    'spells/cleave_cast_base.m2',
    'spells/cleave_impact_chest.m2',
    'spells/cleave_cast_base00.skin',
    'spells/cleave_impact_chest00.skin',
    'spells/warrior_shockwave_area.m2',
    'spells/warrior_shockwave_impact.m2',
    'spells/shockwave10.blp',
    'spells/shockwave10a.blp',
    'particles/dust1.blp'
)
$lookup = @{}
foreach ($line in [System.IO.File]::ReadLines($index)) {
    $parts = $line.Split(';', 2)
    if ($parts.Length -eq 2 -and $names -contains $parts[1]) { $lookup[$parts[1]] = $line }
}
New-Item -ItemType Directory -Force -Path $destination | Out-Null
$selection = Join-Path $destination 'selection.csv'
$names | ForEach-Object {
    if (-not $lookup.ContainsKey($_)) { throw "Filename not in index: $_" }
    $lookup[$_]
} | Set-Content $selection -Encoding ascii

# CASCConsole needs an index in its working directory, even in listfile mode.
Copy-Item $selection "$tool/listfile.csv" -Force
Push-Location $tool
try {
    & './CASCConsole.exe' -m Listfile -e $selection -d $destination -l enUS -p $Product -s $GameRoot --online false
    if ($LASTEXITCODE -ne 0) { throw "CASCConsole failed: $LASTEXITCODE" }
} finally { Pop-Location }

$manifest = foreach ($name in $names) {
    $file = Join-Path $destination $name
    [pscustomobject]@{GamePath=$name; Product=$Product; Exported=(Test-Path $file);
        SHA256=$(if (Test-Path $file) { (Get-FileHash $file -Algorithm SHA256).Hash } else { $null })}
}
$manifest | ConvertTo-Json | Set-Content "$destination/ExportManifest.json" -Encoding utf8
$manifest | Format-Table GamePath, Exported
if ($CreateWavPreviews) {
    $ffmpeg = Get-Command ffmpeg -ErrorAction Stop
    New-Item -ItemType Directory -Force -Path "$destination/Audio" | Out-Null
    foreach ($entry in $manifest | Where-Object { $_.Exported -and $_.GamePath.EndsWith('.ogg') }) {
        $output = Join-Path "$destination/Audio" ([IO.Path]::GetFileNameWithoutExtension($entry.GamePath) + '.wav')
        if (-not (Test-Path $output)) {
            & $ffmpeg.Source -v error -n -i (Join-Path $destination $entry.GamePath) -c:a pcm_s16le $output
            if ($LASTEXITCODE -ne 0) { throw "Audio conversion failed: $($entry.GamePath)" }
        }
    }
}
if ($manifest.Exported -contains $false) {
    Write-Warning 'Some files were unavailable locally; no missing files were reconstructed. Check the manifest.'
}
