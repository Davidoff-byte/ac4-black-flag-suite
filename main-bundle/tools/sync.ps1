# Sync Mods: pulls the latest AC4Gfx + AC4Combat sources, rebuilds the combined plugin AC4Main.asi and deploys it
# to D:\AC4-MAIN\game\plugins. Nothing in D:\AC4-GFX, D:\AC4-COMBAT or the bf-gfx / bf-combat source folders is
# changed: they are only read.
#
#   -RefreshIni   also replace AC4Gfx.ini / AC4Combat.ini with the ones from the graphics / combat copies
#                 (the current ones are backed up as *.ini.bak-<time>). Default: your AC4-MAIN inis are kept.
#   -NoFetch      rebuild from D:\AC4-MAIN\src as it is (no copy from the source folders).
#   -BuildOnly    build into build\stage\out only (allowed while the game runs); deploys nothing.
#
# If the build fails (or the overlay patch anchors are gone), the deployed AC4Main.asi, shaders and src stay as
# they were. Refuses to run while AC4-MAIN's game is running.
#   -ProjRoot <dir>  take bf-gfx / bf-combat from another checkout (e.g. a branch worktree); default D:\Default Project
param([switch]$RefreshIni, [switch]$NoFetch, [switch]$BuildOnly, [string]$ProjRoot = 'D:\Default Project')
$ErrorActionPreference = 'Stop'

$Main      = 'D:\AC4-MAIN'
$Proj      = Join-Path $ProjRoot 'projects\assassins-creed'
$GfxSrc    = Join-Path $Proj 'bf-gfx'
$CombatSrc = Join-Path $Proj 'bf-combat'
$GfxPlug   = 'D:\AC4-GFX\game\plugins'
$CombatPlug= 'D:\AC4-COMBAT\game\plugins'
$Plugins   = Join-Path $Main 'game\plugins'
$Src       = Join-Path $Main 'src'
$Stage     = Join-Path $Main 'build\stage'
$Vcvars    = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat'
function Say($m, $c = 'Gray') { Write-Host $m -ForegroundColor $c }

# ---- 0. refuse while the game runs from this copy
$running = Get-Process -Name AC4BFSP -ErrorAction SilentlyContinue | Where-Object { -not $_.Path -or $_.Path -like "$Main\*" }
if ($running -and -not $BuildOnly) { Say "AC4-MAIN game is running (pid $($running.Id -join ', ')). Close it first; nothing was changed." Red; exit 2 }

# ---- 1. stage the sources
if (Test-Path $Stage) { Remove-Item $Stage -Recurse -Force }
New-Item -ItemType Directory -Force $Stage, "$Stage\gen", "$Stage\out" | Out-Null
if ($NoFetch) {
  foreach ($d in 'gfx','combat','third_party') { Copy-Item "$Src\$d" "$Stage\$d" -Recurse }
} else {
  Copy-Item "$GfxSrc\src" "$Stage\gfx" -Recurse
  Copy-Item "$GfxSrc\third_party" "$Stage\third_party" -Recurse
  Copy-Item "$CombatSrc\src" "$Stage\combat" -Recurse
}
Copy-Item "$Src\main" "$Stage\main" -Recurse

