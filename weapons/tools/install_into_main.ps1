# Installs AC4Weapons into D:\AC4-MAIN\game\plugins. ADD ONLY: never changes AC4Main.asi / AC4Gfx.ini / AC4Combat.ini /
# AC4Main.ini. Anything of ours that already exists there is backed up to D:\AC4-WEAPONS\backup-main\<stamp>\ first.
# Refuses while any AC4BFSP.exe runs. Run by hand only after the owner's OK.
param([string]$Main = "D:\AC4-MAIN\game\plugins", [string]$Src = "D:\AC4-WEAPONS")
$ErrorActionPreference = 'Stop'
if (Get-Process AC4BFSP -ErrorAction SilentlyContinue) { throw "AC4BFSP.exe is running - close the game first" }
if (-not (Test-Path "$Main\AC4Main.asi")) { throw "$Main\AC4Main.asi not found - wrong folder?" }
if (-not (Test-Path "$Main\..\dinput8.dll")) { throw "no ASI loader (dinput8.dll) in $Main\.." }
$stamp = Get-Date -Format yyyyMMdd-HHmmss
$bk = "$Src\backup-main\$stamp"; New-Item -ItemType Directory -Force $bk | Out-Null
# record what was there (hashes) so the backup proves we touched nothing else
Get-ChildItem $Main -File | ForEach-Object { "{0}  {1}" -f (Get-FileHash $_.FullName -Algorithm SHA1).Hash, $_.Name } | Set-Content "$bk\plugins-before.sha1.txt"
$files = @(
  @{ from = "$Src\build\AC4Weapons.asi";      to = "AC4Weapons.asi" },
  @{ from = "$Src\AC4Weapons.main.ini";       to = "AC4Weapons.ini" },
  @{ from = "$Src\AC4Weapons_remap.txt";      to = "AC4Weapons_remap.txt" },
  @{ from = "$Src\game\plugins\AC4Weapons_names.tsv"; to = "AC4Weapons_names.tsv" }
)
foreach ($f in $files) {
  $t = Join-Path $Main $f.to
  if (Test-Path $t) { Copy-Item $t (Join-Path $bk $f.to); "backed up $($f.to)" }
  Copy-Item $f.from $t
  "{0}  {1}" -f (Get-FileHash $t -Algorithm SHA1).Hash, $f.to
}
Get-ChildItem $Main -File | ForEach-Object { "{0}  {1}" -f (Get-FileHash $_.FullName -Algorithm SHA1).Hash, $_.Name } | Set-Content "$bk\plugins-after.sha1.txt"
"installed; backup + before/after hashes in $bk"
"to turn off: delete (or rename to .off) $Main\AC4Weapons.asi"
