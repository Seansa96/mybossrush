# Antigravity Stop Hook: ensures prompts that create/modify C++ (.h/.cpp) files
# run size checks, commit, and push to origin/main before finishing the turn.
$ErrorActionPreference = 'SilentlyContinue'

$rawInput = [Console]::In.ReadToEnd()
if (-not $rawInput) {
    Write-Output '{}'
    exit 0
}

try {
    $payload = $rawInput | ConvertFrom-Json
} catch {
    Write-Output '{}'
    exit 0
}

# Never loop if a Stop continuation already ran, background tasks are still running, or the turn ended abnormally
if ($payload.continuationActive -eq $true -or $payload.fullyIdle -eq $false -or $payload.terminationReason -ne 'NO_TOOL_CALL') {
    Write-Output '{}'
    exit 0
}

$repoRoot = if ($payload.cwd) { $payload.cwd } else { (Resolve-Path (Join-Path $PSScriptRoot '..')).Path }
Push-Location $repoRoot
try {
    $branch = (& git rev-parse --abbrev-ref HEAD 2>$null).Trim()
    if (-not $branch -or $branch -eq 'HEAD') { $branch = 'main' }

    $statusLines = & git status --porcelain -- "Source/*.h" "Source/*.cpp" "Source/**/*.h" "Source/**/*.cpp" 2>$null
    $hasDirtyCpp = ($statusLines | Where-Object { $_ -and $_.Trim().Length -gt 0 }).Count -gt 0

    $aheadCpp = & git diff --name-only "origin/$branch..HEAD" -- "Source/*.h" "Source/*.cpp" "Source/**/*.h" "Source/**/*.cpp" 2>$null
    $hasUnpushedCpp = ($aheadCpp | Where-Object { $_ -and $_.Trim().Length -gt 0 }).Count -gt 0

    if ($hasDirtyCpp -or $hasUnpushedCpp) {
        $result = @{
            decision = 'continue'
            reason   = "Uncommitted or unpushed C++ (.h/.cpp) changes were detected on branch '$branch'. Run BuildScripts/CheckGitLimits.ps1 to verify GitHub size limits, then commit and push to origin $branch before finishing."
        } | ConvertTo-Json -Compress
        Write-Output $result
        exit 0
    }
} finally {
    Pop-Location
}

Write-Output '{}'
exit 0
