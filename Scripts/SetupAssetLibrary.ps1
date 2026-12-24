param(
    [string]$LibraryRoot = 'D:\GameAssetLibrary',
    [switch]$IncludeWoWTools
)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
foreach ($folder in @('Licensed/Audio', 'Licensed/VFX', 'PrivateReference/WoW/Audio',
    'PrivateReference/WoW/VFX', 'Tools', 'Selections/MyBossRush', 'Licenses')) {
    New-Item -ItemType Directory -Force -Path (Join-Path $LibraryRoot $folder) | Out-Null
}

function Get-FreeItchPack($Page, $Folder, $ArchiveName) {
    $destination = Join-Path $LibraryRoot "Licensed/Audio/$Folder"
    New-Item -ItemType Directory -Force -Path $destination | Out-Null
    $archive = Join-Path $destination $ArchiveName
    $session = New-Object Microsoft.PowerShell.Commands.WebRequestSession
    $response = Invoke-WebRequest $Page -WebSession $session
    if (-not (Test-Path "$destination/Source.html")) {
        $response.Content | Set-Content "$destination/Source.html" -Encoding utf8
    }
    if (-not (Test-Path $archive)) {
        $token = [regex]::Match($response.Content, 'name="csrf_token" value="([^"]+)"').Groups[1].Value
        if (-not $token) { throw "Missing download token: $Page" }
        $download = Invoke-RestMethod "$Page/download_url" -Method Post -WebSession $session -Body @{csrf_token=$token}
        $response = Invoke-WebRequest $download.url -WebSession $session
        $upload = [regex]::Match($response.Content, 'data-upload_id="(\d+)"').Groups[1].Value
        if (-not $upload) { throw "No free upload found: $Page" }
        $token = [regex]::Match($response.Content, 'name="csrf_token" value="([^"]+)"').Groups[1].Value
        $file = Invoke-RestMethod "$Page/file/$upload" -Method Post -WebSession $session -Body @{csrf_token=$token}
        if (-not $file.url) { throw "No download URL: $Page" }
        Invoke-WebRequest $file.url -OutFile $archive
    }
    $expanded = Join-Path $destination 'Files'
    if (-not (Test-Path $expanded)) { Expand-Archive -LiteralPath $archive -DestinationPath $expanded }
    [pscustomobject]@{ Pack=$Folder; Source=$Page; License='CC0-1.0 (publisher declaration; retain included notices)';
        Archive=$archive; SHA256=(Get-FileHash $archive -Algorithm SHA256).Hash }
}

$packs = @(
    Get-FreeItchPack 'https://lentikula.itch.io/freecc0-basic-spell-impacts-sfx' 'Lentikula_BasicSpellImpacts' 'BasicSpellImpacts.zip'
    Get-FreeItchPack 'https://untamedpixels.itch.io/gamesoundeffects' 'UntamedPixels_GameSFX' 'GameSFX.zip'
)
$packs | ConvertTo-Json -Depth 4 | Set-Content (Join-Path $LibraryRoot 'Licenses/AudioPacks.json') -Encoding utf8
$packs | Format-Table Pack, Archive

if ($IncludeWoWTools) {
    $toolFolder = Join-Path $LibraryRoot 'Tools/CASCConsole'
    New-Item -ItemType Directory -Force -Path $toolFolder | Out-Null
    $release = Invoke-RestMethod 'https://api.github.com/repos/WoW-Tools/CASCExplorer/releases/tags/CASCExplorer-v1.0.240'
    $asset = $release.assets | Where-Object name -EQ 'CASCConsole.zip'
    $archive = Join-Path $LibraryRoot 'Tools/CASCConsole-v1.0.240.zip'
    if (-not (Test-Path $archive)) { Invoke-WebRequest $asset.browser_download_url -OutFile $archive }
    if (-not (Test-Path "$toolFolder/CASCConsole.exe")) { Expand-Archive $archive $toolFolder -Force }
    $index = Join-Path $LibraryRoot 'Tools/community-listfile.csv'
    if (-not (Test-Path $index)) {
        $release = Invoke-RestMethod 'https://api.github.com/repos/wowdev/wow-listfile/releases/latest'
        $asset = $release.assets | Where-Object name -EQ 'community-listfile.csv'
        Invoke-WebRequest $asset.browser_download_url -OutFile $index
    }
    Get-FileHash $archive, $index -Algorithm SHA256 | Format-Table
}
