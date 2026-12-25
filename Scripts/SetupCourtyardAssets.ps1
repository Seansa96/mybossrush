param([string]$LibraryRoot='D:/GameAssetLibrary')
$ErrorActionPreference='Stop'
$folder=Join-Path $LibraryRoot 'Licensed/Environment/KenneyCastle'
New-Item -ItemType Directory -Force $folder | Out-Null
$page='https://kenney.nl/assets/castle-kit'
if (-not (Test-Path "$folder/Castle.zip")) {
    $session=New-Object Microsoft.PowerShell.Commands.WebRequestSession
    Invoke-WebRequest $page -WebSession $session -OutFile "$folder/Publisher.html"
    $link=Invoke-RestMethod 'https://kenney.nl/download-link/6173736574732f636173746c652d6b6974' -WebSession $session -Headers @{Referer=$page;'X-Requested-With'='XMLHttpRequest'}
    Invoke-WebRequest $link.url -WebSession $session -OutFile "$folder/Castle.zip"
}
if (-not (Test-Path "$folder/Files")) { Expand-Archive "$folder/Castle.zip" "$folder/Files" }
if (-not (Test-Path "$folder/Publisher.html")) { Invoke-WebRequest $page -OutFile "$folder/Publisher.html" }
if ((Get-FileHash "$folder/Castle.zip").Hash -ne '921F3F73927BB23106CAE34BC21D5AB4B033A9FC120475E96F714A406E3169DF') { throw 'Archive changed; review contents and publisher terms before importing' }
Get-FileHash "$folder/Castle.zip"
