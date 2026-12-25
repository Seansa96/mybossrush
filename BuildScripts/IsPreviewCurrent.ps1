$root=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$stamp=Join-Path $root 'Saved/FreePresentationVerification/Saved/PreviewSourceCommit.txt'
if (-not (Test-Path $stamp)) {exit 1}
$head=(& git -C $root rev-parse HEAD).Trim()
if ((Get-Content $stamp -Raw).Trim() -ne $head) {exit 1}
foreach($name in @('Strike','Flourish','Rend','Interrupt','Dash','Defense','Poise','Rage')) {
    if(-not (Test-Path "$root/Saved/FreePresentationVerification/Content/UI/Icons/Adventurer/T_Adventurer_$name.uasset")) {exit 1}
}
$dll='Binaries/Win64/UnrealEditor-MyBossRush.dll'
if(-not (Test-Path "$root/Saved/FreePresentationVerification/Content/Environment/RuneStone/rune_stone_low.uasset")) {exit 1}
foreach($name in @('TrainingSword','IronSword','ChampionBlade','VanguardChest','SwiftBoots')) {
    if(-not (Test-Path "$root/Saved/FreePresentationVerification/Content/UI/Icons/Equipment/T_Gear_$name.uasset")) {exit 1}
}
if(-not (Test-Path "$root/$dll") -or -not (Test-Path "$root/Saved/FreePresentationVerification/$dll")) {exit 1}
if((Get-FileHash "$root/$dll").Hash -ne (Get-FileHash "$root/Saved/FreePresentationVerification/$dll").Hash) {exit 1}
exit 0
