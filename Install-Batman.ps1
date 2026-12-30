# Copies Batman and Robin into the mods folder. Deletes nothing. Replaced files are kept in a backup folder.
# The other mods they need are NOT in this package: see README.md.
param([string]$ModsDir = (Join-Path $env:LOCALAPPDATA 'VODKA\mods'))
$ErrorActionPreference = 'Stop'
if (Get-Process -Name vodka -ErrorAction SilentlyContinue) { Write-Host 'Close the game first, then run this again.'; exit 1 }
$source = Join-Path $PSScriptRoot 'mods'
if (-not (Test-Path (Join-Path $source 'cape_physics.asi'))) { Write-Host 'The mods folder of this package is missing. Unzip the whole package first.'; exit 1 }

$needed = [ordered]@{
    'ViceHook'                 = 'ViceHook.dll'
    'ViceLua'                  = 'ViceLua.asi'
    'ViceLuau'                 = 'ViceLuau.asi'
    'VI Emotes (pose plugin)'  = 'vi-emotes-pose.asi'
    'VicePeds'                 = 'VicePeds.asi'
    'Custom Characters'        = 'CustomCharacters.dll'
    'vicerpf_mods (VicePeds)'  = 'vicerpf_mods.dll'
}
$missing = @($needed.Keys | Where-Object { -not (Test-Path (Join-Path $ModsDir $needed[$_])) })

$backup = Join-Path $ModsDir ('batman-backup-' + (Get-Date -Format 'yyyyMMdd-HHmmss'))
$added = 0; $replaced = 0; $same = 0
foreach ($f in Get-ChildItem -LiteralPath $source -Recurse -File -Force) {
    $rel = $f.FullName.Substring($source.Length + 1)
    $dest = Join-Path $ModsDir $rel
    if (Test-Path -LiteralPath $dest) {
        if ((Get-Item -LiteralPath $dest -Force).Length -eq $f.Length -and
            (Get-FileHash -LiteralPath $dest).Hash -eq (Get-FileHash -LiteralPath $f.FullName).Hash) { $same++; continue }
        $keep = Join-Path $backup $rel
        New-Item -ItemType Directory -Force -Path (Split-Path $keep) | Out-Null
        Copy-Item -LiteralPath $dest -Destination $keep
        $replaced++
    } else { $added++ }
    New-Item -ItemType Directory -Force -Path (Split-Path $dest) | Out-Null
    Copy-Item -LiteralPath $f.FullName -Destination $dest -Force
}

Write-Host "Done. $added files added, $replaced replaced, $same already there."
if ($replaced) { Write-Host "The replaced files are kept in $backup" }
if ($missing) {
    Write-Host ''
    Write-Host 'IMPORTANT: these required mods were not found. Batman will NOT work until they are installed:' -ForegroundColor Yellow
    $missing | ForEach-Object { Write-Host "  - $_ ($($needed[$_]) in $ModsDir)" -ForegroundColor Yellow }
    Write-Host 'See README.md.'
} else { Write-Host 'Start the game and press F3.' }
