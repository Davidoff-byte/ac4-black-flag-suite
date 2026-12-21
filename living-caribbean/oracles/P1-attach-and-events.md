# P1 — Attach + event observation (frozen probe card)

| Field | Value |
|---|---|
| **Card ID** | `P1` |
| **Title** | Attach alongside `AC4Coop.asi`, exe-sha gate refusal, event observation, HandleContainer census |
| **Phase** | `1` (runtime probe pack) |
| **Version** | `v1` (frozen) |
| **Frozen UTC** | `2026-12-20T13:20:38Z` |
| **Status** | `PENDING` |

> **Live executor rule:** explicit **user OK** is required before installing `AC4LivingCaribbean.asi`/`.ini`
> into the game dir or launching `AC4BFSP.exe`. Offline SP only; do not edit the exe, saves or prior-art
> files. Every address below is **STATIC (UNVERIFIED LIVE)** unless the row says prior-art live-proven.
> All PASS criteria are binary; never edit this card after a result (version a new card instead).

## Prerequisites
- [ ] User approval recorded in `work\phase1\runs\<run-id>\notes.md` (scope: add our `.asi`+`.ini` only,
      launch offline SP, run P1 checks).
- [ ] Save folder backed up (`AC4Coop_save_backup` pattern / `um backup`); pre-run sha256 manifest of save
      folder + game-dir baseline (`dinput8.dll`, `AC4Coop.asi`, `AC4Coop.ini`, `AC4Coop.armed`,
      `known_builds.txt`, `*.forge`) in `manifest-pre\`.
- [ ] `AC4BFSP.exe` sha256 = `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150` (45,056,040 B).
- [ ] Record baseline of installed co-op: size/sha256 of `AC4Coop.asi` (observed 781,312 B), mtime of
      `AC4Coop.armed`, and `[Launcher] RequireArm`/`ArmWindowSec` from `AC4Coop.ini` (read-only). Observed
      baseline on 2026-12-20: `RequireArm=1`, `ArmWindowSec=300`, armed file dated 2026-12-08 22:44:21.
- [ ] Our plugin is built x86 v143 DynamicLibrary as `AC4LivingCaribbean.asi`; build sha recorded; config has
      feature flags default off (`[Probe]` flags below). Base init logged from first in-world frame, not
      `DllMain`; exe-sha gate runs before any hook.
- [ ] Freeze check: sha256 of this card equals `oracles\FREEZE-v1.json`.

Required `AC4LivingCaribbean.ini` keys (contract; if implementation differs, freeze a v2 card before run):
```ini
[Core]
ExpectedExeSha256=bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150
GateTestMismatch=0
LogDir=D:\Default Project\projects\ac4-living-caribbean\work\phase1\runs\<run-id>
[Probe]
Card=P1
P1_1_Enable=1          ; attach-only, no engine hooks (read-only 250 ms in-world poll)
P1_2_GateMismatch=0    ; set 1 only in P1-2 mismatch run
P1_3_Candidate=none    ; none|event_send|damage_reaction|health_setter|player_health_setter
P1_4_Enable=0          ; read-only census poll, no detours
AllFeatureSubsystems=0 ; gameplay features off
```

## Static inputs (STATIC = UNVERIFIED LIVE unless noted)
- **Co-op loader/prior art** (live-proven prior art, not Code-RE): `dinput8.dll` ASI loader + `AC4Coop.asi`
  load in this install (co-op `README.md:3-5,34`; `work\live-proven-kb-notes.md:10-13`); co-op `dllmain.cpp:552-607`
  build gate → hooks → deferred net; `build_gate.cpp:189-283,356-441`; `known_builds.txt:1-10`.
- **Per-frame tick candidate** (STATIC): `Ai::UpdateCamera` VA `0x0063BBB0` / RVA `0x23BBB0`, first callee
  `sub_63BA70` (KB transform note `51-52`; Code-RE **SYN-004** `sub_470B00` registers `sub_63BBB0`
  `"UpdateCamera"`; **M16-027** calls `sub_63BA70`, `sub_4F76B0(dword_2ABE588)`, `sub_5062E0(dword_2ABE588,a2)`).
  Camera manager global VA `0x02ABE588` (RVA `0x026BE588`), `+0x4C` → `+0x68` target `+0x50` body pos;
  `camobj+0x10` pos, `+0x20` orientation; globals `0x02ABE530`/`0x02ABE540` (KB transform note `54-65`).
  No byte signature is listed in KB for `0x0063BBB0`; byte-verify before any hook. Co-op's live-proven frame
  hook is a different site: Human update RVA `0x12FAACD` (VA `0x16FAACD`), stolen bytes `8B 8E 08 01 00 00`
  (`phase1.cpp:53-58,8635-8644`). Task registrars `0x00470B00` (**M01-012..014, SYN-004**), `0x00663590`
  (**M09-003**).
- **Event observation candidates** (STATIC, VERIFIED-BINARY):
  - `0x00A014A0` event-send helper: `int __thiscall sub_A014A0(void *this, __int16 a2, int a3)`, builds
    16-byte stack descriptor and forwards to `sub_A00FD0` (**M07-031**, **M11-016**, **SYN-024**,
    **SYN-023**); called by NPC health setter `0x019FB4C0` (**M07-016**, **SYN-024** line 12) and player
    health setter `0x0115ACC0` (**M07-018**, calls at lines 40/44).
  - `0x0173E190` damage reaction handler: matches DamageEvent class ids via `sub_A1D0D0` (`1743972456` =
    0x67F2E868 DamageEvent, `-1686089828` = 0x9B804F9C), calls `Combat_SeamPredicate 0x017106C0` line 65,
    sends event via `sub_A014A0` line 140, dispatch `sub_18BA3D0`/`sub_18BA200` lines 278-280
    (**M07-013**, **M07-012**, **M07-011**, **M07-032**, **SYN-023**).
  - `0x019FB4C0` `CSrvNPCHealth_SetLife` (writes s16 LifePoints at `this+46` = `+0x5C`; no revive when old
    life negative unless a2>=0; **M07-016**); `0x0115ACC0` player health setter (**M07-018**); getters
    `0x01BFF520` (LifePoints at +0x5C) / `0x01BFF530` (MaxLifePoints at +0x5E) (**M07-017**); damage compute
    `0x0173E7C0` (**M07-014**); messenger dispatch `0x018BA200`/`0x18B9EA0`/`0x18B9FE0` (**M07-030**,
    **M11-017**, **SYN-037**).
- **HandleContainer census candidates** (STATIC, VERIFIED-BINARY): `HandleContainer_GetObjectID 0x9F0B50`
  (thunk returns `HandleContainer_ResolveObjectID(this,0,1)`; **M03-005**, **M01-036**, **SYN-047**),
  `ResolveObjectID 0xA200D0` (**M03-006**, **M01-034**), `MintID 0xA1C9A0` (**M03-007**, **M01-035**),
  `GetObjectByID 0xA1F160` (**M03-008**, **M01-033**), ManagedObject init `0x9F0AB0` (**M03-011**); Entity
  slot 21 `0x5131F0` calls component vt+144 OnAddToWorld (**M03-012**, **SYN-051**); World stream reader
  `0x72B8E0` (**M03-017**, **SYN-045**). Co-op census heuristic `entity+0x9C` kind/role is prior-art
  live-proven heuristic (co-op `README.md:17`, `README-REVIEW.md:28,111-113`), not a Code-RE claim.
- **Note:** Code-RE facts are static only (0 VERIFIED-LIVE); live hook safety unverified. Event class rows
  `WitnessEvent`/`FightDamageEvent` in S-M07/M-S11/M-S18 are static only.

## Setup steps
1. Run freeze check; create `runs\<run-id>\{manifest-pre,screenshots,\}`; copy card/config there.
2. Install only `AC4LivingCaribbean.asi` + `AC4LivingCaribbean.ini` into the game dir (user OK).
3. Launch `AC4BFSP.exe` offline SP via normal launcher/Steam; record PID and UTC start.
4. Wait for world load; keep window focused (alt-tab unfocus zeroes camera per KB) except when noting it.

## Procedure & PASS criteria

### P1-1 — Multi-ASI coexistence with `AC4Coop.asi`
1. Config: `[Probe] Card=P1`, `P1_1_Enable=1`, `P1_2_GateMismatch=0`, `P1_3_Candidate=none`,
   `P1_4_Enable=0`. Attach-only mode uses **no engine hooks**: a 250 ms read-only, SEH-guarded poll of
   `World::GetCurrentWorld` (VA `0x0054D4D0`, prior-art KB) and `world->GetPlayer` (VA `0x0070E810`, prior-art
   KB) only to timestamp first in-world frame and heartbeat; log readable/non-null results.
2. Launch and remain idle in-world ≥120 s (≥2 min) without menu/travel.
3. Collect co-op evidence for the **same PID**: `AC4Coop_build_<pid>.log` / `phase0_log_<pid>.txt` /
   `phase1_log_<pid>.txt` next to `AC4Coop.asi` or `%LOCALAPPDATA%\AC4Coop\logs\` (or `OutputDebugString`
   capture), and/or `[BG]` record `verdict=KNOWN/UNKNOWN_BUILD`. Record whether `AC4Coop.armed` was fresh
   at launch (≤`ArmWindowSec`). If co-op is inert because `RequireArm=1` and the arm file is stale, record
   `coop_state=inert_unarmed`; to satisfy the criterion, re-arm via the existing co-op launcher with user OK
   (no prior-art edits) and rerun P1-1 in a new run.
4. **PASS criteria:**
   1. Our journal has `event=module_loaded` and `event=in_world_enter` for the live PID with
      `exe_sha256=bc11ad79...ab5150`, plus ≥120 s between first `in_world_enter` and `event=clean_exit`
      (or end of observation) with heartbeat lines.
   2. Co-op evidence for the **same PID** shows `AC4Coop.asi` loaded/active (e.g. `[BG] ... verdict=KNOWN`
      and/or co-op log `[AC4Coop]`/`[Hook] GetUnusedPadID detour: installed`); both `.asi` module bases
      logged non-zero and distinct.
   3. No game crash / abnormal exit / new crash dump during the ≥120 s; `outcome=fail` absent.
   4. If the co-op evidence cannot be produced because co-op is inert/unarmed, P1-1 is **FAIL/BLOCKED**
      with `coop_state=inert_unarmed` recorded (not PASS).

### P1-2 — Exe-sha gate refusal (no exe edit)
1. **Mismatch run:** set `[Core] GateTestMismatch=1` (or `ExpectedExeSha256Override=000...000`; 64 hex
   zeros). Launch, wait at main menu 30 s (no world required), quit cleanly.
2. **Match run:** set `GateTestMismatch=0` (real expected sha), launch, reach in-world, quit cleanly.
3. **PASS criteria:**
   1. Mismatch run journal/log line: `event=exe_gate` with `sha_expected=0000...0000` (or configured wrong
      value), `sha_actual=bc11ad79...ab5150`, `verdict=MISMATCH`, `hooks_installed=0`, and
      `event=gate_refused action=inert`; **no** hook-install/engine-call event lines in that run.
   2. Mismatch run reaches the game menu and exits cleanly (no crash).
   3. Match run logs `event=exe_gate` with `verdict=MATCH`, `hooks_installed=1` (or the enabled P1 check's
      hook count), and reaches in-world.
   4. No file inside the game dir other than our `.asi`/`.ini` is modified (manifest compare).

### P1-3 — Event observation on a witnessed player-damage/kill
Candidates (STATIC; try **one at a time**, fresh run each): `event_send` = VA `0x00A014A0` (**M07-031**,
**M11-016**, **SYN-024**); `damage_reaction` = VA `0x0173E190` (**M07-013**, **SYN-023**);
`health_setter` = VA `0x019FB4C0` (**M07-016**, **SYN-024**); `player_health_setter` = VA `0x0115ACC0`
(**M07-018**). Optional read-only cross-checks: `0x01BFF520`/`0x01BFF530` health getters (**M07-017**).
1. Set `P1_3_Candidate=<name>` (start with `event_send`), all other hooks off. Before patching, plugin must
   verify bytes at the VA (log `event=hook_verify va=0x... bytes=<hex> match=1|0 stolen_len=<n>`); mismatch
   or ambiguous pattern → do **not** install; record sub-check FAIL with reason.
2. Load the designated test save (record slot name/path; backup exists). Deterministic trigger in Havana
   (or equivalent starting town): walk to a hostile guard in view, let the guard hit the player at least
   once, then kill one guard (record action timestamps in journal via `event=scenario_action`; take optional
   screenshot at HUD health).
3. Wait ≥60 s after the kill; quit cleanly; compare journal timestamps and health cross-check values
   (player health/HUD drop; NPC `GetLife` drop to ≤0).
4. **PASS criteria (P1-3 as a whole):**
   1. For the selected candidate, journal contains ≥1 typed hook event line `event=hook_event` with
      `source=<VA>` and recorded arguments/fields, timestamped within ±1.0 s of a witnessed player-damage or
      kill action.
   2. Cross-check matches HUD/state: `event=health_crosscheck` shows player health/HUD decrease on the
      witnessed hit and/or NPC health reaching ≤0 on the kill, within the same ±1.0 s window.
   3. Run completes with no crash / hang / abnormal exit for ≥60 s after the event; only **one**
      candidate hook was installed in the passing run (`installed_hooks=1`).
   4. Record which candidate passed (`candidate=<name>`) in `oracles\results\P1.md`.
   - If the first candidate fails/crashes: log FAIL for that candidate, stop, restore process/saves, run
     the next candidate in a **new** run. If all four candidates fail/crash/byte-mismatch → **P1-3 FAIL**
     and activate the separately-frozen polling fallback card **P1b** (below). Do not retry the same
     candidate until it passes.

### P1-4 — HandleContainer census vs co-op `entity+0x9C` heuristic
1. Config: `P1_4_Enable=1`, all hooks off (`P1_3_Candidate=none`). Read-only poll only, SEH/readable-guarded;
   no detours, no writes.
2. In-world (same save), record **5 samples** at ≥5 s intervals. Each sample logs `event=census` with
   `sample_index`, `census_hc_count` (via HandleContainer entry points `0x9F0B50`/`0xA200D0`/`0xA1F160`/
   `0xA1C9A0`/`0x9F0AB0` + `0x72B8E0` as applicable; document exact access path in log `census_method`),
   `census_entity_list_count` (independent world/entity-manager list read), `census_9c_classified_count`
   (entities whose byte/short at `entity+0x9C` is readable and maps to the co-op kind/role table),
   `counts_by_kind`, `read_errors`.
3. **PASS criteria:**
   1. All 5 samples present with `read_errors=0`.
   2. On **5/5 samples**: `census_hc_count == census_entity_list_count` and
      `census_9c_classified_count == census_entity_list_count` (sum of `counts_by_kind` equals count).
   3. No crash/hang and no engine writes from the census path (only reads; log `writes=0`).
   4. If the HandleContainer access cannot be resolved safely without hooking or faults, record P1-4 FAIL
      with the exact failing step/exception code; do not weaken to “similar counts”.

## FAIL / stop criteria & rollback
- Crash/hang/abnormal exit/new dump → stop immediately, save journal/log/screenshot, restore saves from
  backup, write FAIL in `oracles\results\P1.md`; do not retune the card or thresholds.
- Any criterion unmet → FAIL for that check with the measured value; do not drop sub-items.
- Prior-art files must hash-identical to `manifest-pre\`; if changed, stop and report BLOCKED/FAIL.
- Rollback script: restore saves; remove our `.asi`/`.ini` only if the user requests (record manifest-post).

## Fallback card if FAIL
- **P1b-polling-fallback** (to be frozen separately before use): no detours at all; low-rate (2–5 Hz) SEH-
  guarded polling of read-only getters (`0x01BFF520`/`0x01BFF530` health, `0x0063BBB0`/camera chain or
  `0x0054D4D0`→`0x0070E810` player refs, HandleContainer census) to derive damage/death/census events.
  P1-3 FAIL on unsafe hooks does not authorize running P1b without its own frozen card.

## Evidence artifacts
- `work\phase1\runs\<run-id>\oracle-journal.jsonl` must contain:
  `{ts_utc,pid,module,asi_sha256,exe_sha256,card:"P1",check:"P1-1|P1-2|P1-3|P1-4",event,outcome,...}`
  with events: `module_loaded` (`image_base`), `exe_gate` (`sha_expected`,`sha_actual`,`verdict`,
  `hooks_installed`), `in_world_enter` (`world_ptr`,`player_ptr`), `heartbeat` (`tick`),
  `hook_verify` (`va`,`bytes`,`match`,`stolen_len`), `hook_installed` (`va`,`method`),
  `scenario_action` (`action`), `hook_event` (`source`,`args`), `health_crosscheck` (`player_hp`, `npc_hp`),
  `census` (`sample_index`,`census_hc_count`,`census_entity_list_count`,`census_9c_classified_count`,
  `counts_by_kind`,`read_errors`), `clean_exit`/`crash`.
- Plain log `AC4LivingCaribbean_<pid>.log`; co-op logs for same PID (copied/referenced);
  `screenshots\P1-<n>.png` (menu/HUD/health optional but record paths); `manifest-pre\`, `manifest-post\`.
- `oracles\results\P1.md` with verdicts P1-1..P1-4, run IDs, evidence paths, deviations.

## Result table (do NOT edit here; copy to `oracles\results\P1.md`)
| Check | Verdict (PENDING/PASS/FAIL/BLOCKED) | Evidence (journal lines/files/screenshot) | Measured value / reason |
|---|---|---|---|
| P1-1 multi-ASI load (AC4Coop + ours, ≥120 s) | PENDING | | |
| P1-2 exe-sha gate mismatch refusal (no exe edit) | PENDING | | |
| P1-3 event observation on witnessed damage/kill | PENDING | | |
| P1-4 HandleContainer census vs entity+0x9C | PENDING | | |
