$ErrorActionPreference='Stop'
$root=(Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$preview=Join-Path $root 'Saved/FreePresentationVerification'
& "$PSScriptRoot/BuildEncounter.cmd"
if($LASTEXITCODE -ne 0) {throw 'Build failed; preview was not refreshed'}
if (-not (Test-Path "$preview/MyBossRush.uproject")) {throw 'Disposable preview project is not installed'}
Copy-Item "$root/MyBossRush.uproject" "$preview/MyBossRush.uproject"
& robocopy "$root/Binaries" "$preview/Binaries" /E /R:1 /W:1 /NFL /NDL /NJH /NJS /NP
if($LASTEXITCODE -ge 8) {throw 'Binary copy failed. Close the preview before refreshing.'}
$env:MYBOSSRUSH_SOURCE_PROJECT=$root
$script=("$PSScriptRoot/RefreshPreview.py").Replace('\','/')
$project=("$preview/MyBossRush.uproject").Replace('\','/')
$log=("$preview/Saved/RefreshPreview.log").Replace('\','/')
& 'C:/Program Files/Epic Games/UE_5.2/Engine/Binaries/Win64/UnrealEditor-Cmd.exe' $project "-ExecutePythonScript=$script" "-abslog=$log" -NullRHI -Unattended -nop4 -nosplash -nosound
if (-not (Select-String -Path $log -SimpleMatch 'PREVIEW_REFRESHED')) {throw "Refresh failed; see $log"}
Write-Output 'Preview refreshed. Restart UserScripts/PreviewCourtyard.cmd.'
(& git -C $root rev-parse HEAD).Trim() | Set-Content "$preview/Saved/PreviewSourceCommit.txt"
