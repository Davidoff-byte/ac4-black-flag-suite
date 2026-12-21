# phase1-run.ps1 - Phase 1 live-run harness for AC4 Living Caribbean.
#
# AST/STATIC PREP + EXECUTOR HARNESS. Read-only except:
#   new-run       writes only under <RunsRoot>\<RunId>\
#   backup-saves  writes only under <RunsRoot>\<RunId>\saves-backup\ (+ logs)
#   manifest      writes only under <RunsRoot>\<RunId>\manifest-<pre|post>\
#   install       copies ONLY build\AC4LivingCaribbean.asi + chosen ini into the game dir
#   uninstall     removes ONLY AC4LivingCaribbean.asi + AC4LivingCaribbean.ini from the game dir
#   status        read-only
#
# Run with Windows PowerShell or pwsh:
#   powershell -NoProfile -ExecutionPolicy Bypass -File tools\phase1-run.ps1 <action> [options]
#
# Actions: new-run | backup-saves | manifest | install | uninstall | status
# See tools\README.md section "Phase 1 live-run harness".
#
# Path overrides (-ProjectRoot/-GameDir/-SavePathFile/-RunsRoot/-BuildDir/-TemplateDir)
# exist ONLY for the synthetic dry-run under work\phase1\runs\prep\dryrun\; real runs use
# the defaults.

[CmdletBinding()]
param(
    [Parameter(Position = 0, Mandatory = $true)]
    [ValidateSet('new-run', 'backup-saves', 'manifest', 'install', 'uninstall', 'status')]
    [string]$Action,

    [string]$RunId,
    [ValidateSet('pre', 'post')]
    [string]$Which,
    [ValidateSet('sha', 'meta')]
    [string]$ForgeMode = 'sha',
    [string]$Config,
    [switch]$Force,
    [switch]$Yes,
    [switch]$RemoveSavesBackup,

    [string]$ProjectRoot = $null,
    [string]$GameDir = $null,
    [string]$SavePathFile = $null,
    [string]$RunsRoot = $null,
    [string]$BuildDir = $null,
    [string]$TemplateDir = $null
)

$ErrorActionPreference = 'Continue'

# ---------------------------------------------------------------- defaults
$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
if (-not $ProjectRoot) { $ProjectRoot = Split-Path -Parent $scriptDir }
if (-not $GameDir) { $GameDir = "D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag" }
if (-not $RunsRoot) { $RunsRoot = Join-Path $ProjectRoot 'work\phase1\runs' }
if (-not $SavePathFile) { $SavePathFile = Join-Path $RunsRoot 'prep\save-path.txt' }
if (-not $BuildDir) { $BuildDir = Join-Path $ProjectRoot 'build' }
if (-not $TemplateDir) { $TemplateDir = Join-Path $RunsRoot 'P1\config' }

$ProjectRoot = [System.IO.Path]::GetFullPath($ProjectRoot)
$RunsRoot = [System.IO.Path]::GetFullPath($RunsRoot)
$SavePathFile = [System.IO.Path]::GetFullPath($SavePathFile)
$BuildDir = [System.IO.Path]::GetFullPath($BuildDir)
$TemplateDir = [System.IO.Path]::GetFullPath($TemplateDir)

$ToolsDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$SaveBackupPy = Join-Path $ToolsDir 'save-backup.py'
$GameDirManifestPy = Join-Path $ToolsDir 'game-dir-manifest.py'
$Utf8NoBom = New-Object System.Text.UTF8Encoding($false)

# ---------------------------------------------------------------- helpers
function Write-Info([string]$msg) { Write-Host "[phase1-run] $msg" }

function Fail([string]$msg) {
    Write-Host "[phase1-run] ERROR: $msg"
    exit 1
}

function Get-UtcNow { return [DateTime]::UtcNow.ToString('yyyy-MM-ddTHH:mm:ssZ') }

function Get-Sha256([string]$Path) {
    $sha = [System.Security.Cryptography.SHA256]::Create()
    try {
        $fs = [System.IO.File]::OpenRead($Path)
        try { $hash = $sha.ComputeHash($fs) } finally { $fs.Dispose() }
    } finally { $sha.Dispose() }
    return ([System.BitConverter]::ToString($hash)).Replace('-', '').ToLowerInvariant()
}