# ---- 2. overlay patch: one ImGui context / Present / WndProc for both panels (anchored; fails loudly if gone)
$ov = Get-Content "$Stage\gfx\overlay.cpp" -Raw
$edits = @(
  @{ name = 'decls';
     old  = 'void Gfx_ReloadIni();';
     new  = "void Gfx_ReloadIni();`r`n// [AC4Main] combat panel: same ImGui context, Present and WndProc hooks as this overlay.`r`nint MainCombat_Key(); bool MainCombat_Shown(); void MainCombat_Toggle(); void MainCombat_Panel();`r`nWorldParams AC4Main_LoadWorld(const char* path, WorldParams cur);  // [AC4Main] world_unit.cpp" },
  @{ name = 'state';
     old  = 'volatile bool g_open = false;';
     new  = 'volatile bool g_open = false; bool g_gfxShown = false, g_combatKeyWas = false;  // [AC4Main] g_open = any panel open' },
  @{ name = 'wndproc-key';
     old  = '&& (int)w == g_key) return 0;';
     new  = '&& ((int)w == g_key || (int)w == MainCombat_Key())) return 0;  // [AC4Main]' },
  @{ name = 'toggle';
     old  = 'if (down && !g_keyWas) SetOpen(!g_open);';
     new  = 'if (down && !g_keyWas) g_gfxShown = !g_gfxShown;  // [AC4Main] graphics panel key (AC4Gfx.ini [Overlay] Key, F8), combat panel key (AC4Main.ini, F3)' + "`r`n" +
             '    { const bool c = (GetAsyncKeyState(MainCombat_Key()) & 0x8000) && !ctrl && GetForegroundWindow() == g_hwnd;' + "`r`n" +
             '      if (c && !g_combatKeyWas) MainCombat_Toggle(); g_combatKeyWas = c; }' + "`r`n" +
             '    if ((g_gfxShown || MainCombat_Shown()) != g_open) SetOpen(!g_open);' },
  @{ name = 'draw';
     old  = 'if (GetTickCount() >= g_hideUntil) Panel();';
     new  = 'if (GetTickCount() >= g_hideUntil && g_gfxShown) Panel();  // [AC4Main]' + "`r`n" + '    if (MainCombat_Shown()) MainCombat_Panel();' },
  @{ name = 'key-default'; optional = $true;   # Community Patches' DebugTools owns F10: the graphics panel defaults to F8 here
     old  = 'GetPrivateProfileIntA("Overlay", "Key", VK_F10, g_ini)';
     new  = 'GetPrivateProfileIntA("Overlay", "Key", VK_F8, g_ini)  /* [AC4Main] F8 default */' },
  @{ name = 'key-init'; optional = $true;
     old  = 'int g_key = VK_F10;';
     new  = 'int g_key = VK_F8;  // [AC4Main]' },
  @{ name = 'title-key'; optional = $true;   # panel texts name the configured key, not F10
     old  = '"AC4 Graphics%s  (F10 closes)###ac4gfx", dirty ? "  *unsaved*" : ""';
     new  = '"AC4 Graphics%s  (F%d closes)###ac4gfx", dirty ? "  *unsaved*" : "", g_key - VK_F1 + 1' },
  @{ name = 'help-key'; optional = $true;
     old  = 'ImGui::BulletText("F10: open/close this panel. The game gets no input while it is open.");';
     new  = 'ImGui::BulletText("F%d: open/close this panel. The game gets no input while it is open.", g_key - VK_F1 + 1);' },
  @{ name = 'loadstate-world'; optional = $true;   # AC4Gfx saves [World] but LoadState never read it (bf-gfx cd35996)
     old  = 's.sw[i] = (v < -1 || v > 1) ? -1 : v; }';
     new  = 's.sw[i] = (v < -1 || v > 1) ? -1 : v; }' + "`r`n" + '    s.w = AC4Main_LoadWorld(path, s.w);  // [AC4Main] presets / Revert also restore [World]' }
)
$bad = @()
foreach ($e in $edits) {
  $n = ([regex]::Matches($ov, [regex]::Escape($e.old))).Count
  if ($n -ne 1) {
    if ($e.optional) { Say "  note: optional overlay edit '$($e.name)' skipped (anchor found $n times)" Yellow; continue }
    $bad += "$($e.name) (found $n times): $($e.old)"; continue }
  $ov = $ov.Replace($e.old, $e.new)
}
if ($bad) {
  Say "BUILD STOPPED: bf-gfx overlay.cpp changed and these patch anchors no longer match exactly once:" Red
  $bad | ForEach-Object { Say "  $_" Red }
  Say "Update the anchors in $Main\tools\sync.ps1. The deployed AC4Main.asi was NOT changed." Yellow
  exit 3
}
Set-Content "$Stage\gen\overlay_main.cpp" $ov -NoNewline -Encoding UTF8

# ---- 3. build
$im = 'third_party\imgui'
$cmd = @"
@echo off
call "$Vcvars" >nul || exit /b 1
cd /d "$Stage"
cl /nologo /O2 /MT /EHa /W3 /LD /DNDEBUG /I$im /Igfx main\main.cpp main\gfx_unit.cpp main\combat_unit.cpp main\world_unit.cpp gfx\shaders.cpp gfx\lighting.cpp gfx\sunlight.cpp gfx\clouds.cpp gen\overlay_main.cpp $im\imgui.cpp $im\imgui_draw.cpp $im\imgui_tables.cpp $im\imgui_widgets.cpp $im\backends\imgui_impl_dx11.cpp /Fo:out\ /Fe:out\AC4Main.asi /link user32.lib kernel32.lib d3dcompiler.lib dxguid.lib
"@
Set-Content "$Stage\build.cmd" $cmd -Encoding ASCII
$log = "$Stage\build.log"
cmd /c "`"$Stage\build.cmd`" > `"$log`" 2>&1"
$ok = ($LASTEXITCODE -eq 0) -and (Test-Path "$Stage\out\AC4Main.asi")
if (-not $ok) {
  Get-Content $log | Select-String -Pattern 'error|fatal' | Select-Object -First 30 | ForEach-Object { Say "  $_" Red }
  Say "BUILD FAILED (full log: $log). The deployed AC4Main.asi was NOT changed." Red
  exit 4
}
Say "build ok" Green
if ($BuildOnly) { Say "BuildOnly: $Stage\out\AC4Main.asi (not deployed)" Green; exit 0 }

