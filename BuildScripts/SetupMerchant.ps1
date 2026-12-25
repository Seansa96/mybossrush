param([string]$LibraryRoot='D:/GameAssetLibrary')
$ErrorActionPreference='Stop'
$folder=Join-Path $LibraryRoot 'Licensed/Characters/MintMerchant'
New-Item -ItemType Directory -Force $folder | Out-Null
if (-not (Test-Path "$folder/Merchant.glb")) {
    Invoke-WebRequest 'https://mint.gg/free-3d-models/download/medieval-merchant-character.glb' -OutFile "$folder/Merchant.glb"
}
if ((Get-FileHash "$folder/Merchant.glb").Hash -ne '300653D23AE59A56F06E3B9548B5DEC030C6837E13D46166F6E63BC6922D6EF4') { throw 'Merchant source changed; review before import' }
if (-not (Test-Path "$folder/Publisher.html")) {
    Invoke-WebRequest 'https://mint.gg/free-3d-models/medieval-merchant-character' -OutFile "$folder/Publisher.html"
}
