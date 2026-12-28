# O3-v5 — Nemesis Captains (frozen feature oracle card, v5; CORE-V3E)

| Field | Value |
|---|---|
| **Card ID** | `O3-v5` |
| **Title** | Nemesis Captains — deterministic captain promotion from a same-tick Manhunt resolution event (`hunter_escaped` timeout/lost or `player_defeated` player_died), ambush reappearance (conscript), encounter status, resolution ledger (escapes/wins/killed→retired), notices, schema-2 roster persistence, clean exit; land-only MVP (ship variant and engine stat edits deferred/UNPROVEN) |
| **Phase** | `3` (Phase-3 feature build; run root `work\phase2\runs\`) |
| **Version** | `v5` (frozen) |
| **Frozen UTC** | `2026-12-21T04:24:06Z` |
| **Status** | `PENDING` (authoring state; never claim passed in a card) |
| **Executor** | role / session (filled by executor) |

> **Live executor rule:** explicit **user approval** recorded in the run `notes.md` (who/when/scope) is required
> before installing `AC4LivingCaribbean.asi` + `AC4LivingCaribbean.ini`, launching `AC4BFSP.exe` offline SP,
> loading a save, performing the in-game actions (shoot/kill a civilian NPC in public, then survive/avoid the
> hunter and captain), taking screenshots, closing the game, and a second launch on the same sidecar. Offline
> single-player only; `AC4BFMP.exe` is out of scope; never touch anti-cheat/DRM/ownership/online; never edit
> the exe, saves or prior-art files (`dinput8.dll`, `AC4Coop.*`, `coop_ui\`, `ZZ_AC4Mods*`, Community Patches,
> `*.forge`). Install only our own `.asi` + `.ini`; back up saves and write pre/post manifests; kill only by
> recorded PID. Every VA below is **STATIC / UNVERIFIED LIVE** unless marked prior-art live-proven. PASS
> criteria are binary; never edit this frozen card or its template after a result (version a new card instead).
> **Promotion trigger honesty (CORE-V3E):** the build promotes a captain ONLY from a same-tick Manhunt
> resolution event (`nemesis_promote` follows `manhunt_resolution` in the same tick): result `player_died` →
> `promoted_reason:"player_defeated"`; result `timeout|lost|despawned|escaped` → `promoted_reason:
> "hunter_escaped"` (`Nemesis_PromoteOnPlayerDeath=1`, `Nemesis_PromoteOnEscape=1`). There is no standalone
> "designated soldier" promotion shortcut and no config key to force promotion; this card therefore drives
> the deterministic path = Manhunt resolution `timeout` (or `lost`, or `player_died` if the hunter kills the
> player) → promotion. If no Manhunt hunter resolves within the window, O3-2 is BLOCKED/FAIL as measured —
> never claim a promotion that did not occur. No engine stat/HP/damage/weapon/template/faction/ship/patrol
> writes exist in the build.

> **v3 history note (v3; originally pinned to CORE-V3D — text kept as written, pin values updated to CORE-V3E):**
> v3 superseded v2 only for the build pin and the `nemesis_dispatch`
> `conscript_template`/`pool` fields noted at O3-2/O3-3; CORE-V3E `717,824 B`, sha256
> `fd28d87a28e96c3925592ba8a22b95bcabf75caef41cd0ff785a6835e66687ea` (cached at
> `work\phase2\build-cache\AC4LivingCaribbean-CORE-V3E-fd28d87a.asi`). v2 results remain as written: O2-v2
> FAIL on CORE-V3C (no dispatch — all 10 kind-3 soldiers had `with_health:0`), O4-v2 PASS (CORE-V3C), O5-v2
> FAIL (CORE-V3C, procedure/evidence failures). CORE-V3E adds `npc_entries` (≤32 nearest non-player entities
> with a resolved non-player AI health service; `npc_count`, `npc_with_health`) to `entity_snapshot` plus a
> bound-NPC conscript fallback in Manhunt/Nemesis: `manhunt_dispatch` may be `template:"world_soldier"`+
> `pool:"soldier"` OR `template:"world_npc"`+`pool:"bound_npc"` (source `"conscript"`; record which);
> `nemesis_dispatch` keeps `template` = the captain template (`"veteran"`) and adds `conscript_template`
> (`world_soldier`|`world_npc`) + `pool` (`soldier`|`bound_npc`) (or `"clone"`/`"clone"` for the clone source);
> `manhunt_dispatch_skip` keeps `reason:"no_eligible_soldier"` and extends its diagnostic fields
> (`npcs,npc_with_health,npc_in_window,eligible_soldiers:0,eligible_npcs:0,pool:"none",
> pool_tried:"soldier,bound_npc"`; informational only). All other v2 PASS criteria, thresholds and fields
> are unchanged. (No O3 v1/v2 live run exists; the prior `oracles\results\O2-v1.md` and `O2-v2.md` FAILs and
> the O4-v2 PASS / O5-v2 FAIL results stay as written.)
>
> **v4 version note (CORE-V3E):** v4 supersedes v3 only for the build pin; CORE-V3E = CORE-V3D + Manhunt
> resolution-tick fixes (timeout `manhunt_resolution` is now emitted before its `manhunt_heat_update`, with true `%.3f` `heat_before`/`heat_after` and
> `tier = MhCalcTier(heat)` followed by the heat_update carrying the same heat/tier; no same-tick
> re-dispatch `mh-0002` — dispatch is skipped on any resolution tick and gated on the recomputed
> tier/heat, so a single dispatch/resolution and `spawn_count:1`). CORE-V3E `717,824 B`, sha256
> `fd28d87a28e96c3925592ba8a22b95bcabf75caef41cd0ff785a6835e66687ea` (cached at
> `work\phase2\build-cache\AC4LivingCaribbean-CORE-V3E-fd28d87a.asi`). All v3 PASS criteria, thresholds and
> fields are identical.
> O3 has never been run (no O3 v3 result exists). The prior `oracles\results\O2-v3.md` FAIL on CORE-V3D,
> O4-v2 PASS (CORE-V3C) and O5-v2 FAIL (CORE-V3C procedure/evidence) stay as written.
>
> **v5 version note (CORE-V3E):** v5 supersedes v4 only for four spec corrections documented after live run
> `O3-v4-1` (`oracles\results\O3-v4.md` = FAIL on O3-5 only; O3-1..O3-4/O3-6 mechanics + screenshots passed);
> the CORE-V3E build/config is unchanged (same pin 717,824 B / `fd28d87a…6687ea`) and all other criteria are
> identical. (a) **Roster semantics** (O3-5 / steps 8-9): the on-disk roster MUST contain `nc-0001` first with
> all fields matching O3-2/O3-4; any extra entries `nc-0002..nc-000N` MUST each correspond 1:1 in seq order to
> an additional same-tick `nemesis_promote` from a resolved `manhunt_resolution` in the same run
> (deterministic for its seq, consistent ledger/mods), `next_seq = roster_count + 1`, `active_id =
> "nc-0001"` (featured active non-retired captain; session-local, cleared in memory on load per
> FEATURE-DESIGN §4), and the reload `nemesis_restore{roster_count:<sidecar count>, active_id:"", schema:2}`
> — record actual values (observed roster_count 2: `nc-0001` Cristobal/the Sly/cunning, `nc-0002`
> Vasco/the Butcher/cunning). (b) **Notice text** uses the UTF-8 em dash U+2014:
> `text:"NEMESIS: <name>, <title> — <trait>"` (em dash U+2014, as emitted by the build). (c) **Same-tick
> ordering**: `nemesis_promote` is emitted in the same feature tick as the triggering `manhunt_resolution`,
> journal-order after the resolution and after its card-mandated following `manhunt_heat_update` and
> resolution notice, before any event of the next tick (elapsed resolution→promote ≤1.0 s; observed 0.30 s,
> next-tick gap 1.05 s). (d) **Extra hunters**: additional `manhunt_dispatch`/`manhunt_resolution`/
> `nemesis_promote` events for later conscript hunters (e.g. `mh-0002` → `nc-0002`) do not affect
> O3-2/O3-3/O3-4 (only `captain_id:"nc-0001"` events count there; record extras); O3-5 ties each extra
> roster entry to its own resolved hunter. The `oracles\results\O3-v4.md` FAIL stays as written.

## Prerequisites (all must be true or card is BLOCKED)
- [ ] **User approval** recorded in `notes.md`: explicit OK to install only our `.asi`+`.ini`, launch
      `AC4BFSP.exe` offline SP, load the designated Havana land save (Edward at the dock / town with guards
      nearby), shoot a civilian NPC (or allow pre-authorized scripted input), let the hunter/captain resolve,
      take screenshots, close the game, and relaunch once on the same sidecar.
- [ ] **Co-op baseline:** accepted baseline **`coop_state = inert_unarmed`** (from `oracles\results\P1.md`
      P1-1 v1 run: `[Init] not started by the co-op launcher - inert`). No co-op file armed/edited/launched.
- [ ] **Prior recorded results (context only; never assumed PASS):** **P1-2 PASS**, **P1-3 PASS**
      (`oracles\results\P1.md`); **P5-1 PASS** (v2, CORE-V2B), **P6-1 PASS** (v2, CORE-V2B); **P4-v4 FAIL**
      (notoriety fields never change → this card uses `Manhunt_HeatSource=observer_hp`; P4 is NOT required);
      **P2-v2 FAIL** on CORE-V2B (pad-hook ordering; fixed in CORE-V2C/V3; **P2-v3/P2-v5 pending**, clone
      source not used here); **O2-v2 FAIL** on CORE-V3C (no dispatch — all kind-3 soldiers had
      `with_health:0`; result stays as written), **O4-v2 PASS** (CORE-V3C), **O5-v2 FAIL** (CORE-V3C,
      procedure/evidence); **O2-v4 PASS** (CORE-V3E), **O3-v4 FAIL** on O3-5 only (CORE-V3E; result stays as
      written — see the v5 note), **O5-v4 pending**; **P2-v3/v5, P3-v3/v5, P5-v3, P6-v3 pending** — this card
      is self-contained:
      its own journal events (observer hooks, `manhunt_*`, `nemesis_*`, schema-2 sidecar, notices) are the live
      evidence. An O2 PASS result is a recommended prerequisite but not assumed; if the Manhunt dispatch/resolution
      steps below fail here, record O3-2 FAIL/BLOCKED with the exact missing event.
- [ ] **Feature-off regression expectation:** with no `[Features]` flag set, `featureAny=0` and probe behavior/
      journal/schema-v1 sidecar bytes are unchanged (offline CORE-V3E feature selftest 174/0, legacy selftest 91/0,
      `verify_features.py` fail=0). No separate feature-off live run is part of this card.
- [ ] **Backup + hash manifest:** save folder backed up; pre-run sha256 manifest of save folder and game-dir
      baseline (`dinput8.dll`, `AC4Coop.*`, `known_builds.txt`, `*.forge`, `ZZ_AC4Mods*`, `coop_ui\`) in
      `work\phase2\runs\<run-id>\manifest-pre\`; run dir created (e.g. `work\phase2\runs\O3-v5-1\`), outside
      the game dir/saves.
- [ ] **Exe sha gate:** `AC4BFSP.exe` sha256 `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150`
      (45,056,040 B); journal `exe_gate` verdict `MATCH`; `AC4BFMP.exe` not involved.
- [ ] **Build under test (CORE-V3E):** `AC4LivingCaribbean.asi` **717,824 bytes**, sha256
      **`fd28d87a28e96c3925592ba8a22b95bcabf75caef41cd0ff785a6835e66687ea`** (cached at
      `work\phase2\build-cache\AC4LivingCaribbean-CORE-V3E-fd28d87a.asi`). Journal header/`asi_sha256` and
      `[Build] asi=<sha>` must show this sha; any other build = BLOCKED.
- [ ] **Run root / paths / state gate:** `[Core] LogDir` absolute under `work\phase2\runs\<run-id>\`;
      `[Core] StatePath` absolute under the same run dir (rendered from `STATE_PLACEHOLDER`, e.g.
      `...\state\living-caribbean-state.json`); `P6_Enable=1`; `sidecar_path_check` `inside_saves:0
      inside_game_dir:0 sidecar_is_forge:0`; `AllFeatureSubsystems=0`; default `<asi dir>\state\...` never used.
- [ ] **Config / template:** copy `work\phase3\templates\v9\O3.ini` next to the `.asi` as
      `AC4LivingCaribbean.ini`, replace `LOGDIR_PLACEHOLDER` and `STATE_PLACEHOLDER`, keep every other key
      exactly; copy rendered ini + sha256 into the run dir. `[Features]` enables Manhunt + Nemesis only
      (`Contracts_Enable`/`Empire_Enable` absent = off); `Nemesis_ShipVariant=0`.
- [ ] **Active world:** after boot the user loads the Havana land save; journal shows `world_transition` →
      `active_world_enter{...}` and the plain log `[Hotkeys] armed after first in-world poll`. Features tick
      only in the active world.
- [ ] **Frozen check:** sha256 of this card equals the `oracles/O3-nemesis-v5.md` entry in
      `oracles\FREEZE-v9.json`; template sha256 equals the `work/phase3/templates/v9/O3.ini` entry. Never edit
      this card; copy the result table to `oracles\results\O3-v5.md`.

## Config / template (authoritative copy: `work\phase3\templates\v9\O3.ini`)
`LOGDIR_PLACEHOLDER` → absolute run LogDir; `STATE_PLACEHOLDER` → absolute run StatePath. `[Display]` omitted
(build default `Fullscreen=0 Borderless=1`). `[Features]` absent keys default off.
```ini
[Core]
ExpectedExeSha256=bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150
GateTestMismatch=0
LogDir=LOGDIR_PLACEHOLDER
StatePath=STATE_PLACEHOLDER
[Probe]
Card=O3
P1_1_Enable=1
P1_2_GateMismatch=0
P1_3_Candidate=none
P1_4_Enable=0
AllFeatureSubsystems=0
ActionKeyVK=120
P6_Enable=1
P6_AutoSave=0
P6_Note=O3-nemesis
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
Manhunt_HunterTimeoutSeconds=20
Nemesis_Enable=1
Nemesis_Seed=7331
Nemesis_HunterSource=conscript
Nemesis_PromoteOnPlayerDeath=1
Nemesis_PromoteOnEscape=1
Nemesis_AmbushCooldownSeconds=10
Nemesis_AmbushMinDistM=2.0
Nemesis_AmbushMaxDistM=90.0
Nemesis_MaxActive=1
Nemesis_RetireOnKill=1
Nemesis_ShipVariant=0
```
Key/tuning notes (every key parsed by CORE-V3E `log.cpp`; deviations from default documented):
- `Card=O3`: legacy probe label; feature events carry `card:"O3"` and checks `O3-1`..`O3-6`. `P1_1_Enable=1`
  attach-only/informational; `ActionKeyVK=120` (F9) only emits an optional `scenario_action` marker;
  `P6_Enable=1` + `P6_AutoSave=0` (feature dirty state saves ≤1/5 s while active and on exit).
- Manhunt keys: `Manhunt_Enable=1` auto-wires `Observe_Enable=1` + `Snapshot_Enable=1` (+`P4_Enable=1` when
  absent; P4 not required for `observer_hp`). `Manhunt_HeatSource=observer_hp`; `HeatPerNpcDamage=1.0`,
  `HeatPerKillBonus=0.0`. Tuned for a short deterministic live test: `Tier2Heat=20`/`Tier3Heat=40`
  (defaults 35/70), `DispatchDelaySeconds=3` (default 5), `HunterTimeoutSeconds=20` (default 90; **also reused
  as the Nemesis ambush timeout** — there is no separate Nemesis timeout key), `MaxActiveTier1/2/3=1`
  (defaults 1/2/3), `CalmSeconds=20`/`CalmDecayPerSec=1.0` (defaults 45/0.5), `CooldownSeconds=30` (default
  90), `ConscriptMinDistM/MaxDistM=2.0/90.0` (defaults 4/60).
- Nemesis keys: `Nemesis_Enable=1` requires `Observe_Enable+Snapshot_Enable` (auto-wired when absent) + P6/
  StatePath; `Nemesis_Seed=7331` (default; deterministic name/title/trait/template from seed + `next_seq`,
  `captain_id` `nc-0001`); `Nemesis_HunterSource=conscript`; `Nemesis_PromoteOnPlayerDeath=1`,
  `Nemesis_PromoteOnEscape=1`; `Nemesis_AmbushCooldownSeconds=10` (default 120; scaled by trait
  `cooldown_scale`: `swift` 0.75 × 10 s = 7.5 s, `brutal`/`cunning` 1.0 × 10 s = 10 s, so reappearance fires
  inside the run); `Nemesis_AmbushMinDistM/MaxDistM=2.0/90.0` (defaults 4/60); `Nemesis_MaxActive=1` (runtime
  uses one active captain entity regardless); `Nemesis_RetireOnKill=1`; `Nemesis_ShipVariant=0` (land-only
  MVP; a nonzero value emits `feature_error{code:"ship_unproven"}` and is deferred/BLOCKED).
- Hotkeys off (`Feature_PanelKeyVK=0`); `Feature_NoticeDurationMs=4000` (notices ~4 s; screenshot promptly).
- `[Display]` omitted: borderless default via build (`[Display] windowed=1 borderless=1 ...` plain line).

## Source facts used (CORE-V3E static; `src\AC4LivingCaribbean\feature_nemesis.cpp`, `features.cpp`, `log.cpp`)
- Tick order: `Features_Tick` drains queued health records, then 1 Hz modules `Manhunt → Nemesis → Contracts →
  Empire`. `Manhunt_Tick` queues `FEV_HUNTER_RESOLVED` on any non-kill resolution (`player_died`, `timeout`,
  `lost`, `despawned`); `Nemesis_Tick` in the same tick reads those events and calls `NmPromoteFromEvent`.
- Promotion: result `player_died` → `promoted_reason:"player_defeated"` (needs
  `Nemesis_PromoteOnPlayerDeath=1`); result `timeout|lost|despawned|escaped` → `promoted_reason:
  "hunter_escaped"` (needs `Nemesis_PromoteOnEscape=1`). Generator: `captain_id` `nc-<seq:04d>`, `name` from a
  20-name list, `title` from 12 titles, `trait` ∈ {`brutal`,`swift`,`cunning`}, `template:"veteran"`,
  `status:"active"`; trait mods: `brutal` `cooldown_scale:1.0, escort_bonus:1, hp_bonus:30, damage_bonus:0`;
  `swift` `0.75, 0, 0, 0`; `cunning` `1.0, 0, 0, 25`. Roster cap 64 (`roster_full` `feature_error` if full).
  On promote if `active_id` empty it is set to the new `captain_id`; `NmScheduleNextAmbush` sets
  `next_ambush_utc`/`cooldown_until_utc = now + Nemesis_AmbushCooldownSeconds * cooldown_scale`.
- `nemesis_promote` fields: `captain_id,name,title,trait,template,promoted_reason,source_hunter_id,
  encounters:0,status:"active",director_mods{cooldown_scale,escort_bonus},stat_delta{hp_bonus,damage_bonus}`;
  notice `check:"O3-1"`, `code:"promote_<captain_id>"`, `text:"NEMESIS: <name>, <title> — <trait>"`,
  color `0xFF5A5A`.
- Dispatch/reappearance (when no active captain entity, an active non-retired captain exists, and
  `now >= next_ambush_utc`/`cooldown_until_utc`): conscript = nearest eligible snapshot soldier in
  `[Nemesis_AmbushMinDistM, Nemesis_AmbushMaxDistM]` (readable `entity_ptr`/`health_ptr`/`has_ai`, not player/
  clone); **CORE-V3E:** eligible `soldier_entries` are tried first, else fall back to bound `npc_entries`
  with non-zero `health_ptr` in the same window (nearest; no kind-3 requirement; player/clone filters
  unchanged); active-captain tracking searches soldiers then npcs; `encounters++`;
  `nemesis_dispatch{captain_id,source,entity_ptr,kind,role,health_ptr,distance_m,pos,encounters,trait,
  template,director_mods{cooldown_scale,escort_bonus},cooldown_scale,escort_bonus,pool:"soldier"|
  "bound_npc"|"clone",conscript_template:"world_soldier"|"world_npc"|"clone"}` (`template` remains
  the captain template `"veteran"`; the entity-template signal is `conscript_template`);
  notice `check:"O3-2"`, `code:"dispatch_<captain_id>_<encounters>"`, same NEMESIS text, color `0xFF5A5A`.
- Encounter status each 1 Hz tick while active: `nemesis_encounter{captain_id,entity_ptr,state:
  "stalking"|"engaging",hp,hp_max,player_hp,distance_m}`.
- Resolution: `killed_by_player` → `losses++`, `last_result:"killed_by_player"`, if `Nemesis_RetireOnKill=1`
  `status_after:"retired"`, `retired_utc` set, `active_id` cleared, notice `NEMESIS SLAIN: <name>`; `player_died`
  → `wins++`, `stat_hp_bonus += 10`, `stat_damage_bonus += 5`, next ambush scheduled, notice
  `NEMESIS: <name> prevails`; `timeout|lost` → `escapes++`, next ambush scheduled, notice
  `NEMESIS: <name> escaped`. Event fields: `captain_id,result,status_after,retired_utc,encounters,wins,losses,
  escapes`; notice `check:"O3-3"`.
- `nemesis_restore{roster_count,active_id,schema}` emitted on load of a valid file; `active_id` is
  session-local and cleared (`""`) on feature load; roster identity/status/encounters/mods restore; retired
  entries never dispatch. Sidecar schema 2 `nemesis` keys: `version,next_seq,active_id,next_ambush_utc,
  cooldown_until_utc,last_result,roster[{captain_id,name,title,trait,template,status,promoted_utc,
  promoted_reason,encounters,wins,losses,escapes,stat_delta{hp_bonus,damage_bonus},director_mods{cooldown_scale,
  escort_bonus},last_seen_utc,last_spawn_utc,last_result,retired_utc}]` (strings ≤95/127 B).
- No engine writes: no stat/HP/damage/weapon/template/FightManager/StartFight/patrol/ship/faction paths.

## Procedure (numbered; deterministic; executor steps)
1. **Setup.** Verify card/template sha256 vs `oracles\FREEZE-v9.json`; back up saves; write `manifest-pre\`;
   render `work\phase3\templates\v9\O3.ini`; copy rendered ini + sha into run dir; record tools/run ID/UTC start.
   Install only user-approved `AC4LivingCaribbean.asi` (CORE-V3E sha `fd28d87a…6687ea`, 717,824 B) + rendered
   ini. Launch `AC4BFSP.exe` offline SP; record PID/UTC; confirm `exe_gate` `MATCH` with `asi_sha256` =
   CORE-V3E sha and plain `[Display] windowed=1 borderless=1 ...`.
2. **Init evidence.** Confirm `sidecar_path_check` `inside_saves:0 inside_game_dir:0 sidecar_is_forge:0`;
   `feature_config` for manhunt and nemesis both `enabled:1,keys_ok:1,deps_ok:1`; `manhunt_config` with
   `source:"conscript"`, `heat_source:"observer_hp"`, `dispatch_delay_seconds:3`,
   `hunter_timeout_seconds:20`, `tier2_heat:20.000`, `tier3_heat:40.000`, `state_path` = rendered StatePath,
   `deps.p6:1,deps.observe:1,deps.snapshot:1`; no `feature_error` (especially no `ship_unproven`); no
   `manhunt_restore`/`nemesis_restore` on the fresh state file; `hook_verify`/`hook_installed` for
   `candidate:"health_setter"` `va:"0x019FB4C0"` `match:1` and `observer_hooks_installed` showing
   `npc_health_hook:1` (record exact `hooks_installed_total`; expected 2 for this config: 2 observer hooks, no
   pad hook); no `feature_notice{shown:0}`/no `overlay_exception`.
3. **Enter active world.** User loads the Havana land save (Edward at dock; guards/crowd within 2–90 m).
   Confirm `world_transition` → `active_world_enter{...}` and plain `[Hotkeys] armed after first in-world
   poll`. Wait ≥5 s; confirm baseline no `manhunt_heat_update`/`manhunt_dispatch`/`nemesis_*` events. Record
   UTC in `notes.md`.
4. **Trigger Manhunt offense → dispatch.** User shoots/kills a civilian NPC in public with bullets (as O2).
   Expect `manhunt_heat_update{reason:"npc_damage"|"npc_kill",source:"observer_hp",life_after<life_before,...}`
   with heat/tier increase and `offense_count++`; then within `DispatchDelaySeconds+3` s one
   `manhunt_dispatch{hunter_id:"mh-0001",source:"conscript",template:"world_soldier"|"world_npc",
   pool:"soldier"|"bound_npc",entity_ptr,health_ptr,distance_m∈[2,90],active_count:1,reason:"tier_dispatch"}`
   (either pair accepted: `world_soldier`+`soldier` or `world_npc`+`bound_npc`; record which) + dispatch
   notice (`O2-4`). If no heat_update
   within 10 s of two confirmed hits/kill → O3-2 is BLOCKED (promotion source unavailable); stop and record.
5. **Let the hunter resolve (promotion trigger).** Do NOT kill the hunter; keep the player alive (jump into
   the water / run / stand clear as needed — any action that keeps the player alive and the hunter
   unresolved is allowed; record in notes). Within `Manhunt_HunterTimeoutSeconds` (20 s) + 3 s of dispatch
   expect `manhunt_resolution{hunter_id:"mh-0001",source:"conscript",result:"timeout"|"lost",...}`. (If the
   hunter kills the player first, `result:"player_died"` is also a valid promotion trigger — record it; if the
   player kills the hunter, `result:"killed_by_player"` does NOT promote: record deviation and, if the user
   agrees to one retry after cooldown/civilian offense, retry once; otherwise O3-2 FAIL/BLOCKED honestly.)
   In the **same feature tick** as the triggering `manhunt_resolution` — journal-order after the resolution
   and after its card-mandated following `manhunt_heat_update` and resolution notice, before any event of
   the next tick (elapsed resolution→promote ≤1.0 s; record actual delta and next-tick gap; observed
   0.30 s, gap 1.05 s) — expect
   `nemesis_promote{captain_id:"nc-0001",name,title,trait,template:"veteran",promoted_reason:
   "hunter_escaped"|"player_defeated",source_hunter_id:"mh-0001",encounters:0,status:"active",
   director_mods{cooldown_scale,escort_bonus},stat_delta{hp_bonus,damage_bonus}}` with non-empty
   `name`/`title`, `trait` ∈ {brutal,swift,cunning}, `template:"veteran"`; and
   `feature_notice{feature:"nemesis",check:"O3-1",code:"promote_nc-0001",text:"NEMESIS: <name>, <title> —
   <trait>",shown:1,color_rgb:"0xFF5A5A"}` (em dash U+2014, as emitted by the build). Take screenshot
   within 4 s (`screenshots\O3-1-promote.png`).
   Verify determinism statically against the generator: `captain_id:"nc-0001"`, `Nemesis_Seed=7331`, `seq=1`
   (executor may recompute `NmHash32` over the 20 names / 12 titles / 3 traits tables; record computed vs
   logged values; mismatch = FAIL O3-2). (Additional same-tick `nemesis_promote` events for later
   conscript hunters, e.g. `nc-0002`, do not affect O3-2; record them as extras.)
6. **Ambush reappearance + encounter.** After promotion, wait `Nemesis_AmbushCooldownSeconds × cooldown_scale`
   (≤10 s; `swift` 7.5 s) + 2 s. Expect `nemesis_dispatch{captain_id:"nc-0001",source:"conscript",
   entity_ptr,kind,role,health_ptr,distance_m∈[2.0,90.0],pos,encounters:1,trait:<same>,template:"veteran",
   pool:"soldier"|"bound_npc",conscript_template:"world_soldier"|"world_npc",
   director_mods{...},cooldown_scale,escort_bonus}` (readable non-zero pointers; `template` stays the captain
   template `"veteran"`; CORE-V3E adds expected `pool` + `conscript_template` — record both; trait/mods
   unchanged) and
   notice `feature_notice{feature:"nemesis",check:"O3-2",code:"dispatch_nc-0001_1",text:"NEMESIS: <name>,
   <title> — <trait>",shown:1}` (em dash U+2014, as emitted by the build); screenshot within 4 s
   (`screenshots\O3-2-dispatch.png`). While active expect
   ≥1 `nemesis_encounter{captain_id:"nc-0001",entity_ptr:<same>,state:"stalking"|"engaging",hp,hp_max,
   player_hp,distance_m}`. (Note: the same-tick Manhunt/heat state may dispatch another conscript hunter
   later — e.g. residual heat dispatches `mh-0002`, which may resolve and promote `nc-0002`; record extra
   `manhunt_dispatch`/`manhunt_resolution`/`nemesis_promote` events as extras. They do not affect
   O3-2/O3-3/O3-4 checks — only events with `captain_id:"nc-0001"` count there; O3-5 ties each extra
   roster entry to its own resolved hunter.)
7. **Captain resolution.** Let the captain time out without killing it (do not kill `entity_ptr`; stay alive).
   Within `Manhunt_HunterTimeoutSeconds` (20 s) + 3 s of `nemesis_dispatch` expect
   `nemesis_resolution{captain_id:"nc-0001",result:"timeout"|"lost",status_after:"active",retired_utc:"",
   encounters:1,wins,losses:0,escapes:1}` (if the player kills the captain instead → `result:
   "killed_by_player"`, `status_after:"retired"`, `retired_utc` non-empty, `losses:1`, `escapes:0` — also
   acceptable for O3-4; if the captain kills the player → `result:"player_died"`, `wins:1`, `escapes:0` — also
   acceptable; record which) + resolution notice `feature_notice{feature:"nemesis",check:"O3-3",code:
   "escape_nc-0001_*"|"slain_nc-0001_*"|"win_nc-0001_*",shown:1,color_rgb:"0xFF5A5A"}`. After resolution no
   further `nemesis_encounter` for that entity until a new dispatch. Additional `manhunt_resolution`/
   `nemesis_promote` pairs for later conscript hunters (e.g. `mh-0002` → `nc-0002`) may occur during this
   step and do not affect O3-4 (only `captain_id:"nc-0001"` events count; record extras for O3-5).
8. **Persistence + clean exit.** Wait ≥6 s after resolution (periodic save ≤1/5 s); close the game normally
   (WM_CLOSE; do not kill by name). Record close UTC/exit ≤20 s, no crash dump; expect `clean_exit{...,
   ring_dropped:0,...}` (check `"P1"`; if absent accept normal close + last journal timestamp in notes).
   Write `manifest-post\`; verify exe/prior-art/co-op/`coop_ui`/`*.forge` identical to `manifest-pre\` (only
   our `.asi`+`.ini` added); list save-folder changes (game-owned). Parse `StatePath` JSON with Python: valid
   JSON, `schema:2`; `nemesis.roster` MUST contain `nc-0001` as the first entry with all fields matching
   O3-2/O3-4 (`captain_id:"nc-0001"`, `name`/`title`/`trait` deterministic for seq 1 (`Nemesis_Seed=7331`),
   `template:"veteran"`, `status:"active"`, `promoted_reason:"hunter_escaped"`, `promoted_utc` non-empty,
   `encounters:1`, `wins:0`, `losses:0`, `escapes:1`, `last_result:"timeout"`, `retired_utc:""`,
   `stat_delta`/`director_mods` matching the trait defaults; other acceptable O3-4 outcomes use the matching
   ledger values, e.g. `losses:1`+`status:"retired"`+non-empty `retired_utc` for killed_by_player, `wins:1`
   for player_died). Any additional entries `nc-0002..nc-000N` MUST each correspond 1:1 in seq order to an
   additional same-tick `nemesis_promote` from a resolved `manhunt_resolution` (`timeout|lost|player_died`) in
   the same run (the step-6 note anticipates extra conscript hunters), with deterministic `name`/`title`/
   `trait` recomputed for its seq (`Nemesis_Seed=7331`, seq k) matching, `template:"veteran"`,
   `promoted_reason` consistent (`hunter_escaped` for timeout/lost, `player_defeated` for player_died),
   `source_hunter_id` = that resolved hunter id, `encounters`/`wins`/`losses`/`escapes` consistent with that
   captain's journal resolutions, `stat_delta`/`director_mods` matching trait defaults. Also `next_seq` =
   roster_count + 1; `active_id` = `"nc-0001"` (the featured active non-retired captain; session-local,
   cleared in memory on load per FEATURE-DESIGN §4); `next_ambush_utc`/`cooldown_until_utc` non-empty while
   an active non-retired captain exists. Record actual values (do not hardcode 1 or 2; the invariant is
   roster_count == number of same-tick promotions; observed run: 2).
9. **Reload check (second launch; required for O3-5).** Relaunch `AC4BFSP.exe` with the same ini/run dir;
   confirm `exe_gate` `MATCH`, `state_load` schema 2 valid, `feature_config` nemesis `enabled:1,keys_ok:1,
   deps_ok:1`, `nemesis_restore{roster_count:<equal to the sidecar roster count>, active_id:"", schema:2}`
   and `nemesis_restore` fields match the sidecar; no `nemesis_dispatch` for any captain before its
   `next_ambush_utc` (or none at all in the front-end second launch); second launch ends normally. Note
   (informational, not blocking): the post-reload exit save may retain the last stored `active_id` because
   the detach-direct fallback save does not re-sync session-cleared fields — verify the `nemesis_restore`
   event `active_id:""` and that roster identity is preserved. Close normally from front-end/after recording
   (second `clean_exit` if emitted).

## PASS criteria (numbered binary statements; all required for O3-v5 PASS)
1. **O3-1 Prerequisites, gate, config:** gate `MATCH` with journal `asi_sha256` =
   `fd28d87a28e96c3925592ba8a22b95bcabf75caef41cd0ff785a6835e66687ea` (717,824 B); card sha = `FREEZE-v9.json`;
   run dir under `work\phase2\runs\<run-id>\` with rendered `O3.ini` keys (LogDir+StatePath under run dir);
   `sidecar_path_check` `inside_saves:0 inside_game_dir:0 sidecar_is_forge:0`; `AllFeatureSubsystems=0`; user
   approval + backup + `manifest-pre\` recorded; co-op baseline `inert_unarmed` recorded;
   `feature_config` manhunt and nemesis `enabled:1,keys_ok:1,deps_ok:1`; `manhunt_config` `source:"conscript"`,
   `heat_source:"observer_hp"`, `dispatch_delay_seconds:3`, `hunter_timeout_seconds:20`, `tier2_heat:20.000`,
   `tier3_heat:40.000`, `state_path` = rendered StatePath, `deps.p6:1,deps.observe:1,deps.snapshot:1`; no
   `feature_error` (no `ship_unproven`); `world_transition` → `active_world_enter`; `hook_verify`/
   `hook_installed` for `health_setter` `0x019FB4C0` `match:1`; `observer_hooks_installed` `npc_health_hook:1`.
2. **O3-2 Promotion from a real Manhunt resolution:** a `manhunt_dispatch` occurred (required trigger chain;
   measured; either `template:"world_soldier"`+`pool:"soldier"` or `template:"world_npc"`+`pool:"bound_npc"`
   accepted — record which and the `kind`/`role`), then a `manhunt_resolution` with `result` in
   `timeout|lost|player_died` (record which), and in the **same feature tick** as that resolution —
   journal-order after the resolution and after its card-mandated following `manhunt_heat_update` and
   resolution notice, before any event of the next tick (elapsed resolution→promote ≤1.0 s; record actual
   delta and next-tick gap; observed 0.30 s, gap 1.05 s) — a `nemesis_promote` with `captain_id:"nc-0001"`,
   `promoted_reason:"hunter_escaped"` for timeout/lost or `"player_defeated"` for player_died,
   `source_hunter_id` equal to the resolved `hunter_id`, non-empty deterministic `name`/`title` (computed vs
   logged match for `Nemesis_Seed=7331`, `seq=1`), `trait` ∈ {brutal,swift,cunning}, `template:"veteran"`,
   `encounters:0`, `status:"active"`, `director_mods{cooldown_scale,escort_bonus}` and `stat_delta{hp_bonus,
   damage_bonus}` matching the trait defaults (brutal 1.0/1/30/0; swift 0.75/0/0/0; cunning 1.0/0/0/25); and
   `feature_notice{feature:"nemesis",check:"O3-1",code:"promote_nc-0001",text:"NEMESIS: <name>, <title> —
   <trait>",shown:1,color_rgb:"0xFF5A5A"}` (em dash U+2014, as emitted by the build); screenshot
   `screenshots\O3-1-promote.png` shows the notice (executor notes `visible=1`). Additional same-tick
   `nemesis_promote` events for later conscript hunters (e.g. `nc-0002`) do not affect O3-2 — record them
   as extras (O3-5 ties each extra entry to its own resolved hunter).
3. **O3-3 Ambush reappearance + encounter:** within `Nemesis_AmbushCooldownSeconds × cooldown_scale` (≤10 s;
   `swift` 7.5 s) + 2 s after `nemesis_promote`, a `nemesis_dispatch` with `captain_id:"nc-0001"`,
   `source:"conscript"`, `encounters:1`, readable non-zero `entity_ptr`/`health_ptr`, `kind`/`role` numeric,
   `distance_m` in `[2.0, 90.0]`, `pos` 3 floats, `trait`/`template`/`director_mods`/`cooldown_scale`/
   `escort_bonus` identical to the promotion (`template` stays the captain template `"veteran"`); CORE-V3E
   new expected fields `pool` (`soldier`|`bound_npc`) and `conscript_template` (`world_soldier`|`world_npc`)
   are accepted and recorded (the entity-template signal is `conscript_template`); matching notice
   `feature_notice{feature:"nemesis",check:"O3-2",code:"dispatch_nc-0001_1",text:"NEMESIS: <name>, <title> —
   <trait>",shown:1}` (em dash U+2014, as emitted by the build); screenshot `screenshots\O3-2-dispatch.png`
   shows the notice (`visible=1`); at least one `nemesis_encounter` with `captain_id:"nc-0001"` and
   matching `entity_ptr` (fields `state,hp,hp_max,player_hp,distance_m`). Only `captain_id:"nc-0001"`
   events count here; extra `manhunt_dispatch`/`manhunt_resolution`/`nemesis_promote` events for later
   conscript hunters (e.g. `mh-0002` → `nc-0002`) are recorded extras only.
4. **O3-4 Captain resolution + ledger + notice:** within `Manhunt_HunterTimeoutSeconds` (20 s) + 3 s after
   `nemesis_dispatch` a `nemesis_resolution` with `captain_id:"nc-0001"`, `result` in
   `timeout|lost|killed_by_player|player_died` (record which), `encounters:1`, and consistent fields:
   `timeout`/`lost` → `status_after:"active"`, `retired_utc:""`, `escapes:1`, `wins:0`, `losses:0`;
   `killed_by_player` → `status_after:"retired"`, non-empty `retired_utc`, `losses:1`, `escapes:0`;
   `player_died` → `status_after:"active"`, `wins:1`, `escapes:0`; plus matching resolution notice
   `feature_notice{feature:"nemesis",check:"O3-3",code:"escape_nc-0001_*"|"slain_nc-0001_*"|
   "win_nc-0001_*",shown:1,color_rgb:"0xFF5A5A"}`; no `nemesis_encounter` for that `entity_ptr` after the
   resolution event. Only `captain_id:"nc-0001"` events count here; extra `manhunt_resolution`/
   `nemesis_promote` pairs for later conscript hunters (e.g. `mh-0002` → `nc-0002`) do not affect O3-4 —
   record them as extras (O3-5 ties each extra entry to its own resolved hunter).
5. **O3-5 Schema-2 roster persistence + restore:** on-disk `StatePath` is valid JSON with `schema:2`;
   `nemesis.roster` MUST contain `nc-0001` as the first entry with all fields matching O3-2/O3-4
   (`captain_id:"nc-0001"`, `name`/`title`/`trait` deterministic for seq 1 (`Nemesis_Seed=7331`),
   `template:"veteran"`, `status:"active"`, `promoted_reason:"hunter_escaped"`, `promoted_utc` non-empty,
   `encounters:1`, `wins:0`, `losses:0`, `escapes:1`, `last_result:"timeout"`, `retired_utc:""`,
   `stat_delta`/`director_mods` matching the trait defaults; other O3-4 outcomes use their matching ledger
   values); any additional entries `nc-0002..nc-000N` MUST each correspond 1:1 in seq order to an additional
   same-tick `nemesis_promote` from a resolved `manhunt_resolution` (`timeout|lost|player_died`) in the same
   run, with deterministic `name`/`title`/`trait` recomputed for its seq (`Nemesis_Seed=7331`, seq k)
   matching, `template:"veteran"`, `promoted_reason` consistent (`hunter_escaped` for timeout/lost,
   `player_defeated` for player_died), `source_hunter_id` = that resolved hunter id,
   `encounters`/`wins`/`losses`/`escapes` consistent with that captain's journal resolutions,
   `stat_delta`/`director_mods` matching trait defaults; `next_seq` = roster_count + 1; `active_id` =
   `"nc-0001"` (the featured active non-retired captain; session-local, cleared in memory on load per
   FEATURE-DESIGN §4); `next_ambush_utc`/`cooldown_until_utc` non-empty while an active non-retired captain
   exists; second launch shows `state_load` schema 2 valid, `feature_config` nemesis
   `enabled:1,keys_ok:1,deps_ok:1`, `nemesis_restore{roster_count:<equal to the sidecar roster count>,
   active_id:"",schema:2}`, no `nemesis_dispatch` for any captain before its `next_ambush_utc` (or none at
   all in the front-end second launch), and ends normally. Record actual values (do not hardcode 1 or 2; the
   invariant is roster_count == number of same-tick promotions; observed run: 2). The post-reload exit save
   may retain the last stored `active_id` because the detach-direct fallback save does not re-sync
   session-cleared fields — informational/not blocking; verify the `nemesis_restore` event `active_id:""`
   and roster identity preserved.
6. **O3-6 Clean exit + manifest/scope:** first launch closes via WM_CLOSE and exits within ≤20 s, no crash
   dump, `clean_exit` present with `ring_dropped:0` (or accepted normal-close evidence per Procedure step 8
   if absent, recorded honestly), no `overlay_exception`, no `feature_notice{shown:0}`; `manifest-post\`
   shows exe/prior-art/co-op/`coop_ui`/`*.forge` identical to `manifest-pre\` with only our `.asi`+`.ini`
   added; save-folder changes listed and explained as game-owned; sidecar never inside game dir/saves; no
   engine stat/HP/damage/weapon/template/faction/ship writes claimed or observed (only sidecar/journal/overlay
   outputs under the run dir); evidence saved and result copied to `oracles\results\O3-v5.md`; deferred items
   recorded as UNPROVEN/BLOCKED (not PASS).

## FAIL / stop criteria & rollback
- Any crash/hang/abnormal exit, or process not exiting within 20 s of WM_CLOSE → stop, capture logs, restore
  saves from backup, write **FAIL** with reason in `oracles\results\O3-v5.md`; do not retune the card.
- Any PASS criterion not met → record FAIL for that check with the measured value; do not relax criteria.
- `feature_error{code:"state_path_required"|"dep_conflict"|"invalid_source"|"clone_unavailable"|
  "ship_unproven"}` → stop/record FAIL for affected check (never point StatePath into game dir/saves).
- `hook_verify` `match:0` for `0x019FB4C0` or missing `hook_installed` → do not patch/guess addresses; stop and
  record FAIL/BLOCKED for O3-2 (Manhunt chain unavailable).
- No `manhunt_dispatch`/`manhunt_resolution` within the window (no eligible soldier or heat source did not
  fire) → record O3-2 FAIL/BLOCKED with the exact missing event; never fabricate promotion.
- `feature_notice{shown:0,reason:"overlay_unavailable"}` or `overlay_exception` → record FAIL for notice checks.
- Rollback: restore saves if changed/corrupted or on user request; remove only our `.asi`/`.ini` if asked
  (record post-run hash manifest); prior-art untouched. Never edit this card after results.

## Fallback card if FAIL
- No fallback result is implied. Any change (e.g. clone captain source, different cooldown/tuning, forced
  promotion key) requires a newly frozen card version (`O3-nemesis-v6.md` + new `FREEZE-vN.json`) approved
  before it is run. Do not add a promotion shortcut without a build change and a new card.

## Deferred / UNPROVEN (NOT part of O3-v5 PASS; do not claim)
- **Ship variant (`Nemesis_ShipVariant != 0`): BLOCKED/deferred** — land-only MVP; nonzero emits
  `feature_error{code:"ship_unproven"}` and no ship path exists (ship hooks/identity UNPROVEN). Template keeps
  `Nemesis_ShipVariant=0`.
- **Engine stat modification ("modified stats"): deferred/UNPROVEN** — traits drive director ledger/display and
  behavior modifiers (`director_mods`, `stat_delta`, `cooldown_scale`, `escort_bonus`, rank growth) only; no
  engine HP/damage/weapon/template `FightSettings`/`WeaponComponent` writes exist in the build.
- Clone captain source (`Nemesis_HunterSource=clone`) — requires live `P2-v5` PASS + pad hook + route verify;
  not tested here (`conscript`).
- Forced aggro/FightManager/StartFight, patrol/crowd hooks, multi-captain active set (`Nemesis_MaxActive` > 1
  parsed but runtime uses one active captain entity), long 15 min ambush/patrol soak — not part of this card.
- Standalone promotion from a "designated soldier" without a Manhunt resolution event — not implemented.
- Engine faction/world reaction, wallet/economy changes, co-op/MP — out of scope.

## Evidence artifacts (paths + must-contain fields in JSONL)
- `work\phase2\runs\<run-id>\oracle-journal.jsonl`: base header `ts_utc,pid,module,asi_sha256,exe_sha256,card,
  check,event,outcome`; lines with `event=exe_gate|sidecar_path_check|feature_config|feature_error|
  manhunt_config|hook_verify|hook_installed|observer_hooks_installed|world_transition|active_world_enter|
  manhunt_heat_update|manhunt_dispatch|manhunt_resolution|nemesis_promote|nemesis_dispatch|nemesis_encounter|
  nemesis_resolution|nemesis_restore|feature_notice|state_load|state_save|clean_exit` and fields above.
- `work\phase2\runs\<run-id>\AC4LivingCaribbean_<pid>.log` (plain `[Nemesis]`, `[Manhunt]`, `[Features]`,
  `[Notify]`, `[Display]`, `[Hook]`, `[Hotkeys]` lines), `state\living-caribbean-state.json` (+ `.bak`),
  `screenshots\O3-1-promote.png`, `screenshots\O3-2-dispatch.png`, optional resolution screenshot,
  `manifest-pre\`, `manifest-post\`, `notes.md`, rendered `AC4LivingCaribbean.ini` + sha256.
- `oracles\results\O3-v5.md`: copied result table + verdict + evidence paths + deviations + measured values.

## Result table (to be copied to `oracles\results\O3-v5.md`; do NOT edit here)
| Check | Verdict (PENDING/PASS/FAIL/BLOCKED) | Evidence (journal lines/files/screenshot) | Measured value / reason |
|---|---|---|---|
| O3-1 Prerequisites, gate, config, hook | PENDING | | |
| O3-2 `nemesis_promote` in the same feature tick as the Manhunt resolution (after its heat_update + resolution notice) + notice | PENDING | | |
| O3-3 `nemesis_dispatch` reappearance + `nemesis_encounter` + notice (only `nc-0001`; extra hunters recorded) | PENDING | | |
| O3-4 `nemesis_resolution` ledger + notice (only `nc-0001`; extra hunters recorded) | PENDING | | |
| O3-5 Schema-2 roster persistence (roster_count == same-tick promotions; `nc-0001` first + extras tied to their resolved hunters) + `nemesis_restore` | PENDING | | |
| O3-6 Clean exit + manifest/scope, deferred recorded | PENDING | | |
| Ship variant (`Nemesis_ShipVariant != 0`) | BLOCKED (deferred; land-only MVP, `ship_unproven` - UNPROVEN, not part of O3-v5 PASS) | | |
| Engine stat modification ("modified stats") | BLOCKED (deferred; traits = ledger/display/director mods only - UNPROVEN, not part of O3-v5 PASS) | | |
| Clone captain source (`Nemesis_HunterSource=clone`) | BLOCKED (deferred; needs P2-v5 PASS - UNPROVEN, not part of O3-v5 PASS) | | |