function Write-TextFile([string]$Path, [string]$Text) {
    $dir = Split-Path -Parent $Path
    if ($dir -and -not (Test-Path -LiteralPath $dir)) { New-Item -ItemType Directory -Path $dir -Force | Out-Null }
    [System.IO.File]::WriteAllText($Path, $Text, $Utf8NoBom)
}

function Invoke-Py {
    param([string[]]$PyArgs, [string]$LogPath = $null, [switch]$Append)
    $lines = New-Object System.Collections.Generic.List[string]
    $lines.Add("> py -3.14 " + ($PyArgs -join ' '))
    $output = & py -3.14 @PyArgs 2>&1
    $code = $LASTEXITCODE
    foreach ($o in $output) { $lines.Add([string]$o) }
    $lines.Add("(exit $code)")
    foreach ($l in $lines) { Write-Host $l }
    if ($LogPath) {
        $text = ($lines -join "`r`n") + "`r`n"
        if ($Append -and (Test-Path -LiteralPath $LogPath)) {
            [System.IO.File]::AppendAllText($LogPath, $text, $Utf8NoBom)
        } else {
            Write-TextFile $LogPath $text
        }
    }
    return $code
}

function Assert-Py {
    if (-not (Get-Command py -ErrorAction SilentlyContinue)) { Fail "python launcher 'py' not found (need py -3.14)" }
    if (-not (Test-Path -LiteralPath $SaveBackupPy)) { Fail "missing helper: $SaveBackupPy" }
    if (-not (Test-Path -LiteralPath $GameDirManifestPy)) { Fail "missing helper: $GameDirManifestPy" }
}

function Assert-RunId {
    if (-not $RunId) { Fail "-RunId <id> is required for '$Action'" }
    if ($RunId -notmatch '^[A-Za-z0-9][A-Za-z0-9._-]*$') { Fail "invalid -RunId '$RunId' (allowed: letters, digits, . _ -)" }
}

function Get-RunDir {
    Assert-RunId
    return (Join-Path $RunsRoot $RunId)
}

function Get-SaveDirOrNull {
    if (-not (Test-Path -LiteralPath $SavePathFile)) { return $null }
    $raw = [System.IO.File]::ReadAllLines($SavePathFile)
    $cand = $null
    foreach ($line in $raw) {
        $t = $line.Trim()
        if ($t -and -not $t.StartsWith('#')) { $cand = $t; break }
    }
    if (-not $cand) { return $null }
    $cand = $cand.Trim('"')
    if (-not (Test-Path -LiteralPath $cand -PathType Container)) { return $null }
    $full = [System.IO.Path]::GetFullPath($cand)
    if ($full.Length -le 3) { return $null }
    return $full
}

function Get-SaveDir {
    if (-not (Test-Path -LiteralPath $SavePathFile)) {
        Fail "save path config missing: $SavePathFile (write the real save folder path there first; see work\phase1\runs\prep\save-locations.md)"
    }
    $sd = Get-SaveDirOrNull
    if (-not $sd) { Fail "save path config invalid or folder missing: $SavePathFile" }
    return $sd
}

function Get-GameProcs {
    $procs = @()
    foreach ($n in @('AC4BFSP', 'AC4BFMP')) {
        $p = Get-Process -Name $n -ErrorAction SilentlyContinue
        if ($p) { $procs += $p }
    }
    return $procs
}

function Assert-NoGameRunning {
    $procs = Get-GameProcs
    if ($procs -and $procs.Count -gt 0) {
        $desc = ($procs | ForEach-Object { "$($_.ProcessName).exe(pid=$($_.Id))" }) -join ', '
        Fail "game process running: $desc - close the game first (do not blanket-kill; close cleanly or kill only the recorded PID)"
    }
}

function Get-ManifestSummary {
    param([string]$JsonPath)
    if (-not (Test-Path -LiteralPath $JsonPath)) { return $null }
    return (Get-Content -LiteralPath $JsonPath -Raw -Encoding UTF8 | ConvertFrom-Json)
}

