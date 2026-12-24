param([string]$LibraryRoot = 'D:\GameAssetLibrary')
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$folder = Join-Path $LibraryRoot 'Licensed/UI/RavenmoreFantasyIcons'
New-Item -ItemType Directory -Force -Path $folder | Out-Null
$archive = Join-Path $folder 'FantasyIcons.zip'
$page = 'https://ravenmore.itch.io/fantasy-icon-pack'
if (-not (Test-Path $archive)) {
    $session = New-Object Microsoft.PowerShell.Commands.WebRequestSession
    $response = Invoke-WebRequest $page -WebSession $session
    $token = [regex]::Match($response.Content, 'name="csrf_token" value="([^"]+)"').Groups[1].Value
    $download = Invoke-RestMethod "$page/download_url" -Method Post -WebSession $session -Body @{csrf_token=$token}
    $response = Invoke-WebRequest $download.url -WebSession $session
    $token = [regex]::Match($response.Content, 'name="csrf_token" value="([^"]+)"').Groups[1].Value
    # Pin the 2017 PNG subset used by this prototype, not the author's paid packs.
    $file = Invoke-RestMethod "$page/file/649305" -Method Post -WebSession $session -Body @{csrf_token=$token}
    Invoke-WebRequest $file.url -OutFile $archive
}
$hash = (Get-FileHash $archive -Algorithm SHA256).Hash
if ($hash -ne '17F8328420CFCB28780BB632E5D2F26C32722E31B5F7568C353544BD8A86999C') {
    throw 'Icon archive differs from the audited version. Review publisher terms and contents before updating the pinned hash.'
}
if (-not (Test-Path "$folder/Files/Icon Pack/128x128")) { Expand-Archive $archive "$folder/Files" }
if (-not (Test-Path "$folder/Publisher.html")) { Invoke-WebRequest $page -OutFile "$folder/Publisher.html" }
Write-Output "COMMERCE_ICONS_READY=$folder (Ravenmore custom commercial-project license; not CC0)"
