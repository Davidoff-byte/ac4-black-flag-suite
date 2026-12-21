# Builds D:\AC4-ALC\game: a separate AC4 install for Living Caribbean CORE-V5 native work, so the retail install and its
# frozen manifest (only our .asi + .ini added) stay as they are. Pattern: bf-combat\tools\make_combat_install.ps1.
# Big read-only game files are hard links to the retail install (same volume, ~0 disk). Saves are real copies.
# The mod loader (dinput8.dll + CommunityPatches, for Mods\ forges) and the test pilot (plugins\AC4Coop.asi with
# [Pilot] Enabled=1, PadIndex=3) are copied from the Map Creator test copy D:\AC4-MAP\game, where that set is proven.
# Re-runnable: existing entries are skipped. Never writes into the retail install or D:\AC4-MAP.
param(
  [string]$Src = "D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag",
  [string]$Kit = "D:\AC4-MAP\game",
  [string]$Dst = "D:\AC4-ALC\game"
)
$ErrorActionPreference = 'Stop'
$skipName = '^(AC4Coop|AC4LivingCaribbean|_DataPC_|AC\.BlackFlag\.PatchFix|known_builds|guest\.ini|HOW-TO-TEST|Check-Connection|Collect-Logs|Test\d|dinput8)|\.(log|txt|bak|dmp|i64|id0|id1|id2|nam|til|pristine|launcher-bak|old|csv|journal|off|armed)$|\.bak|\.asi|\.save$'
$skipDir  = '^(plugins|coop_ui|eos|AC4Coop.*|save3dmgames.*|Mods|CommunityPatches|MapCreator|living-caribbean.*)$'
New-Item -ItemType Directory -Force $Dst | Out-Null
$n=0; $c=0
function Mirror($s, $d) {
  foreach ($it in Get-ChildItem -LiteralPath $s -Force) {
    $t = Join-Path $d $it.Name
    if ($it.PSIsContainer) {
      if ($it.Name -match $skipDir) { continue }
      New-Item -ItemType Directory -Force $t | Out-Null
      Mirror $it.FullName $t
    } else {
      if ($it.Name -match $skipName) { continue }
      if ($it.Name -notmatch '^[\x20-\x7E]+$') { continue }
      if (Test-Path -LiteralPath $t) { continue }
      New-Item -ItemType HardLink -Path $t -Target $it.FullName | Out-Null; $script:n++
    }
  }
}
Mirror $Src $Dst
# saves: a real copy of the retail save folder
if (-not (Test-Path "$Dst\save3dmgames")) { Copy-Item -LiteralPath "$Src\save3dmgames" "$Dst\save3dmgames" -Recurse; $c++ }
# loader + Community Patches (ModPackages) + pilot, from the Map Creator test copy
if (-not (Test-Path "$Dst\dinput8.dll")) { Copy-Item -LiteralPath "$Kit\dinput8.dll" "$Dst\dinput8.dll"; $c++ }
if (-not (Test-Path "$Dst\CommunityPatches")) {
  New-Item -ItemType Directory -Force "$Dst\CommunityPatches" | Out-Null
  foreach ($x in @('CommunityPatches.dll','CommunityPatches.ini')) { Copy-Item -LiteralPath "$Kit\CommunityPatches\$x" "$Dst\CommunityPatches\$x"; $c++ }
  foreach ($x in @('config','modules','data')) { if (Test-Path "$Kit\CommunityPatches\$x") { Copy-Item -LiteralPath "$Kit\CommunityPatches\$x" "$Dst\CommunityPatches\$x" -Recurse; $c++ } }
}
New-Item -ItemType Directory -Force "$Dst\plugins","$Dst\Mods" | Out-Null
if (-not (Test-Path "$Dst\plugins\AC4Coop.asi")) { Copy-Item -LiteralPath "$Kit\plugins\AC4Coop.asi" "$Dst\plugins\AC4Coop.asi"; $c++ }
if (-not (Test-Path "$Dst\plugins\AC4Coop.ini")) { Copy-Item -LiteralPath "$Kit\plugins\AC4Coop.ini" "$Dst\plugins\AC4Coop.ini"; $c++ }
"hardlinks=$n copies=$c dst=$Dst"
