# alc_run.ps1 - CORE-V5 native runs on D:\AC4-ALC\game (cards N1..N4). Install / launch / exit / manifest only; pilot
# actions are driven by alc_drive.sh. Never touches the retail install, D:\AC4-MAP or D:\AC4-MAIN (reads only).
#   prep   -Run <name> -Asi <cached asi> -Forge <forge or ''> -Native "<k=v;...>" [-MapCreator]
#            backup saves + manifest-pre, install our asi + ini (+ forge, + Map Creator for combo), write run.json
#   start  -Run <name> [-Visible]   refuses when ANY AC4BFSP.exe runs; hidden desktop (default) or normal window; prints pid
#   mute   -Pid <pid>
#   stop   -Run <name>              close request, kill by the run's own PID after 30 s, manifest-post, copy logs
param([string]$What, [string]$Run, [string]$Asi, [string]$Forge = '', [string]$Native = '', [switch]$MapCreator,
      [switch]$Visible, [int]$ProcId)
$ErrorActionPreference = 'Stop'
$Proj = 'D:\Default Project\projects\ac4-living-caribbean'
$G = 'D:\AC4-ALC\game'
$RunDir = Join-Path $Proj "work\phase6\runs\$Run"
$ExeSha = 'BC11AD7924E1ECA7363EE86AA3332C05386D0A05896C0B7370131DAEE9AB5150'

