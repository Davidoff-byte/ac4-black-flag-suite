# O2-v4 — Wanted: Live Manhunt (frozen feature oracle card, v4; CORE-V3E)

| Field | Value |
|---|---|
| **Card ID** | `O2-v4` |
| **Title** | Wanted: Live Manhunt — observer_hp heat from real non-player `health_setter` life drops, tiered hunter dispatch (conscript world soldier), active-hunter status/resolution, notices, schema-2 sidecar persistence, clean exit |
| **Phase** | `3` (Phase-3 feature build; run root `work\phase2\runs\`) |
| **Version** | `v4` (frozen) |
| **Frozen UTC** | `2026-12-21T03:47:47Z` |
| **Status** | `PENDING` (authoring state; never claim passed in a card) |
| **Executor** | role / session (filled by executor) |

> **Live executor rule:** explicit **user approval** recorded in the run `notes.md` (who/when/scope) is required
> before installing `AC4LivingCaribbean.asi` + `AC4LivingCaribbean.ini`, launching `AC4BFSP.exe` offline SP,
> loading a save, performing the in-game actions (shoot/kill a civilian NPC in public), taking screenshots, and
> closing the game. Offline single-player only; `AC4BFMP.exe` is out of scope; never touch anti-cheat/DRM/
> ownership/online; never edit the exe, saves or prior-art files (`dinput8.dll`, `AC4Coop.*`, `coop_ui\`,
> `ZZ_AC4Mods*`, Community Patches, `*.forge`). Install only our own `.asi` + `.ini` (user-approved); back up
> saves and write pre/post manifests; kill only by recorded PID. Every VA below is **STATIC / UNVERIFIED LIVE**
> unless marked prior-art live-proven. PASS criteria are binary; never edit this frozen card or its template
> after a result (version a new card instead). The build performs no engine writes (no `FightManager`/
> `StartFight`, no stat/economy/weapon/faction/ship writes); hunter ships, forced aggro and chosen archetypes are
> deferred/UNPROVEN.

> **v3 history note (v3; originally pinned to CORE-V3D — text kept as written, pin values updated to CORE-V3E):**
> v3 superseded v2 only for the build pin and the O2 dispatch
> template/pool allowance below; CORE-V3E `717,824 B`, sha256
> `fd28d87a28e96c3925592ba8a22b95bcabf75caef41cd0ff785a6835e66687ea` (cached at
> `work\phase2\build-cache\AC4LivingCaribbean-CORE-V3E-fd28d87a.asi`). v2 results remain as written: O2-v2
> FAIL on CORE-V3C (no dispatch — all 10 kind-3 soldiers had `with_health:0`), O4-v2 PASS (CORE-V3C), O5-v2
> FAIL (CORE-V3C, procedure/evidence failures). CORE-V3E adds `npc_entries` (≤32 nearest non-player entities
> with a resolved non-player AI health service; `npc_count`, `npc_with_health`) to `entity_snapshot` plus a
> bound-NPC conscript fallback in Manhunt/Nemesis: dispatch prefers eligible soldiers, else falls back to
> bound `npc_entries` in the same distance window (source stays `"conscript"`); `manhunt_dispatch` adds
> `template:"world_soldier"|"world_npc"|"clone"` and `pool:"soldier"|"bound_npc"|"clone"`;
> `manhunt_hunter_status` adds `pool`; `manhunt_dispatch_skip` keeps `reason:"no_eligible_soldier"` and
> extends its diagnostic fields (`npcs,npc_with_health,npc_in_window,eligible_soldiers:0,eligible_npcs:0,
> pool:"none",pool_tried:"soldier,bound_npc"`; informational only). All v2 PASS criteria, thresholds and
> fields are unchanged except the O2-4 template/pool allowance (Procedure steps 5/6 and criteria O2-4/O2-5: accept
> `template:"world_soldier"`+`pool:"soldier"` OR `template:"world_npc"`+`pool:"bound_npc"`; record which).
>
> Where these criteria require `manhunt_hunter_status`/`manhunt_resolution` (or `manhunt_dispatch`), that
> requirement is unchanged; `manhunt_dispatch_skip` is informational only (absence of a dispatch after a
> skip = FAIL per the existing criterion; a skip is not a substitute). For a bound-NPC hunter
> (`pool:"bound_npc"`), `hp`/`hp_max` may start `0/0` and then reflect the bound health service — record the
> actual values.
>
> **v4 version note (CORE-V3E):** v4 supersedes v3 only for the build pin; CORE-V3E = CORE-V3D + Manhunt
> resolution-tick fixes (timeout `manhunt_resolution` is now emitted before its `manhunt_heat_update`, with true `%.3f` `heat_before`/`heat_after` and
> `tier = MhCalcTier(heat)` followed by the heat_update carrying the same heat/tier; no same-tick
> re-dispatch `mh-0002` — dispatch is skipped on any resolution tick and gated on the recomputed
> tier/heat, so a single dispatch/resolution and `spawn_count:1`). CORE-V3E `717,824 B`, sha256
> `fd28d87a28e96c3925592ba8a22b95bcabf75caef41cd0ff785a6835e66687ea` (cached at
> `work\phase2\build-cache\AC4LivingCaribbean-CORE-V3E-fd28d87a.asi`). All v3 PASS criteria, thresholds and
> fields are identical.
> The prior `oracles\results\O2-v3.md` FAIL on CORE-V3D (resolution-tick defects above + executor
> capture-loop screenshots missing) stays as written; O4-v2 PASS (CORE-V3C) and O5-v2 FAIL (CORE-V3C
> procedure/evidence) also stay as written.

## Prerequisites (all must be true or card is BLOCKED)
- [ ] **User approval** recorded in `notes.md`: explicit OK to install only our `.asi`+`.ini`, launch
      `AC4BFSP.exe` offline SP, load the designated Havana land save (Edward at the dock / town with guards
      nearby), perform the scripted actions below (user-performed, or executor-scripted keyboard/mouse input
      under the user's recorded pre-authorization), take screenshots, close the game, and let a second launch
      read the same sidecar state.
- [ ] **Co-op baseline:** accepted baseline **`coop_state = inert_unarmed`** (recorded from `oracles\results\P1.md`
      P1-1 v1 run: `[Init] not started by the co-op launcher - inert`). No co-op file is armed/edited/launched.
- [ ] **Prior recorded results (cited as context; never assumed PASS for this card):** **P1-2 PASS**, **P1-3 PASS**
      (`oracles\results\P1.md`, v1 build `21b9eca9…54180`); **P5-1 PASS** (v2, CORE-V2B), **P6-1 PASS** (v2,
      CORE-V2B); **P4-v4 FAIL** (read-only `world_state`/`notoriety_sample` fields never change → this card uses
      `Manhunt_HeatSource=observer_hp`, NOT the notoriety path; P4-v3/v4 is NOT required for O2 heat);
      **P2-v2 FAIL** on CORE-V2B (`route_verify` pad-hook ordering, fixed in CORE-V2C/V3; **P2-v3/P2-v5 pending**,
      clone source not used here); **P2-v3/v5, P3-v3/v5, P5-v3, P6-v3 pending** — do not claim them; **O2-v2 FAIL**
      on CORE-V3C (no dispatch — all 10 kind-3 soldiers had `with_health:0`; result stays as written),
      **O4-v2 PASS** (CORE-V3C), **O5-v2 FAIL** (CORE-V3C, procedure/evidence); **O2-v4 pending**. This card's
      own journal events (observer hooks installed, `manhunt_*`, schema-2 sidecar, panel/notice) are the live
      evidence for O2.
- [ ] **Feature-off regression expectation:** with no `[Features]` flag set (`Manhunt_Enable`/`Nemesis_Enable`/
      `Contracts_Enable`/`Empire_Enable` all absent/0), `featureAny=0` and probe behavior/journal events/schema-v1
      sidecar bytes are unchanged (`CORE-V3E` feature selftest 174/0 + legacy selftest 91/0 + `verify_features.py`
      fail=0, offline). No separate feature-off live run is part of this card.
- [ ] **Backup + hash manifest:** save folder backed up (`tools\save-backup.py backup` pattern); pre-run sha256
      manifest of the save folder and game-dir baseline (`dinput8.dll`, `AC4Coop.*`, `known_builds.txt`,
      `*.forge`, `ZZ_AC4Mods*`, `coop_ui\`) written to `work\phase2\runs\<run-id>\manifest-pre\`. Run dir
      created (e.g. `work\phase2\runs\O2-v4-1\`), outside the game dir/saves.
- [ ] **Exe sha gate:** `AC4BFSP.exe` sha256 `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150`
      (45,056,040 B); journal `exe_gate` verdict `MATCH`; `AC4BFMP.exe` not involved.
- [ ] **Build under test (CORE-V3E):** `AC4LivingCaribbean.asi` **717,824 bytes**, sha256
      **`fd28d87a28e96c3925592ba8a22b95bcabf75caef41cd0ff785a6835e66687ea`** (cached at
      `work\phase2\build-cache\AC4LivingCaribbean-CORE-V3E-fd28d87a.asi`; CORE-V3B/V3C/V3D changes incl. bound-NPC conscript fallback,
      default borderless display, Phase-3 feature modules). Journal header/`asi_sha256` and `[Build] asi=<sha>` must
      show this sha; any other build = BLOCKED (do not run this card against another build).
- [ ] **Run root / paths / state gate:** `[Core] LogDir` absolute under `work\phase2\runs\<run-id>\`;
      `[Core] StatePath` absolute under the same run dir (rendered from `STATE_PLACEHOLDER`, e.g.
      `...\state\living-caribbean-state.json`); `P6_Enable=1`; `sidecar_path_check` shows `inside_saves:0
      inside_game_dir:0 sidecar_is_forge:0`; `AllFeatureSubsystems=0`; the plugin default `<asi dir>\state\...`
      is never used; only our `.asi`+`.ini` installed in the game dir.
- [ ] **Config / template:** copy `work\phase3\templates\v8\O2.ini` next to the `.asi` as
      `AC4LivingCaribbean.ini`, replace `LOGDIR_PLACEHOLDER` and `STATE_PLACEHOLDER` with absolute run-dir paths,
      keep every other key exactly; copy the rendered ini + sha256 into the run dir. `[Features]` lists only
      Manhunt keys (+ shared/notice keys): `Nemesis_Enable`/`Contracts_Enable`/`Empire_Enable` are absent = off.
- [ ] **Active world:** after boot, the user loads the Havana save; journal shows `world_transition` →
      `active_world_enter{world_ptr,player_ptr,start_world_ptr,world_seq}`; features tick only in the active world.
      Wait for at least one 1 Hz feature tick (plain log `[Hotkeys] armed after first in-world poll` marks the
      first in-world poll; feature hotkeys are not used in this card).
- [ ] **Frozen check:** sha256 of this card equals the `oracles/O2-manhunt-v4.md` entry in
      `oracles\FREEZE-v8.json`; template sha256 equals the `work/phase3/templates/v8/O2.ini` entry. Never edit this
      card; copy the result table to `oracles\results\O2-v4.md`.

## Config / template (authoritative copy: `work\phase3\templates\v8\O2.ini`)
`LOGDIR_PLACEHOLDER` → absolute run LogDir; `STATE_PLACEHOLDER` → absolute run StatePath. `[Display]` omitted
(build default `Fullscreen=0 Borderless=1` is borderless windowed; `[Features]` absent keys default off).
```ini
[Core]
ExpectedExeSha256=bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150
GateTestMismatch=0
LogDir=LOGDIR_PLACEHOLDER
StatePath=STATE_PLACEHOLDER
[Probe]
Card=O2
P1_1_Enable=1
P1_2_GateMismatch=0
P1_3_Candidate=none
P1_4_Enable=0
AllFeatureSubsystems=0
ActionKeyVK=120
P6_Enable=1
P6_AutoSave=0
P6_Note=O2-manhunt
[Features]
Feature_Seed=7331
Feature_PanelKeyVK=0
Feature_NoticeDurationMs=4000
Feature_NoticeFadeMs=500
Feature_PanelLines=64
Manhunt_Enable=1
Manhunt_HeatSource=observer_hp
Manhunt_HeatPerNpcDamage=1.0
Manhunt_HeatPerKillBonus=0.0
Manhunt_Tier2Heat=20
Manhunt_Tier3Heat=40
Manhunt_CalmSeconds=20
Manhunt_CalmDecayPerSec=1.0
Manhunt_CooldownSeconds=30
Manhunt_DispatchDelaySeconds=3
Manhunt_MaxActiveTier1=1
Manhunt_MaxActiveTier2=1
Manhunt_MaxActiveTier3=1
Manhunt_HunterSource=conscript
Manhunt_ConscriptMinDistM=2.0
Manhunt_ConscriptMaxDistM=90.0
Manhunt_HunterTimeoutSeconds=30
```
Key/tuning notes (all keys parsed by CORE-V3E `log.cpp`; values within clamp ranges; each deviation from default
is chosen so the short live test is deterministic):
- `Card=O2`: `[Probe] Card` is the legacy probe card label; feature events always carry `card:"O2".."O5"` via
  `Journal_EmitCard` and feature checks `O2-1`..`O2-8`. `P1_1_Enable=1` is attach-only/informational,
  `P1_2_GateMismatch=0`, `P1_3_Candidate=none`, `P1_4_Enable=0`; `ActionKeyVK=120` (F9) only emits the optional
  `scenario_action` marker. `AllFeatureSubsystems=0` and `P6_Enable=1` are required; `P6_AutoSave=0` = feature
  dirty state saves periodically (≤1/5 s while active) and on exit (no extra probe autosave).
- `Manhunt_Enable=1` auto-wires `Observe_Enable=1` + `Snapshot_Enable=1` (+`P4_Enable=1` when absent; P4 is NOT
  required for `observer_hp`). `Manhunt_HeatSource=observer_hp` (CORE-V3E default): every queued non-player
  `health_setter` observer record (VA `0x019FB4C0`, prologue `55 8B EC 56 8B F1`, stolen 6) with
  `ok_before && ok_after && life_after < life_before` adds `heat += clamp(life_before-life_after,0,100) *
  Manhunt_HeatPerNpcDamage` (+ `Manhunt_HeatPerKillBonus` when `life_after <= 0`), clamped `[0,100]`,
  `offense_count++`, `tier = MhCalcTier(heat)` (`< Tier2Heat` → 1, `< Tier3Heat` → 2, else 3), emits
  `manhunt_heat_update` reason `npc_damage` (or `npc_kill`) with `source:"observer_hp"`.
- Tuning (default → card): `Manhunt_Tier2Heat` 35→**20**, `Manhunt_Tier3Heat` 70→**40** (one real bullet
  hit/kill crosses a tier); `Manhunt_DispatchDelaySeconds` 5→**3** (dispatch within 3 s + 1 tick of last
  offense); `Manhunt_HunterTimeoutSeconds` 90→**30** (timeout resolution inside the window if the hunter is not
  killed/player not killed); `Manhunt_CalmSeconds` 45→**20**, `Manhunt_CalmDecayPerSec` 0.5→**1.0**,
  `Manhunt_CooldownSeconds` 90→**30**; `Manhunt_MaxActiveTier1/2/3` 1/2/3→**1/1/1** (exactly one active hunter);
  `Manhunt_ConscriptMinDistM/MaxDistM` 4/60→**2/90** m (nearby town soldiers eligible).
- Hotkeys off: `Feature_PanelKeyVK=0`; `Feature_NoticeDurationMs=4000` (notices on screen ~4 s; screenshot
  promptly after the triggering journal line).
- `[Display]` omitted: build defaults are borderless (`Fullscreen=0 Borderless=1`, style patch at attach; plain
  log line `[Display] windowed=1 borderless=1 ...`).

## Source facts used (CORE-V3E static; see `src\AC4LivingCaribbean\*`)
- `features.cpp` (`Features_Init`, `Features_Tick`, `Features_LoopTick`, `Feature_Notify`,
  `FeatureEmitManhuntConfig`, `FeatureEmitConfig`, `FeatureEmitError`); `feature_manhunt.cpp`
  (`Manhunt_OnHealthRecord`, `Manhunt_Tick`, `MhResolveOne`, `MhDispatchHunter`, `Manhunt_Init`); `log.cpp`
  (`[Features]` parsing/clamps/defaults, auto-wire); `state.cpp`/`state_features.h` (schema 1/2);
  `probe.cpp`/`hooks.cpp` (observer hook verify/install, 1 Hz tick, 50 ms loop, `[Display]` plain line).
- Common events: `feature_config{feature,enabled,keys_ok,deps_ok}`, `feature_error{feature,code,detail}`,
  `feature_notice{feature,check,code,text,shown,notice_seq,color_rgb,duration_ms}`,
  `feature_panel{feature,visible,line_count,title,reason}`.
- Manhunt events: `manhunt_config{enable,source,heat_source,heat_per_npc_damage,heat_per_kill_bonus,
  tier2_heat,tier3_heat,heat_per_notoriety,notoriety_delta_min,calm_seconds,calm_decay_per_sec,
  cooldown_seconds,dispatch_delay_seconds,max_active_tier1/2/3,hunter_timeout_seconds,state_path,
  deps{p6,observe,snapshot,p4,p2_clone,p2_route_verified}}`;
  `manhunt_restore{heat,tier,offense_count,cooldown,cooldown_until_utc,notoriety_last}`;
  `manhunt_heat_update{reason,source:"observer_hp",notoriety_sig,notoriety_delta,life_before,life_after,
  hp_delta,health_this,bound_entity,entity_ptr,heat,tier,offense_count,decay_mult,empire_territory}`;
  `manhunt_dispatch{hunter_id,source,entity_ptr,kind,role,health_ptr,distance_m,pos,heat,tier,active_count,
  template,pool,reason:"tier_dispatch"}` (CORE-V3E: `template` is `"world_soldier"` with `pool:"soldier"`
  for kind-3 soldiers, `"world_npc"` with `pool:"bound_npc"` for fallback bound NPCs, `"clone"` for
  clone); `manhunt_hunter_status{hunter_id,entity_ptr,state,hp,hp_max,distance_m,player_hp,hp_drop_delta,
  player_hp_drop_delta,pool}` (`pool` is the CORE-V3E extra field);
  `manhunt_resolution{result,hunter_id,source,heat_before,heat_after,tier_before,tier_after,
  cooldown_seconds,spawn_count,kill_count,player_death_count,survived_count,last_result_utc}`.
  Possible resolution results in code: `killed_by_player` (kill_count++, heat-10 clamp≥0, cooldown_seconds=30,
  heat_update reason `kill`), `player_died` (player_death_count++, cooldown_seconds=30, reason `death`),
  `timeout` or `lost` (survived_count++, heat-5 clamp≥0, reason `timeout`; `lost` also occurs on world leave).
- CORE-V3E snapshot/conscript-fallback fields: `entity_snapshot` keeps every existing field and appends
  `npc_entries[{entity_ptr,kind,role,health_ptr,has_ai,pos_readable,pos_x,pos_y,pos_z}]` (≤32 nearest
  non-player entities with a resolved non-player AI health service), `npc_count`, `npc_with_health`;
  conscript dispatch tries eligible `soldier_entries` first, else falls back to bound `npc_entries` in the
  same distance window (source stays `"conscript"`); `manhunt_dispatch_skip` keeps
  `reason:"no_eligible_soldier"` and adds `npcs,npc_with_health,npc_in_window,eligible_soldiers:0,
  eligible_npcs:0,pool:"none",pool_tried:"soldier,bound_npc"` (informational only); hunter tracking
  searches soldiers then npcs; `hp`/`hp_max` come from the matching health-hook record on `health_ptr`
  (for a bound NPC they start `0/0` until the first record arrives).
- Sidecar schema 2 `manhunt` object keys (see `state_features.h` / `state.cpp`): `version,heat,tier,
  offense_count,notoriety_last,last_offense_utc,spawn_count,kill_count,player_death_count,survived_count,
  next_spawn_utc,cooldown_until_utc,active_hunter,last_result,last_result_utc`; `active_hunter` is `null` or an
  object. On load `active_hunter` is nulled and pointers zeroed; heat/tier/offense_count/cooldown/counters
  restore.
- No engine writes exist in the feature code paths: no `FightManager`/`StartFight`, no stat/economy/weapon/
  faction/ship writes; conscript hunters are existing world soldiers selected from the 1 Hz snapshot (no forced
  aggro).

## Procedure (numbered; deterministic; executor steps)
1. **Setup.** Verify this card's sha256 vs `oracles\FREEZE-v8.json` and the template sha256; back up saves; write
   `manifest-pre\`; render `work\phase3\templates\v8\O2.ini` (`LOGDIR_PLACEHOLDER`/`STATE_PLACEHOLDER`); copy
   rendered ini + sha256 into the run dir; record tool versions, run ID, UTC start in `notes.md`. Install only
   the user-approved `AC4LivingCaribbean.asi` (CORE-V3E sha `fd28d87a…6687ea`, 717,824 B) + rendered
   `AC4LivingCaribbean.ini`. Launch `AC4BFSP.exe` offline SP; record PID/UTC; confirm `exe_gate` verdict `MATCH`
   with `asi_sha256` = CORE-V3E sha. Confirm the deferred plain line `[Display] windowed=1 borderless=1 ...`
   (borderless default; no journal event for display).
2. **Init evidence (before any offense).** In `oracle-journal.jsonl` confirm:
   - `sidecar_path_check` shows `inside_saves:0 inside_game_dir:0 sidecar_is_forge:0`;
   - `feature_config{feature:"manhunt",enabled:1,keys_ok:1,deps_ok:1}` and
     `manhunt_config` with `source:"conscript"`, `heat_source:"observer_hp"`, `heat_per_npc_damage:1.000`,
     `heat_per_kill_bonus:0.000`, `tier2_heat:20.000`, `tier3_heat:40.000`, `calm_seconds:20`,
     `calm_decay_per_sec:1.000`, `cooldown_seconds:30`, `dispatch_delay_seconds:3`, `max_active_tier1/2/3:1`,
     `hunter_timeout_seconds:30`, `state_path` = rendered StatePath, `deps.p6:1`, `deps.observe:1`,
     `deps.snapshot:1`, `deps.p2_clone:0`; NO `feature_error`; NO `manhunt_restore` (fresh state file expected;
     if a prior file exists, record and treat as deviation);
   - observer hook events for the NPC health setter: `hook_verify{va:"0x019FB4C0",candidate:"health_setter",
     expected:"558bec56 8bf1"-style 6 bytes `558bec568bf1`, match:1}` and
     `hook_installed{va:"0x019FB4C0",candidate:"health_setter",installed_hooks:1}`, plus the
     `observer_hooks_installed` event (`npc_health_hook:1, player_health_hook:1, event_send_hook:0,
     observer_hooks:2, hooks_installed_total:2` expected; record actual). If `match:0`/not installed for
     `health_setter` → stop, record FAIL for O2-2 (observer_hp heat cannot arrive).
   - no `feature_notice{shown:0,reason:"overlay_unavailable"}` and no `overlay_exception` (overlay init must
     succeed for notice checks).
3. **Enter the active world / baseline.** User loads the Havana land save (Edward near the dock, guards/crowd
   nearby). Confirm `world_transition` → `active_world_enter{...}` and the plain log
   `[Hotkeys] armed after first in-world poll`. Wait ≥5 s of 1 Hz feature ticks; confirm no `manhunt_heat_update`
   with `heat>0` and no `manhunt_dispatch` yet (baseline heat 0, tier 0). Record UTC and HUD wanted-icon state in
   `notes.md` (optional baseline screenshot `O2-1-0.png`).
4. **Witnessed offense (real `health_setter` records).** User (or pre-authorized executor input) shoots a civilian
   NPC in public with bullets; if it survives the first shot, fire again until it dies (record exact shots/UTC
   in `notes.md`). Expect within ≤2 s:
   - one or more `manhunt_heat_update` events with `reason:"npc_damage"` and/or `reason:"npc_kill"`,
     `source:"observer_hp"`, `life_before`/`life_after` numeric with `life_after < life_before`,
     `hp_delta == life_before-life_after`, `health_this` `0x...`, `bound_entity`/`entity_ptr` (`0x00000000`
     allowed if not bound), `heat` increased from previous by `clamp(hp_delta,0,100)*1.0 + (0.0 kill bonus)`
     capped at 100 (`manhunt_heat_update` per applied record; multiple records possible), `offense_count`
     incremented by 1 per record, `tier` = `1` if `heat < 20`, `2` if `20 ≤ heat < 40`, `3` if `heat ≥ 40`,
     `decay_mult:1.000`, `empire_territory:""`, `notoriety_sig`/`notoriety_delta` present.
   - a tier-change notice `feature_notice{feature:"manhunt",check:"O2-4",code:"tier_change_<N>",text:"WANTED:
     Tier <N> heat <H>",shown:1}` for the first tier transition (0→N); take a screenshot within 4 s
     (`screenshots\O2-4-tier.png`).
   - If no `manhunt_heat_update` with `source:"observer_hp"` appears after 2 confirmed civilian hits/kill (wait
     10 s), record FAIL for O2-3 (heat source did not fire) and stop.
5. **Dispatch.** Within `DispatchDelaySeconds` (3 s) + 3 s after the last offense tick (heat tier ≥1), expect
   exactly one active `manhunt_dispatch` (`active_count:1`) with `hunter_id:"mh-0001"`, `source:"conscript"`,
   either `template:"world_soldier"` with `pool:"soldier"` OR `template:"world_npc"` with `pool:"bound_npc"`
   (CORE-V3E allowance: soldiers are preferred, bound `npc_entries` are the fallback; record which),
   `reason:"tier_dispatch"`, readable non-zero `entity_ptr`/`health_ptr`, `kind`/`role` numeric,
   `distance_m` within `[2.0, 90.0]`, `pos:[x,y,z]`, `heat`/`tier` current; and
   `feature_notice{feature:"manhunt",check:"O2-4",code:"dispatch_mh-0001",text:"WANTED: Hunter dispatched
   (Tier <N>)",shown:1,color_rgb:"0xFFC83C"}`. Screenshot within 4 s (`screenshots\O2-4-dispatch.png`). If no
   eligible soldier or bound NPC is in the window (no dispatch within 10 s of the offense despite tier ≥1 and
   heat>0), record FAIL for O2-4 and the measured snapshot/skip absence in notes; do not retune the card.
6. **Active hunter status.** While the hunter is active, each 1 Hz tick emits
   `manhunt_hunter_status{hunter_id:"mh-0001",entity_ptr,state:"stalking"|"engaging",hp,hp_max,distance_m,
   player_hp,hp_drop_delta,player_hp_drop_delta}` (CORE-V3E adds an optional/extra `pool` field; accept and
   record it). Record at least the first status event after dispatch (matching `hunter_id`/`entity_ptr`). For
   a bound-NPC hunter (`pool:"bound_npc"`), `hp`/`hp_max` may start `0/0` and then reflect the bound health
   service — record the actual values. The player may fight back, stand still, or run; record the chosen
   action in notes. Do not press any feature hotkey.
7. **Resolution.** Let the hunter run its course: within `HunterTimeoutSeconds` (30 s) + 3 s of dispatch, expect
   a `manhunt_resolution` with `hunter_id:"mh-0001"`, `source:"conscript"` and `result` one of
   `killed_by_player | player_died | timeout | lost` (any is acceptable; record which). Verify per result:
   - `killed_by_player`: `kill_count:1` (incremented), `heat_after = max(0, heat_before-10)` (rounded ints:
     `heat_before`/`heat_after` are emitted as `%.3f` of state before/after; the ints shown are truncated, so
     verify the relation `heat_after ≈ max(0, heat_before-10)`), `cooldown_seconds:30`, `tier_after =
     MhCalcTier(heat_after)`, immediately-following `manhunt_heat_update` with `reason:"kill"` (`heat` equals
     state after) and notice `WANTED: Hunter eliminated`;
   - `player_died`: `player_death_count:1`, `cooldown_seconds:30`, `heat_after == heat_before`, heat_update
     `reason:"death"`, notice `WANTED: You were killed - hunters pull back`;
   - `timeout` or `lost`: `survived_count:1`, `heat_after ≈ max(0, heat_before-5)`, `cooldown_seconds:0`,
     heat_update `reason:"timeout"`, notice `WANTED: Hunter lost contact`;
   - `spawn_count:1`, `spawn_count` matches first dispatch; `last_result_utc` non-empty; resolution notice
     `feature_notice{feature:"manhunt",check:"O2-2",code:"resolution_*",shown:1}`. After resolution no further
     `manhunt_hunter_status` for `hunter_id:"mh-0001"` (active cleared). Screenshot if notice visible
     (`screenshots\O2-2-resolution.png`, optional).
8. **Persistence + clean exit.** Wait ≥6 s after resolution (feature periodic save ≤1/5 s) then close the game
   window normally (WM_CLOSE; do not kill by name). Record close UTC/exit time (≤20 s, no crash dump, window
   responsive). Expect `clean_exit{reason:"detach",...,ring_dropped:0,...}` (check field `"P1"`); if absent,
   accept normal window-close with last journal timestamp + exit evidence in notes (same rule as P1-3).
   Write `manifest-post\`; verify prior-art/exe/co-op/`coop_ui`/`*.forge` hashes identical to `manifest-pre\`
   (only our `.asi`+`.ini` added); compare save folder and list every changed/added/removed file (attribute
   game-owned save updates to the game's own load/exit; the plugin has no save-write path). Parse the on-disk
   sidecar (`StatePath`) with Python `json`: must be valid JSON, `schema:2`, and its `manhunt` object must match
   the final journal state (heat, tier, offense_count, spawn_count=1, kill_count+player_death_count+
   survived_count=1 consistent with the single resolution result, last_result = resolution result,
   last_result_utc non-empty, active_hunter:null, cooldown_until_utc non-empty iff killed/player_died,
   saved_at/state fields per schema 2).
9. **Reload check (second launch, optional if user time-boxes but required for O2-7).** Relaunch `AC4BFSP.exe`
   with the same rendered ini/run dir; confirm `exe_gate` MATCH, `state_load` schema 2 valid, then
   `manhunt_restore{heat,tier,offense_count,cooldown,cooldown_until_utc,notoriety_last}` with heat/tier/
   offense_count equal to the sidecar values and `cooldown` equal to remaining seconds (0 if expired; if within
   the 30 s cooldown window, record positive seconds and verify no `manhunt_dispatch` occurs before
   `cooldown_until_utc` while heat≥tier1). Load the save or close cleanly from front-end after recording
   `manhunt_restore`; close normally (second `clean_exit` if emitted; record in notes).

## PASS criteria (numbered binary statements; all required for O2-v4 PASS)
1. **O2-1 Prerequisites, gate and config:** gate `MATCH` with journal `asi_sha256` = the CORE-V3E sha
   `fd28d87a28e96c3925592ba8a22b95bcabf75caef41cd0ff785a6835e66687ea` (717,824 B); card sha = `FREEZE-v8.json`
   entry; run dir under `work\phase2\runs\<run-id>\` with rendered `O2.ini` keys (LogDir+StatePath under run
   dir); `sidecar_path_check` `inside_saves:0 inside_game_dir:0 sidecar_is_forge:0`; `AllFeatureSubsystems=0`;
   user approval + save backup + `manifest-pre\` recorded; `co-op baseline inert_unarmed` recorded;
   `feature_config{feature:"manhunt",enabled:1,keys_ok:1,deps_ok:1}` + `manhunt_config` fields matching the
   template (`source:"conscript"`, `heat_source:"observer_hp"`, `heat_per_npc_damage:1.000`,
   `heat_per_kill_bonus:0.000`, `tier2_heat:20.000`, `tier3_heat:40.000`, `calm_seconds:20`,
   `calm_decay_per_sec:1.000`, `cooldown_seconds:30`, `dispatch_delay_seconds:3`, `max_active_tier1:1`,
   `max_active_tier2:1`, `max_active_tier3:1`, `hunter_timeout_seconds:30`, `state_path` = rendered StatePath,
   `deps.p6:1`, `deps.observe:1`, `deps.snapshot:1`); no `feature_error`; `world_transition` →
   `active_world_enter` after save load.
2. **O2-2 Observer hook installed:** `hook_verify` for `candidate:"health_setter"` `va:"0x019FB4C0"` `match:1`
   (expected `558bec568bf1`) and `hook_installed{va:"0x019FB4C0",candidate:"health_setter",
   installed_hooks:1}` present; `observer_hooks_installed` shows `npc_health_hook:1`, `event_send_hook:0`,
   `hooks_installed_total` ≥ 2 (record exact; expected 2 for this config). If hook not installed, this check is
   FAIL (stop; do not patch other addresses).
3. **O2-3 Live heat from a real NPC health drop:** after the first offense, at least one
   `manhunt_heat_update` with `reason:"npc_damage"` or `reason:"npc_kill"`, `source:"observer_hp"`,
   `life_after < life_before`, `hp_delta == life_before - life_after`, heat increased relative to the previous
   event/0 by `clamp(hp_delta,0,100) * 1.0` (capped at 100; kill bonus 0), `offense_count` strictly increased,
   `tier` equals `MhCalcTier(heat)` with `Tier2Heat=20`/`Tier3Heat=40`; all fields present (`notoriety_sig`,
   `notoriety_delta`, `health_this`, `bound_entity`, `entity_ptr`, `decay_mult:1.000`, `empire_territory:""`);
   baseline before offense showed heat 0 / tier 0 and no prior `manhunt_heat_update`.
4. **O2-4 Dispatch + notice:** within `DispatchDelaySeconds+3` s (≤6 s) of the last offense tick (tier ≥1),
   one `manhunt_dispatch` with `hunter_id:"mh-0001"`, `source:"conscript"`, and either
   `template:"world_soldier"` with `pool:"soldier"` OR `template:"world_npc"` with `pool:"bound_npc"`
   (CORE-V3E allowance: soldiers are preferred, bound `npc_entries` are the fallback; record which),
   `reason:"tier_dispatch"`, `active_count:1`, non-zero readable `entity_ptr` and `health_ptr`, `kind`/`role`
   numeric, `distance_m` in `[2.0, 90.0]`, `pos` 3 floats, `heat`/`tier` matching the latest heat_update;
   and a matching `feature_notice{feature:"manhunt",check:"O2-4",code:"dispatch_mh-0001",
   text:"WANTED: Hunter dispatched (Tier <N>)",shown:1}`; screenshot `screenshots\O2-4-dispatch.png` shows the
   notice text (executor notes `visible=1`). Extended `manhunt_dispatch_skip` diagnostic fields (CORE-V3E:
   `npcs,npc_with_health,npc_in_window,eligible_soldiers,eligible_npcs,pool,pool_tried`) are informational and
   accepted; a skip is still not a substitute for a dispatch.
5. **O2-5 Hunter status + resolution + active cleared:** ≥1 `manhunt_hunter_status` with `hunter_id:"mh-0001"`
   and matching `entity_ptr` (fields `state,hp,hp_max,distance_m,player_hp,hp_drop_delta,player_hp_drop_delta`;
   optional/extra `pool` accepted and recorded; for a bound-NPC hunter `hp`/`hp_max` may reflect the bound
   health service — record actual values);
   within `HunterTimeoutSeconds+3` s (≤33 s) of dispatch one `manhunt_resolution` with `hunter_id:"mh-0001"`,
   `source:"conscript"`, `result` in `killed_by_player|player_died|timeout|lost` (record which), `spawn_count:1`,
   the matching counter incremented (`kill_count`, `player_death_count` or `survived_count` = 1),
   `cooldown_seconds` = 30 for killed_by_player/player_died and 0 for timeout/lost, heat/tier relation per
   Procedure step 7 (`heat_after ≈ max(0,heat_before-10)` for kill, unchanged for death, `max(0,heat_before-5)`
   for timeout/lost), a following `manhunt_heat_update` with `reason` `kill|death|timeout` carrying the same
   heat value, and a resolution notice `feature_notice{feature:"manhunt",check:"O2-2",code:"resolution_*",
   shown:1}`; no `manhunt_hunter_status` for `mh-0001` after the resolution event.
6. **O2-6 Tier/notice discipline:** at least one `feature_notice{feature:"manhunt",check:"O2-4",
   code:"tier_change_<N>",shown:1}` for the observed tier transition, exactly one dispatch notice per
   `manhunt_dispatch` (`code:"dispatch_<hunter_id>"`), no `feature_notice{shown:0}` and no
   `overlay_exception`; tier-change screenshot `screenshots\O2-4-tier.png` shows the notice (executor records
   `visible=1`); notice text is one line, `color_rgb:"0xFFC83C"`.
7. **O2-7 Schema-2 persistence + restore:** periodic/exit save wrote valid JSON at the rendered `StatePath`
   with `schema:2` and `manhunt` fields: `version:1`, `heat`/`tier`/`offense_count` equal to final journal
   state, `spawn_count:1`, counter sum = 1 matching the resolution result, `last_result` = resolution result,
   `last_result_utc` non-empty, `active_hunter:null`, `cooldown_until_utc` non-empty iff killed_by_player/
   player_died; second launch shows `state_load` schema 2 valid and `manhunt_restore` with heat/tier/
   offense_count equal to sidecar and `cooldown` equal to remaining seconds (0 if expired); if `cooldown > 0`,
   no `manhunt_dispatch` occurs before `cooldown_until_utc` while heat ≥ tier 1; second launch ends normally.
8. **O2-8 Clean exit + manifest/scope:** first launch closes via WM_CLOSE and exits within ≤20 s, no crash dump,
   `clean_exit` present with `ring_dropped:0` (or accepted normal-close evidence per Procedure step 8 if the
   event is absent, recorded honestly), no `overlay_exception`; `manifest-post\` shows exe/prior-art/co-op/
   `coop_ui`/`*.forge` identical to `manifest-pre\` and only our `.asi`+`.ini` added; save-folder changes listed
   and explained as game-owned; sidecar never inside game dir/saves; no `manhunt_heat_update` with
   `reason:"notoriety_delta"` (observer_hp path only); evidence saved under
   `work\phase2\runs\<run-id>\` and result copied to `oracles\results\O2-v4.md`.

## FAIL / stop criteria & rollback
- Any crash/hang/abnormal exit, or process not exiting within 20 s of WM_CLOSE → stop, capture journal/plain
  log, restore saves from backup, write **FAIL** with reason in `oracles\results\O2-v4.md`; do not retune the
  card.
- Any PASS criterion not met → record FAIL for that check with the measured value; do not relax criteria.
- `feature_error{code:"state_path_required"|"dep_conflict"|"invalid_heat_source"|"invalid_source"}` →
  configuration mismatch; stop and record FAIL/BLOCKED for the affected check (never point StatePath into the
  game dir/saves).
- `hook_verify` `match:0` for `0x019FB4C0` or missing `hook_installed` → do not patch/guess addresses; stop and
  record FAIL for O2-2/O2-3 (observer_hp heat unavailable).
- `feature_notice{shown:0,reason:"overlay_unavailable"}` or `overlay_exception` → record FAIL for notice checks
  (O2-4/O2-6); features keep running but notice criteria are not met.
- Rollback: restore saves if changed/corrupted or on user request; remove only our `.asi`/`.ini` if the user
  asks (record post-run hash manifest); prior-art files remain untouched. Never edit this card after results.

## Fallback card if FAIL
- No fallback result is implied by this card. Any change (e.g. notoriety-source heat, clone hunter source, new
  tuning) requires a newly frozen card version (`O2-manhunt-v5.md` + new `FREEZE-vN.json`) approved before it
  is run. Legacy `Manhunt_HeatSource=notoriety` is **not** validated live here (P4-v4 FAIL showed the read-only
  notoriety fields never change).

## Deferred / UNPROVEN (NOT part of O2-v4 PASS; do not claim)
- Notoriety-source heat (`Manhunt_HeatSource=notoriety`, P4 `world_state` delta path) — P4-v4 FAIL; retained for
  regression only.
- P4 field correlation / HUD notoriety correlation — P4-v4 FAIL (fields unchanged); no claim.
- Clone hunter source (`Manhunt_HunterSource=clone`) — requires live `P2-v5` PASS + pad hook + route verify;
  untested here (template uses `conscript`).
- Hunter ships, forced aggro (`FightManager`/`StartFight`), chosen archetypes/templates, engine stat/weapon/
  economy/money/faction writes, inventory changes — excluded MVP, UNPROVEN (no such code paths).
- Chosen `bound_entity` correlation (`health_this` vs snapshot `health_ptr`) — logged for diagnosis; heat rises
  from any non-player `health_setter` drop even when `bound_entity` is `0x00000000`; not required for PASS.
- Long soak (15 min repeated dispatch/resolution) — separate card/soak task; not part of this short card.
- Second concurrent hunter / Tier-2/3 multi-hunter `active_count` > 1 — `MaxActiveTier*` set to 1 in the
  template; runtime supports up to 8 but this card covers one active hunter only.
- Engine wallet/reward payout, co-op/MP, anti-cheat/DRM/ownership/online — out of scope.

## Evidence artifacts (paths + must-contain fields in JSONL)
- `work\phase2\runs\<run-id>\oracle-journal.jsonl`: base header `ts_utc,pid,module,asi_sha256,exe_sha256,card,
  check,event,outcome`; lines with `event=exe_gate|sidecar_path_check|feature_config|manhunt_config|
  feature_error|hook_verify|hook_installed|observer_hooks_installed|world_transition|active_world_enter|
  manhunt_heat_update|manhunt_dispatch|manhunt_hunter_status|manhunt_resolution|manhunt_restore|feature_notice|
  feature_panel|state_load|state_save|clean_exit` and fields listed above.
- `work\phase2\runs\<run-id>\AC4LivingCaribbean_<pid>.log` (plain `[Manhunt]`, `[Features]`, `[Notify]`,
  `[Display]`, `[Hook]`, `[Hotkeys] armed after first in-world poll` lines),
  `state\living-caribbean-state.json` (+ `.bak` if present), `screenshots\O2-1-0.png` (optional baseline),
  `screenshots\O2-4-tier.png`, `screenshots\O2-4-dispatch.png`, `screenshots\O2-2-resolution.png` (optional),
  `manifest-pre\`, `manifest-post\`, `notes.md`, rendered `AC4LivingCaribbean.ini` + sha256.
- `oracles\results\O2-v4.md`: copied result table + verdict + evidence paths + deviations + measured values.

## Result table (to be copied to `oracles\results\O2-v4.md`; do NOT edit here)
| Check | Verdict (PENDING/PASS/FAIL/BLOCKED) | Evidence (journal lines/files/screenshot) | Measured value / reason |
|---|---|---|---|
| O2-1 Prerequisites, gate, config | PENDING | | |
| O2-2 Observer `health_setter` hook installed | PENDING | | |
| O2-3 Live observer_hp heat update (npc_damage/npc_kill) | PENDING | | |
| O2-4 Conscript hunter dispatch + notice | PENDING | | |
| O2-5 Hunter status, resolution, active cleared | PENDING | | |
| O2-6 Tier/dispatch notices shown, no overlay error | PENDING | | |
| O2-7 Schema-2 sidecar persistence + restore | PENDING | | |
| O2-8 Clean exit + manifest/scope, deferred gaps recorded | PENDING | | |
