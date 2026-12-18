# Installs AC4Healing into D:\AC4-MAIN\game\plugins (built from D:\AC4-HEAL branch compat/kamzik-2026-12-14).
# -WaitPid <id>: wait for that AC4-MAIN game process to exit first. Refuses while any D:\AC4-MAIN copy of the game runs.
# Backs up plugins (no logs) + saves to D:\AC4-MAIN\backup\<time>-pre-healing. Undo: delete plugins\AC4Healing.*.
param([int]$WaitPid = 0)
$ErrorActionPreference = 'Stop'
$main = 'D:\AC4-MAIN'; $plug = "$main\game\plugins"; $src = 'D:\AC4-HEAL'
function MainRunning { @(Get-Process AC4BFSP -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$main\*" }).Count -gt 0 }
if ($WaitPid) { Write-Host "waiting for AC4-MAIN game (pid $WaitPid) to close..."; while (Get-Process -Id $WaitPid -ErrorAction SilentlyContinue) { Start-Sleep 5 }; Start-Sleep 5 }
if (MainRunning) { Write-Host 'AC4-MAIN game is running - close it first. Nothing changed.'; exit 2 }
$ts = Get-Date -Format 'yyyyMMdd-HHmmss'; $bk = "$main\backup\$ts-pre-healing"
New-Item -ItemType Directory -Force "$bk\plugins", "$bk\save3dmgames" | Out-Null
Get-ChildItem $plug -File | Where-Object { $_.Extension -ne '.log' } | Copy-Item -Destination "$bk\plugins"
Copy-Item "$main\game\save3dmgames\*" "$bk\save3dmgames" -Recurse
Copy-Item "$src\out\AC4Healing.asi" $plug -Force
Copy-Item "$src\src\AC4Healing_props.txt" $plug -Force
if (-not (Test-Path "$plug\AC4Healing.ini")) { Copy-Item "$src\src\AC4Healing.ini" $plug }
$a = (Get-FileHash "$src\out\AC4Healing.asi" -Algorithm SHA1).Hash; $b = (Get-FileHash "$plug\AC4Healing.asi" -Algorithm SHA1).Hash
"installed $ts  asi sha1 $b  (source $a)  backup $bk" | Tee-Object -FilePath "$src\out\install-main.txt"
if ($a -ne $b) { exit 1 }
# ini: the new template (comments + new keys, which the Healing page in the Insert menu lists) with every value the
# main ini already has kept. Keys only in the old main ini are appended to their section.
$tpl = Get-Content "$src\src\AC4Healing.ini"; $iniPath = "$plug\AC4Healing.ini"
$have = @{}; $sec = ''
foreach ($l in Get-Content $iniPath) { if ($l -match '^\s*\[(.+)\]') { $sec = $Matches[1] } elseif ($l -match '^\s*([^;#=\s][^=]*?)\s*=(.*)$') { $have["$sec|$($Matches[1])"] = $Matches[2].Trim() } }
$used = @{}; $sec = ''; $out = New-Object System.Collections.Generic.List[string]
function FlushSec($s) { foreach ($k in @($have.Keys)) { if ($k -like "$s|*" -and -not $used[$k]) { $out.Add("$($k.Substring($s.Length + 1))=$($have[$k])"); $used[$k] = 1 } } }
foreach ($l in $tpl) {
  if ($l -match '^\s*\[(.+)\]') { if ($sec) { FlushSec $sec }; $sec = $Matches[1]; $out.Add($l); continue }
  if ($l -match '^\s*([^;#=\s][^=]*?)\s*=(.*)$' -and $have.ContainsKey("$sec|$($Matches[1])")) { $k = "$sec|$($Matches[1])"; $out.Add("$($Matches[1])=$($have[$k])"); $used[$k] = 1; continue }
  $out.Add($l)
}
if ($sec) { FlushSec $sec }
Set-Content -Path $iniPath -Value $out -Encoding ascii
"ini merged: $($used.Count) kept value(s), template $($tpl.Count) lines -> $($out.Count) lines" | Tee-Object -FilePath "$src\out\install-main.txt" -Append
