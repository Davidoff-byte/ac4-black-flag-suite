# Unattended live test of the weapons copy (one short window).
# Launches via launch_weapons.ps1 (refuses if any AC4BFSP/AC4BFMP runs), lets [Pad] AutoBoot + [General] AutoContinue
# load the save, waits for "pump: player in world", streams 20 s, writes the whole batch file into plugins\AC4Weapons.cmd
# at once, waits for "MARK done" (or the timeout), copies log + frames into out\run-<time>, closes ONLY its own PID.
param([string]$Batch = "$PSScriptRoot\batch_all.txt", [int]$BootTimeout = 420, [int]$BatchTimeout = 150, [switch]$KeepRunning)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$plug = "$root\game\plugins"; $log = "$plug\AC4Weapons.log"; $cmd = "$plug\AC4Weapons.cmd"
Remove-Item $cmd -ErrorAction SilentlyContinue
Remove-Item "$plug\frames" -Recurse -ErrorAction SilentlyContinue
$out = & "$root\launch_weapons.ps1"
if (-not ($out -match 'started pid (\d+)')) { "launch refused: $out"; exit 2 }
$procId = [int]$Matches[1]; "pid $procId"
function Alive { [bool](Get-Process -Id $procId -ErrorAction SilentlyContinue) }
function Seen($pat) { try { $t = [IO.File]::Open($log,'Open','Read','ReadWrite,Delete'); $r = New-Object IO.StreamReader($t); $s = $r.ReadToEnd(); $r.Close(); return $s -match $pat } catch { return $false } }
$t0 = Get-Date; $inWorld = $false
while (((Get-Date) - $t0).TotalSeconds -lt $BootTimeout -and (Alive)) { Start-Sleep 3; if (Seen 'pump: player in world') { $inWorld = $true; break } }
"in world: $inWorld after $([int]((Get-Date) - $t0).TotalSeconds) s"
if ($inWorld -and (Alive)) {
    Start-Sleep 20
    Copy-Item $Batch $cmd
    $t1 = Get-Date
    while (((Get-Date) - $t1).TotalSeconds -lt $BatchTimeout -and (Alive)) { Start-Sleep 2; if (Seen 'MARK done') { break } }
    "batch done: $(Seen 'MARK done') after $([int]((Get-Date) - $t1).TotalSeconds) s"
    Start-Sleep 2
}
$alive = Alive
$dst = "$root\out\run-$(Get-Date -Format yyyyMMdd-HHmmss)"; New-Item -ItemType Directory $dst | Out-Null
Copy-Item $log $dst -ErrorAction SilentlyContinue
if (Test-Path "$plug\frames") { Copy-Item "$plug\frames\*" $dst }
if (-not $KeepRunning -and $alive) { Stop-Process -Id $procId -Force; "closed pid $procId" }
elseif (-not $alive) { "pid $procId not running (crash or exit)" }
"saved to $dst"