# ---------------------------------------------------------------- actions
function Action-NewRun {
    $runDir = Get-RunDir
    $notesPath = Join-Path $runDir 'notes.md'
    if (Test-Path -LiteralPath $notesPath) {
        Fail "run already prepared (notes.md exists): $runDir - refusing to overwrite; use a new RunId or remove the test run"
    }
    Assert-Py
    $cardSrc = Join-Path $ProjectRoot 'oracles\P1-attach-and-events.md'
    $freezeSrc = Join-Path $ProjectRoot 'oracles\FREEZE-v1.json'
    if (-not (Test-Path -LiteralPath $cardSrc)) { Fail "missing card: $cardSrc" }
    if (-not (Test-Path -LiteralPath $freezeSrc)) { Fail "missing freeze manifest: $freezeSrc" }

    # Freeze gate: card sha256 must equal FREEZE-v1.json before a run dir is created.
    $freeze = Get-Content -LiteralPath $freezeSrc -Raw -Encoding UTF8 | ConvertFrom-Json
    $p1 = $freeze.cards | Where-Object { $_.card_id -eq 'P1' }
    if (-not $p1) { Fail "FREEZE-v1.json has no P1 card entry" }
    $cardSha = Get-Sha256 $cardSrc
    if ($cardSha -ne $p1.sha256) {
        Fail "P1 card sha256 $cardSha does not match FREEZE-v1.json $($p1.sha256) - do not run; restore or re-freeze v2"
    }
    $freezeSha = Get-Sha256 $freezeSrc

    if (-not (Test-Path -LiteralPath $TemplateDir)) { Fail "config template dir missing: $TemplateDir" }
    $templates = @(Get-ChildItem -LiteralPath $TemplateDir -Filter '*.ini' -File -ErrorAction SilentlyContinue)
    if ($templates.Count -eq 0) { Fail "no *.ini config templates in $TemplateDir" }

    foreach ($d in @('manifest-pre', 'manifest-post', 'screenshots', 'config', 'logs')) {
        $p = Join-Path $runDir $d
        if (-not (Test-Path -LiteralPath $p)) { New-Item -ItemType Directory -Path $p -Force | Out-Null }
    }

    Copy-Item -LiteralPath $cardSrc -Destination (Join-Path $runDir 'P1-attach-and-events.md') -Force
    Copy-Item -LiteralPath $freezeSrc -Destination (Join-Path $runDir 'FREEZE-v1.json') -Force

    # Copy config templates, resolving LOG_DIR_PLACEHOLDER -> absolute run dir.
    $runDirFull = [System.IO.Path]::GetFullPath($runDir)
    $resolved = @()
    foreach ($t in $templates) {
        $dest = Join-Path (Join-Path $runDirFull 'config') $t.Name
        $text = [System.IO.File]::ReadAllText($t.FullName)
        $newText = $text.Replace('LOG_DIR_PLACEHOLDER', $runDirFull)
        if (-not (Test-Path -LiteralPath $dest) -or ([System.IO.File]::ReadAllText($dest) -ne $newText)) {
            Write-TextFile $dest $newText
        }
        $resolved += $t.Name
    }

    $now = Get-UtcNow
    $notes = @"
# Run notes - $RunId

- Card: P1 ``oracles/P1-attach-and-events.md`` (v1, frozen $($freeze.frozen_utc))
- Run directory: ``$runDirFull``
- Created UTC: ``$now`` by ``tools\phase1-run.ps1 new-run``

## Approval record
- User approval: **granted 2026-12-20** (PLAN.md Rules 5 + MODLOG.md section 6): install our own
  ``AC4LivingCaribbean.asi`` + ``AC4LivingCaribbean.ini`` into the game dir and launch ``AC4BFSP.exe``
  offline single-player; backup + pre/post hash manifests mandatory; prior-art files untouched.
- Approval scope (executor: confirm before install): [ ] add our ``.asi`` + ``.ini`` only
  [ ] launch offline SP  [ ] run this card's checks  [ ] (if needed) re-arm co-op via existing launcher
- Approval recorded by / confirmed at (executor fill): ____________________

## Run identity
- Run ID: $RunId
- Target check(s) (fill, e.g. P1-1): ____________
- Config used (fill, e.g. config\P1-1.ini -> installed as AC4LivingCaribbean.ini): ____________
- ``AC4BFSP.exe`` sha256: bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150 (45,056,040 B)
- Installed ``AC4LivingCaribbean.asi`` sha256 / bytes (fill from install output / manifest-post): ____________
- Installed ``AC4LivingCaribbean.ini`` sha256 / bytes (fill): ____________
- PID: ____________
- Launch UTC: ____________   Quit UTC: ____________
- Launch method (fill, e.g. Steam offline / AC4BFSP.exe): ____________
- ``AC4Coop.armed`` mtime at launch / fresh? (<= ArmWindowSec): ____________
- Co-op state observed (loaded KNOWN / inert_unarmed / other): ____________

## Timeline / actions
| UTC | Action | Notes |
|---|---|---|
| | | |

## Freeze check
- Card sha256: $cardSha (matches FREEZE-v1.json P1 entry: yes)
- FREEZE-v1.json sha256: $freezeSha

## Evidence collected
- [ ] ``manifest-pre\saves.json`` + ``manifest-pre\game-dir.json``
- [ ] ``saves-backup\`` created and verified (``backup-saves``)
- [ ] ``oracle-journal.jsonl`` (in LogDir = this run dir)
- [ ] ``AC4LivingCaribbean_<pid>.log``
- [ ] co-op evidence for the same PID (``AC4Coop_build_<pid>.log`` / ``phase1_log_<pid>.txt`` / ``%LOCALAPPDATA%\AC4Coop\logs\``)
- [ ] ``manifest-post\saves.json`` + ``manifest-post\game-dir.json``
- [ ] optional screenshots in ``screenshots\``

## Deviations / incidents
- none recorded yet

## Rollback
- Saves: ``py -3.14 tools\save-backup.py restore "<this run>\saves-backup" "<real save dir>" -Force`` (game closed)
- Our files only: ``powershell -NoProfile -ExecutionPolicy Bypass -File tools\phase1-run.ps1 uninstall -RunId $RunId -Yes``
"@
    Write-TextFile $notesPath ($notes.Replace("`r`n", "`n"))

    Write-Info "new-run OK: $runDirFull"
    Write-Info "  dirs: manifest-pre, manifest-post, screenshots, config, logs"
    Write-Info "  card+FREEZE copied (card sha256 $cardSha matches FREEZE-v1.json)"
    Write-Info "  config templates resolved for LogDir=$runDirFull : $($resolved -join ', ')"
    Write-Info "  notes.md skeleton written (approval granted 2026-12-20; fill PID/start/end/actions)"
    exit 0
}