function Manifest([string]$out) {
  $rows = foreach ($f in Get-ChildItem -LiteralPath $G -Recurse -File -Force | Where-Object { $_.FullName -notmatch '\\save3dmgames\\' }) {
    [ordered]@{ path = $f.FullName.Substring($G.Length + 1); bytes = $f.Length; mtime = $f.LastWriteTimeUtc.ToString('o') }
  }
  $ours = foreach ($n in 'AC4LivingCaribbean.asi', 'AC4LivingCaribbean.ini', 'AC4BFSP.exe', 'plugins\AC4MapCreator.asi', 'Mods\LivingCaribbeanUI\DataPC_LivingCaribbeanUI.forge') {
    $p = Join-Path $G $n; if (Test-Path -LiteralPath $p) { [ordered]@{ path = $n; sha256 = (Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash } }
  }
  [ordered]@{ utc = [DateTime]::UtcNow.ToString('o'); files = @($rows).Count; hashed = @($ours); list = @($rows) } | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath $out -Encoding utf8
}
function Act([string]$a) { "$([DateTime]::UtcNow.ToString('o')) $a" | Add-Content -LiteralPath (Join-Path $RunDir 'actions.txt') -Encoding utf8 }

if ($What -eq 'prep') {
  if (Get-Process AC4BFSP -ErrorAction SilentlyContinue) { throw 'an AC4BFSP.exe is running: refusing to touch the install' }
  if ((Get-FileHash -LiteralPath "$G\AC4BFSP.exe" -Algorithm SHA256).Hash -ne $ExeSha) { throw 'exe sha mismatch' }
  New-Item -ItemType Directory -Force $RunDir, "$RunDir\screens", "$RunDir\saves-backup", "$RunDir\state" | Out-Null
  Copy-Item -LiteralPath "$G\save3dmgames" -Destination "$RunDir\saves-backup" -Recurse -Force
  # our files only: remove the previous run's, then install this run's
  foreach ($p in "$G\AC4LivingCaribbean.asi", "$G\AC4LivingCaribbean.ini", "$G\Mods\LivingCaribbeanUI", "$G\plugins\AC4MapCreator.asi", "$G\plugins\AC4MapCreator.ini", "$G\Mods\MapCreatorUI") {
    if (Test-Path -LiteralPath $p) { Remove-Item -LiteralPath $p -Recurse -Force }
  }
  Manifest "$RunDir\manifest-pre.json"
  Copy-Item -LiteralPath (Join-Path $Proj $Asi) -Destination "$G\AC4LivingCaribbean.asi"
  $ini = Get-Content -LiteralPath (Join-Path $Proj 'work\phase2\runs\O5-v4-2\config\O5.ini') -Raw
  $ini = $ini.Replace('D:\Default Project\projects\ac4-living-caribbean\work\phase2\runs\O5-v4-2', $RunDir)
  $ini += "`r`n[Native]`r`n" + (($Native -split ';' | Where-Object { $_ }) -join "`r`n") + "`r`n"
  Set-Content -LiteralPath "$G\AC4LivingCaribbean.ini" -Value $ini -Encoding ascii -NoNewline
  Copy-Item -LiteralPath "$G\AC4LivingCaribbean.ini" -Destination "$RunDir\run.ini"
  if ($Forge) { New-Item -ItemType Directory -Force "$G\Mods\LivingCaribbeanUI" | Out-Null; Copy-Item -LiteralPath (Join-Path $Proj $Forge) -Destination "$G\Mods\LivingCaribbeanUI\DataPC_LivingCaribbeanUI.forge" }
  if ($MapCreator) {
    Copy-Item -LiteralPath 'D:\AC4-MAIN\game\plugins\AC4MapCreator.asi' -Destination "$G\plugins\AC4MapCreator.asi"
    if (Test-Path 'D:\AC4-MAIN\game\plugins\AC4MapCreator.ini') { Copy-Item -LiteralPath 'D:\AC4-MAIN\game\plugins\AC4MapCreator.ini' -Destination "$G\plugins\AC4MapCreator.ini" }
    Copy-Item -LiteralPath 'D:\AC4-MAIN\game\Mods\MapCreatorUI' -Destination "$G\Mods\MapCreatorUI" -Recurse
  }
  Remove-Item -LiteralPath "$G\CommunityPatches\CommunityPatches.log" -ErrorAction SilentlyContinue
  [ordered]@{ run = $Run; asi = $Asi; asi_sha256 = (Get-FileHash "$G\AC4LivingCaribbean.asi" -Algorithm SHA256).Hash; forge = $Forge;
    forge_sha256 = $(if ($Forge) { (Get-FileHash "$G\Mods\LivingCaribbeanUI\DataPC_LivingCaribbeanUI.forge" -Algorithm SHA256).Hash } else { '' });
    native = $Native; mapcreator = [bool]$MapCreator; prepared_utc = [DateTime]::UtcNow.ToString('o') } | ConvertTo-Json | Set-Content "$RunDir\run.json" -Encoding utf8
  'prepared ' + $RunDir
}
elseif ($What -eq 'start') {
  if (Get-Process AC4BFSP -ErrorAction SilentlyContinue) { 'refused: an AC4BFSP.exe is running'; exit 1 }
  $env:AC4_GAME_DIR = $G
  if ($Visible) { $p = (Start-Process "$G\AC4BFSP.exe" -WorkingDirectory $G -PassThru).Id }
  else { $p = [int]((& powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot 'alc_hidden.ps1') start 2>$null) | Select-Object -Last 1) }
  if ($p -le 0) { "launch failed $p"; exit 1 }
  Set-Content "$RunDir\pid.txt" $p; Act "launch pid $p"; "pid $p"
}
elseif ($What -eq 'stop') {
  $p = [int](Get-Content "$RunDir\pid.txt")
  $proc = Get-Process -Id $p -ErrorAction SilentlyContinue
  if (-not $proc -or $proc.Path -notlike "$G\*") { Act 'crash (process gone before exit)' }
  else {
    Act 'exit'; [void]$proc.CloseMainWindow()
    if (-not $proc.WaitForExit(30000)) { Stop-Process -Id $p -Force; Act 'exit killed by pid after 30 s' }
  }
  Start-Sleep 2
  Manifest "$RunDir\manifest-post.json"
  Copy-Item -LiteralPath "$G\CommunityPatches\CommunityPatches.log" -Destination "$RunDir\cp.log" -ErrorAction SilentlyContinue
  Copy-Item -LiteralPath "$G\plugins\AC4MapCreator.log" -Destination "$RunDir\mapcreator.log" -ErrorAction SilentlyContinue
  'stopped ' + $p
}
else { throw "what? $What" }
