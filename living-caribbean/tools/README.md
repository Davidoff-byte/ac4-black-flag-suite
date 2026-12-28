# tools/ - save backup and hash manifest (Phase 0 lab tooling)

`save-backup.py` writes deterministic SHA-256 manifests, backs up a directory tree,
verifies a tree against a manifest, and restores a backup after re-verifying it.
It covers the backup half of Phase 0 (oracle O0-3) and is intended for AC4 save
folders and for recording a read-only install baseline (`dinput8.dll`,
`AC4Coop.*`, `ZZ_AC4Mods*`, `*.forge`, ...).

Run it with `py -3.14` (bare `python` is only a WindowsApps shim on this host).

## Commands

| Command | What it does | Exit |
|---|---|---|
| `py -3.14 tools\save-backup.py manifest <dir> [--out manifest.json]` | Hash every regular file recursively (SHA-256 + size + relative path), sorted, deterministic JSON. Prints JSON to stdout when `--out` is omitted. | 0 |
| `py -3.14 tools\save-backup.py backup <src> <dest> [-Force]` | Copy `<src>` to `<dest>` preserving structure, write `<dest>\manifest.json`, verify the copy. Refuses a non-empty `<dest>` unless `-Force`. | 0 / 1 |
| `py -3.14 tools\save-backup.py verify <dir> <manifest>` | Recompute `<dir>` and compare with `<manifest>`; prints `missing` / `extra` / `changed` lines. | 0 pass / 1 mismatch |
| `py -3.14 tools\save-backup.py restore <backupdir> <dest> [-Force]` | Verify `<backupdir>` against its manifest first, refuse a non-empty `<dest>` unless `-Force`, copy back, verify `<dest>` afterwards. | 0 / 1 |

`-Force` and `--force` are synonyms. Exit 1 also covers corrupt or missing
manifest, missing directory, overlapping source/destination and refused targets.
Command-line usage errors exit 2. `restore --manifest <path>` overrides the
default `<backupdir>\manifest.json`.

## Manifest format

UTF-8 (no BOM), LF, 2-space indent, ASCII-escaped, fixed key order, `files`
sorted by relative path with `/` separators:

```json
{
  "schema": 1,
  "algorithm": "sha256",
  "generated_utc": "2026-12-20T13:19:28Z",
  "file_count": 4,
  "total_bytes": 425,
  "files": [
    { "path": "slot1/assassin.sav", "size": 256, "sha256": "<64 lowercase hex>" }
  ]
}
```

- Nothing is excluded by default; every regular file is recorded. Empty
  directories are not recorded in the manifest (backup/restore still preserve
  them when they exist).
- `verify` ignores the manifest file itself when it sits inside the directory
  being checked (e.g. `dummy-backup\manifest.json`). A manifest stored outside
  the directory (`--out` / `--manifest`) excludes nothing.
- `generated_utc` is the only field that differs between two manifests of an
  unchanged tree.

## Safety behaviour

- **`-Force` replaces the destination; it does not merge.** `backup -Force`
  clears `<dest>` and copies `<src>` fresh (plus `manifest.json`). `restore
  -Force` clears `<dest>` and copies the verified backup back. Do not point
  `-Force` at a directory you are not prepared to replace.
- **Overlap guard:** `backup` and `restore` refuse when source/backup and
  destination are equal or one contains the other, and refuse a filesystem
  root, so `-Force` can never delete the source or the backup.
- **Restore refuses a tampered backup:** `<backupdir>` is re-hashed against its
  manifest before anything is copied; any changed/missing/extra file aborts the
  restore without touching `<dest>`. After copying, `<dest>` is verified again.
- **Manifest name collision:** `backup` refuses a source that already has a
  root-level `manifest.json`, because the backup manifest would overwrite it.
- **Manifest self-check:** `verify`/`restore` reject truncated JSON, wrong
  schema/algorithm, invalid paths, bad sizes/hashes, duplicate entries and
  mismatched `file_count`/`total_bytes` as corrupt (exit 1).