function Action-BackupSaves {
    Assert-Py
    $runDir = Get-RunDir
    if (-not (Test-Path -LiteralPath (Join-Path $runDir 'notes.md'))) {
        Fail "run dir not prepared (no notes.md): $runDir - run 'new-run -RunId $RunId' first"
    }
    $saveDir = Get-SaveDir
    $backupDir = Join-Path $runDir 'saves-backup'
    $log = Join-Path $runDir 'logs\backup-saves.txt'
    if ((Test-Path -LiteralPath $backupDir) -and -not $Force) {
        $existing = @(Get-ChildItem -LiteralPath $backupDir -Force -ErrorAction SilentlyContinue)
        if ($existing.Count -gt 0) { Fail "saves-backup already exists and is not empty: $backupDir (pass -Force to replace)" }
    }
    Write-Info "backup-saves: src=$saveDir dest=$backupDir"
    $args1 = @($SaveBackupPy, 'backup', $saveDir, $backupDir)
    if ($Force) { $args1 += '-Force' }
    $c1 = Invoke-Py -PyArgs $args1 -LogPath $log
    if ($c1 -ne 0) { Fail "save-backup.py backup failed (exit $c1); see $log" }
    $manifest = Join-Path $backupDir 'manifest.json'
    $c2 = Invoke-Py -PyArgs @($SaveBackupPy, 'verify', $backupDir, $manifest) -LogPath $log -Append
    if ($c2 -ne 0) { Fail "save-backup.py verify failed (exit $c2); see $log" }
    $m = Get-ManifestSummary $manifest
    Write-Info "backup-saves PASS: $($m.file_count) files, $($m.total_bytes) bytes backed up + verified -> $backupDir (log: $log)"
    exit 0
}

