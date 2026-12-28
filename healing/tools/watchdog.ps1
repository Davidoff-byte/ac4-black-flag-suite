# Kills the given AC4 test process if it stops responding for 4 s, or if AC4Healing.log gets an EXCEPTION line.
param([int]$ProcId, [string]$Log = 'D:\AC4-HEAL\game\plugins\AC4Healing.log', [int]$MaxMinutes = 15)
$start = Get-Date; $bad = 0
$base = if (Test-Path $Log) { (Get-Content $Log).Count } else { 0 }
while ((Get-Date) -lt $start.AddMinutes($MaxMinutes)) {
    $p = Get-Process -Id $ProcId -ErrorAction SilentlyContinue
    if (-not $p) { "process gone"; exit 0 }
    if ($p.MainWindowHandle -ne 0 -and -not $p.Responding) { $bad++ } else { $bad = 0 }
    $exc = (Test-Path $Log) -and ((Get-Content $Log | Select-Object -Skip $base) -match 'EXCEPTION|exception 0x')
    if ($bad -ge 4 -or $exc) { Stop-Process -Id $ProcId -Force; "KILLED pid $ProcId (notResponding=$bad exception=$exc) at $(Get-Date -Format T)"; exit 1 }
    Start-Sleep 1
}
Stop-Process -Id $ProcId -Force -ErrorAction SilentlyContinue; "time limit: killed"
