# Starts the rope test copy (D:\AC4-ROPE\game\AC4BFSP.exe) directly from the exe, never via Steam.
# Refuses if ANY AC4BFSP/AC4BFMP process is running. Saves stay in game\save3dmgames.
param([switch]$NoInstall)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$exe = "$root\game\AC4BFSP.exe"
$plug = "$root\game\plugins"
$busy = Get-Process | Where-Object { $_.ProcessName -match '^(AC4BFSP|AC4BFMP)$' }
if ($busy) { $busy | ForEach-Object { Write-Host "running: pid $($_.Id) $($_.Path)" -ForegroundColor Red }; Write-Host 'Not launched.' -ForegroundColor Red; exit 2 }
if (-not $NoInstall) { Copy-Item "$root\build\AC4Rope.asi", "$root\AC4Rope.ini" $plug -Force }
$p = Start-Process -FilePath $exe -WorkingDirectory (Split-Path $exe) -PassThru
"started pid $($p.Id)"