function Action-Manifest {
    Assert-Py
    $runDir = Get-RunDir
    if (-not (Test-Path -LiteralPath $runDir)) { Fail "run dir not found: $runDir - run 'new-run -RunId $RunId' first" }
    if (-not $Which) { Fail "-Which pre|post is required for 'manifest'" }
    $outDir = Join-Path $runDir "manifest-$Which"
    if (-not (Test-Path -LiteralPath $outDir)) { New-Item -ItemType Directory -Path $outDir -Force | Out-Null }
    $log = Join-Path $runDir "logs\manifest-$Which.txt"
    if (Test-Path -LiteralPath $log) { Remove-Item -LiteralPath $log -Force }

    $saveDir = Get-SaveDir
    $savesOut = Join-Path $outDir 'saves.json'
    $c1 = Invoke-Py -PyArgs @($SaveBackupPy, 'manifest', $saveDir, '--out', $savesOut) -LogPath $log
    if ($c1 -ne 0) { Fail "save-folder manifest failed (exit $c1); see $log" }

    if (-not (Test-Path -LiteralPath $GameDir -PathType Container)) { Fail "game dir not found: $GameDir" }
    $gameOut = Join-Path $outDir 'game-dir.json'
    $c2 = Invoke-Py -PyArgs @($GameDirManifestPy, '--dir', $GameDir, '--out', $gameOut, '--forge-mode', $ForgeMode, '--run-id', $RunId, '--which', $Which) -LogPath $log -Append
    if ($c2 -ne 0) { Fail "game-dir manifest failed (exit $c2); see $log" }

    $postCheckCode = 0
    if ($Which -eq 'post') {
        $preGame = Join-Path $runDir 'manifest-pre\game-dir.json'
        if (Test-Path -LiteralPath $preGame) {
            Write-Info "manifest post: verifying prior-art baseline against manifest-pre\game-dir.json ..."
            $postCheckCode = Invoke-Py -PyArgs @($GameDirManifestPy, '--mode', 'verify', '--dir', $GameDir, '--against', $preGame) -LogPath $log -Append
        } else {
            Write-Info "manifest post: no manifest-pre\game-dir.json in run dir; skip prior-art compare"
        }
    }

    $sm = Get-ManifestSummary $savesOut
    $gm = Get-ManifestSummary $gameOut
    $ourDesc = @($gm.our_files | ForEach-Object { if ($_.present) { $_.path + '=present' } else { $_.path + '=absent' } }) -join ','
    $paPresent = @($gm.prior_art | Where-Object { $_.present }).Count
    $paTotal = @($gm.prior_art).Count
    Write-Info "manifest $Which OK: saves $($sm.file_count) files/$($sm.total_bytes) B -> $savesOut"
    Write-Info "manifest $Which OK: game-dir forges=$($gm.forges.count) ($($gm.forges.total_bytes) B, mode=$($gm.forge_mode), hash_seconds=$($gm.forges.hash_seconds)) prior_art_present=$paPresent/$paTotal coop_ui=$(@($gm.prior_art_coop_ui).Count) our_files=$ourDesc exe_match=$($gm.exe.matches_target) -> $gameOut"
    if ($ForgeMode -eq 'meta') {
        Write-Info "NOTE: -ForgeMode meta records forge name/size/mtime only; P1-1 prerequisite asks for a sha256 manifest of *.forge (use -ForgeMode sha for the card-compliant pre/post manifest; full sha of 62 forges ~24.46 GB takes ~3 min on this host)."
    }
    if ($postCheckCode -ne 0) { Fail "manifest post: prior-art verification FAILED against manifest-pre (exit $postCheckCode); see $log" }
    exit 0
}

function Resolve-ConfigPath([string]$runDir) {
    if (-not $Config) { Fail "-Config <ini name|path> is required for 'install'" }
    if (Test-Path -LiteralPath $Config -PathType Leaf) { return [System.IO.Path]::GetFullPath($Config) }
    $inRun = Join-Path (Join-Path $runDir 'config') $Config
    if (Test-Path -LiteralPath $inRun -PathType Leaf) { return [System.IO.Path]::GetFullPath($inRun) }
    Fail "config not found: '$Config' (not a path, and not in $runDir\config\)"
}

