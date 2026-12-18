# Builds a separate AC4 install for combat work, so co-op and graphics runs never load combat hooks.
# Big/read-only files are hard links (same volume, ~0 disk). Saves, loader and plugins are real copies.
# Re-runnable: existing entries are skipped.
param(
  [string]$Src = "D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag",
  [string]$Dst = "D:\AC4-COMBAT\game"
)
$ErrorActionPreference = 'Stop'
if ((Get-Item $Src).PSDrive.Name -ne (Split-Path $Dst -Qualifier).TrimEnd(':')) { throw "Src and Dst must be on the same volume for hard links" }

# Co-op only, logs, backups, IDA side files: never mirrored.
$skipName = '^(AC4Coop|_DataPC_|AC\.BlackFlag\.PatchFix|known_builds|guest\.ini|HOW-TO-TEST|Check-Connection|Collect-Logs|Test\d)|\.(log|txt|bak|dmp|i64|id0|id1|id2|nam|til|pristine|launcher-bak|old|csv|journal)$|\.bak|\.asi|\.save$'
$skipDir  = '^(plugins|coop_ui|eos|AC4Coop.*|save3dmgames\.bak.*)$'
$copyNotLink = '^(dinput8\.dll)$'          # loader is ours to replace in this copy
$copyDirs = '^(save3dmgames)$'             # saves must be independent of the co-op install

New-Item -ItemType Directory -Force $Dst | Out-Null
$n=0; $c=0
function Mirror($s, $d) {
  foreach ($it in Get-ChildItem -LiteralPath $s -Force) {
    $t = Join-Path $d $it.Name
    if ($it.PSIsContainer) {
      if ($it.Name -match $skipDir) { continue }
      if ($it.Name -match $copyDirs) { if (-not (Test-Path -LiteralPath $t)) { Copy-Item -LiteralPath $it.FullName $t -Recurse; $script:c++ }; continue }
      New-Item -ItemType Directory -Force $t | Out-Null
      Mirror $it.FullName $t
    } else {
      if ($it.Name -match $skipName) { continue }
      if ($it.Name -notmatch '^[\x20-\x7E]+$') { continue }   # stray binary-named files in the root
      if (Test-Path -LiteralPath $t) { continue }
      if ($it.Name -match $copyNotLink) { Copy-Item -LiteralPath $it.FullName $t; $script:c++ }
      else { New-Item -ItemType HardLink -Path $t -Target $it.FullName | Out-Null; $script:n++ }
    }
  }
}
Mirror $Src $Dst
New-Item -ItemType Directory -Force (Join-Path $Dst 'plugins') | Out-Null
"hardlinks=$n copies=$c dst=$Dst"