## Restore path (planned live-run procedure; not run in Phase 0)

All live-run steps need PM/user approval first. Phase 0 only ran the synthetic
dry-run under `work\lab\`; no real saves or game files were read or written.

1. **Before the live run**, confirm the real save-folder path (do not guess it)
   and back it up:
   ```
   py -3.14 tools\save-backup.py backup "<REAL_SAVE_DIR>" "work\lab\saves-backup-pre-<timestamp>"
   py -3.14 tools\save-backup.py verify "work\lab\saves-backup-pre-<timestamp>" "work\lab\saves-backup-pre-<timestamp>\manifest.json"
   ```
2. **Install baseline (read-only scan)** before adding anything to the game dir:
   ```
   py -3.14 tools\save-backup.py manifest "<GAME_DIR>" --out work\lab\install-manifest-pre.json
   py -3.14 tools\save-backup.py verify "<GAME_DIR>" work\lab\install-manifest-pre.json
   ```
3. **After the run** (game closed), check both trees:
   ```
   py -3.14 tools\save-backup.py verify "<REAL_SAVE_DIR>" "work\lab\saves-backup-pre-<timestamp>\manifest.json"
   py -3.14 tools\save-backup.py verify "<GAME_DIR>" work\lab\install-manifest-pre.json
   ```
   Expected for `<GAME_DIR>`: nothing `changed`/`missing`; only the user-approved
   added files appear as `extra`.
4. **Restore saves** (game closed) if anything changed or the run crashed:
   ```
   py -3.14 tools\save-backup.py restore "work\lab\saves-backup-pre-<timestamp>" "<REAL_SAVE_DIR>" -Force
   ```
   `restore` re-verifies the backup, replaces the save folder with the backed-up
   copy, and verifies the restored folder; exit 0 is the proof hash manifest
   matched again.

## Dry-run (O0-3 evidence)

Synthetic tree and the full pass/refusal/corruption script live under `work\lab\`:

```
powershell -NoProfile -ExecutionPolicy Bypass -File work\lab\run-dryrun.ps1
```

Writes only inside `work\lab\`. Latest transcript: `work\lab\dryrun-transcript.txt`.
Result: 26 steps, 0 unexpected exit codes, 11 targeted checks PASS, `DRYRUN: PASS`
(see `work\lab\lab-log.md`).

---

# Phase 1 live-run harness (added 2026-12-20, P1-RUNNER-PREP)

Three new tools (existing `save-backup.py` untouched):

| Tool | What it does |
|---|---|
| `tools\freeze-verify.py` | Independent recompute of `oracles\FREEZE-v1.json` (sha256 + bytes for every card and supporting doc) plus card markers (`Version v1`, `Frozen UTC 2026-12-20T13:20:38Z`, `Status PENDING`) and check IDs (`P1-1..4` etc.). Read-only, exit 0 PASS / 1 FAIL. |
| `tools\game-dir-manifest.py` | Read-only game-dir baseline manifest required by the P1 card: `dinput8.dll`, `dinput8.dll.launcher-bak` (if present), `AC4Coop.asi`, `AC4Coop.ini` (+ parsed `[Launcher] RequireArm`/`ArmWindowSec`), `AC4Coop.armed`, `known_builds.txt`, `coop_ui\*`, `AC4BFSP.exe` sha256, our `AC4LivingCaribbean.asi`/`.ini` presence+sha, and all `*.forge` in `-ForgeMode sha` (default) or `meta` (name/size/mtime). `--mode verify --against <pre.json>` compares prior-art/exe/coop_ui/forges with a saved manifest (our two files are reported but ignored for exit code; exit 0 PASS / 1 mismatch). |
| `tools\phase1-run.ps1` | Phase 1 run harness (`new-run`, `backup-saves`, `manifest`, `install`, `uninstall`, `status`). |

## `phase1-run.ps1` usage

```
powershell -NoProfile -ExecutionPolicy Bypass -File tools\phase1-run.ps1 <action> [options]
```

| Action | Arguments | Effect |
|---|---|---|
| `new-run` | `-RunId <id>` | Refuses if `work\phase1\runs\<id>\notes.md` exists. Verifies P1 card sha256 against `oracles\FREEZE-v1.json` first. Creates `work\phase1\runs\<id>\{manifest-pre,manifest-post,screenshots,config,logs}`, copies `oracles\P1-attach-and-events.md` + `oracles\FREEZE-v1.json`, copies `work\phase1\runs\P1\config\*.ini` into `<run>\config\` replacing `LOG_DIR_PLACEHOLDER` with the absolute run dir, writes `notes.md` skeleton (user approval 2026-12-20 recorded; PID/start/end/actions filled manually by the executor). |
| `backup-saves` | `-RunId <id>` `[-Force]` | Reads the real save folder from `work\phase1\runs\prep\save-path.txt` (fails clearly if missing/invalid), runs `py -3.14 tools\save-backup.py backup <save-dir> work\phase1\runs\<id>\saves-backup`, then `save-backup.py verify` on the backup. Transcript: `<run>\logs\backup-saves.txt`. Requires `notes.md` (prepared run) and refuses a non-empty `saves-backup` without `-Force`. |
| `manifest` | `-RunId <id> -Which pre|post [-ForgeMode sha|meta]` | Writes `<run>\manifest-<which>\saves.json` (`save-backup.py manifest <save-dir> --out ...`) and `<run>\manifest-<which>\game-dir.json` (`game-dir-manifest.py`). Default `-ForgeMode sha` (card-compliant: sha256 of all 62 `*.forge`). For `post`, also verifies prior-art against `<run>\manifest-pre\game-dir.json` and exits 1 on any difference. Transcript: `<run>\logs\manifest-<which>.txt`. |
| `install` | `-RunId <id> -Config <name|path> [-Force]` | Copies ONLY `build\AC4LivingCaribbean.asi` + the chosen ini into the game dir as `AC4LivingCaribbean.asi` / `AC4LivingCaribbean.ini`. Refuses if `AC4BFSP.exe` (or `AC4BFMP.exe`) is running; if source asi is missing; if run has no `notes.md` / `manifest-pre\game-dir.json` / `manifest-pre\saves.json` / `saves-backup\manifest.json`; if prior-art baseline differs from `manifest-pre`; if config still has `LOG_DIR_PLACEHOLDER` or lacks `[Core]`/`[Probe]`; if targets exist without `-Force`. `-Config P1-1.ini` resolves to `<run>\config\P1-1.ini`; an explicit path also works. Records hashes in `<run>\install-record.json` + `<run>\logs\install.txt`. **Prepared only — do not run until the plugin build lands and the user/PM gives the final go.** |
| `uninstall` | `-RunId <id> -Yes` | Requires `-Yes`. Refuses if game running. Removes ONLY `AC4LivingCaribbean.asi` + `AC4LivingCaribbean.ini` from the game dir, verifies prior-art/exe/coop_ui/forges against `<run>\manifest-pre\game-dir.json` (`PASS`/`FAIL`; exit 1 on mismatch), writes `<run>\uninstall-record.json` + `<run>\logs\uninstall.txt`. `-RemoveSavesBackup` is accepted but ignored (backups are never deleted). |
| `status` | (none) | Read-only: save path + save-folder file count/bytes/newest, game processes, build asi presence/sha, installed ours presence/sha, prior-art hashes (`AC4BFSP.exe`, `dinput8.dll`, `dinput8.dll.launcher-bak`, `AC4Coop.asi/.ini/.armed`, `known_builds.txt`), `coop_ui` count, `AC4Coop.ini [Launcher]` values, forge count/bytes, latest run dirs. |

Defaults: `-ProjectRoot` = project root (parent of `tools\`), `-GameDir` =
`D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag`, `-RunsRoot` =
`<project>\work\phase1\runs`, `-SavePathFile` = `<runs>\prep\save-path.txt`, `-BuildDir` = `<project>\build`,
`-TemplateDir` = `<runs>\P1\config`. The path overrides (`-ProjectRoot`, `-GameDir`, `-SavePathFile`,
`-RunsRoot`, `-BuildDir`, `-TemplateDir`) exist ONLY for the synthetic dry-run and must not be used for the
real P1 run.

### P1-1 executor order (after plugin build + approval; do not run now)

```
powershell -NoProfile -ExecutionPolicy Bypass -File tools\phase1-run.ps1 new-run      -RunId P1
powershell -NoProfile -ExecutionPolicy Bypass -File tools\phase1-run.ps1 backup-saves -RunId P1
powershell -NoProfile -ExecutionPolicy Bypass -File tools\phase1-run.ps1 manifest     -RunId P1 -Which pre
powershell -NoProfile -ExecutionPolicy Bypass -File tools\phase1-run.ps1 install      -RunId P1 -Config P1-1.ini
# launch AC4BFSP.exe offline SP via normal Steam/exe; record PID; wait in world >= 120 s; quit cleanly
powershell -NoProfile -ExecutionPolicy Bypass -File tools\phase1-run.ps1 manifest     -RunId P1 -Which post
powershell -NoProfile -ExecutionPolicy Bypass -File tools\phase1-run.ps1 status
```

Freeze check: `py -3.14 tools\freeze-verify.py --out-json work\phase1\runs\prep\freeze-verify.json --out-md work\phase1\runs\prep\freeze-verify.md`
(2026-12-20 result: PASS, 6/6 cards + 5/5 docs, markers 6/6, 0 problems — see `work\phase1\runs\prep\freeze-verify.md`).

### Forge manifest cost (`-ForgeMode sha` vs `meta`)

P1-1 prerequisite names `*.forge` in the pre-run sha256 manifest. Measured on this host (read-only,
2026-12-20, `work\phase1\runs\prep\forge-sha-cost.json`): **62 `*.forge` files, 26,267,041,952 bytes
(24.46 GiB), 185.6 s (~3.1 min)** with `-ForgeMode sha` (~141 MB/s). This is under the 5-minute budget,
so `sha` is the **default** and is card-compliant. Time budget: `manifest -Which pre` ≈ 3.1 min; `manifest
-Which post` ≈ 6.2 min (hashes the 62 forges once for `manifest-post\game-dir.json` and again for the
prior-art compare against `manifest-pre`); both manifests ≈ 9–10 min total. `-ForgeMode meta` (name/
size/mtime only, seconds) is kept for speed/debug; it prints a note that it is not the literal sha256
manifest P1-1 asks for. Each run has its own `manifest-pre` (and `manifest-post` verify uses whatever
mode/fields the run's `manifest-pre\game-dir.json` recorded: sha256 if present, else size+mtime for forges).

### Dry-run (synthetic, no real saves / no real game dir)

```
powershell -NoProfile -ExecutionPolicy Bypass -File work\phase1\runs\prep\dryrun\run-dryrun.ps1
```

Writes only under `work\phase1\runs\prep\dryrun\` (dummy `saves\`, `gamedir\`, `build\`, `runs\`; the
`PREP-TEST` run dir is deleted at the end). Transcript: `work\phase1\runs\prep\dryrun-transcript.txt`.
Result 2026-12-20: **56/56 checks OK, `DRYRUN: PASS`** (new-run + refusal, backup-saves + verify +
refusals, manifest pre meta/sha, install refusals incl. placeholder/bad-sections/missing-asi/dummy
`AC4BFSP` process running, install copies only 2 files, uninstall `-Yes` refusal/removal, manifest post
with our files present + tamper detection, status read-only, real `status`).
