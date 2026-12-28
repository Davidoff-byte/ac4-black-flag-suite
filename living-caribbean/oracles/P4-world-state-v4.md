# P4-v4 — Read-only notoriety sampling tracks witnessed offense + HUD (frozen probe card, v4)

| Field | Value |
|---|---|
| **Card ID** | `P4-v4` |
| **Title** | P4-1 re-scoped on CORE-V3: read-only `world_state`/`notoriety_sample` at `dword_4DECBE0` + singleton fields (`writes=0`) baseline ≥3 samples, F9 `scenario_action` witness marker, witnessed offense, after ≥3 samples with delta > 0 on the pre-registered field, HUD before/after screenshots ≥1 level/icon increase; P4-2/P4-3(+b)/P4-4 deferred UNPROVEN |
| **Phase** | `1` (runtime probe pack; phase-2 run root `work\phase2\runs\`) |
| **Version** | `v4` (frozen) |
| **Frozen (UTC)** | `2026-12-21T00:25:00Z` |
| **Status** | `PENDING` (authoring state; never claim passed in a card) |
| **Executor** | role / session (filled by executor) |

> **Live executor rule:** explicit **user OK** required before installing `AC4LivingCaribbean.asi`/`.ini`
> or launching `AC4BFSP.exe` (recorded in the run `notes.md`). Offline single-player only; `AC4BFMP.exe`
> out of scope; never touch anti-cheat/DRM/ownership/online; never edit the exe, saves or prior-art files
> (`dinput8.dll`, `AC4Coop.*`, `coop_ui\`, `ZZ_AC4Mods*`, Community Patches, `*.forge`). Install only our
> `.asi` + `.ini`; back up saves and write pre/post manifests; kill only by recorded PID. **No AC4
> save-format edits; no writes of any kind in this card** (`writes=0` always in the read-only build).
> Every address below is **STATIC (UNVERIFIED LIVE)** unless marked prior-art live-proven. PASS criteria
> binary; never edit this frozen card after a result (version a new card instead).
>
> **v4 scope + version note (PM decision, CORE-V3 build):** This v4 card supersedes the v2 card

> **v4 version note (PM decision, CORE-V3 build):** v4 supersedes v3 only by the **build pin**: CORE-V3 = CORE-V2C (route_verify pre-install snapshot, hotkey arming) + Phase-3 feature modules (`[Features]` all default OFF in this config) + default borderless display enabler (`[Display] Fullscreen=0 Borderless=1`: game runs as a windowed WS_POPUP borderless window; no extra ini keys required). Build under test: `AC4LivingCaribbean.asi` **709,632 B**, sha256 **`d2fc3d62efbd9351e39600dd59618d2af2c9fe54fd28db75155f795b99ccb318`**. All P4-v3-v4 PASS criteria, thresholds and evidence requirements are unchanged. v3 was never run (the one prepped instance was closed before any gameplay when the borderless requirement landed); v2 was never run. No frozen v1/v2/v3 file was edited.
> `oracles\P4-world-state-v2.md` only for the **build pin** (CORE-V3 `709,632 B` / sha
> `d2fc3d62…ccb318`) and the **documented procedure wording changes** below (notably: the witnessed
> offense may be performed by the executor via scripted keyboard/mouse input under the user's
> pre-authorization, or manually by the user if present — no cheats, no engine/aggro functions, no
> memory writes); every PASS criterion and threshold is identical to v2 (**no PASS criterion is
> weakened**). The frozen v2 results remain as written: `oracles\results\P2-v2.md` is **FAIL** on
> CORE-V2B (`route_verify` `0x00744CF0` `match=0` pad-hook self-patch ordering + boot `spawn_error`);
> **P3-v2 was never run**; **P4-v2 was never run**. IN SCOPE = **P4-1-v4** only (read-only notoriety
> sampling + witnessed offense + HUD match). NOT part of v4 PASS, deferred and **UNPROVEN/BLOCKED**:
> **P4-2** controlled write/reaction/save-reload, **P4-3** faction relation read (+ **P4-3b**
> controlled-change sub-result), **P4-4** TimeOfDayManager read/set round-trip (the plugin explicitly
> skips TOD as `tod_read:"skipped_unverified"`). The v1 card `oracles\P4-world-state.md` and v2 card/file
> remain untouched.
>
> **CORE-V3 fixes + expected live signatures (`work\phase2\core\CORE-V2-NOTES.md` §"CORE-V2C (live-defect
> fixes)", `work\phase2\core\CORE-V2C-report.md`):** CORE-V3 fixes (1) pre-install 9-VA `route_verify`
> snapshot (expect 9/9 `route_verify match:1`, unchanged `pad_hook_verify`/`pad_hook_installed`, for
> P2/P3 builds that enable the pad hook) and (2) hotkey arming: P2 spawn/despawn, P4 read, P6 save and
> P1 action-key edges are ignored until the first successful in-world poll; expect the plain log line
> `[Hotkeys] armed after first in-world poll` (no new journal event) and **no boot `spawn_error` before
> `in_world_enter`**. For this P4 card (P1_1 attach-only, no probe hook): `exe_gate.hooks_installed=0`
> expected; F9 (`ActionKeyVK=120`) and F10 (`P4_ReadKeyVK=121`) edges are ignored until arming — the
> executor must **not** press F7/F8/F10/F9/F4 before the first in-world poll (keys pressed/held before
> arming are ignored; a held key yields no edge until released + pressed again); after arming, behavior
> is unchanged (F10 outside active world still logs `p4_read_error`).

## Prerequisites (all must be true or card is BLOCKED)
- [ ] **User approval** recorded in `notes.md`: explicit OK to install our `.asi`+`.ini`, launch
      `AC4BFSP.exe` offline SP, load the designated town save, take HUD screenshots, press F9/F10 markers.
      The witnessed offense is performed by the **executor** via scripted keyboard/mouse input
      (`um win drive` / equivalent; user pre-authorized automation — "do whatever you need"; **no in-game
      cheats, no engine/aggro functions, no memory writes**) **or** the user may perform it manually at
      the PC if present; record the method/actor in `notes.md`.
- [ ] **Co-op prerequisite waived (PM decision; `MODLOG.md` §6/§9):** offline SP mod, no co-op features;
      `AC4Coop.asi`/co-op code are prior-art environment only. Accepted baseline **`coop_state =
      inert_unarmed`** (`oracles\results\P1.md` P1-1 v1, PID 9804). P1-1 PASS is **not** required; do not
      re-arm/edit co-op files. Record observed co-op state in notes (prior-art `AC4Coop.ini` had
      `SharedNotoriety=1` in v1 notes; with co-op inert it has no effect — record, do not edit).
- [ ] **Prior Phase-1 results (v1, build `21b9eca9…54180`):** **P1-2 PASS** and **P1-3 PASS** (candidate
      `event_send` `0x00A014A0`) in `oracles\results\P1.md`. P1-4 v1 FAIL is expected for the old build;
      the P1-4 fix run is separate and not a prerequisite here.
- [ ] **Backup + hash manifest:** save folder backed up (`tools\save-backup.py backup` /
      `AC4Coop_save_backup` pattern); pre-run sha256 manifest of save folder and game-dir baseline
      (`dinput8.dll`, `AC4Coop.*`, `known_builds.txt`, `*.forge`, `ZZ_AC4Mods*`, `coop_ui\`) in
      `work\phase2\runs\<run-id>\manifest-pre\`; run dir created (e.g. `work\phase2\runs\P4-v4-1\`).
- [ ] **Exe sha gate:** `AC4BFSP.exe` sha256 `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150`
      (45,056,040 B); journal `exe_gate` verdict `MATCH`; `AC4BFMP.exe` not involved.
- [ ] **Build under test (CORE-V3):** `AC4LivingCaribbean.asi` **709,632 bytes**, sha256
      **`d2fc3d62efbd9351e39600dd59618d2af2c9fe54fd28db75155f795b99ccb318`** (CORE-V3; commit marker
      `4d2f0b7`, tree `8d3e4e8`; static build/offline selftests only — live-unverified); journal
      `asi_sha256`/`[Build]` must show it; any other build = BLOCKED (including CORE-V2B `307b…d107`).
- [ ] **Run root:** `[Core] LogDir` absolute under `work\phase2\runs\<run-id>\` (rendered from
      `LOGDIR_PLACEHOLDER`); `AllFeatureSubsystems=0`; P6 off (no `StatePath` used; plugin default
      `<asi dir>\state\...` never used).
- [ ] **Config / template:** copy `work\phase2\templates\v4\P4.ini` (v4 copy; keys identical to the frozen
      v2 `P4.ini`, only comment headers updated to CORE-V3) as `AC4LivingCaribbean.ini`, replace
      `LOGDIR_PLACEHOLDER`, keep all other keys exactly (listed below); copy rendered ini + sha256 into the
      run dir.
- [ ] **Frozen check:** sha256 of this card equals `oracles\P4-world-state-v4.md` in
      `oracles\FREEZE-v4.json` (v1/v2 files and `FREEZE-v1.json`/`FREEZE-v2.json` untouched). Copy the
      result table to `oracles\results\P4-v4.md`; never edit this card.

## Config / template
Template `work\phase2\templates\v4\P4.ini` (`LOGDIR_PLACEHOLDER` → absolute run LogDir):
```ini
[Core]
ExpectedExeSha256=bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150
GateTestMismatch=0
LogDir=LOGDIR_PLACEHOLDER
[Probe]
Card=P4
P1_1_Enable=1
P1_2_GateMismatch=0
P1_3_Candidate=none
P1_4_Enable=0
AllFeatureSubsystems=0
ActionKeyVK=120
P4_Enable=1
P4_ReadKeyVK=121
```
Key behaviour (CORE-V3, verified in `log.cpp`/`probe.cpp` + `CORE-V2-NOTES.md` §CORE-V3):
- `P4_Enable=1`: 1 Hz read-only `world_state` poll while active world (`reason:"poll"`), each
  accompanied by the `notoriety_sample` alias event (`phase:"poll"`).
- `P4_ReadKeyVK=121` (F10): immediate on-demand sample (`reason:"key"` / `phase:"key"`); outside active
  world it logs `p4_read_error{stage:"world",code:"not_active_world"}` and no sample.
- `ActionKeyVK=120` (F9): edge-triggered `scenario_action{action:"key_120",in_world,uptime_ms}` witness
  marker (no gameplay effect). Because `P1_1_Enable=1`, its journal `check` field is `"P1-1"` (documented
  deviation b in `oracles\results\P1.md`); `world_state`/`notoriety_sample` carry `check:"P4"`.
- **Hotkey arming (CORE-V3):** `ActionKeyVK=120` (F9) and `P4_ReadKeyVK=121` (F10) edges are likewise
  ignored until the first successful in-world poll arms hotkeys; the plain log then contains
  `[Hotkeys] armed after first in-world poll` (no new journal event). Keys pressed/held before arming are
  ignored (a key held at arm time yields no edge until released and pressed again). Do not press F9/F10
  before the active world is ready; after arming, behavior is unchanged (an F10 edge outside the active
  world still logs `p4_read_error`).
- `P1_1_Enable=1` is the attach/observational flag from the core config (no probe hook installed;
  `hooks_installed=0` expected). `P1_3_Candidate=none`, `P1_4_Enable=0`.
- The build also parses v1 card aliases (`P4_1_ReadNotoriety=1` → `P4_Enable=1`; nonzero
  `P4_2_WriteNotoriety`/`P4_3_FactionRead`/`P4_4_TimeRoundTrip` → `config_gap`, no writes/faction/time
  code). This card uses the template keys above; do not add aliases.

## Static inputs (all addresses STATIC / UNVERIFIED LIVE unless marked prior-art live-proven)
- Source of truth: `work\phase2\core\CORE-V2-NOTES.md` §2, §3.4, §4, §5 (P4), §7.6, §10, §11 and
  §"CORE-V2C (live-defect fixes)"; `work\phase2\core\CORE-V2C-report.md`;
  `work\phase2\gap\cards-vs-build.md` (P4 section); v1 card `oracles\P4-world-state.md`; v2 card
  `oracles\P4-world-state-v2.md`.
- `dword_4DECBE0` VA `0x04DECBE0` (process singleton; guarded read-only u32): v1 claim text **M18-001**
  (`ActionNotoriety::vslot_22` = `sub_127F100` reads `dword_4DECBE0`, snapshots bytes `+377/+569/+572`,
  writes action byte `+45` back) and **M18-002** (`ActionEnableNotorietySystem::vslot_22` =
  `sub_1148EE0`: same singleton, stores old byte `+572`, walks singleton entity list `*(singleton+12)`
  count u16 `+262`, array `+256`, stride 4). Class identity not localized (`S-M18.md:81`); residual
  tunables **M18-034** UNVERIFIED. `dword_4DECBE0` is not in any claim `addresses` field.
- Read-only fields emitted per sample: `notoriety_dword_4DECBE0`/`value_raw` (same u32 raw value),
  `notoriety_ptr` (= raw value), `notoriety_readable` (1 when the raw value is a readable pointer to
  ≥573 bytes), `b377`/`b569`/`b572` (bytes at singleton `+377/+569/+572`), `ent_count`/`ent_array` (u16
  at `+262`, ptr at `+256`), `tod_read:"skipped_unverified"`, `tod_note`, `read_errors`, `error`,
  `reason`/`phase` (`"poll"`|`"key"`), `world_ptr`, `player_ptr`, `writes:0`.
- Time-of-day is deliberately skipped: getter `0x00409AC0` bytes are statically known
  (`8B 81 B4 00 00 00 D9 00 C3`) but the cache getter `0x0071C160` needs an unresolved owner `this`
  (`CORE-V2-NOTES.md` §3.4/§7.6; v1 **M18-010**, **M18-011**); no call is made. Setter `0x0040D0C0`
  (v1 **M18-010** lead only) never referenced as a call. No writer path exists.
- No code in this build writes notoriety, faction relations or time (`writes:0` is a constant field and
  there is no write method; `verify_source.py` asserts absence of writer/setter calls). CORE-V3 changes
  only route snapshot/hotkey arming; P4 sample fields, `writes:0` and `tod_read:"skipped_unverified"` are
  unchanged.

## Procedure (numbered; deterministic; executor steps)
1. **Setup.** Verify card sha256 vs `FREEZE-v4.json`; back up saves; write `manifest-pre\`; render
   `work\phase2\templates\v4\P4.ini`; install user-approved `.asi` (CORE-V3 sha `ec9e…ccb318`, 709,632 B)
   + `.ini`; launch `AC4BFSP.exe` offline SP; record PID/UTC, tool versions, and the in-game day/time
   shown on the HUD (manual baseline note). Confirm `exe_gate` MATCH (`hooks_installed=0` expected; P1_1 is
   attach-only). **Do not press any hotkey (F7/F8/F9/F10/F4) before the first in-world poll** — hotkeys
   are disarmed until then and keys pressed before arming are ignored.
2. **User loads a Havana/town save with guards and HUD.** Journal must show `world_transition` →
   `active_world_enter{world_ptr,player_ptr,start_world_ptr,world_seq}` (boot/front-end world never
   counts); the plain log should show `[Hotkeys] armed after first in-world poll` at the first in-world
   poll (record it; no new journal event). Position the player in a guard-visible public street; keep the
   window focused. Take baseline HUD screenshot **`screenshots\P4-1-before.png`** showing the live game
   with the notoriety HUD indicator visible **before any offense**; record UTC + a description (e.g., "no
   wanted icons / level 0") in `notes.md`.
3. **Pre-register the tracked field (before the offense).** In `notes.md`, before performing the offense,
   write the rule: **pre-register the tracked field BEFORE the offense** — primary tracked field = raw
   dword `value_raw`/`notoriety_dword_4DECBE0` (delta > 0); secondary documented singleton field = `b569`
   (with `b377`/`b572` as recorded context) only if `notoriety_readable:1` in baseline samples and only if
   selected by this pre-registered rule. Record which field will be used and why. (No post-hoc field
   substitution after seeing results.)
4. **Baseline samples (≥3 at ~1 s).** While idle before any offense, let the 1 Hz poll run for ≥3
   consecutive samples or press F10 (`P4_ReadKeyVK`, only after hotkey arming) for an immediate
   `reason:"key"` sample: expect `world_state` + `notoriety_sample` pairs with `check:"P4"`, `writes:0`,
   `read_errors:0`, numeric `value_raw`/`notoriety_dword_4DECBE0`, `notoriety_ptr`, `notoriety_readable`,
   `b377/b569/b572`, `ent_count/ent_array` (or `fields{...}` in `notoriety_sample`), `reason`/`phase`
   `"poll"`/`"key"`, `world_ptr`/`player_ptr` equal to the active-world pointers. Record the ≥3 baseline
   values and their `ts_utc` in notes; note `notoriety_readable` (0 or 1) and `tod_read:"skipped_unverified"`.
5. **Witnessed offense + F9 marker.** The witnessed offense is performed **either** (a) by the
   **executor** via scripted keyboard/mouse input (`um win drive` / equivalent; user pre-authorized
   automation — "do whatever you need"; **no in-game cheats, no engine/aggro functions, no memory
   writes**) **or** (b) by the **user** at the PC if present. Perform a witnessed crime in view of guards
   in the town (e.g., openly attack/kill a guard or civilian in a crowded guarded street). At the offense
   moment (immediately after the crime, while still in-world) press **F9** once → journal
   `scenario_action{action:"key_120",in_world:1,uptime_ms}` (check `"P1-1"`; F9 is only recognised after
   hotkey arming at the first in-world poll). Record the exact action, offense UTC, the F9 marker UTC,
   and the method/actor (executor scripted keyboard/mouse input vs user manual) in `notes.md`; optionally
   a HUD screenshot at the offense (name/UTC in notes). If the F9 marker is missing between the last
   baseline sample and the first after sample, the offense timing is not journal-witnessed → record
   **FAIL** (procedure not executed) and do not substitute an inferred timestamp.
6. **After samples (~5 s later; ≥3 at ~1 s).** Wait ≈5 s after the offense/F9 marker; then collect ≥3
   consecutive after-offense samples at ~1 s intervals (1 Hz poll; optional F10 for an extra
   `reason:"key"` sample, recorded but not counted toward the required ≥3 poll samples). Take HUD
   screenshot **`screenshots\P4-1-after.png`** showing the same HUD area after the offense; record UTC +
   description (notoriety level/icons visible) in `notes.md`. Optionally a repeat F9 marker after the
   after-samples as an end timestamp (note it; not required).
7. **Observe ≥10 s post-offense in-world.** Keep the game in active world at least 10 s after the F9
   marker (samples continue at 1 Hz); confirm no `p4_read_error` and all samples `read_errors:0`,
   `writes:0`.
8. **Clean exit.** Close the game window normally (WM_CLOSE; never kill by name). Record close UTC and
   exit time (≤20 s, no crash dump, window responsive). Expect `clean_exit{...}` (check `"P1"`); if
   absent, accept normal window-close with last journal event timestamp + exit evidence in notes.
9. **Compare & compute.** Compare baseline vs after on the pre-registered field: list baseline values,
   after values, `baseline_max`, `after_max`, `delta = after_max − baseline_max` (record exact numbers).
   Compare `screenshots\P4-1-before.png` vs `screenshots\P4-1-after.png`: record `hud_match=1|0`, whether
   the notoriety indicator shows ≥1 level/icon increase, and both paths in notes/results. If the tracked
   value did not increase or the HUD did not increase → **FAIL** with the reason (e.g., offense not
   witnessed); do not substitute a different field after seeing results.
10. **Manifests / saves compare.** Write `manifest-post\`; verify prior-art/exe/co-op/`coop_ui`/`*.forge`
    hashes identical to `manifest-pre\` (only our `.asi`+`.ini` added); compare save folder and list any
    changed file with sizes/sha256, attributing game-owned save updates (load/exit) honestly; no
    unexplained save change; restore backup only on crash/corruption/user request.

## PASS criteria (numbered binary statements; all required for P4-1-v4 PASS)
1. **Prerequisites:** gate `MATCH` with journal `asi_sha256` =
   `d2fc3d62efbd9351e39600dd59618d2af2c9fe54fd28db75155f795b99ccb318` (709,632 B CORE-V3 build), card
   sha256 equals `FREEZE-v4.json`, run dir under `work\phase2\runs\<run-id>\` with rendered v4 `P4.ini`
   keys (`P4_Enable=1`, `P4_ReadKeyVK=121`, `ActionKeyVK=120`), `AllFeatureSubsystems=0`; user approval +
   backup + `manifest-pre\` recorded; active world entered via `world_transition` →
   `active_world_enter` after the user loaded the save (boot-world samples not counted); co-op baseline
   `inert_unarmed` recorded.
2. **Baseline samples:** ≥3 `world_state`/`notoriety_sample` pairs (`check:"P4"`) before the F9
   `scenario_action` marker, spaced ~1 s (poll `reason`/`phase:"poll"`, or a documented F10 `"key"`
   sample in place of one poll), each with `read_errors:0`, `writes:0`, numeric
   `value_raw`/`notoriety_dword_4DECBE0`, `notoriety_ptr`, `notoriety_readable`, `world_ptr`/`player_ptr`
   equal to the active-world pointers; no `p4_read_error` in the run before the marker.
3. **Witness marker:** an `event=scenario_action` line with `action:"key_120"`, `in_world:1` (journal
   `check:"P1-1"`) logged between the last baseline sample and the first after sample; `notes.md`
   records the exact offense action, offense UTC, F9 marker UTC, `screenshots\P4-1-before.png` UTC,
   the pre-registered tracked-field rule (written before the offense), and the offense method/actor
   (executor scripted keyboard/mouse input under user pre-authorization, or user manual).
4. **After samples:** ≥3 after-offense `world_state`/`notoriety_sample` pairs at ~1 s intervals starting
   ≥5 s after the F9 marker, each with `read_errors:0`, `writes:0`, numeric
   `value_raw`/`notoriety_dword_4DECBE0`, `world_ptr`/`player_ptr` equal to the active-world pointers; no
   `p4_read_error` anywhere in the run.
5. **Delta > 0 on the pre-registered field:** using the field/rule recorded before the offense, `delta =
   after_max − baseline_max > 0` on the raw dword `value_raw`/`notoriety_dword_4DECBE0`, or (only if the
   pre-registered rule selected it) on the documented singleton field `b569` (or `b377`/`b572`) with
   `notoriety_readable:1`; exact baseline/after values and delta recorded in results. Unchanged or
   decreased → **FAIL** (e.g., offense not witnessed).
6. **HUD match:** `screenshots\P4-1-before.png` and `screenshots\P4-1-after.png` exist non-empty, show
   the live SP game with the notoriety HUD indicator, and visibly show **≥1 level/icon increase** after
   the offense; notes/results record `hud_match=1`, both paths and UTCs, and a short visible description.
   HUD unchanged → **FAIL**.
7. **Read-only:** every `world_state`/`notoriety_sample` has `writes:0`; no write/reaction/reload events
   or save-slot events exist in the journal (the build has no write path); `tod_read:"skipped_unverified"`
   on every `world_state` (TOD never read or set); no `p4_read_error`.
8. **No crash / clean exit:** no crash dump, window responsive throughout, normal close and exit within
   ≤20 s; journal `clean_exit` (outcome info) or, if absent, last journal event timestamp + normal
   WM_CLOSE exit evidence recorded in notes.
9. **Manifests / saves:** prior-art/exe/co-op/`coop_ui`/`*.forge` hashes in `manifest-post` identical to
   `manifest-pre` (only our `.asi`+`.ini` added); every save-folder change listed in notes and attributed
   to game-owned load/exit updates (no unexplained change; crash/corruption would require restore);
   plugin wrote only run-dir logs (no game-dir state; P6 off).

## FAIL / stop criteria & rollback
- Crash/hang/abnormal exit/new dump → stop immediately, capture journal/log/screenshots, restore saves
  from backup, write **FAIL** with reason in `oracles\results\P4-v4.md`; no retuning.
- Missing F9 `scenario_action` marker between baseline and after samples → record FAIL (procedure not
  executed; offense not journal-witnessed); do not hand-wave timing.
- Tracked value unchanged/decreased or HUD shows no level/icon increase → FAIL with measured values; do
  not substitute a different field after seeing results, do not repeat until green.
- `p4_read_error`, `read_errors > 0`, or `writes` != 0 → FAIL the check with the exact event; never relax
  read-only verification.
- Rollback: restore save folder from backup if crash/corruption; remove only our `.asi`+`.ini` if the
  user requests; prior-art files must remain hash-identical to `manifest-pre`.

## Deferred / UNPROVEN (NOT part of v4 PASS; BLOCKED/UNPROVEN — do not run inside this card)
- **P4-2 controlled notoriety write + reaction + save/reload persistence:** `notoriety_write`,
  `notoriety_reaction`, `save_slot_before`, `notoriety_reload`, `saves_restored` — no write path exists
  in CORE-V3 (`writes:0` always; `P4_2_WriteNotoriety` nonzero → `config_gap`). UNPROVEN/BLOCKED.
- **P4-3 faction relation read (`+0x14`/`+0xC`) + P4-3b controlled-change sub-result:**
  `faction_sample` / `0x01865790` path — not implemented (`P4_3_FactionRead` nonzero → `config_gap`).
  UNPROVEN/BLOCKED.
- **P4-4 TimeOfDayManager read/set round-trip:** `time_verify`, `time_read`, `visible_change` — not
  implemented (`P4_4_TimeRoundTrip` nonzero → `config_gap`); `tod_read:"skipped_unverified"` always;
  `0x71C160` owner `this` unresolved statically, `0x409AC0` never called, setter `0x0040D0C0` never
  called. UNPROVEN/BLOCKED.
- Not emitted by the build (executor-side): `notoriety_sample.phase` is `"poll"`/`"key"` only (no
  `baseline`/`after` state — executor correlates by timestamps); `hud_match`/screenshot checks are
  executor notes only; `scenario_action` carries `check:"P1-1"` because `P1_1_Enable=1`.

## Fallback card / next card
- If P4-1-v4 FAILs (value/HUD mismatch or no delta): record FAIL; freeze a new **P4b** notoriety-mapping
  card (scan singleton fields / actors) before any Manhunt work; no guessed writes. P4-2/P4-3/P4-4
  require a new plugin build (write/faction/TOD capabilities) and separately frozen cards; no result is
  implied by this card.

## Evidence artifacts
- `work\phase2\runs\<run-id>\oracle-journal.jsonl` — base fields + events: `exe_gate`,
  `world_transition`, `active_world_enter`, `world_state` / `notoriety_sample` (1 Hz + optional F10
  `reason:"key"`; `check:"P4"`), `scenario_action` (`action:"key_120"`, `in_world`, `uptime_ms`,
  `check:"P1-1"`), `p4_read_error` (must be absent), `clean_exit`; no `config_gap` expected. Expected
  plain log line `[Hotkeys] armed after first in-world poll` at the first in-world poll (not a journal
  event).
- `work\phase2\runs\<run-id>\AC4LivingCaribbean_<pid>.log`, `screenshots\P4-1-before.png`,
  `screenshots\P4-1-after.png`, rendered ini (+sha256), `manifest-pre\`, `manifest-post\`, `notes.md`
  (approval, co-op baseline, PID, timeline/UTCs, HUD day/time baseline, offense action + method/actor +
  F9 marker UTC, pre-registered tracked-field rule, baseline/after value tables + delta, `hud_match` +
  screenshot descriptions, hotkey-arming line observed, exit evidence, save-diff attribution).
- `oracles\results\P4-v4.md`: copied result table + verdicts + evidence paths + deviations (v1/v2
  card/results untouched).

## Result table (to be copied to `oracles\results\P4-v4.md`; do NOT edit here)
| Check | Verdict (PENDING/PASS/FAIL/BLOCKED) | Evidence (journal lines/files/screenshot) | Measured value / reason |
|---|---|---|---|
| P4-1-v4 read-only notoriety samples track witnessed offense (delta > 0) + HUD match (≥1 level/icon), `writes=0`, clean exit | PENDING | | |
| P4-2 controlled write reaction + save/reload persistence | BLOCKED (deferred; not implemented in CORE-V3 — UNPROVEN, not part of v4 PASS) | | |
| P4-3 faction relation read +0x14/+0xC stable (+ P4-3b) | BLOCKED (deferred; not implemented in CORE-V3 — UNPROVEN, not part of v4 PASS) | | |
| P4-4 TimeOfDayManager getter/setter/cache round-trip + visible change | BLOCKED (deferred; not implemented in CORE-V3 — `tod_read:"skipped_unverified"` — UNPROVEN, not part of v4 PASS) | | |