function Action-Install {
    Assert-Py
    $runDir = Get-RunDir
    if (-not (Test-Path -LiteralPath (Join-Path $runDir 'notes.md'))) { Fail "run dir not prepared (no notes.md): $runDir - run new-run first" }
    $preGame = Join-Path $runDir 'manifest-pre\game-dir.json'
    $preSaves = Join-Path $runDir 'manifest-pre\saves.json'
    $backupMan = Join-Path $runDir 'saves-backup\manifest.json'
    if (-not (Test-Path -LiteralPath $preGame)) { Fail "missing $preGame - run 'manifest -RunId $RunId -Which pre' first" }
    if (-not (Test-Path -LiteralPath $preSaves)) { Fail "missing $preSaves - run 'manifest -RunId $RunId -Which pre' first" }
    if (-not (Test-Path -LiteralPath $backupMan)) { Fail "missing $backupMan - run 'backup-saves -RunId $RunId' first (backup mandatory before install)" }

    Assert-NoGameRunning

    $srcAsi = Join-Path $BuildDir 'AC4LivingCaribbean.asi'
    if (-not (Test-Path -LiteralPath $srcAsi -PathType Leaf)) { Fail "source plugin missing: $srcAsi (build it first)" }
    $srcIni = Resolve-ConfigPath $runDir
    $iniText = [System.IO.File]::ReadAllText($srcIni)
    if ($iniText -match 'LOG_DIR_PLACEHOLDER') { Fail "config still contains LOG_DIR_PLACEHOLDER: $srcIni (run new-run to resolve LogDir, or edit the run copy)" }
    if (($iniText -notmatch '(?m)^\[Core\]') -or ($iniText -notmatch '(?m)^\[Probe\]')) { Fail "config missing [Core] or [Probe] section: $srcIni" }
    if (-not (Test-Path -LiteralPath $GameDir -PathType Container)) { Fail "game dir not found: $GameDir" }

    $dstAsi = Join-Path $GameDir 'AC4LivingCaribbean.asi'
    $dstIni = Join-Path $GameDir 'AC4LivingCaribbean.ini'
    foreach ($t in @($dstAsi, $dstIni)) {
        if ((Test-Path -LiteralPath $t) -and -not $Force) {
            Fail "target already exists: $t - run 'uninstall -RunId <id> -Yes' first, or pass -Force to replace our own file"
        }
    }

    $log = Join-Path $runDir 'logs\install.txt'
    if (Test-Path -LiteralPath $log) { Remove-Item -LiteralPath $log -Force }
    Write-Info "install: verifying prior-art baseline against manifest-pre before copying ..."
    $vc = Invoke-Py -PyArgs @($GameDirManifestPy, '--mode', 'verify', '--dir', $GameDir, '--against', $preGame) -LogPath $log
    if ($vc -ne 0) { Fail "prior-art baseline differs from manifest-pre (exit $vc) - aborting install; see $log" }

    $srcAsiSha = Get-Sha256 $srcAsi
    $srcIniSha = Get-Sha256 $srcIni
    Copy-Item -LiteralPath $srcAsi -Destination $dstAsi -Force
    Copy-Item -LiteralPath $srcIni -Destination $dstIni -Force
    $dstAsiSha = Get-Sha256 $dstAsi
    $dstIniSha = Get-Sha256 $dstIni
    if ($dstAsiSha -ne $srcAsiSha) { Fail "post-copy hash mismatch for $dstAsi" }
    if ($dstIniSha -ne $srcIniSha) { Fail "post-copy hash mismatch for $dstIni" }

    $rec = [ordered]@{
        schema           = 1
        action           = 'install'
        utc              = (Get-UtcNow)
        run_id           = $RunId
        game_dir         = $GameDir
        source_asi       = $srcAsi
        source_asi_sha256 = $srcAsiSha
        source_asi_bytes = (Get-Item -LiteralPath $srcAsi).Length
        source_ini       = $srcIni
        source_ini_sha256 = $srcIniSha
        source_ini_bytes = (Get-Item -LiteralPath $srcIni).Length
        target_asi       = $dstAsi
        target_asi_sha256 = $dstAsiSha
        target_ini       = $dstIni
        target_ini_sha256 = $dstIniSha
        prior_art_verify = 'PASS'
    }
    $recPath = Join-Path $runDir 'install-record.json'
    Write-TextFile $recPath (($rec | ConvertTo-Json -Depth 5) + "`n")
    Add-Content -LiteralPath $log -Value ("install OK: copied 2 files: $dstAsi (sha256 $dstAsiSha), $dstIni (sha256 $dstIniSha)") -Encoding UTF8

    Write-Info "install OK: only our two files copied into game dir"
    Write-Info "  $dstAsi  bytes=$((Get-Item -LiteralPath $dstAsi).Length) sha256=$dstAsiSha"
    Write-Info "  $dstIni  bytes=$((Get-Item -LiteralPath $dstIni).Length) sha256=$dstIniSha (from $srcIni)"
    Write-Info "  record: $recPath ; log: $log"
    Write-Info "  prior-art baseline: PASS (unchanged vs manifest-pre\game-dir.json)"
    exit 0
}

