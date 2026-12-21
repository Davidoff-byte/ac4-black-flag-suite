# P6-v2 — Sidecar atomic write/load/counter round-trip + corrupt/missing fallback with quarantine (frozen probe card, v2)

| Field | Value |
|---|---|
| **Card ID** | `P6-v2` |
| **Title** | P6-1 CORE-V2B sidecar schema v1 atomic write/load/counter round-trip across two launches (no `.tmp`, sha/bytes match, `.bak` = previous valid sidecar, honest `exact_roundtrip:0`); P6-2 missing/truncated-50%/corrupt/wrong-schema fallback clean with warning + quarantine on first save, bad file preserved until then, gameplay unaffected; P6-3/P6-4 deferred UNPROVEN |
| **Phase** | `1` (runtime probe pack; phase-2 run root `work\phase2\runs\`) |
| **Version** | `v2` (frozen) |
| **Frozen UTC** | `2026-12-20T16:23:14Z` |
| **Status** | `PENDING` (authoring state; never claim passed in a card) |
| **Executor** | role / session (filled by executor) |

> **Live executor rule:** explicit **user OK** required before installing `AC4LivingCaribbean.asi`/`.ini`
> or launching `AC4BFSP.exe` (recorded in the run `notes.md`). Offline single-player only; `AC4BFMP.exe`
> out of scope; never touch anti-cheat/DRM/ownership/online; **never edit `assassin.sav` or any AC4 save
> / `.forge` / prior-art file** (`dinput8.dll`, `AC4Coop.*`, `coop_ui\`, `ZZ_AC4Mods*`, Community
> Patches); sidecar only. Install only our `.asi` + `.ini`; back up saves and write pre/post manifests;
> kill only by recorded PID. Every address below is **STATIC (UNVERIFIED LIVE)** unless marked prior-art
> live-proven. PASS criteria binary; never edit this frozen card after a result (version a new card
> instead). **Path rule:** `[Core] StatePath` MUST be inside the run dir
> (`work\phase2\runs\<run-id>\state\living-caribbean-state.json`); the plugin default `<asi dir>\state\...
> ` in the game dir is forbidden and triggers FAIL if observed (`sidecar_path_check.inside_game_dir:1`).
>
> **v2 scope (PM decision, CORE-V2B build):** IN SCOPE = **P6-1-v2** and **P6-2-v2** (both on the
> CORE-V2B own schema v1/atomic/counter/fallback implementation, using the real `state_*` events and
> `sidecar_*` aliases). Persistence claim is limited to `schema`, `build_sha256`, `run_count`,
> `last_pid`, `session_id`, timestamps, `p6_note`, `probe.p6_counter` + `.bak` consistency: the build
> reports **`exact_roundtrip:0`** (counters increment per launch; `manhunt`/`nemesis`/`contracts`/
> `empire` nested sections are empty) — full v1 fixture round-trip is **UNPROVEN** and not claimed.
> NOT part of v2 PASS, deferred and **UNPROVEN/BLOCKED**: **P6-3** save-slot hint, **P6-4** plugin
> hash events (`hash_manifest`; external manifests only; game-owned save-write hazard — P6-4 is
> BLOCKED/UNPROVEN; `sidecar_path_check` is recorded as evidence in P6-1/P6-2 runs). The v1 card
> `oracles\P6-persistence.md` is untouched.

## Prerequisites (all must be true or card is BLOCKED)
- [ ] **User approval** recorded in `notes.md`: explicit OK to install our `.asi`+`.ini`, launch
      `AC4BFSP.exe` offline SP (multiple launches), load the designated save, write/load our sidecar in
      the configured run path, and inject/corrupt **test copies** of the sidecar under the run dir for
      P6-2 (never real saves).
- [ ] **Co-op prerequisite waived (PM decision; `MODLOG.md` §6/§9):** offline SP mod, no co-op features;
      `AC4Coop.asi`/co-op code are prior-art environment only. Accepted baseline **`coop_state =
      inert_unarmed`** (`oracles\results\P1.md` P1-1 v1, PID 9804). P1-1 PASS is **not** required; do
      not re-arm/edit co-op files. Record observed co-op state in notes.
- [ ] **Prior Phase-1 results (v1, build `21b9eca9…54180`):** **P1-2 PASS** and **P1-3 PASS** (candidate
      `event_send` `0x00A014A0`) in `oracles\results\P1.md`. P1-4 v1 FAIL is expected for the old build;
      the P1-4 fix run is separate and not a prerequisite here.
- [ ] **Backup + hash manifest:** save folder backed up (`tools\save-backup.py backup` /
      `AC4Coop_save_backup` pattern); pre-run sha256 manifest of the save folder (record exact save
      folder path(s) in notes) and game-dir baseline (`dinput8.dll`, `AC4Coop.*`, `known_builds.txt`,
      `*.forge` recursive list/count, `ZZ_AC4Mods*`, `coop_ui\`) in `work\phase2\runs\<run-id>\
      manifest-pre\`; run dir(s) created (e.g. `work\phase2\runs\P6-1-v2-1\` for P6-1;
      `work\phase2\runs\P6-2-v2-<case>\` for P6-2).
- [ ] **Exe sha gate:** `AC4BFSP.exe` sha256 `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150`
      (45,056,040 B); journal `exe_gate` verdict `MATCH`; `AC4BFMP.exe` not involved.
- [ ] **Build under test (CORE-V2B):** `AC4LivingCaribbean.asi` **618,496 bytes**, sha256
      **`307bdb5bce92acb7d8aa9b157a3b33612a283acaeea79c93a636d3ea1c20d107`** (commit `4d2f0b7`, tree
      `8d3e4e8`); journal `asi_sha256`/`[Build]` must show it; any other build = BLOCKED.
- [ ] **Run root / StatePath:** `[Core] LogDir` and `[Core] StatePath` are absolute paths under
      `work\phase2\runs\<run-id>\` (rendered from `LOGDIR_PLACEHOLDER`/`STATE_PLACEHOLDER`); never the
      plugin default `<asi dir>\state\...`; `AllFeatureSubsystems=0`; `P6_AutoSave=0` (deterministic
      key+exit saves only).
- [ ] **Config / template:** copy `work\phase2\templates\P6-1.ini` (P6-1) or
      `work\phase2\templates\P6-2.ini` (P6-2) as `AC4LivingCaribbean.ini`, replace
      `LOGDIR_PLACEHOLDER` (per-launch LogDir) and `STATE_PLACEHOLDER` (state path inside the run dir),
      keep all other keys exactly (listed below); copy each rendered ini + sha256 into the run dir.
- [ ] **Frozen check:** sha256 of this card equals `oracles\P6-persistence-v2.md` in
      `oracles\FREEZE-v2.json` (v1 files/`FREEZE-v1.json` untouched). Copy the result table to
      `oracles\results\P6-v2.md`; never edit this card.

## Config / templates
`work\phase2\templates\P6-1.ini` and `work\phase2\templates\P6-2.ini` (identical keys; different header
comments) — keys:
```ini
[Core]
ExpectedExeSha256=bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150
GateTestMismatch=0
LogDir=LOGDIR_PLACEHOLDER
StatePath=STATE_PLACEHOLDER
[Probe]
Card=P6
P1_1_Enable=1
P1_2_GateMismatch=0
P1_3_Candidate=none
P1_4_Enable=0
AllFeatureSubsystems=0
ActionKeyVK=0
P6_Enable=1
P6_AutoSave=0
P6_SaveKeyVK=115
P6_Note=probe
```
Placeholder values: `LOGDIR_PLACEHOLDER` → absolute run LogDir for that launch (P6-1 Run 1:
`…\runs\<run-id>\launch1`; Run 2: `…\runs\<run-id>\launch2`; P6-2 case: `…\runs\<run-id-case>\launch1`);
`STATE_PLACEHOLDER` → absolute sidecar path inside the run dir, e.g.
`…\runs\<run-id>\state\living-caribbean-state.json` (P6-1: **same path for both launches**; P6-2: one
state path per case run dir).
Key behaviour (CORE-V2B, verified in `log.cpp`/`state.cpp`/`probe.cpp`):
- `P6_Enable=1` loads the sidecar at init (after gate/log open, before any world entry) and enables
  save triggers. `P6_AutoSave=0`: saves happen only on `P6_SaveKeyVK` edge (reason `"key"`) and on
  graceful exit (reason `"exit"`); no `active_world_enter`/`periodic` saves. `P6_SaveKeyVK=115` (F4,
  decimal VK) is a **plain single-key edge** (not the Ctrl+Alt card-trigger mode; `P6_TriggerKey` is not
  used). `P6_Note=probe` is written into `probe.p6_note`. `[Core] StatePath` wins over the v1 alias
  `P6_SidecarPath` (alias not needed here).
- Schema v1 written (one-line JSON + `\n`): `{"schema":1,"build_sha256":<ASI sha>,"updated_utc":…,
  "run_count":N,"last_pid":P,"session_id":…,"saved_at_utc":…,"probe":{"p6_counter":C,"p6_note":…},
  "manhunt":{},"nemesis":{"roster":[]},"contracts":{},"empire":{}}`. `run_count` and `probe.p6_counter`
  are incremented once per launch when a valid sidecar loads (missing/corrupt starts fresh at 1/1);
  `session_id` is new per launch; `build_sha256` is the plugin (ASI) sha.
- Save: ensures state dir; if the previously loaded file was corrupt, renames it to
  `<path>.corrupt-<pid>-<tick>` (quarantine); else if the state file exists copies it to `<path>.bak`
  (one backup kept, overwritten each save); writes `<path>.<pid>.tmp` (CREATE_ALWAYS, WriteFile,
  FlushFileBuffers, close) then `MoveFileExW(tmp, path, MOVEFILE_REPLACE_EXISTING |
  MOVEFILE_WRITE_THROUGH)`; on failure deletes temp, logs `state_error{stage,path,code}` +
  `state_save{ok:0,...}`; on success logs
  `state_save{path,ok:1,bytes,reason,schema:1,atomic:1,sha256,run_count,counter,pid,temp_cleaned:1,
  quarantine_path:<path|null>,after_state_valid:1}` and alias
  `sidecar_write{reason:"event"|"exit",our_reason:"key"|"exit",path,bytes,sha256,canonical_sha256,
  schema_version:1,atomic:1,temp_path:"<path>.<pid>.tmp",temp_cleaned:1,pid,quarantine_path,
  after_state_valid:1,run_count,counter}` (key reason maps to `"event"` in the alias).
- Load at init: missing → `state_load{path,existed:0,ok:1,missing:1,schema:0,run_count:0,counter:0,
  next_run_count:1,next_counter:1}` + `sidecar_load{outcome:"missing",fallback:"clean",warning:1,
  state:"default",quarantine_path:"none",quarantine_pending:0}` + plain `[State] load missing=1 fresh
  run_count=1 counter=1 path=…` (fresh in-memory state, file not created until a save; no plain WARNING
  line for missing). Valid schema 1 → `state_load{existed:1,ok:1,schema:1,run_count:<old>,counter:<old>,
  next_run_count,next_counter,bytes}` + `sidecar_load{outcome:"ok",fallback:"none",warning:0,
  state:"loaded",quarantine_pending:0}` + `sidecar_restore{path,schema_version:1,sha256:<file sha>,
  canonical_sha256:<file sha>,fields_compared:4,exact_roundtrip:0,pid,roundtrip_note}`.
  Truncated/corrupt/wrong schema → `state_load{existed:1,ok:0,schema:<parsed or 0>,run_count:0,
  counter:0,error:"truncated"|"corrupt"|"schema_unsupported"}` (journal **outcome `info`** — the
  discriminator is `ok:0` + `error`) + `sidecar_load{outcome:"truncated"|"corrupt",fallback:"clean",
  warning:1,state:"default",quarantine_path:"none",quarantine_pending:1,error:<err>,schema_version:1,
  pid}` (`schema_unsupported` maps to `outcome:"corrupt"` with `error:"schema_unsupported"`) +
  `state_corrupt_fallback{path,error}` + plain `[State] WARNING corrupt fallback error=<err> path=…
  (fresh state, file preserved until save)`; bad file left untouched on load and until first successful
  save; fresh state run_count=1,counter=1.
- `sidecar_path_check{sidecar_path,inside_saves,inside_game_dir,sidecar_is_forge}` is emitted at load
  (P6-4 evidence only). Check field for all P6 events is `"P6"`; `clean_exit` carries `"P1"`.
- `P1_1_Enable=1` is the attach/observational flag from the core config (no probe hook; 0 expected
  hook installs; `hooks_installed=0`).

## Static inputs (all addresses STATIC / UNVERIFIED LIVE unless marked prior-art live-proven)
- Source of truth: `work\phase2\core\CORE-V2-NOTES.md` §2, §3.5 (P6 sidecar persistence), §4, §5 (P6),
  §7.7, §10 (P6 aliases), §11 (P6 rows), §12; `work\phase2\gap\cards-vs-build.md` (P6 section); v1 card
  `oracles\P6-persistence.md`.
- Own sidecar contract (our code; no Code-RE claim): `ARCHITECTURE.md:94-95` v1 schema intent
  (`schema_version`, `save_slot_hint`, `world`, `manhunt`, `nemesis`, `contracts`, `empire`, `settings`,
  `journal_seq`); CORE-V2B implements its own schema v1 (`schema`, `build_sha256`, `updated_utc`,
  `run_count`, `last_pid`, `session_id`, `saved_at_utc`, `probe{p6_counter,p6_note}`, `manhunt:{}`,
  `nemesis:{roster:[]}`, `contracts:{}`, `empire:{}`) and reports `exact_roundtrip:0` honestly. Do not
  expect v1 `fixture_loaded`/`canonical_sha256`/`fields_compared`/`exact_roundtrip:1`/
  `sidecar_ui_restored` events (not implemented; `P6_SidecarPath`/`P6_TriggerKey`/`P6_1_StateWrite`/
  `P6_2_FallbackCase` aliases exist but are not used by this card's templates).
- Atomic write pattern: temp file in same directory → `FlushFileBuffers` → `MoveFileExW(REPLACE_EXISTING
  | WRITE_THROUGH)`; one `.bak` via `CopyFileW`; quarantine via `MoveFileExW` to
  `<path>.corrupt-<pid>-<tick>`. No external library (hand-written JSON parse/serialize in `state.cpp`).
  Offline selftest evidence (`CORE-V2-NOTES.md` §12: 91/91 PASS, real `log.cpp`+`hooks.cpp`+
  `state.cpp`) covers missing/valid/truncated/corrupt/wrong-schema round-trips statically; live file
  I/O in the game process is unproven until this run.
- No save-format parsing, no SaveGameManager reads (`0x4242C0`/`0x447DB0`/`0x447990` from v1 **M11-021..025**,
  **SYN-030**, **SYN-038** are NOT called), no `SaveToFile 0x43D1B0` / `assassin.sav` helpers
  (`0x5F20E0`/`0x5FB4B0`/`0x5F3D50`) — P6-3 is not implemented. The plugin writes only `StatePath` +
  `.bak`/`.tmp`/`.corrupt-*` next to it and the run log dir.
- Save-folder hash hazard (v1 `oracles\results\P1.md` deviation 3): the game itself updates
  `1.save`/`2.save`/`saves.ini` on load/exit during launches. This card therefore requires the save
  folder to be compared with every diff enumerated and attributed to game-owned updates (control: the
  plugin has no save-writing code path); unexpected/unexplained save changes → FAIL + restore backup.

## Procedure — P6-1 (schema/atomic/counter round-trip across two launches)
Run dir `work\phase2\runs\<run-id>\` with `state\` subdir; state path
`…\runs\<run-id>\state\living-caribbean-state.json`; per-launch LogDirs `…\runs\<run-id>\launch1` and
`…\runs\<run-id>\launch2`. Designated save: same save for both launches (record slot/file name in notes).
1. **Setup.** Verify card sha256 vs `FREEZE-v2.json`; back up saves; write `manifest-pre\`; ensure
   `state\` exists and contains **no** sidecar (fresh/missing start; if a leftover test copy exists,
   remove only that run-path copy); render `P6-1.ini` for launch 1; install user-approved `.asi`
   (CORE-V2B sha) + `.ini`; launch `AC4BFSP.exe` offline SP; record PID = **pid1**, UTC, tool versions.
2. **Run 1 init (before world entry).** Expect `exe_gate` MATCH, `sidecar_path_check{sidecar_path:…<
   run dir>\state\living-caribbean-state.json,inside_saves:0,inside_game_dir:0,sidecar_is_forge:0}`,
   `state_load{path,existed:0,ok:1,missing:1,schema:0,run_count:0,counter:0,next_run_count:1,
   next_counter:1}`, `sidecar_load{outcome:"missing",fallback:"clean",warning:1,state:"default",
   quarantine_pending:0}`, plain `[State] load missing=1 fresh run_count=1 counter=1`. Confirm no
   state file exists yet (record `state\` listing in notes). If `inside_game_dir:1` or
   `inside_saves:1` → stop (wrong path), FAIL.
3. **Run 1 active world (no auto save).** The user loads the designated save → `world_transition` →
   `active_world_enter`; confirm no `state_save` with reason `active_world_enter`/`periodic` appears
   (`P6_AutoSave=0`). Remain in-world ≥5 s. Press **F4** once (plain single-key edge →
   `State_Save("key")`). Expect UTC-stamped:
   `state_save{path,ok:1,bytes>0,reason:"key",schema:1,atomic:1,sha256,run_count:1,counter:1,pid:pid1,
   temp_cleaned:1,quarantine_path:null,after_state_valid:1}` (outcome info) + `sidecar_write{reason:"event",
   our_reason:"key",path,bytes,sha256,canonical_sha256:<same sha>,schema_version:1,atomic:1,
   temp_path:"<path>.<pid1>.tmp",temp_cleaned:1,pid:pid1,quarantine_path:null,after_state_valid:1,
   run_count:1,counter:1}` + plain `[State] save reason=key ok=1 …`. Record UTC and the `sha256`/`bytes`.
   (No `.bak` expected after this first save because no state file existed before it; record actual
   `state\` listing.)
4. **Run 1 clean exit.** Close the game window normally (WM_CLOSE; never kill by name) → graceful stop
   saves on exit: expect `state_save{reason:"exit",ok:1,atomic:1,schema:1,bytes>0,sha256,run_count:1,
   counter:1,pid:pid1,temp_cleaned:1,quarantine_path:null,after_state_valid:1}` + `sidecar_write{reason:
   "exit",…}` after the key save and before `clean_exit{…}` (check `"P1"`). Record close UTC and exit
   time (≤20 s, no crash dump). If `clean_exit` is absent but the exit save + normal exit evidence are
   present, record that (same rule as P1-3; `state_save reason:"exit"` is still required).
5. **Run 1 on-disk verification (external).** Copy the state file to `…\runs\<run-id>\
   run1-final-state.json` and record its size + sha256 in notes. Verify: exactly one line + `\n`,
   valid JSON; keys `schema:1`, `build_sha256:"307bdb5bce92acb7d8aa9b157a3b33612a283acaeea79c93a636d3ea1c20d107"`,
   non-empty `updated_utc`, `saved_at_utc`, `session_id`; `run_count:1`, `last_pid:pid1`,
   `probe{p6_counter:1,p6_note:"probe"}`, `manhunt:{}`, `nemesis:{roster:[]}`, `contracts:{}`,
   `empire:{}`; on-disk sha256 == the exit-save `state_save.sha256` (and `sidecar_write.canonical_sha256`);
   on-disk size == `state_save.bytes`; no `<path>.*.tmp` file present in `state\` (list the directory:
   expect the state file + `.bak` if the exit save copied the key-save file; record `.bak` size/sha
   honestly).
6. **Run 2 launch (new process, same state path).** Render `P6-1.ini` for launch 2 (only `LogDir` =
   `…\runs\<run-id>\launch2`; `StatePath` unchanged). Launch offline SP; record PID = **pid2**; require
   **pid2 != pid1**. At init expect: `state_load{existed:1,ok:1,schema:1,run_count:1,counter:1,
   bytes:<run1 final size>}` (counters shown are the pre-increment on-disk values) +
   `sidecar_load{outcome:"ok",fallback:"none",warning:0,state:"loaded",quarantine_pending:0}` +
   `sidecar_restore{path,schema_version:1,sha256:<run1 final sha>,canonical_sha256:<same>,
   fields_compared:4,exact_roundtrip:0,pid:pid2,roundtrip_note:…}` + plain `[State] load ok schema=1
   run_count=1 counter=1 -> next run_count=2 counter=2`. Verify `sidecar_restore.sha256` == Run 1 final
   on-disk sha (record `exact_roundtrip:0` + `roundtrip_note` as the honest limitation).
7. **Run 2 active world + F4 save + snapshot `.bak`.** The user loads the **same** designated save →
   `world_transition` → `active_world_enter`; remain in-world ≥5 s. Press **F4** once → expect
   `state_save{ok:1,atomic:1,reason:"key",schema:1,run_count:2,counter:2,pid:pid2,sha256:<run2 key sha>,
   temp_cleaned:1,quarantine_path:null,after_state_valid:1}` + `sidecar_write{reason:"event",
   our_reason:"key",…}`. **Immediately after this key save is journaled and before closing the game**,
   copy `<path>.bak` to `…\runs\<run-id>\run2-bak-after-keysave.bak` and the state file to
   `run2-keysave-state.json`; record their sha256/size (the `.bak` written by this save must be the
   pre-save valid sidecar = Run 1 final state file).
8. **Run 2 clean exit.** Close the game window normally → `state_save{reason:"exit",ok:1,atomic:1,
   schema:1,run_count:2,counter:2,pid:pid2,sha256:<run2 final sha>,temp_cleaned:1,quarantine_path:null,
   after_state_valid:1}` + `sidecar_write{reason:"exit",…}` then `clean_exit`. Record UTC/exit time.
9. **Run 2 on-disk verification (external).** Copy the final state file to `run2-final-state.json`;
   verify valid one-line JSON: `schema:1`, `build_sha256` = CORE-V2B sha, `run_count:2`,
   `probe.p6_counter:2`, `last_pid:pid2`, `p6_note:"probe"`, `session_id` non-empty and different from
   Run 1's `session_id`, non-empty timestamps, `manhunt:{}`/`nemesis:{roster:[]}`/`contracts:{}`/
   `empire:{}`; on-disk sha == exit-save `state_save.sha256`; size == `state_save.bytes`; no
   `<path>.*.tmp`; list `state\` and record `.bak` sha (end-of-run `.bak` = Run 2 key-save state file).
   Compare `run2-bak-after-keysave.bak` sha256 == `run1-final-state.json` sha256 (== `sidecar_restore.
   sha256`). Record every file name/size/sha256 and both 1→2 counter transitions in notes.
10. **Manifests / saves compare.** Write `manifest-post\`; verify prior-art/exe/co-op/`coop_ui`/`*.forge`
    identical to `manifest-pre` (only our `.asi`+`.ini` added); compare the save folder for both launches
    and list each changed file with sizes/sha256, attributing game-owned load/exit updates honestly; no
    unexplained save change; restore backup only on crash/corruption/user request. Confirm no file was
    created by the plugin in the game dir (only `.asi`+`.ini` added; logs/state under run dir).

### PASS criteria P6-1-v2 (binary; all required)
1. **Prerequisites:** gate MATCH with journal `asi_sha256` = CORE-V2B sha `307bdb5bce92acb7d8aa9b157a3b33612a283acaeea79c93a636d3ea1c20d107`
   (618,496 B build), card sha256 equals `FREEZE-v2.json`, rendered `P6-1.ini` keys (`P6_AutoSave=0`,
   `P6_SaveKeyVK=115`, `P6_Note=probe`, `P6_Enable=1`, `AllFeatureSubsystems=0`), run dir under
   `work\phase2\runs\<run-id>\`; user approval + backup + `manifest-pre\` recorded; both launches on the
   same designated save; **pid2 != pid1**; co-op baseline `inert_unarmed` recorded.
2. **StatePath safety:** on both launches `sidecar_path_check` shows `inside_saves:0`,
   `inside_game_dir:0`, `sidecar_is_forge:0`, and `sidecar_path` is under
   `work\phase2\runs\<run-id>\state\`; `state_load`/`state_save.path` = that path.
3. **Run 1 load (missing start):** `state_load{existed:0,ok:1,missing:1,schema:0,run_count:0,counter:0,
   next_run_count:1,next_counter:1}` + `sidecar_load{outcome:"missing",fallback:"clean",warning:1,
   state:"default"}` + plain `[State] load missing=1` line; no state file existed before the first save.
4. **Run 1 writes:** `state_save` with `reason:"key"` (F4) and `reason:"exit"`, both `ok:1`, `atomic:1`,
   `schema:1`, `bytes>0`, non-empty `sha256`, `pid`:pid1, `temp_cleaned:1`, `quarantine_path:null`,
   `after_state_valid:1`, `run_count:1`, `counter:1`; matching `sidecar_write` lines (`reason:"event"`,
   `our_reason:"key"` for the key save; `reason:"exit"` for exit) with `schema_version:1`, `atomic:1`,
   `canonical_sha256 == sha256`, non-empty `temp_path` ending `.tmp`; no `state_save` with reason
   `active_world_enter` or `periodic` in the run; no `state_error`.
5. **Run 1 on-disk state:** valid JSON as written (`schema:1`, `build_sha256` = CORE-V2B sha,
   `run_count:1`, `last_pid`:pid1, `probe{p6_counter:1,p6_note:"probe"}`, non-empty `session_id`/
   `updated_utc`/`saved_at_utc`, `manhunt:{}`, `nemesis:{roster:[]}`, `contracts:{}`, `empire:{}`);
   on-disk sha256 == exit-save `state_save.sha256`; size == exit-save `state_save.bytes`; no
   `<path>.*.tmp` file present; `.bak` presence/sha after Run 1 recorded honestly.
6. **Run 2 load/restore:** at init `state_load{existed:1,ok:1,schema:1,run_count:1,counter:1,
   bytes:<run1 size>}` + `sidecar_load{outcome:"ok",fallback:"none",warning:0,state:"loaded"}` +
   `sidecar_restore{schema_version:1,sha256:<run1 final sha>,fields_compared:4,exact_roundtrip:0,
   pid:pid2}`; `sidecar_restore.sha256` == Run 1 final on-disk sha; `exact_roundtrip:0` and
   `roundtrip_note` recorded as the honest limitation (fixture/nested round-trip is NOT claimed).
7. **Run 2 writes & on-disk state:** key save then exit save both `ok:1`, `atomic:1`, `schema:1`,
   `run_count:2`, `counter:2`, `pid`:pid2, `temp_cleaned:1`, `quarantine_path:null`,
   `after_state_valid:1`, with matching `sidecar_write` lines; final on-disk JSON valid with `schema:1`,
   `build_sha256` = CORE-V2B sha, `run_count:2`, `probe.p6_counter:2`, `last_pid`:pid2,
   `p6_note:"probe"`, `session_id` != Run 1 `session_id`, non-empty timestamps, nested empty sections
   present; on-disk sha == exit-save `state_save.sha256`; size == `state_save.bytes`; no `.tmp`.
   Counters incremented exactly once per launch (1→2) and persisted.
8. **Backup `.bak` consistency:** `run2-bak-after-keysave.bak` (copied right after the Run 2 key save,
   before exit) exists and its sha256 equals `run1-final-state.json` sha256 (== `sidecar_restore.sha256`);
   end-of-run `.bak` sha recorded honestly (expected = Run 2 key-save state file sha). `.bak` mismatch or
   missing snapshot (when the end-of-run `.bak` does not prove the pre-save copy) → FAIL.
9. **No crash / clean exits:** no crash dump/abnormal exit in either launch; both processes closed
   normally and exited within ≤20 s; journal `clean_exit` in each launch (or, if absent in a launch,
   exit-save `state_save reason:"exit"`/`sidecar_write` + last journal event timestamp + normal WM_CLOSE
   evidence recorded in notes).
10. **Manifests / saves:** prior-art/exe/co-op/`coop_ui`/`*.forge` hashes identical to `manifest-pre`
    in both launches (only our `.asi`+`.ini` added); save-folder changes enumerated and attributed to
    game-owned load/exit updates (no unexplained change; restore on crash/corruption/user request);
    plugin wrote only `StatePath` + `.bak`/`.tmp`/`.corrupt-*` next to it (under the run dir) + run logs.

## Procedure — P6-2 (missing / truncated-50% / corrupt / wrong-schema fallback with quarantine)
Four separate launches, one per case, each in its own run dir `work\phase2\runs\<run-id-case>\` with its
own `state\` subdir, LogDir `…\runs\<run-id-case>\launch1`, StatePath
`…\runs\<run-id-case>\state\living-caribbean-state.json` (render `P6-2.ini` per case). Inject the test
file at the StatePath **before launch** (fresh copy per case; never real saves):
- **Case A — missing:** no file at StatePath (`state\` may be empty/absent).
- **Case B — truncated 50%:** copy a valid CORE-V2B sidecar (the P6-1 `run1-final-state.json` if
  available, otherwise a recorded valid state file produced by this build) and truncate it to
  `floor(size/2)` bytes; record source path/sha, original size, injected size and injected sha256.
- **Case C — corrupt:** write invalid JSON (e.g. `{"schema":1,"run_count":` or random bytes); record
  bytes/sha256.
- **Case D — wrong schema:** copy a valid CORE-V2B sidecar and change `"schema":1` to `"schema":999`
  (valid JSON, wrong schema); record injected content sha256.
Per case:
1. **Setup.** Verify card sha256, backup, `manifest-pre\`, render `P6-2.ini`, copy rendered ini + sha256
   to run dir, record injected input details in notes, create the injected state file (cases B–D) or
   confirm absent (case A), install/replace `.asi` (CORE-V2B sha) + `.ini`; launch `AC4BFSP.exe` offline
   SP; record PID, UTC, injected file sha256.
2. **Init load event (before world entry).** Confirm `exe_gate` MATCH, `sidecar_path_check`
   (`inside_saves:0`, `inside_game_dir:0`), **exactly one** `state_load` and **exactly one**
   `sidecar_load` in this launch, with the case-specific fields:
   - A: `state_load{existed:0,ok:1,missing:1,schema:0,run_count:0,counter:0,next_run_count:1,
     next_counter:1}` + `sidecar_load{outcome:"missing",fallback:"clean",warning:1,state:"default",
     quarantine_pending:0}` + plain `[State] load missing=1 fresh run_count=1 counter=1`; **no**
     `state_corrupt_fallback`; record that no plain WARNING line is expected for missing (the build logs
     the `[State] load missing=1` line instead);
   - B: `state_load{existed:1,ok:0,error:"truncated",schema:<0|parsed>,run_count:0,counter:0}` +
     `sidecar_load{outcome:"truncated",fallback:"clean",warning:1,state:"default",quarantine_pending:1,
     error:"truncated"}` + `state_corrupt_fallback{path,error:"truncated"}` + plain `[State] WARNING
     corrupt fallback error=truncated` line;
   - C: `state_load{existed:1,ok:0,error:"corrupt"}` + `sidecar_load{outcome:"corrupt",fallback:"clean",
     warning:1,state:"default",quarantine_pending:1,error:"corrupt"}` + `state_corrupt_fallback{
     error:"corrupt"}` + plain `[State] WARNING corrupt fallback error=corrupt` line;
   - D: `state_load{existed:1,ok:0,error:"schema_unsupported",schema:999}` +
     `sidecar_load{outcome:"corrupt",fallback:"clean",warning:1,state:"default",quarantine_pending:1,
     error:"schema_unsupported"}` + `state_corrupt_fallback{error:"schema_unsupported"}` + plain
     `[State] WARNING corrupt fallback error=schema_unsupported` line.
   Note: `state_load`/`state_corrupt_fallback` are journaled with `outcome:"info"`; the fallback is
   identified by `ok:0` + `error` (and `sidecar_load.outcome`/`fallback:"clean"`/`warning:1`/
   `state:"default"`). Grep the plain log for the exact warning/load line and record it in notes.
3. **Bad file preserved on load.** Before any save: verify for B/C/D that the state file on disk is
   byte-identical to the injected file (sha256 == injected sha256); for A that no state file exists.
   Record `state\` listing.
4. **In-world ≥60 s, gameplay unaffected.** The user loads the designated save → `world_transition` →
   `active_world_enter`; play/move normally for ≥60 s (no error dialog/block; record that the player
   moved in notes). Confirm still exactly one `state_load`/`sidecar_load` (no reload loop), no
   `state_error`, and no `state_save` with reason `active_world_enter`/`periodic` (`P6_AutoSave=0`).
5. **First save (F4) → quarantine or fresh state.** Press **F4** once → expect
   `state_save{ok:1,atomic:1,reason:"key",schema:1,bytes>0,sha256,run_count:1,counter:1,pid,
   temp_cleaned:1,after_state_valid:1}`:
   - B/C/D: `quarantine_path` non-null = `<path>.corrupt-<pid>-<tick>`; the quarantine file exists with
     sha256 == injected bad-file sha256; the new state file is valid JSON (`schema:1`, `build_sha256` =
     CORE-V2B sha, `run_count:1`, `probe.p6_counter:1`, `last_pid` = launch PID, `p6_note:"probe"`,
     `session_id`, timestamps, `manhunt:{}`, `nemesis:{roster:[]}`, `contracts:{}`, `empire:{}`), its sha
     == `state_save.sha256`, no `.tmp`; `sidecar_write{reason:"event",quarantine_path:<same>,
     after_state_valid:1,schema_version:1,atomic:1,…}`;
   - A: `quarantine_path:null`; valid fresh state file written (`run_count:1`, `counter:1`), sha ==
     `state_save.sha256`, no `.tmp`, no `.corrupt-*` created; record `.bak` (not expected on first save).
   Record the directory listing of `state\` (state file, `.corrupt-*` for B/C/D, `.bak`/`.tmp` presence).
6. **Clean exit.** Close the game window normally (WM_CLOSE) → `state_save{reason:"exit",ok:1,atomic:1,
   schema:1,run_count:1,counter:1,pid,…}` + `sidecar_write{reason:"exit",…}` then `clean_exit`. Record
   close UTC and exit time (≤20 s, no crash dump).
7. **Manifests / notes.** Write `manifest-post\`; verify prior-art/exe/co-op/`coop_ui`/`*.forge`
   identical to `manifest-pre`; compare save folder and attribute game-owned save updates honestly
   (list every diff; no in-game menu save was performed in this run); confirm sidecar/`.corrupt-*`/`.bak`
   are under the run dir (`inside_saves:0`, `inside_game_dir:0`).

### PASS criteria P6-2-v2 (binary; all required for each case A–D)
1. **Prerequisites (per case):** gate MATCH with journal `asi_sha256` = CORE-V2B sha
   `307bdb5bce92acb7d8aa9b157a3b33612a283acaeea79c93a636d3ea1c20d107` (618,496 B build), card sha256
   equals `FREEZE-v2.json`, rendered `P6-2.ini` keys (`P6_AutoSave=0`, `P6_SaveKeyVK=115`, `P6_Enable=1`,
   `AllFeatureSubsystems=0`), own run dir under `work\phase2\runs\<run-id-case>\`; user approval +
   backup + `manifest-pre\`; co-op baseline `inert_unarmed` recorded; injected input recorded in notes
   (path, type, size, sha256; valid source for B/D recorded).
2. **StatePath safety (all cases):** `sidecar_path_check{inside_saves:0,inside_game_dir:0,
   sidecar_is_forge:0}`, sidecar path under the case run dir.
3. **Case A (missing) init:** exactly one `state_load{existed:0,ok:1,missing:1,schema:0,run_count:0,
   counter:0,next_run_count:1,next_counter:1}` + one `sidecar_load{outcome:"missing",fallback:"clean",
   warning:1,state:"default",quarantine_pending:0}`; no `state_corrupt_fallback`; plain `[State] load
   missing=1` line recorded; no state file existed before the first save (and no plain WARNING line is
   claimed for missing).
4. **Case B (truncated 50%) init:** exactly one `state_load{existed:1,ok:0,error:"truncated"}` + one
   `sidecar_load{outcome:"truncated",fallback:"clean",warning:1,state:"default",quarantine_pending:1,
   error:"truncated"}` + `state_corrupt_fallback{path,error:"truncated"}`; plain `[State] WARNING corrupt
   fallback error=truncated` line recorded (grep).
5. **Case C (corrupt invalid JSON) init:** exactly one `state_load{existed:1,ok:0,error:"corrupt"}` +
   one `sidecar_load{outcome:"corrupt",fallback:"clean",warning:1,state:"default",quarantine_pending:1,
   error:"corrupt"}` + `state_corrupt_fallback{path,error:"corrupt"}`; plain `[State] WARNING corrupt
   fallback error=corrupt` line recorded.
6. **Case D (wrong schema) init:** exactly one `state_load{existed:1,ok:0,error:"schema_unsupported",
   schema:999}` + one `sidecar_load{outcome:"corrupt",fallback:"clean",warning:1,state:"default",
   quarantine_pending:1,error:"schema_unsupported"}` + `state_corrupt_fallback{path,
   error:"schema_unsupported"}`; plain `[State] WARNING corrupt fallback error=schema_unsupported` line
   recorded.
7. **Bad input preserved until first save, then quarantined (cases B/C/D):** state file on disk after
   load (before any save) is byte-identical to the injected file (sha256 == injected sha256); the first
   save (`state_save{ok:1,atomic:1,reason:"key",schema:1,run_count:1,counter:1,temp_cleaned:1,
   after_state_valid:1}`) records non-null `quarantine_path` = `<path>.corrupt-<pid>-<tick>`, that
   quarantine file exists with sha256 == injected bad-file sha256, and the new state file is valid JSON
   (`schema:1`, `build_sha256` = CORE-V2B sha, `run_count:1`, `probe.p6_counter:1`, `last_pid` = launch
   PID, `p6_note:"probe"`, non-empty `session_id`/timestamps, `manhunt:{}`, `nemesis:{roster:[]}`,
   `contracts:{}`, `empire:{}`) with on-disk sha == `state_save.sha256` and no `.tmp`; matching
   `sidecar_write{reason:"event",canonical_sha256 == sha256,after_state_valid:1,schema_version:1,atomic:1,
   quarantine_path:<same>}`.
8. **Case A first save:** `state_save{ok:1,atomic:1,reason:"key",schema:1,run_count:1,counter:1,
   quarantine_path:null,after_state_valid:1,temp_cleaned:1}` writes valid fresh state as in criterion 7
   (schema/build_sha256/run_count 1/probe counter 1/last_pid/p6_note/nested empty sections, sha ==
   `state_save.sha256`, no `.tmp`, no `.corrupt-*` file created, `sidecar_write{reason:"event",…}`).
9. **Gameplay unaffected & stable (all cases):** each launch reaches active world via
   `world_transition` → `active_world_enter` after the save load, stays in-world ≥60 s with the player
   moving normally (no error dialog/block; recorded in notes), only **one** `state_load` and one
   `sidecar_load` per launch (no reload loop), no `state_error`, no `state_save` with reason
   `active_world_enter`/`periodic`, exit save (`reason:"exit"`, `ok:1`, `atomic:1`, `run_count:1`,
   `counter:1`, `pid` same launch) logged; no crash/hang/abnormal exit; normal close and exit within
   ≤20 s; `clean_exit` (or exit-save + last journal event timestamp + normal WM_CLOSE evidence per P6-1
   criterion 9).
10. **Manifests / saves (all cases):** prior-art/exe/co-op/`coop_ui`/`*.forge` hashes identical to
    `manifest-pre` (only our `.asi`+`.ini` added); save-folder changes enumerated and attributed to
    game-owned load/exit updates (no in-game menu save performed; no unexplained change; restore on
    crash/corruption/user request); plugin wrote only `StatePath` + `.bak`/`.tmp`/`.corrupt-*` next to
    it (under the case run dir) + run logs.

## FAIL / stop criteria & rollback
- Crash/hang/abnormal exit/new dump/save corruption → stop, capture logs, restore saves from backup,
  write **FAIL** with reason in `oracles\results\P6-v2.md`; no retune.
- `inside_game_dir:1`/`inside_saves:1` (StatePath misconfigured) → stop before any save; do not delete
  or edit anything outside the run dir; record FAIL with the logged path and report to the user/PM.
- P6-1 round-trip mismatch (on-disk sha/bytes/fields/counter mismatch, `.tmp` left, `.bak` mismatch or
  missing pre-exit snapshot, `exact_roundtrip` claimed as 1) → FAIL P6-1 with exact diff/values.
- P6-2 any case wrong `outcome`/`error`, missing warning line, bad file altered before first save,
  no quarantine rename, missing `.corrupt-*`, reload loop (>1 `state_load`), or `state_error` → FAIL that
  case with exact events; never drop criteria. (If the executor misses the F4 key save, the case has no
  first save → procedure not executed → FAIL that case; do not hand-edit sidecar state files except the
  documented injected test copies before launch.)
- Sidecar tests must never touch real user saves except the designated backed-up save loads; if any save
  file not accounted for changes → restore backup, FAIL.
- Rollback: restore the save folder from backup if crash/corruption; verify hashes; remove only our
  `.asi`+`.ini` if the user requests; prior-art untouched; sidecar test files live only under
  `work\phase2\runs\<run-id>\state\`.

## Deferred / UNPROVEN (NOT part of v2 PASS; BLOCKED/UNPROVEN — do not run inside this card)
- **P6-3 save-slot association heuristic:** `save_manager_verify`, `save_slot_hint`, `sidecar_slot_field`;
  SaveGameManager reads (`0x4242C0`/`0x447DB0`/`0x447990`); sidecar schema has no `save_slot_hint` field
  (`P6_3_SaveSlotHint` nonzero → `config_gap`). UNPROVEN/BLOCKED.
- **P6-4 plugin hash events:** `hash_manifest` event and plugin-side pre/post save/forge hashing are not
  implemented (`P6_4_HashOnly` nonzero → `config_gap`); manifests are executor-side only; save-folder
  0-change criterion is hazardous because the game itself writes saves on load/exit. `sidecar_path_check`
  is emitted at load and recorded as evidence in P6-1/P6-2, but **P6-4 as a check is
  UNPROVEN/BLOCKED** (not part of v2 PASS).
- **Full v1 fixture schema round-trip:** `fixture_loaded`, `canonical_sha256` over fixture, `fields_compared`
  ≥N with `exact_roundtrip:1`, `sidecar_ui_restored`, schema keys `schema_version`/`save_slot_hint`/
  `world`/`settings`/`manhunt{heat,cooldown_s,tier}`/`nemesis` roster entries/`contracts` sections/
  `empire` nodes/`journal_seq` — not implemented in CORE-V2B (`exact_roundtrip:0`, nested sections
  empty, counters increment per launch). UNPROVEN; the v2 PASS claim is limited to schema/build_sha256/
  run_count/last_pid/session_id/timestamps/p6_note/counter + atomic write + `.bak`.
- **EXACT P6-2 case count deviation note:** v1 P6-2 listed three cases (missing/truncated/corrupt);
  CORE-V2B distinguishes `corrupt` from `schema_unsupported`, so v2 requires **four** case launches
  (A missing, B truncated-50%, C corrupt, D wrong-schema). If only three launches are run, the missing
  case's criterion is FAIL/BLOCKED (do not merge C and D silently); record honestly.

## Fallback card / next card
- P6-1 FAIL → diagnose atomic write/JSON load/counter round-trip in a new frozen **P6b** card; no
  feature may depend on persistence until a v2 P6-1 PASS. P6-2 FAIL → freeze P6b corruption-handling
  card; never ship sidecar without clean fallback. P6-3/P6-4 require a new plugin build and separately
  frozen cards (no save-slot parsing in MVP). No fallback result is implied by this card.

## Evidence artifacts
- `work\phase2\runs\<run-id>\oracle-journal.jsonl` (P6-1: `launch1\oracle-journal.jsonl`,
  `launch2\oracle-journal.jsonl`; P6-2: one per case launch) — base fields + events: `exe_gate`,
  `sidecar_path_check` (`sidecar_path`, `inside_saves`, `inside_game_dir`, `sidecar_is_forge`),
  `state_load` (`path`, `existed`, `ok`, `schema`, `run_count`, `counter`, `missing`, `next_run_count`,
  `next_counter`, `bytes`, `error`), `sidecar_load` (`outcome`, `fallback`, `warning`, `state`,
  `quarantine_path`, `quarantine_pending`, `schema_version`, `pid`, `error`), `sidecar_restore` (`path`,
  `schema_version`, `sha256`, `canonical_sha256`, `fields_compared`, `exact_roundtrip`, `pid`,
  `roundtrip_note`), `state_corrupt_fallback` (`path`, `error`), `state_save` (`path`, `ok`, `bytes`,
  `reason`, `schema`, `atomic`, `sha256`, `run_count`, `counter`, `pid`, `temp_cleaned`,
  `quarantine_path`, `after_state_valid`), `sidecar_write` (`reason`, `our_reason`, `path`, `bytes`,
  `sha256`, `canonical_sha256`, `schema_version`, `atomic`, `temp_path`, `temp_cleaned`, `pid`,
  `quarantine_path`, `after_state_valid`, `run_count`, `counter`), `state_error` (must be absent),
  `world_transition`, `active_world_enter`, `clean_exit` (check `"P1"`).
- `work\phase2\runs\<run-id>\` (P6-1): `state\living-caribbean-state.json` (+ `.bak`, any `.corrupt-*`
  if present, no `.tmp`), `run1-final-state.json`, `run2-bak-after-keysave.bak`, `run2-keysave-state.json`,
  `run2-final-state.json`, per-launch rendered ini (+sha256), `launch1\`/`launch2\` logs +
  `AC4LivingCaribbean_<pid>.log`, `manifest-pre\`, `manifest-post\`, `notes.md` (approval, co-op baseline,
  pid1/pid2, timeline/UTCs, directory listings, file sizes/sha256, counter transitions, save-diff
  attribution, exit evidence).
- `work\phase2\runs\<run-id-case>\` (P6-2, per case A–D): `state\living-caribbean-state.json` +
  `state\*.corrupt-<pid>-<tick>` (B/C/D) + `.bak` if any, original injected-copy metadata in notes,
  rendered `P6-2.ini` (+sha256), journal + log, `manifest-pre\`, `manifest-post\`, `notes.md` (injected
  type/size/sha256, valid source for B/D, grep of plain warning/load line, in-world movement note,
  dir listings, shas, save-diff attribution, exit evidence).
- `oracles\results\P6-v2.md`: copied result table + verdicts + evidence paths + deviations (v1 card/
  results untouched).

## Result table (to be copied to `oracles\results\P6-v2.md`; do NOT edit here)
| Check | Verdict (PENDING/PASS/FAIL/BLOCKED) | Evidence (journal lines/files/screenshot) | Measured value / reason |
|---|---|---|---|
| P6-1-v2 sidecar schema v1 atomic write/load/counter round-trip across two launches (pid differs, no `.tmp`, sha/bytes match, `.bak` = previous valid sidecar, `exact_roundtrip:0` honest) | PENDING | | |
| P6-2-v2 A: missing sidecar → fresh default state, no warning line claimed for missing | PENDING | | |
| P6-2-v2 B: truncated 50% → `error:"truncated"`, fallback clean + warning, preserved then quarantined on first save | PENDING | | |
| P6-2-v2 C: corrupt invalid JSON → `error:"corrupt"`, fallback clean + warning, preserved then quarantined on first save | PENDING | | |
| P6-2-v2 D: wrong schema (`schema:999`) → `error:"schema_unsupported"`, fallback clean + warning, preserved then quarantined on first save | PENDING | | |
| P6-2-v2 common: gameplay unaffected ≥60 s in-world, one `state_load` per launch, clean exit, manifests | PENDING | | |
| P6-3 save-slot association heuristic (SaveGameManager) | BLOCKED (deferred; not implemented in CORE-V2B — UNPROVEN, not part of v2 PASS) | | |
| P6-4 plugin hash events (`hash_manifest`) / save-folder+forge 0-change | BLOCKED (deferred; external manifests only, game-owned save-write hazard — UNPROVEN, not part of v2 PASS; `sidecar_path_check` recorded as evidence in P6-1/P6-2) | | |
| Full v1 fixture schema round-trip (`exact_roundtrip:1`, fixture fields) | BLOCKED (not implemented; build reports `exact_roundtrip:0` — UNPROVEN) | | |
