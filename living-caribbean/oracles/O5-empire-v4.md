# O5-v4 — Empire of the Brotherhood (frozen feature oracle card, v4; CORE-V3E)

| Field | Value |
|---|---|
| **Card ID** | `O5-v4` |
| **Title** | Empire of the Brotherhood — seeded 4-territory director layer (`havana`/`nassau`/`kingston`/`charlestown`), influence from completed contracts, threshold flip `navy`→`brotherhood` (`ownership_rev`++, notice + panel), consumed effects (`contract_reward_mult` 1.25 on the next `contracts_complete`; `heat_decay_mult` 0.5 on Manhunt decay), cycle hotkey, schema-2 persistence/restore, clean exit; engine faction/world reaction NOT claimed (deferred/UNPROVEN) |
| **Phase** | `3` (Phase-3 feature build; run root `work\phase2\runs\`) |
| **Version** | `v4` (frozen) |
| **Frozen UTC** | `2026-12-21T03:47:47Z` |
| **Status** | `PENDING` (authoring state; never claim passed in a card) |
| **Executor** | role / session (filled by executor) |

> **Live executor rule:** explicit **user approval** recorded in the run `notes.md` (who/when/scope) is required
> before installing `AC4LivingCaribbean.asi` + `AC4LivingCaribbean.ini`, launching `AC4BFSP.exe` offline SP,
> loading a save, pressing the hotkeys (panel U / Ctrl+Alt+U, accept Ctrl+Alt+V, cycle Ctrl+Alt+X), performing
> the in-game actions (stay alive for the survive contracts; shoot a civilian NPC once after the flip for the
> heat-decay probe), taking screenshots, closing the game, and relaunching on the same sidecar. Offline
> single-player only; `AC4BFMP.exe` out of scope; never touch anti-cheat/DRM/ownership/online; never edit the
> exe, saves or prior-art files (`dinput8.dll`, `AC4Coop.*`, `coop_ui\`, `ZZ_AC4Mods*`, Community Patches,
> `*.forge`). Install only our own `.asi` + `.ini`; back up saves and write pre/post manifests; kill only by
> recorded PID. Every VA below is **STATIC / UNVERIFIED LIVE** unless marked prior-art live-proven. PASS
> criteria are binary; never edit this frozen card or its template after a result (version a new card instead).
> **Scope honesty:** the build maintains a sidecar/director layer only (`Empire_CurrentTerritory` cursor +
> effects consumed by Manhunt calm decay and Contracts reward multiplication). It writes NO engine region,
> faction, notoriety, fort, shop, fleet, economy, ModPackages, forge or save data; true engine faction/world
> reaction is deferred/UNPROVEN and NOT claimed. Contract rewards remain a sidecar ledger
> (`engine_reward_written:0`), never the vanilla wallet.

> **v3 history note (v3; originally pinned to CORE-V3D — text kept as written, pin values updated to CORE-V3E):**
> v3 superseded v2 only for the build pin, plus a wording-only hotkey hold
> note in Procedure steps 4/7; CORE-V3E `717,824 B`, sha256
> `fd28d87a28e96c3925592ba8a22b95bcabf75caef41cd0ff785a6835e66687ea` (cached at
> `work\phase2\build-cache\AC4LivingCaribbean-CORE-V3E-fd28d87a.asi`). v2 results remain as written: O2-v2
> FAIL on CORE-V3C (no dispatch — all 10 kind-3 soldiers had `with_health:0`), O4-v2 PASS (CORE-V3C), O5-v2
> FAIL on CORE-V3C for procedure/evidence failures (not logic: missed/short Ctrl+Alt hotkey presses racing the
> 50 ms worker poll / focus; no O5 criterion logic regression was shown) — O5 is cleanly rerun here on CORE-V3E.
> CORE-V3E adds `npc_entries` (bound-NPC conscript fallback; `manhunt_dispatch` template/pool,
> `manhunt_hunter_status.pool`, extended `manhunt_dispatch_skip` diagnostic fields, informational only) — none
> of the O5 PASS criteria, thresholds or fields change. The prior O2/O5 v1-v2 results stay as written.
>
> **v4 version note (CORE-V3E):** v4 supersedes v3 only for the build pin; CORE-V3E = CORE-V3D + Manhunt
> resolution-tick fixes (timeout `manhunt_resolution` is now emitted before its `manhunt_heat_update`, with true `%.3f` `heat_before`/`heat_after` and
> `tier = MhCalcTier(heat)` followed by the heat_update carrying the same heat/tier; no same-tick
> re-dispatch `mh-0002` — dispatch is skipped on any resolution tick and gated on the recomputed
> tier/heat, so a single dispatch/resolution and `spawn_count:1`). CORE-V3E `717,824 B`, sha256
> `fd28d87a28e96c3925592ba8a22b95bcabf75caef41cd0ff785a6835e66687ea` (cached at
> `work\phase2\build-cache\AC4LivingCaribbean-CORE-V3E-fd28d87a.asi`). All v3 PASS criteria, thresholds and
> fields are identical.
> O5-v2 FAIL was procedure/evidence only (not logic) and stays as written; the prior `oracles\results\O2-v3.md`
> FAIL on CORE-V3D and O4-v2 PASS (CORE-V3C) also stay as written.

## Prerequisites (all must be true or card is BLOCKED)
- [ ] **User approval** recorded in `notes.md`: explicit OK to install only our `.asi`+`.ini`, launch
      `AC4BFSP.exe` offline SP, load the designated Havana land save (Edward at the dock/town with guards/crowd
      nearby), press the hotkeys below, stay alive ~20 s per survive contract, shoot a civilian NPC once after
      the flip, take screenshots, close the game, and relaunch once on the same sidecar.
- [ ] **Co-op baseline:** accepted baseline **`coop_state = inert_unarmed`** (from `oracles\results\P1.md`
      P1-1 v1 run: `[Init] not started by the co-op launcher - inert`). No co-op file armed/edited/launched.
- [ ] **Prior recorded results (context only; never assumed PASS):** **P1-2 PASS**, **P1-3 PASS**
      (`oracles\results\P1.md`); **P5-1 PASS** (v2, CORE-V2B), **P6-1 PASS** (v2, CORE-V2B); **P4-v4 FAIL**
      (notoriety fields never change → heat uses `Manhunt_HeatSource=observer_hp`; P4 not required);
      **P2-v2 FAIL** on CORE-V2B (pad-hook ordering, fixed in CORE-V2C/V3; P2-v3/P2-v5 pending);
      **O2-v2 FAIL** on CORE-V3C (no dispatch — all kind-3 soldiers had `with_health:0`), **O4-v2 PASS**
      (CORE-V3C), **O5-v2 FAIL** on CORE-V3C (procedure/evidence, not logic; result stays as written);
      **O2-v4, O3-v4 pending**; **P2-v3/v5, P3-v3/v5, P5-v3, P6-v3 pending** — this card is self-contained: its
      own journal events (`feature_config`, `hook_verify`/`hook_installed`, `contracts_*`, `manhunt_*`,
      `empire_*`, `feature_panel`/`feature_notice`, schema-2 sidecar, `state_load`) are the live evidence. If
      the overlay panel/notice path or the observer health hook fails live, the dependent checks FAIL/BLOCKED
      as measured — never assume a pending probe PASS.
- [ ] **Feature-off regression expectation:** with no `[Features]` flag set, `featureAny=0` and probe behavior/
      journal/schema-v1 sidecar bytes are unchanged (offline CORE-V3E feature selftest 174/0, legacy selftest
      91/0, `verify_features.py` fail=0). No separate feature-off live run is part of this card.
- [ ] **Backup + hash manifest:** save folder backed up; pre-run sha256 manifest of save folder and game-dir
      baseline (`dinput8.dll`, `AC4Coop.*`, `known_builds.txt`, `*.forge`, `ZZ_AC4Mods*`, `coop_ui\`) in
      `work\phase2\runs\<run-id>\manifest-pre\`; run dir created (e.g. `work\phase2\runs\O5-v4-1\`), outside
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
- [ ] **Config / template:** copy `work\phase3\templates\v8\O5.ini` next to the `.asi` as
      `AC4LivingCaribbean.ini`, replace `LOGDIR_PLACEHOLDER` and `STATE_PLACEHOLDER`, keep every other key
      exactly; copy rendered ini + sha256 into the run dir. `[Features]` enables Empire + Contracts + Manhunt
      (`Nemesis_Enable` absent = off).
- [ ] **Active world:** after boot the user loads the Havana land save; journal shows `world_transition` →
      `active_world_enter{...}` and plain `[Hotkeys] armed after first in-world poll`. Hotkeys are ignored
      until that arming line. Features tick only in the active world.
- [ ] **Frozen check:** sha256 of this card equals the `oracles/O5-empire-v4.md` entry in
      `oracles\FREEZE-v8.json`; template sha256 equals `work/phase3/templates/v8/O5.ini`. Never edit this card;
      copy the result table to `oracles\results\O5-v4.md`.

## Config / template (authoritative copy: `work\phase3\templates\v8\O5.ini`)
`LOGDIR_PLACEHOLDER` → absolute run LogDir; `STATE_PLACEHOLDER` → absolute run StatePath. `[Display]` omitted
(build default `Fullscreen=0 Borderless=1`). `[Features]` absent keys default off.
```ini
[Core]
ExpectedExeSha256=bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150
GateTestMismatch=0
LogDir=LOGDIR_PLACEHOLDER
StatePath=STATE_PLACEHOLDER
[Probe]
Card=O5
P1_1_Enable=1
P1_2_GateMismatch=0
P1_3_Candidate=none
P1_4_Enable=0
AllFeatureSubsystems=0
ActionKeyVK=120
P6_Enable=1
P6_AutoSave=0
P6_Note=O5-empire
[Features]
Feature_Seed=7331
Feature_PanelKeyVK=0x75
Feature_NoticeDurationMs=4000
Feature_NoticeFadeMs=500
Feature_PanelLines=64
Manhunt_Enable=1
Manhunt_HeatSource=observer_hp
Manhunt_HeatPerNpcDamage=1.0
Manhunt_HeatPerKillBonus=0.0
Manhunt_Tier2Heat=20
Manhunt_Tier3Heat=40
Manhunt_CalmSeconds=5
Manhunt_CalmDecayPerSec=1.0
Manhunt_CooldownSeconds=30
Manhunt_DispatchDelaySeconds=60
Manhunt_MaxActiveTier1=1
Manhunt_MaxActiveTier2=1
Manhunt_MaxActiveTier3=1
Manhunt_HunterSource=conscript
Manhunt_ConscriptMinDistM=2.0
Manhunt_ConscriptMaxDistM=90.0
Manhunt_HunterTimeoutSeconds=30
Contracts_Enable=1
Contracts_Seed=4
Contracts_Offers=1
Contracts_RewardAssassinate=100
Contracts_RewardHunt=150
Contracts_RewardSurvive=80
Contracts_ExpireSeconds=300
Contracts_SurviveSeconds=20
Contracts_TargetMaxDistM=60.0
Contracts_TargetLostSeconds=15
Contracts_AcceptKeyVK=0x76
Contracts_AbandonKeyVK=0x77
Empire_Enable=1
Empire_CurrentTerritory=havana
Empire_FlipThreshold=40
Empire_InfluencePerContract=40
Empire_InfluencePerHunterKill=25
Empire_BrotherhoodHeatDecayMult=0.5
Empire_BrotherhoodRewardMult=1.25
Empire_CycleKeyVK=0x78
Empire_ShowPanelOnFlip=1
```
Key/tuning notes (every key parsed by CORE-V3E `log.cpp`; deviations from default documented):
- `Card=O5`: legacy probe label; feature events carry `card:"O5"` and checks `O5-1`..`O5-7`.
  `P1_1_Enable=1` attach-only/informational; `ActionKeyVK=120` (F9) only emits an optional `scenario_action`
  marker; `P6_Enable=1` + `P6_AutoSave=0` (feature dirty state saves ≤1/5 s while active and on exit).
- Empire: `Empire_Enable=1` (needs P6 + StatePath; no Observe/Snapshot dependency of its own);
  `Empire_CurrentTerritory=havana` (valid ids `havana|nassau|kingston|charlestown`, invalid →
  `feature_error{code:"invalid_territory"}`); `Empire_FlipThreshold=40` (default 100; **40 = one contract's
  influence**), `Empire_InfluencePerContract=40` (default), `Empire_InfluencePerHunterKill=25` (default; not
  required in this card), `Empire_BrotherhoodHeatDecayMult=0.5` (default), `Empire_BrotherhoodRewardMult=1.25`
  (default), `Empire_CycleKeyVK=0x78` (**Ctrl+Alt+X**), `Empire_ShowPanelOnFlip=1` (default).
- Contracts: `Contracts_Enable=1` auto-wires `Observe_Enable=1` + `Snapshot_Enable=1` (+`P4_Enable=1` when
  absent). `Contracts_Seed=4`, `Contracts_Offers=1`: static generator math (`CtHash32(seed*2654435761 ^
  seq*0x9E3779B1 ^ i*0x85EBCA6B ^ 0x42A5F00D)`, `roll%3`: 0 `assassinate`, 1 `hunt`, 2 `survive`) gives for
  seed 4: `seq=1,i=0` → `roll=1241529677` → **`survive`** (`ct-0001`); `seq=2,i=0` → `roll=118663511` →
  **`survive`** (`ct-0002`); `seq=3,i=0` → `roll=2227946657` → **`survive`** (`ct-0003`). Default seed 4242
  gives `hunt` for seq 1 — seed 4 is chosen so both contracts complete by staying alive, deterministic.
  `Contracts_SurviveSeconds=20` (default 90); `Contracts_ExpireSeconds=300` (default 600);
  `Contracts_RewardSurvive=80` (default); `Contracts_RewardAssassinate=100`/`RewardHunt=150` (defaults);
  `Contracts_TargetMaxDistM=60.0`/`TargetLostSeconds=15` (defaults, unused by survive).
- Manhunt (for the heat-decay effect probe): `Manhunt_Enable=1` auto-wires Observe+Snapshot; `HeatSource=
  observer_hp`, `HeatPerNpcDamage=1.0`, `HeatPerKillBonus=0.0`; `Tier2Heat=20`/`Tier3Heat=40` (defaults
  35/70); **`CalmSeconds=5`** (default 45), **`CalmDecayPerSec=1.0`** (default 0.5) so post-flip decay is
  measurable as ≈0.5 heat per 1 s tick (`1.0 × dt × 0.5`); **`DispatchDelaySeconds=60`** (default 5) so no
  hunter dispatch interferes during the short heat-decay probe; `MaxActiveTier1/2/3=1`; `HunterTimeoutSeconds=30`
  (default 90); `CooldownSeconds=30` (default 90); `ConscriptMinDistM/MaxDistM=2.0/90.0` (defaults 4/60).
- Hotkeys (worker `Features_LoopTick` 50 ms; Ctrl+Alt+VK after first in-world poll): `Feature_PanelKeyVK=0x75`
  (**U**; overlay also polls plain U in Present), `Contracts_AcceptKeyVK=0x76` (**Ctrl+Alt+V**),
  `Contracts_AbandonKeyVK=0x77` (Ctrl+Alt+W; unused here), `Empire_CycleKeyVK=0x78` (**Ctrl+Alt+X**). Avoid
  typing in-game while hotkeys are armed; release keys between presses.
- `[Display]` omitted: borderless default via build (`[Display] windowed=1 borderless=1 ...` plain line).

## Source facts used (CORE-V3E static; `src\AC4LivingCaribbean\feature_empire.cpp`, `feature_contracts.cpp`,
`feature_manhunt.cpp`, `features.cpp`, `log.cpp`, `state_features.h`)
- Seeded 4 territories (ids `havana`,`nassau`,`kingston`,`charlestown`; names Havana/Nassau/Kingston/
  Charlestown; `owner:"navy"`, `influence:0`, `flips:0`, `effects{heat_decay_mult:1.000,
  contract_reward_mult:1.000}`); `ownership_rev:0`; `current_territory` from `Empire_CurrentTerritory`
  (havana); `last_result:"none"`.
- `empire_state{territory_count:4,current_territory:"havana",ownership_rev:0,
  territories:[{id,owner,influence,flips,effects{heat_decay_mult,contract_reward_mult}}...],last_result}` emitted
  on `Empire_Init` (check `O5-1`). `empire_restore{territories_count,current_territory,ownership_rev,
  owners:[...]}` emitted on load of a valid file (check `O5-2`).
- `Empire_Tick` runs last in the 1 Hz chain (`Manhunt → Nemesis → Contracts → Empire`) and consumes this tick's
  resolved feature events: `FEV_CONTRACT_COMPLETED` → `source:"contract"`, `delta = Empire_InfluencePerContract`
  to the **current territory**; `FEV_HUNTER_KILLED` → `source:"hunter_kill"`, `delta =
  Empire_InfluencePerHunterKill` (killed_by_player Manhunt resolution; not required by this card). Influence is
  clamped ≥0; emits `empire_influence{territory_id,source,delta,influence_before,after,influence_after,
  threshold}` (check `O5-2`).
- Flip: after an influence add, every `navy` territory with `influence >= Empire_FlipThreshold` becomes
  `owner:"brotherhood"`, `flips++`, `ownership_rev++`, `last_flip_utc/by` set, `heat_decay_mult =
  Empire_BrotherhoodHeatDecayMult`, `contract_reward_mult = Empire_BrotherhoodRewardMult`; emits
  `empire_flip{territory_id,owner_before:"navy",owner_after:"brotherhood",influence,ownership_rev,flips,
  effects{heat_decay_mult,contract_reward_mult}}` (check `O5-2`), notice `check:"O5-2"`, `code:
  "flip_<id>_<rev>"`, `text:"<NAME> LIBERATED — Brotherhood control"` (UTF-8 em dash `\xE2\x80\x94`), color
  `0x7CFF7C`; `Empire_ShowPanelOnFlip=1` requests the panel visible (next rebuild/toggle emits
  `feature_panel{visible:1,...}`). Already-`brotherhood` territories are skipped (no re-flip).
- Consumed effects (`Empire_RewardMult` = current territory `contract_reward_mult` if Empire enabled and value
  in `[0,10]`, else 1.0; `Empire_HeatDecayMult` analogous): `contracts_complete` uses `reward_mult` and
  `applied = (int)(reward_base * reward_mult + 0.5)`; if `reward_mult != 1.0`, emits
  `empire_effect{territory_id,owner,effect:"contract_reward_mult",value,consumed_by:"contracts",
  sample_before,sample_after}` (check `O5-4`; `sample_before` = credits_before, `sample_after` = credits_after).
  `manhunt_heat_update{reason:"decay"}` multiplies `CalmDecayPerSec * dt` by `decay_mult`; if `decay_mult !=
  1.0`, emits `empire_effect{territory_id,owner,effect:"heat_decay_mult",value,consumed_by:"manhunt",
  sample_before,sample_after}` (check `O5-3`; before/after = heat before/after that decay step) and the
  `manhunt_heat_update` itself carries `decay_mult:0.500` and `empire_territory:"havana"`. Decay applies only
  when calm: no offense yet this tick and (`last_offense_utc` empty or `now - last_offense >= CalmSeconds`).
- Cycle key: `Feature_ConsumeKeyEdge(FEAT_KEY_EMPIRE_CYCLE)` (Ctrl+Alt+VK) cycles the current territory to the
  next roster entry (`havana→nassau→kingston→charlestown→havana`), sets `last_result:"noop"`, emits
  `empire_select{from,to,key:"key_0x78"}` (check `O5-1`).
- Sidecar schema 2 `empire` keys: `version,current_territory,ownership_rev,last_result,last_result_utc,
  territories[{id,name,owner,influence,flips,last_flip_utc,last_flip_by,effects{heat_decay_mult,
  contract_reward_mult}}]` (≤16 territories; owner enum `navy|brotherhood`).
- Panel lines always include the Manhunt/Nemesis/Contracts/Empire summaries + 4 territory rows (`  <id>
  [<owner>] inf <n> flips <f>`), each offer, and `Active: ...`; rebuilds emit `feature_panel{feature:"panel",
  visible,line_count,title:"Living Caribbean - Director",reason:"rebuild"}`; visibility changes emit
  `feature_panel{...,reason:"toggle"}`; overlay-unavailable emits `feature_notice{shown:0,
  reason:"overlay_unavailable"}` and panel checks FAIL as designed.
- No engine writes exist: no faction/naval/upgrade/world-writer statics, no region-ID reads, no ModPackages/
  forge/save edits; only sidecar + log/journal + overlay outputs under the run dir.

## Procedure (numbered; deterministic; executor steps)
1. **Setup.** Verify card/template sha256 vs `oracles\FREEZE-v8.json`; back up saves; write `manifest-pre\`;
   create fresh run dir with absent/empty `state\living-caribbean-state.json`; render
   `work\phase3\templates\v8\O5.ini`; copy rendered ini + sha into run dir; record tools/run ID/UTC start.
   Install only user-approved `AC4LivingCaribbean.asi` (CORE-V3E sha `fd28d87a…6687ea`, 717,824 B) + rendered
   ini. Launch `AC4BFSP.exe` offline SP; record PID/UTC; confirm `exe_gate` `MATCH` with `asi_sha256` =
   CORE-V3E sha; plain `[Display] windowed=1 borderless=1 ...`.
2. **Init evidence (fresh state).** Confirm `sidecar_path_check` `inside_saves:0 inside_game_dir:0
   sidecar_is_forge:0`; `feature_config` for `manhunt`, `contracts`, `empire` each `enabled:1,keys_ok:1,
   deps_ok:1`; `manhunt_config` with `source:"conscript"`, `heat_source:"observer_hp"`,
   `calm_seconds:5,calm_decay_per_sec:1.000,dispatch_delay_seconds:60,tier2_heat:20.000,tier3_heat:40.000,
   state_path:<rendered>`, `deps.p6:1,deps.observe:1,deps.snapshot:1`; no `feature_error`; no
   `manhunt_restore`/`contracts_restore`/`empire_restore` (fresh state); `empire_state{territory_count:4,
   current_territory:"havana",ownership_rev:0,last_result:"none",territories:[4 entries with owner:"navy",
   influence:0,flips:0,effects{heat_decay_mult:1.000,contract_reward_mult:1.000}]}` with ids `havana`,
   `nassau`, `kingston`, `charlestown`; `hook_verify`/`hook_installed` for `health_setter` `0x019FB4C0`
   `match:1` and `observer_hooks_installed` `npc_health_hook:1` (record exact `hooks_installed_total`);
   no `feature_notice{shown:0}`/no `overlay_exception`.
3. **Enter active world.** User loads the Havana land save; confirm `world_transition` → `active_world_enter
   {...}` and plain `[Hotkeys] armed after first in-world poll`. Within the first 1 Hz tick expect
   `contracts_generated{seed:4,next_seq:2,count:1,offers:[{id:"ct-0001",template:"survive",reward:80,
   roll:1241529677,expires_utc:<+300s>}]}`. Record UTC in `notes.md`.
4. **First contract (pre-flip baseline).** Press **Ctrl+Alt+V** once (executor note for every Ctrl+Alt combo
   in this card, incl. steps 5 and 7: hold the combo key ≥600 ms — the worker polls at 50 ms — and keep the
   game foreground during the hold) → `contracts_accept{id:"ct-0001",
   template:"survive",target zeroed,active_id:"ct-0001",deadline_utc:<accept+20s>}` + notice; stay alive ~20 s
   (expect `contracts_progress` `event:"timer"` ticks; `contracts_complete{id:"ct-0001",template:"survive",
   reward_base:80,reward_mult:1.000,credits_before:0,credits_after:80,duration_ms≈20000,
   engine_reward_written:0}` and notice `Contract complete: +80 credits`). In the **same tick** after
   `contracts_complete` expect `empire_influence{territory_id:"havana",source:"contract",delta:40,
   influence_before:0,after:40,influence_after:40,threshold:40}` followed by
   `empire_flip{territory_id:"havana",owner_before:"navy",owner_after:"brotherhood",influence:40,
   ownership_rev:1,flips:1,effects:{heat_decay_mult:0.500,contract_reward_mult:1.250}}`; notice
   `feature_notice{feature:"empire",check:"O5-2",code:"flip_havana_1",text:"HAVANA LIBERATED — Brotherhood
   control",shown:1,color_rgb:"0x7CFF7C"}`; and `feature_panel{feature:"panel",visible:1,...}` (panel requested
   on flip: expect `reason:"rebuild"` with `visible:1` and/or `reason:"toggle"` `visible:1`; `Empire_ShowPanel
   OnFlip=1`). Take screenshot within 4 s of the flip notice (`screenshots\O5-2-flip.png`; if the panel overlays
   the notice, take `screenshots\O5-5-panel.png` too showing the panel with `havana [brotherhood] inf 40 flips 1`
   and `Empire: havana [brotherhood] inf 40`). On the next tick expect `contracts_generated{seed:4,next_seq:3,
   count:1,offers:[{id:"ct-0002",template:"survive",reward:80,roll:118663511,...}]}`.
5. **Second contract (reward multiplier effect).** Press **Ctrl+Alt+V** once → `contracts_accept{id:"ct-0002",
   template:"survive",...}`; stay alive ~20 s. Expect `contracts_complete{id:"ct-0002",template:"survive",
   reward_base:80,reward_mult:1.250,credits_before:80,credits_after:180,duration_ms≈20000,
   engine_reward_written:0}`, notice `Contract complete: +100 credits`, and
   `empire_effect{territory_id:"havana",owner:"brotherhood",effect:"contract_reward_mult",value:1.250,
   consumed_by:"contracts",sample_before:80.000,sample_after:180.000}`; then `empire_influence{territory_id:
   "havana",source:"contract",delta:40,influence_before:40,after:80,influence_after:80,threshold:40}` with NO
   second `empire_flip` (already brotherhood; `ownership_rev` stays 1). Take screenshot of the completion
   notice within 4 s (`screenshots\O5-4-reward.png`, optional).
6. **Heat-decay multiplier effect (post-flip).** After the second contract completes, user shoots a civilian
   NPC once in public with bullets (a real non-player `health_setter` life drop; it may be a kill). Expect
   `manhunt_heat_update{reason:"npc_damage"|"npc_kill",source:"observer_hp",life_after<life_before,...,heat>0,
   decay_mult:0.500,empire_territory:"havana"}` (`heat` increases by `clamp(hp_delta,0,100)*1.0`). Then do not
   commit further offenses and wait ≥ `Manhunt_CalmSeconds` (5 s) + up to 10 s: each calm 1 Hz tick emits
   `manhunt_heat_update{reason:"decay",...,decay_mult:0.500,empire_territory:"havana"}` with the heat drop
   ≈ `1.0 × dt × 0.5` (≈0.5 per 1 s tick; verify successive `heat` values) and
   `empire_effect{territory_id:"havana",owner:"brotherhood",effect:"heat_decay_mult",value:0.500,
   consumed_by:"manhunt",sample_before,sample_after}` (before/after = heat before/after that step). No
   `manhunt_dispatch` is expected within this window (`DispatchDelaySeconds=60`; if one occurs, record it as a
   deviation — it does not fail O5 unless it breaks a listed field). If no `manhunt_heat_update` with
   `source:"observer_hp"` arrives within 10 s of two confirmed hits/kill, O5-4 is FAIL/BLOCKED (heat probe
   unavailable).
7. **Cycle hotkey.** Press **Ctrl+Alt+X** once (same hold rule: ≥600 ms, game foreground); within ≤2 s expect
   `empire_select{from:"havana",to:"nassau",
   key:"key_0x78"}`. Press Ctrl+Alt+X three more times (waiting ≤2 s after each) and expect
   `nassau→kingston`, `kingston→charlestown`, `charlestown→havana` `empire_select` events, leaving
   `current_territory:"havana"` for persistence. Record all four events.
8. **Persistence + clean exit.** Wait ≥6 s after the last event (periodic save ≤1/5 s); close the game window
   normally (WM_CLOSE; do not kill by name). Record close UTC/exit ≤20 s, no crash dump; expect
   `clean_exit{...,ring_dropped:0,...}` (check `"P1"`; if absent accept normal close + last journal timestamp
   in notes). Write `manifest-post\`; verify exe/prior-art/co-op/`coop_ui`/`*.forge` identical to
   `manifest-pre\` (only our `.asi`+`.ini` added); list save-folder changes (game-owned). Parse `StatePath`
   JSON with Python: valid JSON, `schema:2`; `empire`: `version:1,current_territory:"havana",ownership_rev:1,
   last_result:"noop"` (last cycle) with `territories` of 4 entries — `havana` `owner:"brotherhood",
   influence:80,flips:1,effects{heat_decay_mult:0.500,contract_reward_mult:1.250},last_flip_by:"contract"`,
   `last_flip_utc` non-empty, and `nassau`/`kingston`/`charlestown` `owner:"navy",influence:0,flips:0,
   effects 1.000/1.000`; `contracts.credits:180,credits_lifetime:180,completed_count:2,failed_count:0,
   seed:4,next_seq:4,offer_count:1` with offered `ct-0003` (`survive`,`reward:80`,`roll` logged); `manhunt`
   fields updated (`heat` reduced by decay, `offense_count ≥ 2`, `spawn_count:0`).
9. **Reload check (second launch; required for O5-6).** Relaunch `AC4BFSP.exe` with the same ini/run dir;
   confirm `exe_gate` `MATCH`, `state_load` schema 2 valid; expect `empire_state{territory_count:4,
   current_territory:"havana",ownership_rev:1,territories:[havana brotherhood influence 80 flips 1 effects
   0.500/1.250; others navy 0]}` and `empire_restore{territories_count:4,current_territory:"havana",
   ownership_rev:1,owners:["brotherhood","navy","navy","navy"]}`; no new `empire_flip` and no
   `empire_influence` on load (havana influence stays 80); `feature_config` manhunt/contracts/empire
   `enabled:1,keys_ok:1,deps_ok:1`; `contracts_restore{offers_count:1,active_id:"",credits:180,seed:4,
   completed_count:2,failed_count:0}`; load the save or record events then close normally (second
   `clean_exit` if emitted).

## PASS criteria (numbered binary statements; all required for O5-v4 PASS)
1. **O5-1 Prerequisites, gate, config, initial state:** gate `MATCH` with journal `asi_sha256` =
   `fd28d87a28e96c3925592ba8a22b95bcabf75caef41cd0ff785a6835e66687ea` (717,824 B); card sha = `FREEZE-v8.json`;
   run dir under `work\phase2\runs\<run-id>\` with rendered `O5.ini` keys (LogDir+StatePath under run dir; fresh
   state absent before launch); `sidecar_path_check` `inside_saves:0 inside_game_dir:0 sidecar_is_forge:0`;
   `AllFeatureSubsystems=0`; user approval + backup + `manifest-pre\` recorded; co-op baseline `inert_unarmed`
   recorded; `feature_config` manhunt/contracts/empire each `enabled:1,keys_ok:1,deps_ok:1`; `manhunt_config`
   fields per template (`source:"conscript"`, `heat_source:"observer_hp"`, `calm_seconds:5`,
   `calm_decay_per_sec:1.000`, `dispatch_delay_seconds:60`, `tier2_heat:20.000`, `tier3_heat:40.000`,
   `state_path` = rendered StatePath, `deps.p6:1,deps.observe:1,deps.snapshot:1`); no `feature_error`;
   `hook_verify`/`hook_installed` for `health_setter` `0x019FB4C0` `match:1`; `observer_hooks_installed`
   `npc_health_hook:1`; `world_transition` → `active_world_enter`; `empire_state{territory_count:4,
   current_territory:"havana",ownership_rev:0,last_result:"none",territories:[{havana,nassau,kingston,
   charlestown with owner:"navy",influence:0,flips:0,effects{heat_decay_mult:1.000,
   contract_reward_mult:1.000}}]}` present on init; no `empire_restore` on the fresh state.
2. **O5-2 Influence + flip on first contract completion:** `contracts_generated` ct-0001 survive → accept →
   `contracts_complete{id:"ct-0001",template:"survive",reward_base:80,reward_mult:1.000,credits_before:0,
   credits_after:80,engine_reward_written:0}`; in the same tick `empire_influence{territory_id:"havana",
   source:"contract",delta:40,influence_before:0,after:40,influence_after:40,threshold:40}` then
   `empire_flip{territory_id:"havana",owner_before:"navy",owner_after:"brotherhood",influence:40,
   ownership_rev:1,flips:1,effects:{heat_decay_mult:0.500,contract_reward_mult:1.250}}`; notice
   `feature_notice{feature:"empire",check:"O5-2",code:"flip_havana_1",text:"HAVANA LIBERATED — Brotherhood
   control",shown:1,color_rgb:"0x7CFF7C"}`; screenshot `screenshots\O5-2-flip.png` shows the notice
   (`visible=1`); panel requested visible on flip (`feature_panel{visible:1,...}` present after the flip).
3. **O5-3 Heat-decay multiplier consumed:** after the flip, a live `manhunt_heat_update` with
   `reason:"npc_damage"|"npc_kill"`, `source:"observer_hp"`, `life_after<life_before`, `heat>0`,
   `decay_mult:0.500`, `empire_territory:"havana"` raises heat; after `Manhunt_CalmSeconds` (5 s) without
   further offenses, a `manhunt_heat_update{reason:"decay",decay_mult:0.500,empire_territory:"havana"}` shows
   measured heat drop ≈ `CalmDecayPerSec × dt × 0.5` (≈0.5 per 1 s tick, within ±0.25 of 0.5 for observed
   `dt≈1 s`), and a matching `empire_effect{territory_id:"havana",owner:"brotherhood",effect:
   "heat_decay_mult",value:0.500,consumed_by:"manhunt",sample_before,sample_after}` with
   `sample_before - sample_after` equal to the measured decay matches it.
4. **O5-4 Contract reward multiplier consumed:** second accept `contracts_accept{id:"ct-0002",template:
   "survive",target zeroed,active_id:"ct-0002"}` completes with `contracts_complete{id:"ct-0002",template:
   "survive",reward_base:80,reward_mult:1.250,credits_before:80,credits_after:180,duration_ms in
   [19000,23000],engine_reward_written:0}` (delta 100 = `(int)(80×1.25+0.5)`), notice
   `feature_notice{feature:"contracts",check:"O4-3",code:"complete_ct-0002",text:"Contract complete: +100
   credits",shown:1}`, and `empire_effect{territory_id:"havana",owner:"brotherhood",effect:
   "contract_reward_mult",value:1.250,consumed_by:"contracts",sample_before:80.000,sample_after:180.000}`;
   the same-tick `empire_influence{territory_id:"havana",source:"contract",delta:40,influence_before:40,
   after:80,influence_after:80,threshold:40}` occurs with NO second `empire_flip` (`ownership_rev` remains 1).
5. **O5-5 Cycle hotkey + panel:** pressing Ctrl+Alt+X four times after arming emits, in order,
   `empire_select{from:"havana",to:"nassau",key:"key_0x78"}`, `from:"nassau",to:"kingston"`,
   `from:"kingston",to:"charlestown"`, `from:"charlestown",to:"havana"`; panel is visible on flip and
   `feature_panel{feature:"panel",visible:1,line_count:≥9,title:"Living Caribbean - Director",...}` events
   occur with no `overlay_exception` and no `feature_notice{shown:0}`; screenshot `screenshots\O5-5-panel.png`
   shows the panel with `Empire: havana [brotherhood] inf 40` (or `inf 80` after the second contract) and the
   territory row `havana [brotherhood] ... flips 1` plus offers/active lines (executor notes `visible=1`).
6. **O5-6 Schema-2 persistence + restore + clean exit:** on-disk `StatePath` valid JSON `schema:2`, `empire`
   as specified in Procedure step 8 (4 territories; havana `owner:"brotherhood",influence:80,flips:1,
   effects{heat_decay_mult:0.500,contract_reward_mult:1.250},last_flip_by:"contract"`; others navy 0 flips 0
   effects 1.000/1.000; `current_territory:"havana"`, `ownership_rev:1`); `contracts.credits:180,
   credits_lifetime:180,completed_count:2,failed_count:0,seed:4,next_seq:4,offer_count:1` (offered ct-0003
   survive reward 80); `manhunt` fields updated; reload launch shows `state_load` schema 2 valid,
   `empire_state` same owners/influence/rev, `empire_restore{territories_count:4,current_territory:"havana",
   ownership_rev:1,owners:["brotherhood","navy","navy","navy"]}`, `contracts_restore{offers_count:1,
   active_id:"",credits:180,seed:4,completed_count:2,failed_count:0}`, and no new `empire_flip` /
   `empire_influence` on load; first launch closes via WM_CLOSE within ≤20 s with `clean_exit` `ring_dropped:0`
   (or accepted normal-close evidence recorded honestly if absent), no crash/`overlay_exception`; second
   launch ends normally.
7. **O5-7 Manifest/scope honesty, deferred gaps recorded:** `manifest-post\` shows exe/prior-art/co-op/
   `coop_ui`/`*.forge` identical to `manifest-pre\` with only our `.asi`+`.ini` added; save-folder changes
   listed and explained as game-owned; sidecar never inside game dir/saves; every `contracts_complete` in the
   journal has `engine_reward_written:0` (no vanilla wallet/economy claim); no engine faction/fort/shop/fleet/
   notoriety/ModPackages/forge/save writes claimed or observed (only sidecar/journal/overlay outputs under the
   run dir); evidence saved under `work\phase2\runs\<run-id>\` and result copied to `oracles\results\O5-v4.md`;
   deferred items recorded UNPROVEN/BLOCKED (not PASS).

## FAIL / stop criteria & rollback
- Any crash/hang/abnormal exit, or process not exiting within 20 s of WM_CLOSE → stop, capture logs, restore
  saves from backup, write **FAIL** with reason in `oracles\results\O5-v4.md`; do not retune the card.
- Any PASS criterion not met → record FAIL for that check with the measured value; do not relax criteria.
- `feature_error{code:"state_path_required"|"invalid_territory"|"dep_conflict"}` → stop/record FAIL for the
  affected check (never point StatePath into game dir/saves; never use an invalid territory id).
- `feature_notice{shown:0,reason:"overlay_unavailable"}` or `overlay_exception` → notice/panel checks
  (O5-2/O5-5) FAIL as designed (features keep running headless).
- `hook_verify` `match:0` for `0x019FB4C0` or no `manhunt_heat_update` with `source:"observer_hp"` → do not
  patch/guess addresses; set O5-3 FAIL/BLOCKED with the exact missing event (influence/reward-mult checks do
  not require the hook, record them separately as measured).
- Any `contracts_error` (`active_exists`, `no_offer`, `no_target`, `no_active`) → record the error and the
  affected check; a stray double hotkey press must be recorded, not hidden.
- Rollback: restore saves if changed/corrupted or on user request; remove only our `.asi`/`.ini` if asked
  (record post-run hash manifest); prior-art untouched. Never edit this card after results.

## Fallback card if FAIL
- No fallback result is implied. Any change (e.g. different flip threshold/seed, hunter-kill influence source,
  panel-only or notice-only evidence, multi-territory ownership) requires a newly frozen card version
  (`O5-empire-v5.md` + new `FREEZE-vN.json`) approved before it is run. If the overlay panel/notice path fails
  live, record FAIL/BLOCKED for those checks; do not claim them.

## Deferred / UNPROVEN (NOT part of O5-v4 PASS; do not claim)
- **Engine faction/world reaction:** no faction relations, notoriety writes, fort ownership, shop/fleet/
  economy/region-ID reads or writes, ModPackages/forge/save edits — sidecar/director layer only; true engine
  world reaction is UNPROVEN and not claimed.
- **Vanilla wallet/economy payout:** contract rewards are a sidecar ledger (`contracts.credits`/
  `credits_lifetime`, `engine_reward_written:0`) + overlay notice; no inventory/money change claimed.
- **Hunter-kill influence source (`Empire_InfluencePerHunterKill=25`, `source:"hunter_kill"`):** implemented
  but not required/exercised by this card (would need a Manhunt hunter killed by the player; Manhunt dispatch
  is delayed 60 s in the template to keep the heat probe quiet).
- **Manual region detection / automatic territory selection:** the cursor is manual (`Empire_CurrentTerritory`
  + Ctrl+Alt+X cycle); no proven region read seam.
- **Multiple flips / other territories / long 20 min campaign soak:** only Havana is flipped in this card
  (`Empire_FlipThreshold=40` + one contract); other territories stay navy 0; long soak is a separate task.
- **Collect/ship_sink templates, Domino/operator VM, objective injection, co-op/MP** — out of scope.

## Evidence artifacts (paths + must-contain fields in JSONL)
- `work\phase2\runs\<run-id>\oracle-journal.jsonl`: base header `ts_utc,pid,module,asi_sha256,exe_sha256,card,
  check,event,outcome`; lines with `event=exe_gate|sidecar_path_check|feature_config|feature_error|
  manhunt_config|hook_verify|hook_installed|observer_hooks_installed|world_transition|active_world_enter|
  empire_state|empire_restore|empire_select|empire_influence|empire_flip|empire_effect|contracts_generated|
  contracts_accept|contracts_progress|contracts_complete|contracts_restore|manhunt_heat_update|
  feature_panel|feature_notice|state_load|state_save|clean_exit` and fields above.
- `work\phase2\runs\<run-id>\AC4LivingCaribbean_<pid>.log` (plain `[Empire]`, `[Contracts]`, `[Manhunt]`,
  `[Features]`, `[Notify]`, `[Display]`, `[Hook]`, `[Hotkeys]` lines), `state\living-caribbean-state.json`
  (+ `.bak`), `screenshots\O5-2-flip.png`, `screenshots\O5-5-panel.png`, optional
  `screenshots\O5-4-reward.png`, `manifest-pre\`, `manifest-post\`, `notes.md`, rendered
  `AC4LivingCaribbean.ini` + sha256.
- `oracles\results\O5-v4.md`: copied result table + verdict + evidence paths + deviations + measured values.

## Result table (to be copied to `oracles\results\O5-v4.md`; do NOT edit here)
| Check | Verdict (PENDING/PASS/FAIL/BLOCKED) | Evidence (journal lines/files/screenshot) | Measured value / reason |
|---|---|---|---|
| O5-1 Prerequisites, gate, config, initial `empire_state` | PENDING | | |
| O5-2 Contract influence + Havana flip + notice + panel | PENDING | | |
| O5-3 `heat_decay_mult` 0.5 consumed by Manhunt decay | PENDING | | |
| O5-4 `contract_reward_mult` 1.25 consumed by next contract | PENDING | | |
| O5-5 Cycle hotkey (`empire_select`) + panel/notices | PENDING | | |
| O5-6 Schema-2 persistence + `empire_restore` + clean exit | PENDING | | |
| O5-7 Manifest/scope honesty, deferred gaps recorded | PENDING | | |
| Engine faction/world reaction; wallet payout; hunter-kill influence; auto region | BLOCKED (deferred - sidecar/director layer only; UNPROVEN, not part of O5-v4 PASS) | | |