function Action-Uninstall {
    Assert-Py
    $runDir = Get-RunDir
    if (-not $Yes) { Fail "uninstall removes AC4LivingCaribbean.asi + AC4LivingCaribbean.ini from the game dir; pass -Yes to confirm" }
    if (-not (Test-Path -LiteralPath $runDir)) { Fail "run dir not found: $runDir" }
    if ($RemoveSavesBackup) { Write-Info "note: -RemoveSavesBackup ignored - saves-backup is never deleted automatically" }
    Assert-NoGameRunning

    $preGame = Join-Path $runDir 'manifest-pre\game-dir.json'
    if (-not (Test-Path -LiteralPath $preGame)) { Fail "missing $preGame - cannot verify prior-art baseline after uninstall" }
    $log = Join-Path $runDir 'logs\uninstall.txt'
    $utc = Get-UtcNow

    $removed = @()
    foreach ($name in @('AC4LivingCaribbean.asi', 'AC4LivingCaribbean.ini')) {
        $p = Join-Path $GameDir $name
        if (Test-Path -LiteralPath $p -PathType Leaf) {
            $h = Get-Sha256 $p
            Remove-Item -LiteralPath $p -Force
            $removed += "$name (sha256 $h)"
        } else {
            $removed += "$name (already absent)"
        }
    }
    Write-Info "uninstall: removed/absent: $($removed -join '; ')"
    Write-Info "uninstall: verifying prior-art baseline against manifest-pre ..."
    $vc = Invoke-Py -PyArgs @($GameDirManifestPy, '--mode', 'verify', '--dir', $GameDir, '--against', $preGame) -LogPath $log
    $rec = [ordered]@{
        schema    = 1
        action    = 'uninstall'
        utc       = $utc
        run_id    = $RunId
        game_dir  = $GameDir
        removed   = $removed
        prior_art_verify = $(if ($vc -eq 0) { 'PASS' } else { 'FAIL' })
    }
    Write-TextFile (Join-Path $runDir 'uninstall-record.json') (($rec | ConvertTo-Json -Depth 5) + "`n")
    if ($vc -ne 0) { Fail "uninstall: prior-art verification FAILED (exit $vc) - inspect $log and manifest-pre" }
    Write-Info "uninstall OK: our two files removed; prior-art baseline unchanged (log: $log)"
    exit 0
}