# ---- 4. deploy (only after a good build)
New-Item -ItemType Directory -Force $Plugins, "$Plugins\shaders", "$Plugins\presets" | Out-Null
foreach ($stray in 'AC4Gfx.asi','AC4Combat.asi') {   # would hook everything twice next to AC4Main.asi
  if (Test-Path "$Plugins\$stray") { Rename-Item "$Plugins\$stray" "$stray.disabled" -Force; Say "  $stray found in plugins: renamed to $stray.disabled" Yellow }
}
if (Test-Path "$Plugins\AC4Main.asi") { Copy-Item "$Plugins\AC4Main.asi" "$Plugins\AC4Main.asi.prev" -Force }
Copy-Item "$Stage\out\AC4Main.asi" "$Plugins\AC4Main.asi" -Force
Copy-Item "$Stage\gfx\shaders\*.hlsl" "$Plugins\shaders\" -Force
foreach ($pdir in "$Stage\gfx\presets", "$GfxPlug\presets") {   # new presets only; yours are never overwritten
  if (Test-Path $pdir) { Get-ChildItem "$pdir\*.ini" | Where-Object { -not (Test-Path "$Plugins\presets\$($_.Name)") } | ForEach-Object { Copy-Item $_.FullName "$Plugins\presets\"; Say "  new preset $($_.Name)" } }
}
# Claude presets: master copies in custom-presets\ (gfx\ -> plugins\presets, combat\ -> plugins\presets\combat).
# Only MISSING files are restored; nothing in plugins\presets is ever overwritten, renamed or deleted by this script.
$Custom = Join-Path $Main 'custom-presets'
New-Item -ItemType Directory -Force "$Plugins\presets\combat" | Out-Null
foreach ($pair in @(@{ s = "$Custom\gfx"; d = "$Plugins\presets" }, @{ s = "$Custom\combat"; d = "$Plugins\presets\combat" })) {
  if (Test-Path $pair.s) { Get-ChildItem "$($pair.s)\*.ini" | Where-Object { -not (Test-Path -LiteralPath (Join-Path $pair.d $_.Name)) } | ForEach-Object { Copy-Item -LiteralPath $_.FullName $pair.d; Say "  restored preset $($_.Name)" } }
}
$stamp = Get-Date -Format 'yyyyMMdd-HHmmss'
foreach ($ini in @(@{ n = 'AC4Gfx.ini';    a = "$GfxPlug\AC4Gfx.ini";       b = "$Stage\gfx\AC4Gfx.ini" },
                   @{ n = 'AC4Combat.ini'; a = "$CombatPlug\AC4Combat.ini"; b = "$Stage\combat\AC4Combat.ini" })) {
  $dst = "$Plugins\$($ini.n)"
  $from = if (Test-Path $ini.a) { $ini.a } else { $ini.b }
  if (-not (Test-Path $dst)) { Copy-Item $from $dst; Say "  $($ini.n) installed from $from" }
  elseif ($RefreshIni) {
    Copy-Item $dst "$dst.bak-$stamp"; Copy-Item $from $dst -Force; Say "  $($ini.n) refreshed from $from (old: $($ini.n).bak-$stamp)" Yellow
    if ($ini.n -eq 'AC4Gfx.ini') {   # keep this copy's panel key (F8 beside Community Patches) instead of the source copy's
      $oldKey = Select-String -LiteralPath "$dst.bak-$stamp" -Pattern '^\s*Key\s*=' | Select-Object -First 1
      if ($oldKey) { $t = [IO.File]::ReadAllText($dst); $t = ([regex]'(?m)^\s*Key\s*=[^\r\n]*').Replace($t, $oldKey.Line.Replace('$', '$$'), 1); [IO.File]::WriteAllText($dst, $t); Say "  AC4Gfx.ini panel key kept: $($oldKey.Line.Trim())" }
    }
  }
  else { Say "  $($ini.n) kept (use -RefreshIni to replace)" }
}
if (-not (Test-Path "$Plugins\AC4Main.ini")) {
  Set-Content "$Plugins\AC4Main.ini" "; AC4Main - combined AC4Gfx + AC4Combat plugin.`r`n; Graphics panel key: AC4Gfx.ini [Overlay] Key (F8 = 119 here).`r`n[Combat]`r`nPanelKey=114          ; F3 (virtual-key code). Opens the combat panel. (F9 is Community Patches' noclip.)`r`n" -Encoding ASCII
}

# keep src = what is deployed
if (-not $NoFetch) {
  foreach ($d in 'gfx','combat','third_party') {
    if (Test-Path "$Src\$d") { Remove-Item "$Src\$d" -Recurse -Force }
    Copy-Item "$Stage\$d" "$Src\$d" -Recurse
  }
}
function GitRev($p) { try { $r = (git -C $p log -1 --format='%h %cd' --date=format:'%Y-%m-%d %H:%M' -- . 2>$null); $d = (git -C $p status --porcelain -- . 2>$null); if ($d) { "$r (+uncommitted changes)" } else { $r } } catch { '?' } }
$hash = (Get-FileHash "$Plugins\AC4Main.asi" -Algorithm SHA256).Hash.Substring(0, 16)
@"
AC4Main.asi built $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')  sha256 $hash
bf-gfx    : $(GitRev $GfxSrc)
bf-combat : $(GitRev $CombatSrc)
"@ | Set-Content "$Main\build-info.txt"
Get-Content "$Main\build-info.txt" | ForEach-Object { Say $_ Green }
Say "deployed to $Plugins (previous DLL kept as AC4Main.asi.prev)" Green
exit 0
