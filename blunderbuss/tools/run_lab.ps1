# Unattended lab run on the blunderbuss test copy D:\AC4-BB\game (direct exe start, never Steam).
# Installs build\AC4BBLab.asi + AC4BBLab.ini, waits for "player in world", writes the batch into plugins\AC4BBLab.cmd,
# waits for "MARK done", copies log + frames to out\run-<time>, closes ONLY the process it started (by PID).
# Other AC4 processes (the owner's own game) are left alone.
param([string]$Batch, [switch]$Release, [int]$BootTimeout = 480, [int]$BatchTimeout = 240, [switch]$KeepRunning)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$game = 'D:\AC4-BB\game'; $plug = "$game\plugins"; $stem = if ($Release) { 'AC4Blunderbuss' } else { 'AC4BBLab' }
$log = "$plug\$stem.log"; $cmd = "$plug\$stem.cmd"
if ($Release) { Copy-Item "$root\build\AC4Blunderbuss.asi" $plug -Force; Copy-Item "$root\tools\AC4Blunderbuss.test.ini" "$plug\AC4Blunderbuss.ini" -Force }
else { Copy-Item "$root\build\AC4BBLab.asi", "$root\AC4BBLab.ini" $plug -Force }
Remove-Item $cmd, $log -ErrorAction SilentlyContinue
Remove-Item "$plug\frames" -Recurse -ErrorAction SilentlyContinue
$p = Start-Process -FilePath "$game\AC4BFSP.exe" -WorkingDirectory $game -PassThru
$procId = $p.Id; "pid $procId"
function Alive { [bool](Get-Process -Id $procId -ErrorAction SilentlyContinue) }
function Seen($pat) { try { $t = [IO.File]::Open($log,'Open','Read','ReadWrite,Delete'); $r = New-Object IO.StreamReader($t); $s = $r.ReadToEnd(); $r.Close(); return $s -match $pat } catch { return $false } }
$t0 = Get-Date; $inWorld = $false
while (((Get-Date) - $t0).TotalSeconds -lt $BootTimeout -and (Alive)) { Start-Sleep 3; if (Seen 'pump: player in world') { $inWorld = $true; break } }
"in world: $inWorld after $([int]((Get-Date) - $t0).TotalSeconds) s"
if ($inWorld -and (Alive) -and $Batch) {
    Start-Sleep 15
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
