# P3-v5 — Observer/entity snapshot + clone engagement evidence (frozen probe card, v5)

| Field | Value |
|---|---|
| **Card ID** | `P3-v5` |
| **Title** | P3-1 re-scoped on CORE-V3B: clone spawned ~6 m, 1 Hz `entity_snapshot`/`p3_sample` ≥30 s with `read_errors=0` and `clone_ptr`, authorized read-only health-setter detours + binding, and engagement criterion = player HP drop ≥1 LifePoint within 30 s via `player_health_setter` `hook_event`/`health_crosscheck` + `health_bind{is_player:1}`; P3-2/P3-3 deferred UNPROVEN |
| **Phase** | `1` (runtime probe pack; phase-2 run root `work\phase2\runs\`) |
| **Version** | `v5` (frozen) |
| **Frozen UTC** | `2026-12-21T03:06:09Z` |
| **Status** | `PENDING` (authoring state; never claim passed in a card) |
| **Executor** | role / session (filled by executor) |

> **Live executor rule:** explicit **user OK** required before installing `AC4LivingCaribbean.asi`/`.ini`
> or launching `AC4BFSP.exe` (recorded in the run `notes.md`). Offline single-player only; `AC4BFMP.exe`
> out of scope; never touch anti-cheat/DRM/ownership/online; never edit the exe, saves or prior-art files
> (`dinput8.dll`, `AC4Coop.*`, `coop_ui\`, `ZZ_AC4Mods*`, Community Patches, `*.forge`). Install only our
> `.asi` + `.ini`; back up saves and write pre/post manifests; kill only by recorded PID. Every address
> below is **STATIC (UNVERIFIED LIVE)** unless marked prior-art live-proven. PASS criteria binary; never
> edit this frozen card after a result (version a new card instead). **Perception/engagement of a spawned
> actor is unproven** (`README-REVIEW.md:33,114-116` as carried by v1): `no_engagement_damage_observed` is
> an acceptable, expected FAIL outcome and must be recorded honestly.
>
> **v5 scope + version note (PM decision, CORE-V3B build):** This v5 card supersedes the v2 card
> `oracles\P3-ai-perception-v2.md` only for the **build pin** (CORE-V3B `712,704 B` / sha
> `955cae07…9404f`) and the **documented procedure wording changes** below; every PASS criterion and
> threshold is identical to v2 (**no PASS criterion is weakened**). The frozen v2 results remain as
> written: `oracles\results\P2-v2.md` is **FAIL** on CORE-V2B (criterion 2: `route_verify` for the pad-hook
> VA `0x00744CF0` read our own E9 patch → `match=0` → spawn refused; boot `spawn_error` also logged; run
> stopped at procedure step 2) — cited here as **prior evidence only**; **P3-v2 was never run**; P4-v2 was
> never run. A **P2-v5 run is pending/planned** (do not claim P2-v5 results in this card): this P3-v5 run
> must itself satisfy the spawn/pad-hook criteria in this card (it spawns its own clone with the same pad
> hook and route byte-verification). This card explicitly authorizes the two concurrent read-only
> health-setter detours (`0x019FB4C0`, `0x0115ACC0`) together with the 1 Hz entity-list poll/snapshot
> (supersedes the v1 "one hook at a time / never both" wording; v1 keys `P3_ObserveMethod` are
> informational only). IN SCOPE = **P3-1-v5** only (observer hooks + entity snapshot + clone evidence +
> player-HP-drop engagement criterion). NOT part of v5 PASS, deferred and **UNPROVEN/BLOCKED**: **P3-2**
> scripted FightManager/StartFight aggro, **P3-3** guard patrol FSM/crowd observation, and a full
> fight/reaction/perception mechanism proof (the build has no fight/reaction hooks; engagement is
> inferred from HP-drop evidence only). The v1 card `oracles\P3-ai-perception.md` and v2 card/file remain
> untouched.
>
> **v5 note (PM decision, CORE-V3B build):** this v5 card supersedes the v3 card only for the **build
> pin** (CORE-V3B `712,704 B` / sha `955cae07f08cc1cde22dafb2276d65a35a8b420a3b99492e53453be5ad79404f`),
> the template reference (`work\phase3\templates\v5\P3.ini`) and the result/freeze references
> (`oracles\FREEZE-v5.json`, `oracles\results\P3-v5.md`); every PASS criterion and threshold is
> identical to v2/v3 (**no PASS criterion is weakened**). The v3 card/template were frozen on CORE-V2C
> (`619,008 B`, sha `ec9eea80…f4a950`) and were **never run** (no v3 result exists; the only recorded P2
> result remains `P2-v2` FAIL on CORE-V2B, fixed in CORE-V2C). CORE-V3B = CORE-V2C live-defect fixes +
> Phase-3 feature modules (all `[Features]` flags default OFF; no `[Features]` key in this template) +
> default borderless display (`[Display] Fullscreen=0 Borderless=1`, applied by the build; no `[Display]`
> section needed in the template). Exact expected live signatures on CORE-V3B: `route_verify` 9/9
> `match:1` including pad-hook VA `0x00744CF0`; `pad_hook_verify`/`pad_hook_installed` unchanged;
> `observer_hooks_installed` expected `observer_hooks:2, hooks_installed_total:3` (2 observer + 1 pad hook).
> **CORE-V3B fixes + expected live signatures (`work\phase2\core\CORE-V2-NOTES.md` §"CORE-V3B (live-defect
> fixes)", `work\phase2\core\CORE-V3B-report.md`):** (1) `CaptureRouteVasBeforeHooks()` snapshots the
> 8-byte prologues of the 9 route VAs **before any hook is installed**, and `VerifyRouteVas()` compares
> that pre-install snapshot — expect **9/9 `route_verify match:1`** (including `0x00744CF0` prologue
> `558bec83ec085356`), unchanged `pad_hook_verify{va:"0x00744CF0",bytes:"558bec83ec08",match:1}` +
> `pad_hook_installed{candidate:"pad_hook",installed_hooks:1}`, and the two health-setter detours
> unchanged (`hooks_installed_total:3` expected: 2 observer + 1 pad hook). (2) Hotkeys are **armed only
> after the first successful in-world poll**: expect the plain log line `[Hotkeys] armed after first
> in-world poll` (no new journal event) and **no boot `spawn_error` before `in_world_enter`**. The
> spurious boot F7 edge is fixed by hotkey arming; the executor must **not** press F7/F8/F10/F9/F4 before
> the first in-world poll — keys pressed/held before arming are ignored (a held key yields no edge until
> released + pressed again); after arming, behavior is unchanged. Event order and
> `pad_hook_verify`/`pad_hook_installed` are unchanged from CORE-V2B.

## Prerequisites (all must be true or card is BLOCKED)
- [ ] **User approval** recorded in `notes.md`: explicit OK to install our `.asi`+`.ini`, launch
      `AC4BFSP.exe` offline SP, load the designated town save, spawn a clone at +6 m, let it stand/act
      naturally, take screenshots, and record HUD/HP observations.
- [ ] **Co-op prerequisite waived (PM decision; `MODLOG.md` §6/§9):** offline SP mod, no co-op features;
      `AC4Coop.asi`/co-op code are prior-art environment only. Accepted baseline **`coop_state =
      inert_unarmed`** (`oracles\results\P1.md` P1-1 v1, PID 9804). P1-1 PASS is **not** required; do not
      re-arm/edit co-op files. Record observed co-op state in notes.
- [ ] **Prior Phase-1 results (v1, build `21b9eca9…54180`):** **P1-2 PASS** and **P1-3 PASS** (candidate
      `event_send` `0x00A014A0`) in `oracles\results\P1.md`. P1-4 v1 FAIL is expected for the old build;
      the CORE-V2 census fix (`work\phase2\core\configs\P1-4-fix.ini`) is run separately (not a
      prerequisite). Note for this card: the `entity_snapshot` and health→entity binding rely on the same
      fixed entity-list walk (`hc = data[i*4]`, `obj = hc->m_Object`) introduced by CORE-V2; a P1-4-fix
      result is contextual only.
- [ ] **P2 evidence (prior + pending):** cite `oracles\results\P2-v2.md` — **P2-v2 FAIL on CORE-V2B**
      (`route_verify` `0x00744CF0` `match=0` pad-hook self-patch ordering + boot `spawn_error`; prior
      evidence only, not a P3-v5 result). A P2-v5 run is pending/planned; if a P2-v5 result/evidence path
      exists when this run starts, cite it, otherwise record that it is pending — **this run must itself
      satisfy the spawn/pad-hook criteria below** (it spawns its own clone with the same pad hook and
      route byte-verification). P2-v5 PASS is not a precondition for executing P3-v5, but P3-1-v5 PASS
      requires the spawn criteria in this run.
- [ ] **Backup + hash manifest:** save folder backed up (`tools\save-backup.py backup` /
      `AC4Coop_save_backup` pattern); pre-run sha256 manifest of save folder and game-dir baseline
      (`dinput8.dll`, `AC4Coop.*`, `known_builds.txt`, `*.forge`, `ZZ_AC4Mods*`, `coop_ui\`) in
      `work\phase2\runs\<run-id>\manifest-pre\`; run dir created (e.g. `work\phase2\runs\P3-v5-1\`).
- [ ] **Exe sha gate:** `AC4BFSP.exe` sha256 `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150`
      (45,056,040 B); journal `exe_gate` verdict `MATCH`; `AC4BFMP.exe` not involved.
- [ ] **Build under test (CORE-V3B):** `AC4LivingCaribbean.asi` **712,704 bytes**, sha256
      **`955cae07f08cc1cde22dafb2276d65a35a8b420a3b99492e53453be5ad79404f`** (CORE-V3B; commit marker
      `4d2f0b7`, tree `8d3e4e8`; static build/offline selftests only — live-unverified); journal
      `asi_sha256`/`[Build]` must show it; any other build = BLOCKED (including CORE-V2B `307b…d107`).
- [ ] **Run root:** `[Core] LogDir` absolute under `work\phase2\runs\<run-id>\` (rendered from
      `LOGDIR_PLACEHOLDER`); `AllFeatureSubsystems=0`; P6 off (no `StatePath` used; plugin default
      `<asi dir>\state\...` never used).
- [ ] **Config / template:** copy `work\phase3\templates\v5\P3.ini` (v5 copy; keys identical to the frozen
      v2 `P3.ini`, only comment headers updated to CORE-V3B) as `AC4LivingCaribbean.ini`, replace
      `LOGDIR_PLACEHOLDER`, keep all other keys exactly (listed below); copy rendered ini + sha256 into the
      run dir.
- [ ] **Frozen check:** sha256 of this card equals `oracles\P3-ai-perception-v5.md` in
      `oracles\FREEZE-v5.json` (v1/v2 files and `FREEZE-v1.json`/`FREEZE-v2.json` untouched). Copy the
      result table to `oracles\results\P3-v5.md`; never edit this card.

## Config / template
Template `work\phase3\templates\v5\P3.ini` (`LOGDIR_PLACEHOLDER` → absolute run LogDir):
```ini
[Core]
ExpectedExeSha256=bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150
GateTestMismatch=0
LogDir=LOGDIR_PLACEHOLDER
[Probe]
Card=P3
P1_1_Enable=0
P1_2_GateMismatch=0
P1_3_Candidate=none
P1_4_Enable=0
AllFeatureSubsystems=0
ActionKeyVK=120
P3_SpawnRoute=cached_builder_clone
P3_1_Enable=1
P3_1_ObserveSeconds=30
P3_2_ScriptedAggro=0
P3_3_PatrolObserve=0
P3_ObserveMethod=poll
P2_Enable=1
P2_AutoSpawn=1
P2_SpawnKeyVK=118
P2_DespawnKeyVK=119
P2_OffsetX=6.0
P2_OffsetY=0.0
P2_OffsetZ=0.0
Observe_Enable=1
Observe_EventSend=0
Snapshot_Enable=1
```
Key behaviour (CORE-V3B, verified in `log.cpp`/`probe.cpp` + `CORE-V2-NOTES.md` §CORE-V3B):
- `P3_1_Enable=1` sets `p3Requested` (enables the 1 Hz `p3_sample` window) and also implies
  `P2_Enable=1`, `P2_AutoSpawn=1`, `Observe_Enable=1`, `Snapshot_Enable=1`; the explicit keys keep the
  rendered config self-documenting. `P3_1_ObserveSeconds=30` bounds `p3_sample` to 30 s after clone spawn.
- `P3_SpawnRoute=cached_builder_clone` and `P3_ObserveMethod=poll` are parsed but informational in this
  build (clone route is the only implemented route; both health detours + 1 Hz poll run concurrently).
  `P3_2_ScriptedAggro=0` / `P3_3_PatrolObserve=0` (any nonzero → `config_gap`; no aggro/patrol code).
- `P2_Enable=1` installs the mandatory pad hook (`0x00744CF0`) and `P2_AutoSpawn=1` spawns one clone
  ~1.5 s after first active-world enter at offset `6.0,0.0,0.0` m from the player matrix position
  (`P2_SpawnKeyVK=118` F7 = manual retry; `P2_DespawnKeyVK=119` F8 = `RemoveEntity` `0x0070E880`). On
  CORE-V3B the 9 route-VA prologues are snapshotted **before** any hook is installed, so `route_verify`
  compares original bytes (expected 9/9 `match:1`).
- `Observe_Enable=1` installs two read-only health-setter detours: `health_setter` `0x019FB4C0` and
  `player_health_setter` `0x0115ACC0` (stolen 6 bytes `55 8B EC 56 8B F1` each), runs the 1 Hz
  health→entity binding map, `entity_snapshot` 1 Hz, and the read-only player HP poll
  (`health_crosscheck source:"player_poll"`). `Observe_EventSend=0` (no `event_send` detour).
- `ActionKeyVK=120` (F9) emits `scenario_action{action:"key_120",in_world,uptime_ms}` markers (journal
  check `"P1"`; no gameplay effect) — optional timestamp markers only.
- **Hotkey arming (CORE-V3B):** F7/F8/F9 key edges are ignored until the first successful in-world poll
  arms hotkeys; the plain log then contains `[Hotkeys] armed after first in-world poll` (no new journal
  event). Keys pressed/held before arming are ignored (a key held at arm time yields no edge until
  released and pressed again). Do not press F7/F8/F9 before the active world is ready; after arming,
  behavior is unchanged (an F7 edge outside the active world still logs `spawn_error`).
- `P1_1_Enable=0`, `P1_3_Candidate=none`, `P1_4_Enable=0`: only the P2 pad hook + 2 observer hooks are
  installed (`hooks_installed_total` = 3 expected).

## Static inputs (all addresses STATIC / UNVERIFIED LIVE unless marked prior-art live-proven)
- Source of truth: `work\phase2\core\CORE-V2-NOTES.md` §2, §3.1, §3.2, §3.3, §4, §5 (P3), §7, §10, §11 and
  §"CORE-V3B (live-defect fixes)"; `work\phase2\core\CORE-V3B-report.md`; `work\phase2\gap\cards-vs-build.md`
  (P3 section); v1 card `oracles\P3-ai-perception.md`; v2 card `oracles\P3-ai-perception-v2.md`.
- Hook targets (static prologues verified against exe sha `bc11ad79…ab5150`): `health_setter`
  `0x019FB4C0` (`55 8B EC 56 8B F1`), `player_health_setter` `0x0115ACC0` (`55 8B EC 56 8B F1`); v1 claim
  background for the health setter `0x0115ACC0` (player health setter used in P1-3 live cross-check:
  `oracles\results\P1.md` `health_crosscheck` player 105→85) and Entity vtable `0x01E4CE90` (**M03-001**
  from v1 card). The pad hook `0x00744CF0` (**M16-012**) and route VAs are listed in
  `oracles\P2-spawn-elite-v5.md`.
- `entity_snapshot` classification (static from `probe.cpp`, same table as census): kind=(v&7),
  role=((v>>3)&0x3F) from `entity+0x9C`; soldier = kind 3 + fighter role {1,3,5,6,15,16,17,23,25,28};
  civilian = kind 2 + role 2; else other. Entity list at `world+0x80` (data ptr at +0, int32 size at
  +4); entry `hc = *(u32*)(data+i*4)`, `obj = *(u32*)hc` (`HandleContainer::m_Object`); walk capped at
  1024 entries; up to 32 soldier entries logged; positions = floats at `entity+0x40/+0x44/+0x48`; health
  service resolved via `entity+0xE8` → AI `+0x1C` → service array `ai+0x70`/count u16 `ai+0x76` (≤64),
  service vtables `0x0269BBF8` (CSrvPlayerHealth) / `0x02712F60` (CSrvNPCHealth). All reads guarded; no
  writes. All STATIC/UNVERIFIED LIVE until this run.
- Health hooks are read-only detours that log typed `hook_event` and `health_crosscheck`; the plugin
  never calls FightManager/StartFight/group/reaction functions (`0x71C1F0`, `0x01625330`, `0x01342F70`,
  `0x01622990`, `0x015B37E0`) — that capability is not present in this build (§11).
- Known CORE-V3B gaps vs v1 (carried from CORE-V2B; do not expect v1 events): no `p3_engagement`,
  `p3_1_result`, `scripted_aggro` event, `patrol_change`, `crowd_update`; `p3_sample.fight_active` is
  constant `0` with `fight_active_note:"not_measured_in_this_build"` (not a measurement of no fight);
  `p3_sample.scripted_aggro_used:0` is a constant field; `hook_verify`/`hook_installed`/`hook_event`/
  `health_crosscheck` carry journal `check:"P1-3"` (candidate names `health_setter`/
  `player_health_setter`), `health_bind`/`entity_snapshot`/`p3_sample`/`observer_hooks_installed` carry
  `check:"P3"`; `clean_exit` carries `check:"P1"`. CORE-V3B adds plain log line `[Hotkeys] armed after
  first in-world poll` (not a journal event) and pre-install route snapshot comparison.

## Procedure (numbered; deterministic; executor steps)
1. **Setup.** Verify card sha256 vs `FREEZE-v5.json`; back up saves; write `manifest-pre\`; render
   `work\phase3\templates\v5\P3.ini`; install user-approved `.asi` (CORE-V3B sha `955cae07…9404f`, 712,704 B)
   + `.ini`; launch `AC4BFSP.exe` offline SP; record PID/UTC and tool versions. Confirm `exe_gate` MATCH
   (`hooks_installed` = actual count, expected 3 with both health hooks + pad hook). **Do not press any
   hotkey (F7/F8/F9/F10/F4) before the first in-world poll** — hotkeys are disarmed until then and keys
   pressed before arming are ignored.
2. **Init hook events (before world entry).** Confirm in `oracle-journal.jsonl`:
   - `hook_verify` for `candidate:"health_setter"` with `va:"0x019FB4C0"`, `bytes:"558bec568bf1"`,
     `stolen_len:6`, `match:1`; and `hook_installed` for the same (`method:"e9_trampoline"`,
     `installed_hooks:1`);
   - `hook_verify` for `candidate:"player_health_setter"` with `va:"0x0115ACC0"`,
     `bytes:"558bec568bf1"`, `stolen_len:6`, `match:1`; and `hook_installed` for the same;
   - `observer_hooks_installed{npc_health_hook:1,player_health_hook:1,event_send_hook:0,observer_hooks:2,
     hooks_installed_total:3}` (record actual `hooks_installed_total`);
   - route + pad hook events required for the spawn: `route_verify` for all 9 route VAs with `match=1`
     (`0x0054D4D0`, `0x0070E810`, `0x0070E860`, `0x0070E880`, `0x00A2D5A0`, `0x007A3BD0`, `0x005FAC00`,
     `0x00A2F320`, `0x00744CF0`; CORE-V3B compares the pre-install 9-VA snapshot captured before hook
     install, so `0x00744CF0` is expected `match=1` on `558bec83ec085356`),
     `pad_hook_verify{va:"0x00744CF0",bytes:"558bec83ec08",match:1,stolen_len:6}`,
     `pad_hook_installed{candidate:"pad_hook",installed_hooks:1}`.
   Any `match=0` (including any `route_verify`) or missing health hook install → stop: record FAIL for
   P3-1-v5 (dependent hook) and do not spawn. (No `config_gap` for P3_2/P3_3 is expected; a `config_gap`
   line means the config is wrong.) Also expect **no** `spawn_error` before `in_world_enter` (spurious boot
   F7 edge fixed by hotkey arming): if one appears, record it as a deviation in notes and apply the stop
   rule / criterion 3 as written.
3. **User loads a town save; active world required.** Do not press any hotkey before the first in-world
   poll; the plain log should show `[Hotkeys] armed after first in-world poll` at this first in-world poll
   (record it; no new journal event). The user loads the designated Havana/town land save with guards and
   crowd in a guard-visible street; journal shows `world_transition` →
   `active_world_enter{world_ptr,player_ptr,start_world_ptr,world_seq}` (boot/front-end world never
   counts). Keep the game window focused. **Player instructions (perception-neutral):** the user stands
   still, does not crouch/hide, does not attack anyone, sends no input; the executor types no gameplay
   keys (F9 is optional as a marker only, after arming; F7/F8 only on retry/despawn). No scripted aggro is
   used (the build has no such code path; `P3_2_ScriptedAggro=0`).
4. **Spawn observation + markers.** ~1.5 s after `active_world_enter` the clone auto-spawns at +6.0 m from
   the player: record UTC of `spawn_begin{route:"clone",auto:1,offset}` and of `spawn_result{rc:0,added:1,
   entity_ptr}` / `spawn` (`route:"cached_builder_clone"`) / `clone_info{entity_ptr,kind,role,pos_*,
   req_*}`. If no spawn within 10 s, press **F7** once (only after the active world is ready — post-arm F7
   edges outside the active world still log `spawn_error`). If `spawn_error` occurs → record FAIL (spawn
   dependency) and stop. Record spawn-time offset error (≤1.0 m from `player_pos + offset_requested`,
   from `spawn`/`clone_info` fields). Confirm `pad_forced` (pad_forced_slot 0..7, player_pad_slot
   before == after, forced slot != player slot, `player_slot_unchanged:1`); if missing/unsafe → stop,
   restore backup, FAIL. Optional: press **F9** once at spawn as a timestamp marker
   (`scenario_action{action:"key_120",in_world:1,uptime_ms}`, journal check `"P1"`).
5. **30 s observation window (spawn t0 → t0+30 s).** Without touching the game, keep the clone alive in
   the active world and let the game run naturally for the 30 s window (do not despawn, do not load a
   save). Expected journal streams while active world:
   - `entity_snapshot` every ~1 s (`check:"P3"`): `world_ptr`, `player_ptr`, `entity_list_count`,
     `enumerated`, `soldiers`, `civilians`, `other`, `read_errors`, `soldier_entries` (≤32,
     `{entity_ptr,kind,role,health_ptr,has_ai,pos_readable[,pos_x,pos_y,pos_z]}`), `clone_ptr` (non-zero
     while the clone is alive, equal to the spawn `entity_ptr`); outcome `info` iff `read_errors==0`.
   - `p3_sample` every ~1 s for `t_s` 0..30 (`P3_1_ObserveSeconds=30`, `check:"P3"`): `t_s`, `t_ms`,
     `actor_ptr` (= spawn `entity_ptr`), `actor_alive:1`, `actor_state`, `has_ai`, `health_ptr`, `kind`,
     `role`, `player_hp`, `player_max_hp`, `player_hp_valid`, `fight_active:0`,
     `fight_active_note:"not_measured_in_this_build"`, `scripted_aggro_used:0`, `world_ptr`, `player_ptr`.
   - `actor_check` (P2 check) every ~5 s (t_ms ≈ 5000, 10000, …): `entity_ptr`, `entity_vtable`,
     `entity_readable`, `entity_eq_player`, `getplayer_unchanged`, `human_or_ai_ptr`,
     `actor_component_nonzero`, `has_ai`, `health_ptr`, `kind`, `role`, `t_ms`.
   - Health events: `hook_event` (`check:"P1-3"`, `candidate:"health_setter"|"player_health_setter"`,
     `source:"0x019FB4C0"|"0x0115ACC0"`, `args{this,edx,life_arg,life_before,life_after,max_life}`);
     `health_crosscheck` (`check:"P1-3"`; hook-sourced lines carry `source:"hook:<candidate>"`,
     `player_hp`, `npc_hp`, `life_before`, `life_after`, `life_arg`, `max_hp`, `this_ptr`; poll-sourced
     lines carry `source:"player_poll"`, `player_hp`, `npc_hp:null`, `player_max_hp`, `world_ptr`,
     `player_ptr`); `health_bind` (`check:"P3"`, `health_ptr`, `entity_ptr`, `kind`, `role`, `is_player`,
     `candidate`) logged on first match / change; `health_bind_unmatched{health_ptr,candidate,
     reason:"no_binding_yet"}` rate-limited (10 s/health ptr) before the map exists.
   - Record player HP baseline: from the first `p3_sample` with `player_hp_valid:1` (`player_hp`,
     `player_max_hp`) and/or the first `health_crosscheck` (`player_poll` baseline). Note the player
     max/starting HP.
6. **Engagement wait (within 30 s of spawn).** Watch for natural player damage (no forcing; the user does
   not attack; the clone/guards behave naturally). The moment player health drops, the journal records it
   in one or more of: `hook_event` candidate `player_health_setter` (`source:"0x0115ACC0"`,
   `args.life_before > args.life_after`, numeric), `health_crosscheck` with
   `source:"hook:player_health_setter"` (`life_after < life_before`), `player_poll`/`p3_sample.player_hp`
   change (HP drop ≥1). Record timestamps, `life_before`/`life_after`, `player_hp` series, and check
   `health_bind{is_player:1}` for the player health service (bind any time during the run; note
   `health_bind_unmatched` if no binding is logged). Optional: press **F9** once at the damage moment as a
   timestamp marker (no gameplay effect). Take screenshot `screenshots\P3-1-<n>.png`:
   - `P3-1-1.png` at t≈2–10 s after spawn: live game view with the clone visible near the player + HUD;
   - `P3-1-2.png` at or just after the damage event (or at the end of the 30 s window if the moment was
     not visually caught): live game view/HUD at that time;
   - optional `P3-1-3.png`… for later moments (actor turns/attacks). Record each file's path, UTC and
     short visible description in `notes.md`.
   If **no** player HP drop occurs within 30 s of spawn → record `no_engagement_damage_observed` → P3-1-v5
   **FAIL** (expected possible; do not extend the window, do not force aggro, do not count a test-run
   damage from before the spawn).
7. **Hold ≥60 s after last damage/observation.** After the 30 s window and at least 60 s after the last
   damage event (if damage occurred) and after the last observation/P3 sample, keep the game in the same
   active world with the window responsive (the user may idle; no new save load). Do not press F8 before
   this hold ends. Then, if the user/executor wants, press **F8** once to despawn
   (`despawn_result{entity_ptr,world_ptr,ok:1,removed_requested:1,reason:"key"}`) or close directly.
8. **Clean exit.** Close the game window normally (WM_CLOSE; never kill by name). Record close UTC and
   process exit time (≤20 s, no crash dump, responsive throughout). Expect `clean_exit{reason:"detach",
   uptime_ms,in_world_seen,in_world_ms,hooks_restored,ring_dropped,census_samples}` (check `"P1"`); if
   absent, accept normal window-close with last journal event timestamp + exit evidence recorded in notes.
9. **Manifests / saves compare.** Write `manifest-post\`; verify prior-art/exe/co-op/`coop_ui`/`*.forge`
   identical to `manifest-pre\` (only our `.asi`+`.ini` added); compare save folder and list every changed
   file with sizes/sha256, attributing game-owned save updates (load/exit) honestly; no unexplained save
   change; restore backup only on crash/corruption/user request. Also record the `overlay`-free log note
   (P5 off, no overlay events expected).

## PASS criteria (numbered binary statements; all required for P3-1-v5 PASS)
1. **Prerequisites:** gate `MATCH` with journal `asi_sha256` =
   `955cae07f08cc1cde22dafb2276d65a35a8b420a3b99492e53453be5ad79404f` (712,704 B CORE-V3B build), card
   sha256 equals `FREEZE-v5.json`, run dir under `work\phase2\runs\<run-id>\` with rendered v5 `P3.ini`
   keys, `AllFeatureSubsystems=0`; user approval + backup + `manifest-pre\` recorded; active world entered
   via `world_transition` → `active_world_enter` after the user loaded the save; co-op baseline
   `inert_unarmed` recorded; notes cite `oracles\results\P2-v2.md` as prior evidence and state whether a
   P2-v5 run/evidence exists (if the P2-v5 run is pending, say so; this run's own spawn evidence below is
   still required).
2. **Authorized observer hooks installed:** `hook_verify` `match=1` for `candidate:"health_setter"`
   (`va:"0x019FB4C0"`, `bytes:"558bec568bf1"`, `stolen_len:6`) and for `candidate:"player_health_setter"`
   (`va:"0x0115ACC0"`, `bytes:"558bec568bf1"`, `stolen_len:6`), each with `hook_installed`
   (`method:"e9_trampoline"`, `installed_hooks:1`); `observer_hooks_installed{npc_health_hook:1,
   player_health_hook:1, event_send_hook:0, observer_hooks:2, hooks_installed_total:3}` (actual value
   recorded; 2 observer + 1 pad hook). The concurrent read-only health detours + 1 Hz poll are explicitly
   authorized by this card.
3. **Spawn in this run:** route + pad hook verified (`route_verify` all 9 `match=1` — CORE-V3B pre-install
   snapshot comparison, `pad_hook_verify` `match=1` for `0x00744CF0` `558bec83ec08`, `pad_hook_installed`);
   exactly one successful spawn (`spawn_result{route:"clone",rc:0,added:1,entity_ptr,player_unchanged:1,
   pos_write_ok:1}` + matching `spawn` alias `route:"cached_builder_clone"` same `entity_ptr` +
   `clone_info`); offset error ≤ 1.0 m (recorded); `pad_forced` safe (`pad_forced_slot` 0..7, differs from
   player slot, player slot unchanged, `player_slot_unchanged:1`); no `spawn_error` at/after spawn.
4. **≥30 s of 1 Hz `entity_snapshot` with `read_errors=0` and clone present:** within the observation
   window `[spawn_ts, spawn_ts+32 s]` there are ≥28 `entity_snapshot` lines (1 Hz) spanning ≥30 s
   (earliest ≤ spawn_ts + 2 s, latest ≥ spawn_ts + 30 s); every snapshot in that window has
   `world_ptr`/`player_ptr` non-zero and equal to the active-world pointers of the spawn, `read_errors:0`,
   outcome `info`, `enumerated`/`entity_list_count`/`soldiers`/`civilians`/`other` logged (record counts
   and whether `entity_list_count > 1024` cap applied), and `clone_ptr` equal to `spawn_result.entity_ptr`
   on every sample with `ts_utc` ≥ spawn_ts + 1 s in the window (a zero/absent `clone_ptr` after spawn
   = **FAIL**). Record whether the clone appears in `soldier_entries` (it is listed only if classified as
   soldier kind 3 + fighter role; if absent from `soldier_entries` record the classification gap and the
   clone's `kind`/`role` from `clone_info`/`p3_sample`/`actor_check` — record honestly; FAIL only if
   `clone_ptr` is not the spawned entity or the clone is unreadable). Clone kind/role/health_ptr/has_ai
   recorded from `p3_sample`/`actor_check` fields (`has_ai`, `health_ptr`, `kind`, `role`).
5. **`p3_sample` window:** ≥28 `p3_sample` lines with `t_s` starting ≤1 and ending ≥29 (1 Hz, bounded by
   `P3_1_ObserveSeconds=30`); every sample has `actor_ptr` == spawn `entity_ptr`, `actor_alive:1`,
   `scripted_aggro_used:0`, non-zero `world_ptr`/`player_ptr` equal to the active-world pointers;
   `player_hp` numeric with `player_hp_valid:1` (and `player_max_hp`) on the baseline sample and on the
   damage sample. `fight_active:0` with `fight_active_note:"not_measured_in_this_build"` is expected and
   is not evidence that no fight occurred.
6. **No scripted aggro / no manual forcing:** `P3_2_ScriptedAggro=0` and `P3_3_PatrolObserve=0` (no
   `config_gap` for them in the journal); every `p3_sample` has `scripted_aggro_used:0`; journal contains
   no `scripted_aggro` event; executor notes confirm the executor sent no gameplay input (no attacks, no
   forced aggro calls, no `FightManager`/`StartFight`/reaction functions exist in the build; F9 optional
   marker only).
7. **Engagement criterion — player HP drop within 30 s of spawn:** within 30 s after the clone spawn
   timestamp, the player loses **≥1 LifePoint**, evidenced by at least one of:
   (a) `hook_event` with `candidate:"player_health_setter"`, `source:"0x0115ACC0"`, numeric
   `args.life_before` and `args.life_after` with `life_after < life_before`; or
   (b) `health_crosscheck` with `source:"hook:player_health_setter"` (or `source:"hook:health_setter"`
   when its `player_hp` field drops) and numeric `life_after < life_before` / `player_hp` drop; or
   (c) `p3_sample.player_hp` (with `player_hp_valid:1`) and/or `health_crosscheck source:"player_poll"`
   dropping by ≥1 from the pre-drop baseline within the window;
   **and** a `health_bind` with `is_player:1` logged for the player health service (`health_ptr` matches
   the hook's `args.this`/the player service; `entity_ptr` = player entity or CSrvPlayerHealth vtable
   `0x0269BBF8`). Record `elapsed_s` (= damage `ts_utc` − `spawn_result` `ts_utc`) ≤ 30 s, `life_before`,
   `life_after`, the `player_hp` series and the bound entity. If no damage occurs within 30 s → **FAIL**
   with reason `no_engagement_damage_observed` (expected possible, record honestly). If damage evidence
   exists but no `health_bind{is_player:1}` is logged (`health_bind_unmatched` only) → FAIL with reason
   `player_health_bind_not_observed` (binding gap; do not claim PASS). **Honest scope:** CORE-V3B has no
   fight/reaction hooks (`fight_active` unmeasured), so the engagement mechanism is **inferred** from the
   player-HP-drop evidence; this is not a proof of perception/reaction internals.
8. **No crash ≥60 s after last damage/observation:** process alive, responsive and in-world for ≥60 s
   after the last damage event (and after the last `p3_sample`/observation event), then normal close and
   exit within ≤20 s; no crash dump; journal `clean_exit` (outcome info) or, if absent, last journal
   event timestamp + normal WM_CLOSE exit evidence in notes.
9. **Screenshots:** `screenshots\P3-1-1.png` exists non-empty and shows the live SP game with the spawned
   clone visible near the player and HUD; `screenshots\P3-1-2.png` exists non-empty and was captured at
   or after the player-damage event (or at the end of the 30 s window if the moment was not visually
   caught); optional `P3-1-3.png`…; each path, UTC and short description recorded in notes.
10. **Manifests / saves:** prior-art/exe/co-op/`coop_ui`/`*.forge` hashes identical to `manifest-pre`
    (only our `.asi`+`.ini` added); save-folder changes listed in notes and attributed to game-owned
    load/exit updates (no unexplained change; restore on crash/corruption/user request); plugin wrote
    only run-dir logs (no game-dir state; P6 off).

## FAIL / stop criteria & rollback
- Crash/hang/abnormal exit/new dump → stop immediately, capture journal/log/screenshot, restore saves
  from backup, write **FAIL** with reason in `oracles\results\P3-v5.md`; no retuning.
- No player HP drop within 30 s of spawn → **FAIL** (`no_engagement_damage_observed`), a valid expected
  probe result; keep it FAIL; do not extend the window, force aggro or retest for green.
- Hook byte mismatch (including any `route_verify match=0`) / missing health-hook install / safe-spawn
  failure (`spawn_error`, missing or unsafe `pad_forced`, offset > 1.0 m) → stop, do not spawn (or stop
  immediately if pad is unsafe), restore backup if needed, FAIL dependent check; never patch another
  address or call with guessed args.
- `entity_snapshot` with `read_errors > 0`, `clone_ptr` mismatch/zero after spawn, missing/sparse
  `p3_sample` (<28 or window >30 s), missing `health_bind{is_player:1}`, or a missing required screenshot
  → FAIL P3-1-v5 with the measured gap (record exact counts/values).
- Rollback: despawn via F8 if alive; restore saves from backup if crash/corruption; remove only our
  `.asi`+`.ini` if the user requests; prior-art hashes must match `manifest-pre`.

## Deferred / UNPROVEN (NOT part of v5 PASS; BLOCKED/UNPROVEN — do not run inside this card)
- **P3-2 scripted aggro:** `hook_verify` for `0x71C1F0`/`0x01625330`, `scripted_aggro`, `p3_2_result`,
  `FightManager`/`StartFight`/group/reaction calls — not implemented (`P3_2_ScriptedAggro` nonzero →
  `config_gap`). UNPROVEN/BLOCKED.
- **P3-3 guard patrol FSM/crowd observation:** `patrol_change`, `crowd_update`, hooks/poll for
  `0x01C55910`/`0x01C55F40`/`0x01C6F350`/`0x01C6F580`/`0x019792A0` — not implemented
  (`P3_3_PatrolObserve` nonzero → `config_gap`). UNPROVEN/BLOCKED.
- **Full fight/reaction/perception mechanism proof:** `p3_engagement`, `p3_1_result`, reaction hooks
  (`0x015B37E0`, `0x01342F70`), `StartFight`/group observation (`0x01625330`, `0x01622990`) and
  `fight_active` measurement are absent in CORE-V3B (constant `fight_active:0` +
  `fight_active_note`); engagement is inferred from HP-drop evidence only. UNPROVEN.
- v1 events not emitted by the build (`p3_engagement`, `p3_1_result`, etc.) are not required in v5 and
  their absence is not scored; no P3-2/P3-3 result is implied.

## Fallback card / next card
- If P3-1-v5 FAILs with `no_engagement_damage_observed`: record the FAIL; the active-Phase-2 fallback is
  a new frozen **P3b** card implementing fight/reaction observation (hooks on `0x01625330`/`0x01622990`/
  `0x015B37E0`/`0x01342F70`) and/or the P3-2 scripted FightManager/StartFight path with verified args —
  freeze before use; no forcing in this card. If hooks/snapshot fail (byte mismatch, read errors), freeze
  a P3b observation-fix card; do not retune this card.

## Evidence artifacts
- `work\phase2\runs\<run-id>\oracle-journal.jsonl` — base fields + events: `exe_gate`, `config_gap` (must
  be absent for P3_2/P3_3), `hook_verify`/`hook_installed` (`check:"P1-3"`, both health setters),
  `observer_hooks_installed`, `route_verify` ×9, `pad_hook_verify`, `pad_hook_installed`,
  `world_transition`, `active_world_enter`, `spawn_begin`, `spawn_result`, `spawn`, `clone_info`,
  `actor_check` (~5 s), `pad_forced`, `spawn_error` (absent), `entity_snapshot` (1 Hz), `p3_sample`
  (1 Hz, 0..30 s), `hook_event` / `health_crosscheck` (`check:"P1-3"`), `health_bind` /
  `health_bind_unmatched` (`check:"P3"`), optional `scenario_action` (F9 marker, `check:"P1"`),
  `despawn_result` (if F8), `clean_exit`. Expected plain log line `[Hotkeys] armed after first in-world
  poll` at the first in-world poll (not a journal event).
- `work\phase2\runs\<run-id>\AC4LivingCaribbean_<pid>.log`, `screenshots\P3-1-1.png`,
  `screenshots\P3-1-2.png` (+ optional `P3-1-3.png`…), rendered ini (+sha256), `manifest-pre\`,
  `manifest-post\`, `notes.md` (approval, co-op baseline, PID, timeline/UTCs, spawn offset error,
  snapshot/sample counts + spans, baseline HP/damage series, `elapsed_s`, screenshot descriptions, P2-v2
  prior evidence + P2-v5 pending/evidence status, hotkey-arming line observed, exit evidence, save-diff
  attribution).
- `oracles\results\P3-v5.md`: copied result table + verdicts + evidence paths + deviations
  (v1/v2 cards/results untouched).

## Result table (to be copied to `oracles\results\P3-v5.md`; do NOT edit here)
| Check | Verdict (PENDING/PASS/FAIL/BLOCKED) | Evidence (journal lines/files/screenshot) | Measured value / reason |
|---|---|---|---|
| P3-1-v5 observer hooks + 1 Hz snapshot/p3_sample ≥30 s + clone readable + player HP drop ≥1 within 30 s (inferred engagement) + no crash ≥60 s/clean exit | PENDING | | |
| P3-2 scripted aggro (FightManager `0x71C1F0` / StartFight `0x01625330`) | BLOCKED (deferred; not implemented in CORE-V3B — UNPROVEN, not part of v5 PASS) | | |
| P3-3 guard patrol FSM + crowd update observation | BLOCKED (deferred; not implemented in CORE-V3B — UNPROVEN, not part of v5 PASS) | | |
| Full fight/reaction/perception mechanism proof | BLOCKED (no fight/reaction hooks in CORE-V3B — UNPROVEN) | | |