function Action-Status {
    Write-Info "status (read-only)"
    Write-Info "  project root : $ProjectRoot"
    Write-Info "  game dir     : $GameDir"
    Write-Info "  runs root    : $RunsRoot"
    Write-Info "  save-path.txt: $SavePathFile"
    if (Test-Path -LiteralPath $SavePathFile) {
        $sd = Get-SaveDirOrNull
        if ($sd) {
            $sf = @(Get-ChildItem -LiteralPath $sd -Recurse -Force -File -ErrorAction SilentlyContinue)
            $newest = ($sf | Sort-Object LastWriteTimeUtc -Descending | Select-Object -First 1)
            Write-Info "  save folder  : $sd ($($sf.Count) files, $(($sf | Measure-Object Length -Sum).Sum) bytes, newest $(if ($newest) { $newest.LastWriteTimeUtc.ToString('yyyy-MM-ddTHH:mm:ssZ') } else { 'n/a' }))"
        } else { Write-Info "  save folder  : INVALID (path missing or folder not found)" }
    } else { Write-Info "  save folder  : (save-path.txt missing)" }

    $procs = Get-GameProcs
    if ($procs -and $procs.Count -gt 0) {
        Write-Info ("  game process : RUNNING " + (($procs | ForEach-Object { "$($_.ProcessName).exe(pid=$($_.Id))" }) -join ', '))
    } else { Write-Info "  game process : not running (AC4BFSP/AC4BFMP)" }

    $srcAsi = Join-Path $BuildDir 'AC4LivingCaribbean.asi'
    if (Test-Path -LiteralPath $srcAsi) {
        Write-Info "  build asi    : $srcAsi bytes=$((Get-Item -LiteralPath $srcAsi).Length) sha256=$(Get-Sha256 $srcAsi)"
    } else { Write-Info "  build asi    : ABSENT ($srcAsi)" }

    if (Test-Path -LiteralPath $GameDir -PathType Container) {
        foreach ($n in @('AC4LivingCaribbean.asi', 'AC4LivingCaribbean.ini')) {
            $p = Join-Path $GameDir $n
            if (Test-Path -LiteralPath $p) {
                Write-Info "  installed ours: $n PRESENT bytes=$((Get-Item -LiteralPath $p).Length) mtime_utc=$((Get-Item -LiteralPath $p).LastWriteTimeUtc.ToString('yyyy-MM-ddTHH:mm:ssZ')) sha256=$(Get-Sha256 $p)"
            } else { Write-Info "  installed ours: $n absent" }
        }
        foreach ($n in @('AC4BFSP.exe', 'dinput8.dll', 'dinput8.dll.launcher-bak', 'AC4Coop.asi', 'AC4Coop.ini', 'AC4Coop.armed', 'known_builds.txt')) {
            $p = Join-Path $GameDir $n
            if (Test-Path -LiteralPath $p) {
                Write-Info "  prior-art    : $n bytes=$((Get-Item -LiteralPath $p).Length) mtime_utc=$((Get-Item -LiteralPath $p).LastWriteTimeUtc.ToString('yyyy-MM-ddTHH:mm:ssZ')) sha256=$(Get-Sha256 $p)"
            } else { Write-Info "  prior-art    : $n ABSENT" }
        }
        $ui = Join-Path $GameDir 'coop_ui'
        if (Test-Path -LiteralPath $ui) {
            $uiFiles = @(Get-ChildItem -LiteralPath $ui -Recurse -File -Force)
            Write-Info "  coop_ui      : $($uiFiles.Count) files, $(($uiFiles | Measure-Object Length -Sum).Sum) bytes"
        }
        $coopIni = Join-Path $GameDir 'AC4Coop.ini'
        if (Test-Path -LiteralPath $coopIni) {
            $sec = ''
            $req = ''; $win = ''
            foreach ($line in [System.IO.File]::ReadAllLines($coopIni)) {
                $t = $line.Trim()
                if ($t -match '^\[(.+)\]$') { $sec = $Matches[1].Trim(); continue }
                if ($sec -eq 'Launcher' -and $t -match '^(RequireArm|ArmWindowSec)\s*=\s*([^;]+)') {
                    if ($Matches[1] -eq 'RequireArm') { $req = $Matches[2].Trim() } else { $win = $Matches[2].Trim() }
                }
            }
            Write-Info "  coop [Launcher]: RequireArm=$req ArmWindowSec=$win"
        }
        $forges = @(Get-ChildItem -LiteralPath $GameDir -Recurse -Force -Filter '*.forge' -ErrorAction SilentlyContinue)
        Write-Info "  forges       : $($forges.Count) files, $(($forges | Measure-Object Length -Sum).Sum) bytes"
    } else { Write-Info "  game dir MISSING" }

    Write-Info "  runs (latest 10):"
    if (Test-Path -LiteralPath $RunsRoot) {
        $runs = @(Get-ChildItem -LiteralPath $RunsRoot -Directory -Force | Sort-Object LastWriteTimeUtc -Descending)
        if ($runs.Count -eq 0) { Write-Info "    (none)" }
        foreach ($r in ($runs | Select-Object -First 10)) {
            $notes = Test-Path -LiteralPath (Join-Path $r.FullName 'notes.md')
            $pre = Test-Path -LiteralPath (Join-Path $r.FullName 'manifest-pre\game-dir.json')
            $post = Test-Path -LiteralPath (Join-Path $r.FullName 'manifest-post\game-dir.json')
            $bk = Test-Path -LiteralPath (Join-Path $r.FullName 'saves-backup\manifest.json')
            Write-Info "    $($r.Name): notes=$notes manifest-pre=$pre saves-backup=$bk manifest-post=$post ($($r.LastWriteTimeUtc.ToString('yyyy-MM-ddTHH:mm:ssZ')))"
        }
    }
    exit 0
}

# ---------------------------------------------------------------- dispatch
switch ($Action) {
    'new-run'      { Action-NewRun }
    'backup-saves' { Action-BackupSaves }
    'manifest'     { Action-Manifest }
    'install'      { Action-Install }
    'uninstall'    { Action-Uninstall }
    'status'       { Action-Status }
}
