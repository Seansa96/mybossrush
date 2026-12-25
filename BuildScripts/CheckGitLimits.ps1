# Verifies staged/pending Git changes stay safely within GitHub's data limits.
# Exit 0 = safe to commit/push, Exit 1 = blocked by size or forbidden-path rule.
param(
    [int]$WarnFileMB = 45,
    [int]$MaxFileMB = 90,
    [int]$MaxCommitMB = 150,
    [switch]$StagedOnly
)

$ErrorActionPreference = 'Stop'

$gitArgs = if ($StagedOnly) {
    @('diff', '--cached', '--name-only', '--diff-filter=ACM')
} else {
    @('status', '--porcelain')
}

$raw = & git @gitArgs
if ($LASTEXITCODE -ne 0) {
    Write-Error "git command failed."
    exit 1
}

$files = @()
if ($StagedOnly) {
    $files = $raw | Where-Object { $_ -and $_.Trim().Length -gt 0 }
} else {
    foreach ($line in $raw) {
        if (-not $line -or $line.Length -lt 4) { continue }
        $status = $line.Substring(0, 2)
        if ($status -match 'D') { continue }
        $path = $line.Substring(3).Trim().Trim('"')
        if ($path -match ' -> ') { $path = ($path -split ' -> ')[-1].Trim().Trim('"') }
        if (Test-Path -LiteralPath $path -PathType Container) {
            Get-ChildItem -LiteralPath $path -Recurse -File | ForEach-Object {
                $rel = Resolve-Path -LiteralPath $_.FullName -Relative
                $files += ($rel -replace '^\.\\', '' -replace '\\', '/')
            }
        } elseif (Test-Path -LiteralPath $path -PathType Leaf) {
            $files += ($path -replace '\\', '/')
        }
    }
}

$forbiddenRegex = '^(Binaries|Intermediate|Saved|DerivedDataCache)/|\.(zip|7z|rar|pak|pdb|exe|dll)$'
$blocked = @()
$warnings = @()
[long]$totalBytes = 0

foreach ($relPath in ($files | Select-Object -Unique)) {
    if ($relPath -match $forbiddenRegex) {
        $blocked += "FORBIDDEN PATH/EXT: $relPath"
        continue
    }
    if (-not (Test-Path -LiteralPath $relPath -PathType Leaf)) { continue }
    $bytes = (Get-Item -LiteralPath $relPath).Length
    $totalBytes += $bytes
    $mb = [math]::Round($bytes / 1MB, 2)
    if ($bytes -gt ($MaxFileMB * 1MB)) {
        $blocked += "OVERSIZED FILE ($mb MB > $MaxFileMB MB): $relPath"
    } elseif ($bytes -gt ($WarnFileMB * 1MB)) {
        $warnings += "LARGE FILE WARNING ($mb MB > $WarnFileMB MB): $relPath"
    }
}

$totalMB = [math]::Round($totalBytes / 1MB, 2)
if ($totalBytes -gt ($MaxCommitMB * 1MB)) {
    $blocked += "TOTAL CHANGE SIZE TOO LARGE ($totalMB MB > $MaxCommitMB MB). Split or ignore large binary packs before pushing."
}

Write-Output "Git Limit Check: $($files.Count) file(s), $totalMB MB total (limits: ${MaxFileMB}MB/file, ${MaxCommitMB}MB/commit)"
foreach ($w in $warnings) { Write-Warning $w }
if ($blocked.Count -gt 0) {
    foreach ($b in $blocked) { Write-Output "BLOCKED: $b" }
    exit 1
}

Write-Output "GIT_LIMITS_OK"
exit 0
