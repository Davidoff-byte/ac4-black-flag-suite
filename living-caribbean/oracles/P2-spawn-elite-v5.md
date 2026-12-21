# P2-v5 — Spawn one extra NPC via Route A cached-builder clone + mandatory pad hook (frozen probe card, v5)

| Field | Value |
|---|---|
| **Card ID** | `P2-v5` |
| **Title** | Route A clone spawn (`cached_builder_clone`) with mandatory pad hook: verified route bytes, one added entity at player+offset (≤1.0 m), readable Entity actor ≥30 s, pad slot safe, HUD inventory unchanged, clean exit — scoped to P2-1 on CORE-V3B; P2-2/P2-3/Route B deferred UNPROVEN |
| **Phase** | `1` (runtime probe pack; phase-2 run root `work\phase2\runs\`) |
| **Version** | `v5` (frozen) |
| **Frozen UTC** | `2026-12-21T03:06:09Z` |
| **Status** | `PENDING` (authoring state; never claim passed in a card) |
| **Executor** | role / session (filled by executor) |

> **Live executor rule:** explicit **user OK** required before installing `AC4LivingCaribbean.asi`/`.ini`
> or launching `AC4BFSP.exe` (recorded in the run `notes.md`: who/when/scope). Offline single-player only;
> `AC4BFMP.exe` is out of scope; never touch anti-cheat/DRM/ownership/online; never edit the exe, saves or
> prior-art files (`dinput8.dll`, `AC4Coop.*`, `coop_ui\`, `ZZ_AC4Mods*`, Community Patches, `*.forge`).
> Install only our two files (`.asi` + `.ini`); back up saves and write pre/post manifests; kill only by
> recorded PID. Every address below is **STATIC (UNVERIFIED LIVE)** unless marked prior-art live-proven.
> PASS criteria are binary; never edit this frozen card after a result (version a new card instead).
> **Inventory-loss hazard:** without a working `GetUnusedPadID` hook the spawned body can enroll on the
> player's pad and the player can lose inventory. If the pad hook cannot be byte-verified and installed the
> build refuses to spawn (`spawn_error{stage:"pad_hook"}`); stop and record FAIL — never bypass the hook.
>
> **v5 scope + version note (PM decision, CORE-V3B build):** This v5 card supersedes the v2 card
> `oracles\P2-spawn-elite-v2.md` only for the **build pin** (CORE-V3B `712,704 B` / sha
> `955cae07…9404f`) and the **documented procedure wording changes** below; every PASS criterion and
> threshold is identical to v2 (**no PASS criterion is weakened**). The frozen v2 results remain as written:
> `oracles\results\P2-v2.md` is **FAIL** on CORE-V2B (criterion 2: `route_verify` for the pad-hook VA
> `0x00744CF0` read our own E9 patch → `match=0` → spawn refused; a boot `spawn_error` was also logged;
> the run was stopped at procedure step 2); P3-v2 and P4-v2 were never run. IN SCOPE = **P2-1-v5** only
> (Route A clone + pad safety + actor readback + screenshot/HUD evidence). NOT part of v5 PASS, deferred
> and **UNPROVEN/BLOCKED**: **P2-2** FightSettings template probe, **P2-3** 10 spawn/despawn cycles,
> **Route B** `chosen_character`. The v1 card `oracles\P2-spawn-elite.md` and v2 card/file remain untouched.
>
> **v5 note (PM decision, CORE-V3B build):** this v5 card supersedes the v3 card only for the **build
> pin** (CORE-V3B `712,704 B` / sha `955cae07f08cc1cde22dafb2276d65a35a8b420a3b99492e53453be5ad79404f`),
> the template reference (`work\phase3\templates\v5\P2.ini`) and the result/freeze references
> (`oracles\FREEZE-v5.json`, `oracles\results\P2-v5.md`); every PASS criterion and threshold is
> identical to v2/v3 (**no PASS criterion is weakened**). The v3 card/template were frozen on CORE-V2C
> (`619,008 B`, sha `ec9eea80…f4a950`) and were **never run** (no v3 result exists; the only recorded P2
> result remains `P2-v2` FAIL on CORE-V2B, fixed in CORE-V2C). CORE-V3B = CORE-V2C live-defect fixes +
> Phase-3 feature modules (all `[Features]` flags default OFF; no `[Features]` key in this template) +
> default borderless display (`[Display] Fullscreen=0 Borderless=1`, applied by the build; no `[Display]`
> section needed in the template). Exact expected live signatures on CORE-V3B: `route_verify` 9/9
> `match:1` including pad-hook VA `0x00744CF0`; `pad_hook_verify`/`pad_hook_installed` unchanged;
> `hooks_installed_total=1` (the single P2 pad hook) expected for this config.
> **CORE-V3B fixes + expected live signatures (`work\phase2\core\CORE-V2-NOTES.md` §"CORE-V3B (live-defect
> fixes)", `work\phase2\core\CORE-V3B-report.md`):** (1) `CaptureRouteVasBeforeHooks()` now snapshots the
> 8-byte prologues of the 9 route VAs **before any hook is installed**, and `VerifyRouteVas()` compares that
> pre-install snapshot — expect **9/9 `route_verify match:1`** (including `0x00744CF0` prologue
> `558bec83ec085356`), unchanged `pad_hook_verify{va:"0x00744CF0",bytes:"558bec83ec08",match:1}` +
> `pad_hook_installed{candidate:"pad_hook",installed_hooks:1}`, and `exe_gate.hooks_installed=1` for P2.
> (2) Hotkeys are **armed only after the first successful in-world poll**: expect the plain log line
> `[Hotkeys] armed after first in-world poll` (no new journal event) and **no boot `spawn_error` before
> `in_world_enter`**. The spurious boot F7 edge is fixed by hotkey arming; the executor must **not** press
> F7/F8/F10/F9/F4 before the first in-world poll — keys pressed/held before arming are ignored (a held key
> yields no edge until released + pressed again); after arming, behavior is unchanged. Event order and
> `pad_hook_verify`/`pad_hook_installed` are unchanged from CORE-V2B.

## Prerequisites (all must be true or card is BLOCKED)
- [ ] **User approval** recorded in `notes.md`: explicit OK to install `AC4LivingCaribbean.asi` + `.ini`
      (only new game-dir files), launch `AC4BFSP.exe` offline SP, load the designated save, spawn/despawn a
      clone body, record HUD inventory, take screenshots. Co-op files are not armed, edited or launched.
- [ ] **Co-op prerequisite waived (PM decision; `MODLOG.md` §6/§9):** the project is an offline SP mod with
      no co-op features; `AC4Coop.asi`/co-op code are prior-art environment only. The accepted baseline is
      **`coop_state = inert_unarmed`** (recorded in `oracles\results\P1.md`, P1-1 v1 run, PID 9804:
      `phase1_log_9804.txt` `[Init] not started by the co-op launcher - inert`). P1-1 PASS is **not**
      required and P1-1 is not re-run for this card. Record the co-op state observed in notes; do not
      re-arm or edit any co-op/prior-art file.
- [ ] **Prior Phase-1 results (v1, build `21b9eca9…54180`):** **P1-2 PASS** (mismatch gate refusal) and
      **P1-3 PASS** (candidate `event_send` `0x00A014A0`) recorded in `oracles\results\P1.md`. P1-4 v1 FAIL
      (`census_hc_count=0`, boot-world sampling) is expected for the old build; the CORE-V2 census fix
      (`work\phase2\core\configs\P1-4-fix.ini`) is run separately and is **not** a prerequisite here.
- [ ] **Backup + hash manifest:** save folder backed up (`tools\save-backup.py backup` /
      `AC4Coop_save_backup` pattern), pre-run sha256 manifest of the save folder and the game-dir baseline
      (`dinput8.dll`, `AC4Coop.*`, `known_builds.txt`, `*.forge`, `ZZ_AC4Mods*`, `coop_ui\`) written to
      `work\phase2\runs\<run-id>\manifest-pre\`. Run directory created (e.g. `work\phase2\runs\P2-v5-1\`).
- [ ] **Exe sha gate:** `AC4BFSP.exe` sha256 `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150`
      (45,056,040 B); journal `exe_gate` verdict `MATCH`; `AC4BFMP.exe` not involved.
- [ ] **Build under test (CORE-V3B):** `AC4LivingCaribbean.asi` **712,704 bytes**, sha256
      **`955cae07f08cc1cde22dafb2276d65a35a8b420a3b99492e53453be5ad79404f`** (CORE-V3B; commit marker
      `4d2f0b7`, tree `8d3e4e8`; static build/offline selftests only — live-unverified). Journal
      header/`asi_sha256` and `[Build] asi=<sha>` must show this sha; any other build = BLOCKED (do not run
      this card against another build, including CORE-V2B `307b…d107`).
- [ ] **Run root / no game-dir state:** `[Core] LogDir` is an absolute path under
      `work\phase2\runs\<run-id>\` (rendered from `LOGDIR_PLACEHOLDER`); P6 is off, so no `StatePath` is
      used; `AllFeatureSubsystems=0`; the plugin default `<asi dir>\state\...` is never used.
- [ ] **Config / template:** copy `work\phase3\templates\v5\P2.ini` (v5 copy; keys identical to the frozen
      v2 `P2.ini`, only comment headers updated to CORE-V3B) next to the `.asi` as
      `AC4LivingCaribbean.ini`, replace `LOGDIR_PLACEHOLDER` with the absolute run LogDir, keep all other
      keys exactly (listed below). Record the rendered ini (copy + sha256) in the run dir.
- [ ] **Frozen check:** sha256 of this card file equals the `oracles\P2-spawn-elite-v5.md` entry in
      `oracles\FREEZE-v5.json` (v1/v2 files and `FREEZE-v1.json`/`FREEZE-v2.json` untouched; v1/v2 results
      remain valid as written). Do not edit this card after the run; copy the result table to
      `oracles\results\P2-v5.md`.

## Config / template
Template `work\phase3\templates\v5\P2.ini` (placeholders: `LOGDIR_PLACEHOLDER` → absolute run LogDir):
```ini
[Core]
ExpectedExeSha256=bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150
GateTestMismatch=0
LogDir=LOGDIR_PLACEHOLDER
[Probe]
Card=P2
P1_1_Enable=0
P1_2_GateMismatch=0
P1_3_Candidate=none
P1_4_Enable=0
AllFeatureSubsystems=0
ActionKeyVK=0
P2_Enable=1
P2_AutoSpawn=1
P2_SpawnKeyVK=118
P2_DespawnKeyVK=119
P2_OffsetX=2.0
P2_OffsetY=0.0
P2_OffsetZ=0.0
```
Key behaviour (CORE-V3B, verified in `log.cpp`/`probe.cpp`/`hooks.cpp` + `CORE-V2-NOTES.md` §CORE-V3B):
- `P2_Enable=1` installs the mandatory `PlayerPadManager_GetUnusedPadID` detour (VA `0x00744CF0`, stolen
  6 bytes `55 8B EC 83 EC 08`) after gate MATCH and before any spawn; spawns are refused while it is not
  installed (`spawn_error{stage:"pad_hook",code:"not_installed"}`). On CORE-V3B the 9 route-VA prologues are
  snapshotted **before** this hook is installed, so `route_verify` compares the original bytes.
- `P2_AutoSpawn=1` spawns one clone ~1.5 s after the first `active_world_enter` (retries a failed pre-spawn
  attempt up to 5× at 1.5 s; stops once an entity was added).
- `P2_SpawnKeyVK=118` (F7) = manual spawn edge (active world only); `P2_DespawnKeyVK=119` (F8) =
  `World::RemoveEntity` (`0x0070E880`, deferred engine removal), only while active world is valid.
- **Hotkey arming (CORE-V3B):** F7/F8 key edges are ignored until the first successful in-world poll arms
  hotkeys; the plain log then contains `[Hotkeys] armed after first in-world poll` (no new journal event).
  Keys pressed/held before arming are ignored (a key held at arm time yields no edge until released and
  pressed again). Do not press F7/F8 before the active world is ready; after arming, behavior is unchanged
  (an F7 edge outside the active world still logs `spawn_error`).
- `P2_OffsetX/Y/Z` (`2.0/0.0/0.0` m) added to the player matrix position (`+0x40/+0x44/+0x48`).
- The build also parses the v1 card key aliases (`P2_1_Route=cached_builder_clone`,
  `P2_1_RequestedOffset=2.0,0.0,0.0`, `P2_1_HoldSeconds` informational, `LegacyPadIdHook` ignored when 0;
  `P2_2_FightSettingsProbe`/`P2_3_Cycles` nonzero → `config_gap`). This card uses the template keys
  above; do not add conflicting aliases.

## Static inputs (all addresses are STATIC / UNVERIFIED LIVE unless marked prior-art live-proven)
- Source of truth for this card: `work\phase2\core\CORE-V2-NOTES.md` §2, §3.2, §4, §5 (P2), §7.1-7.3, §10,
  §11 and §"CORE-V3B (live-defect fixes)"; `work\phase2\core\CORE-V3B-report.md`;
  `work\phase2\gap\cards-vs-build.md` (P2 section); v1 card `oracles\P2-spawn-elite.md`; v2 card
  `oracles\P2-spawn-elite-v2.md` — claim IDs **M16-012** `PlayerPadManager_GetUnusedPadID` VA `0x00744CF0`
  (RVA `0x344CF0`; prior-art live-proven co-op `phase1.cpp:8415-8444`, KB log "pad forced to empty slot 1
  (player pad kept)"), **M16-013** `sub_734500` is a pad-slot setter (not GetUnusedPadID), **M03-034 /
  M12-017 / SYN-050** `EntityBuilder::BuildEntityWithSelector` VA `0x005FAC00` (vtable `0x1E57790` slot
  17), **M03-001** `Entity` class vtable `0x01E4CE90` / class id `0x0984415E` (class id is not emitted by
  the build).
- Route VAs verified at runtime by `route_verify` (8-byte static prologues from exe sha `bc11ad79…ab5150`;
  CORE-V3B compares the pre-install snapshot of all 9 route VAs): `0x0054D4D0` `World::GetCurrentWorld`,
  `0x0070E810` `World::GetPlayer`, `0x0070E860` `World::AddEntity`, `0x0070E880` `World::RemoveEntity`,
  `0x00A2D5A0` `DuplicationManager::Begin` (`begin_args:"1,0"`, `begin_args_source:"coop"`), `0x007A3BD0`
  `RowSelector::Duplicate`, `0x005FAC00` `EntityBuilder::BuildEntityWithSelector`, `0x00A2F320`
  `DuplicationManager::End`, `0x00744CF0` `PlayerPadManager_GetUnusedPadID` (expected prologue
  `558bec83ec085356`, static). Globals: selector `*(0x04DEEF90)`, builderHC `*(0x04DEEF94)`; builder
  reload chain `0x00A0BE50 → 0x00A3FB90 → 0x00A2A6C0 → 0x00A278F0` (HandleManager static `0x04DD5FA0`).
- Prior-art live-proven route (KB/co-op): cached EntityBuilder clone + pad slot force; co-op reference
  `phase1.cpp:481-564, 1575-1616, 8415-8444`, `World.cpp:22-45`, `EntityBuilder.cpp:9-12`,
  `RowSelector.cpp:7-10`, `DuplicationManager.cpp:9-18` (citations as carried in the v1 card).
- Known CORE-V3B deviations from v1 (carried from CORE-V2B; do not assume v1 events): route string is
  `"clone"` in `spawn_begin`/`spawn_result`/`clone_info` and `route:"cached_builder_clone"` (+
  `clone_route:"clone"`) in the `spawn` alias event; there are no `visual_check` or `inventory_snapshot`
  journal events (executor notes/screenshots); `clone_info` is logged immediately at spawn (no separate
  0.5 s actor position sample); `actor_check` runs every ~5 s from t_ms≈5000 while the clone is alive in
  the active world (no position fields, no class id `0x0984415E`); the spawn runs on the worker thread
  (thread-safety of `AddEntity`/`Duplicate`/`BuildEntityWithSelector` off the main thread is unproven —
  notes §7.2). CORE-V3B also adds plain log line `[Hotkeys] armed after first in-world poll` (not a journal
  event) and replaces the live route-byte re-read with the pre-install snapshot comparison.

## Procedure (numbered; deterministic; executor steps)
1. **Setup.** Verify this card's sha256 against `oracles\FREEZE-v5.json`; back up saves; write
   `manifest-pre\`; render `work\phase3\templates\v5\P2.ini` (replace `LOGDIR_PLACEHOLDER`), copy rendered
   ini + sha256 into the run dir; record tool versions, run ID, UTC start in `notes.md`. Install only the
   user-approved `AC4LivingCaribbean.asi` (CORE-V3B sha `955cae07…9404f`, 712,704 B) + rendered
   `AC4LivingCaribbean.ini`. Launch `AC4BFSP.exe` offline SP; record PID and UTC; confirm `exe_gate` MATCH
   (`asi_sha256` = CORE-V3B sha, `hooks_installed=1` reflects the P2 pad hook). **Do not press any hotkey
   (F7/F8/F9/F10/F4) before the first in-world poll** — hotkeys are disarmed until then and keys pressed
   before arming are ignored.
2. **Init evidence (before any spawn).** In `oracle-journal.jsonl` confirm:
   - `route_verify` for all 9 route VAs with `va`, `name`, `bytes`, `expected`, `match` (each must be
     `match=1`; CORE-V3B compares the pre-install 9-VA snapshot captured before hook install, so
     `0x00744CF0` is expected `match=1` on `558bec83ec085356`; `0x00A2D5A0` carries `begin_args:"1,0"`,
     `begin_args_source:"coop"`);
   - `pad_hook_verify{va:"0x00744CF0",bytes:"558bec83ec08",expected,match:1,stolen_len:6}` and
     `pad_hook_installed{va:"0x00744CF0",method:"e9_trampoline",stolen_len:6,candidate:"pad_hook",installed_hooks:1}`.
   Any `match=0` or missing `pad_hook_installed` → the build refuses to spawn; stop and record FAIL
   (dependent check; do not patch/guess addresses). Also expect **no** `spawn_error` before `in_world_enter`
   (spurious boot F7 edge fixed by hotkey arming): if one appears, record it as a deviation in notes and
   apply the stop rule / criterion 3 as written.
3. **Enter the active world (save load required).** Do not press any hotkey before the first in-world poll.
   Wait for the first in-world poll (boot/front-end world: `in_world_enter`, `active_world=0`; this world
   never counts); the plain log should show `[Hotkeys] armed after first in-world poll` at this first
   in-world poll (record it; no new journal event). The **user** then loads the designated town/Havana land
   save; the journal must show `world_transition` → `active_world_enter{world_ptr,player_ptr,
   start_world_ptr,world_seq}` with `world_ptr != start_world_ptr`. Keep the game window focused; the user
   stands still so the 2 m offset is visibly beside the player.
4. **Record HUD inventory baseline.** In `notes.md` record the HUD money, ammo and HP values exactly as
   displayed before the spawn (the build has no money/ammo journal event). Optional: HUD screenshot file
   name/UTC in notes.
5. **Auto spawn (single).** The plugin attempts the clone spawn ~1.5 s after `active_world_enter`: record
   UTC of `spawn_begin{route:"clone",player_ptr,world_ptr,auto:1,offset:[x,y,z]}`. Expected on success (one
   and only one):
   - `spawn_result{route:"clone",rc:0,entity_ptr,added:1,builder_ptr,selector_ptr,dup_sel_ptr,
     dup_sel_begin_rc,builderHC_ptr,builderID,builder_reloaded,entity_vtable,world_ptr,player_ptr,
     player_unchanged:1,player_pos_readable:1,pos_write_ok:1}`;
   - `clone_info{entity_ptr,vtable,kind,role,pos_readable,pos_x,pos_y,pos_z,req_x,req_y,req_z}`;
   - `spawn` (alias event): `route:"cached_builder_clone"`, `clone_route:"clone"`, `builderID`,
     `selector_ptr`, `builderHC_ptr`, `builder_reloaded`, `dupSel_ptr`/`dup_sel_ptr`,
     `begin_rc`/`dup_sel_begin_rc`, `rc:0`, `entity_ptr`, `entity_vtable`, `added:1`, `offset_requested`
     (`"x,y,z"`), `player_pos` (`"x,y,z"`), `entity_pos` (`"x,y,z"`), `world_ptr`, `player_ptr`,
     `player_unchanged:1`.
   If no spawn has occurred within 10 s of `active_world_enter`, press **F7** once (manual spawn; only after
   the active world is ready — post-arm F7 edges outside the active world still log `spawn_error`; record
   in notes) — the retry must still yield one and only one successful `spawn_result{added:1}`/`spawn`. Any
   `spawn_error{stage,code,detail}` without a final successful spawn, or a second added entity → FAIL with
   the exact event. If `spawn_error{stage:"pad_hook",code:"not_installed"}` or `stage:"route_verify"` →
   no spawn happened; stop, FAIL (inventory untouched).
6. **Position check (spawn-time).** From the `spawn`/`clone_info` event compute the Euclidean distance
   between `spawn.entity_pos` (or `clone_info.pos_x/y/z`) and `spawn.player_pos + spawn.offset_requested`
   (or `clone_info.req_x/y/z`); record both points, the offset, the distance and formula in `notes.md`.
   Must be ≤ 1.0 m. (The build logs `clone_info` at spawn only; there is no separate 0.5 s position sample
   — record this deviation in results; use `pos_readable:1` as the readback flag.)
7. **Pad safety.** After `spawn_result`/`spawn`, expect a `pad_forced` event emitted by the pad detour
   during enrollment: fields `slot`, `pad_forced_slot`, `player_pad_slot`, `player_pad_slot_before`,
   `player_pad_slot_after`, `player_slot_unchanged:1`. Verify `pad_forced_slot` in 0..7,
   `pad_forced_slot != player_pad_slot` (`player_pad_slot` = first non-null slot = player's pad),
   `player_pad_slot_before == player_pad_slot_after`, `player_slot_unchanged:1`. If no `pad_forced` line is
   observed (or `pad_forced_failed{reason:"no_empty_slot"}` appears, or the forced slot equals the player
   slot): **stop immediately**, close the game, restore saves from backup if needed, write FAIL.
8. **Hold ≥35 s; actor checks; optional despawn.** Keep the game focused and in the same active world with
   the clone alive for at least 35 s after spawn (do not press F8, do not load another save). While the
   clone is alive the build liveness-checks it every 250 ms and logs `actor_check` every ~5 s (`t_ms` ≈
   5000, 10000, 15000, 20000, 25000, 30000, 35000): fields `entity_ptr`, `entity_vtable`,
   `entity_readable`, `entity_eq_player` (literal 0), `getplayer_unchanged`, `human_or_ai_ptr`,
   `actor_component_nonzero`, `has_ai`, `health_ptr`, `kind`, `role`, `t_ms`, `world_ptr`, `player_ptr`.
   Record the `actor_check` with `t_ms` in [29000, 35000] (~30000). After that sample is journaled, the
   executor may press **F8** once to despawn (`despawn_result{entity_ptr,world_ptr,ok:1,
   removed_requested:1,reason:"key",exception_code}`) or skip F8 and close directly; record which.
9. **Screenshot (two humanoids).** Between t≈2 s and 25 s after spawn (clone alive, before despawn), take
   `work\phase2\runs\<run-id>\screenshots\P2-1-1.png` showing the live SP game viewport with two humanoid
   bodies: the original player and the new clone ~2 m to the side (offset +2 m X). Record UTC, file size
   and a short visible-content description (`visible=1|0`) in `notes.md` (the build emits no `visual_check`).
10. **HUD inventory after.** After the ≥35 s hold record HUD money, ammo and HP again in `notes.md` and
    compare with the step-4 baseline (optional HUD after screenshot path/UTC).
11. **Clean exit.** Close the game window normally (WM_CLOSE; do not kill by name). Record close UTC and
    process exit time (must exit within ≤20 s, no crash dump, window responsive throughout). Expect
    `clean_exit{reason:"detach",uptime_ms,in_world_seen,in_world_ms,hooks_restored,ring_dropped,
    census_samples}` (check field `"P1"`); if absent, accept normal window-close with the last journal
    event timestamp + exit evidence recorded in notes (same rule as P1-3). No `overlay_*` events are
    expected (P5 off).
12. **Manifests / saves compare.** Write `manifest-post\`; verify prior-art/exe/co-op/`coop_ui`/`*.forge`
    hashes identical to `manifest-pre\` (only our `.asi`+`.ini` added); compare the save folder and list
    every changed/added/removed file with sizes/sha256 in notes; attribute game-owned save updates to the
    game's own load/exit behaviour (do not claim the plugin wrote saves — it has no save-write path).
    Restore backup only on crash/corruption/user request.

## PASS criteria (numbered binary statements; all required for P2-1-v5 PASS)
1. **Prerequisites:** gate `MATCH` with journal `asi_sha256` = `955cae07f08cc1cde22dafb2276d65a35a8b420a3b99492e53453be5ad79404f`
   (712,704 B CORE-V3B build), card sha256 equals `FREEZE-v5.json`, run dir under `work\phase2\runs\<run-id>\`
   with rendered v5 template keys, `AllFeatureSubsystems=0`; user approval + backup + `manifest-pre\`
   recorded; active world entered via `world_transition` → `active_world_enter` after the user loaded the
   save (boot/front-end world samples do not count). Co-op state recorded (`inert_unarmed` baseline
   accepted; no P1-1 PASS required).
2. **Route + pad hook byte verification:** `route_verify` lines for all 9 route VAs (`0x0054D4D0`,
   `0x0070E810`, `0x0070E860`, `0x0070E880`, `0x00A2D5A0` with `begin_args:"1,0"`/`begin_args_source:"coop"`,
   `0x007A3BD0`, `0x005FAC00`, `0x00A2F320`, `0x00744CF0`) each with `match=1` (CORE-V3B compares the
   pre-install snapshot captured before hook install); `pad_hook_verify` with `va:"0x00744CF0"`,
   `bytes:"558bec83ec08"`, `match:1`, `stolen_len:6`; `pad_hook_installed` with `candidate:"pad_hook"`,
   `installed_hooks:1`.
3. **Exactly one successful spawn:** exactly one `spawn_result` with `route:"clone"`, `rc:0`, `added:1`,
   non-null/readable `entity_ptr`, non-null `builder_ptr`, `selector_ptr`, `dup_sel_ptr`, `builderHC_ptr`,
   `builder_reloaded` 0|1, `player_unchanged:1`, `player_pos_readable:1`, `pos_write_ok:1`; and the
   matching `spawn` alias event for the same `entity_ptr` with `route:"cached_builder_clone"`,
   `clone_route:"clone"`, `rc:0`, `added:1`, non-empty `builderID`, `selector_ptr`, `builderHC_ptr`,
   `builder_reloaded`, `dupSel_ptr`, `begin_rc`, `entity_vtable`, `offset_requested`, `player_pos`,
   `entity_pos`; `spawn_begin{route:"clone",auto:1,offset}` present for the same spawn. No second
   `spawn_result` with `added:1` in the run; no `spawn_error` without a subsequent successful spawn.
4. **Offset error ≤ 1.0 m:** at spawn, `pos_readable:1` and the Euclidean distance between `entity_pos`
   and `player_pos + offset_requested` (equivalently `clone_info` `pos_x/y/z` vs `req_x/y/z`) is
   **≤ 1.0 m**; measured value and formula recorded in results.
5. **Actor at ~30 s:** an `actor_check` with `t_ms` in **[29000, 35000]** (~30000) shows `entity_ptr` equal
   to the spawned entity, `entity_readable:1`, `entity_eq_player:0`, `entity_ptr != spawn.player_ptr`,
   `getplayer_unchanged:1`, `entity_vtable:"0x01E4CE90"`, `actor_component_nonzero:1`, `has_ai:1`
   (record `human_or_ai_ptr`, `health_ptr`, `kind`, `role`, `t_ms`). Clone stays readable ≥30 s: no
   `despawn_result` (except an executor F8 press after the ≥30 s sample), liveness loss, world change or
   `spawn_error` before that sample.
6. **Screenshot shows two humanoids:** `screenshots\P2-1-1.png` exists, is non-empty PNG, captured between
   t≈2 s and 25 s after spawn, and visibly shows the live SP game with two humanoid bodies (original player
   + new clone ~2 m to the side); notes record path, UTC and description. (Executor-observed; no
   `visual_check` event is emitted.)
7. **Pad safety:** `pad_forced` present with `pad_forced_slot` in 0..7, `pad_forced_slot !=
   player_pad_slot_before` (`player_pad_slot`), `player_pad_slot_after == player_pad_slot_before`,
   `player_slot_unchanged:1`; no `pad_forced_failed`.
8. **HUD inventory unchanged:** executor notes record HUD money, ammo and HP after == before (no missing
   inventory items observed); no inventory loss reported. (Executor-observed; the build has no money/ammo
   event — notes (+ optional HUD screenshots) are the evidence.)
9. **No crash/hang + clean exit:** no crash dump, no hang (window responsive), process alive through the
   ≥35 s hold, then normal window close and exit within ≤20 s; journal `clean_exit` (outcome info) or, if
   absent, last journal event timestamp + normal WM_CLOSE exit evidence recorded in notes.
10. **Manifests / saves:** prior-art/exe/co-op/`coop_ui`/`*.forge` hashes in `manifest-post` identical to
    `manifest-pre` (only our `.asi`+`.ini` added); every save-folder change listed in notes and attributed
    to game-owned load/exit updates (no unexplained save change; crash/corruption would require restore);
    plugin wrote only the run-dir logs (no game-dir state written; P6 off).

## FAIL / stop criteria & rollback
- Any crash/hang/abnormal exit/new crash dump or inventory loss → stop immediately, capture journal/log/
  screenshot, restore saves from backup, write **FAIL** with the measured reason in
  `oracles\results\P2-v5.md`; do not retune or retest for green.
- `route_verify`/`pad_hook_verify` mismatch (`match=0`) or missing `pad_hook_installed` → the build must
  refuse to spawn; do not spawn by any other means; record FAIL for P2-1 and stop.
- No `pad_forced` line, `pad_forced_failed`, or forced slot equal to the player slot → stop immediately,
  close the game, restore backup, record FAIL.
- `spawn_error{stage,code,detail}`, no entity added, a second added entity, entity unreadable,
  `has_ai:0` at the ~30 s `actor_check`, offset > 1.0 m, clone gone before 30 s, screenshot not showing
  two humanoids, or HUD inventory changed → record FAIL for P2-1 with exact event/measured value; do not
  weaken thresholds.
- A PASS criterion not met → FAIL that check with measured value; do not reinterpret evidence.
- Rollback: if the clone is alive and the game responsive, F8 (or close the game); restore the save folder
  from backup if a crash/corruption/inventory-loss occurred; remove only our `.asi`+`.ini` if the user
  asks (record post-run manifests); prior-art files must remain hash-identical to `manifest-pre`.

## Deferred / UNPROVEN (NOT part of v5 PASS; BLOCKED/UNPROVEN — do not run inside this card)
- **P2-2 FightSettings elite template:** `fightsettings_live`, `offsets_read`, private variant copy,
  `variant_readback`, `restored`, `after_sha256` — not implemented in CORE-V3B (`P2_2_FightSettingsProbe`
  nonzero → `config_gap`). UNPROVEN/BLOCKED.
- **P2-3 10 spawn/despawn cycles:** `census_baseline`, `cycle_spawn`, `cycle_census`, `cycles_done`,
  orphan/inventory cycle checks — not implemented (`P2_3_Cycles` nonzero → `config_gap`); only manual
  F7/F8 spawn/despawn exists. UNPROVEN/BLOCKED.
- **Route B `chosen_character`:** not implemented (`spawn_error{stage:"route_verify",code:"unsupported_route"}`
  + `config_gap`). UNPROVEN.
- Not emitted by the build (executor/notes substitute as stated above): `visual_check`,
  `inventory_snapshot`, class id `0x0984415E` log field, 0.5 s actor position sample (spawn-time
  `clone_info`/`spawn` is used), `P2_1_HoldSeconds` timer (hold is executor timing).
- Worker-thread spawn (`AddEntity`/`Duplicate`/`BuildEntityWithSelector` off the main thread) is
  thread-safety-unproven until a live result exists (`CORE-V2-NOTES.md` §7.2); this card tests it live
  but makes no claim before the run.

## Fallback card / next card
- If byte verification fails or no spawn occurs (`spawn_error`), or the spawn crashes/hangs: stop P2 spawn
  tests in Phase 2; freeze a new **P2b** card for a main-thread-queued spawn hook or alternate pad/enrollment
  route before any further spawn attempt (no unverified writes/addresses in this card). If the clone
  spawns but does not render or despawns early, record FAIL; P3-v5 is then not attempted on spawn evidence
  from a passing run. No fallback result is implied by this card; a fallback card must be frozen before use.

## Evidence artifacts
- `work\phase2\runs\<run-id>\oracle-journal.jsonl` — base fields (`ts_utc,pid,module,asi_sha256,
  exe_sha256,card,check,event,outcome`) + events: `exe_gate`, `world_transition`, `active_world_enter`,
  `route_verify` ×9, `pad_hook_verify`, `pad_hook_installed`, `spawn_begin`, `spawn_result`, `spawn`,
  `clone_info`, `actor_check` (t_ms 5000..35000), `pad_forced`, `despawn_result` (if F8), `spawn_error`
  (must be absent), `clean_exit`. (CORE-V3B events also in the plain log: `[Route] verify`, `[Hook]
  pad_verify`, `[Spawn] spawn_begin/spawn_result/clone_info/event=spawn/actor_check`, `[Pad] pad_forced`;
  expected plain line `[Hotkeys] armed after first in-world poll` at the first in-world poll.)
- `work\phase2\runs\<run-id>\AC4LivingCaribbean_<pid>.log`, `screenshots\P2-1-1.png`, rendered
  `AC4LivingCaribbean.ini` (+sha256), `manifest-pre\`, `manifest-post\`, `notes.md` (user approval, co-op
  baseline `inert_unarmed`, PID, timeline/UTCs, HUD money/ammo/HP before/after, distance computation,
  screenshot description, hotkey-arming line observed, exit evidence, save-diff attribution).
- `oracles\results\P2-v5.md`: copied result table + verdicts + evidence paths + deviations (v1/v2 result
  files and frozen v1/v2 cards remain untouched).

## Result table (to be copied to `oracles\results\P2-v5.md`; do NOT edit here)
| Check | Verdict (PENDING/PASS/FAIL/BLOCKED) | Evidence (journal lines/files/screenshot) | Measured value / reason |
|---|---|---|---|
| P2-1-v5 Route A clone spawn + pad safety + actor ≥30 s + screenshot/HUD inventory + clean exit | PENDING | | |
| P2-2 FightSettings elite template probe | BLOCKED (deferred; not implemented in CORE-V3B — UNPROVEN, not part of v5 PASS) | | |
| P2-3 10 spawn/despawn cycles | BLOCKED (deferred; not implemented in CORE-V3B — UNPROVEN, not part of v5 PASS) | | |
| Route B `chosen_character` spawn | BLOCKED (deferred; not implemented — UNPROVEN) | | |
