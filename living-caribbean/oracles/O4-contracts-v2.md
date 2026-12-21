# O4-v2 — Infinite Contracts: Rumor Mill (frozen feature oracle card, v2; CORE-V3C)

| Field | Value |
|---|---|---|
| **Card ID** | `O4-v2` |
| **Title** | Infinite Contracts (Rumor Mill) — deterministic seeded offer generation (same seed → identical offers on a second fresh run), overlay panel/notices, accept/abandon hotkeys, survive contract complete (`engine_reward_written:0`, sidecar credits ledger), abandon fail path + offer refresh, schema-2 persistence/restore, clean exit; vanilla wallet change NOT claimed (deferred/UNPROVEN) |
| **Phase** | `3` (Phase-3 feature build; run root `work\phase2\runs\`) |
| **Version** | `v2` (frozen) |
| **Frozen UTC** | `2026-12-21T00:49:53Z` |
| **Status** | `PENDING` (authoring state; never claim passed in a card) |
| **Executor** | role / session (filled by executor) |

> **Live executor rule:** explicit **user approval** recorded in the run `notes.md` (who/when/scope) is required
> before installing `AC4LivingCaribbean.asi` + `AC4LivingCaribbean.ini`, launching `AC4BFSP.exe` offline SP,
> loading a save, pressing the hotkeys (panel U / Ctrl+Alt+U, accept Ctrl+Alt+V, abandon Ctrl+Alt+W), taking
> screenshots, closing the game, and relaunching on the same sidecar. Offline single-player only;
> `AC4BFMP.exe` out of scope; never touch anti-cheat/DRM/ownership/online; never edit the exe, saves or
> prior-art files (`dinput8.dll`, `AC4Coop.*`, `coop_ui\`, `ZZ_AC4Mods*`, Community Patches, `*.forge`).
> Install only our own `.asi` + `.ini`; back up saves and write pre/post manifests; kill only by recorded PID.
> Every VA below is **STATIC / UNVERIFIED LIVE** unless marked prior-art live-proven. PASS criteria are binary;
> never edit this frozen card or its template after a result (version a new card instead). **Scope honesty:**
> the build never writes the vanilla wallet/inventory/economy/progression (`engine_reward_written:0`); rewards
> are a sidecar credits ledger (`contracts.credits`/`credits_lifetime`) + overlay notice. A card demanding a
> vanilla money change is FAIL/BLOCKED pending economy RE — this card does NOT claim engine wallet change.

> **v2 version note (CORE-V3C):** v2 supersedes v1 only for the build pin + expected fixes: CORE-V3C
> `714,240 B`, sha256 `14cc8830d28ae4233c538353032261551d3aff07c6c1e349a049b56424dada94` (cached at
> `work\phase2\build-cache\AC4LivingCaribbean-CORE-V3C-14cc8830.asi`) fixes the O2-v1 live defects:
> `entity_snapshot` JSON is now valid (double-quote typo fixed); the entity-list walk cap is 8192 (was
> 1024; binding map capacity 2048; snapshot selects the 32 nearest soldiers); `TakeEntitySnapshot`/
> `BuildHealthBindings` walk the full entity list; player health-binding fallback + binding dedupe; new
> Manhunt conscript diagnostic `manhunt_dispatch_skip{reason:"no_eligible_soldier",soldiers,with_health,
> in_window,eligible:0,snapshot_valid,player_pos_valid,min_dist_m,max_dist_m,tier,heat}` + plain
> `[Manhunt] dispatch_wait ...` (rate-limited 3 s) may appear and is evidence only. Existing events are
> unchanged; all v1 PASS criteria, thresholds and fields are unchanged; the prior v1 result on the
> previous build (`oracles\results\O2-v1.md` = FAIL) stays FAIL as written (no O4 v1 run exists)

## Prerequisites (all must be true or card is BLOCKED)
- [ ] **User approval** recorded in `notes.md`: explicit OK to install only our `.asi`+`.ini`, launch
      `AC4BFSP.exe` offline SP, load the designated Havana land save (Edward at the dock/town), press the
      hotkeys below, stay alive ~20 s per survive contract, take screenshots, close the game, and relaunch
      twice (once on the same sidecar, once fresh for determinism).
- [ ] **Co-op baseline:** accepted baseline **`coop_state = inert_unarmed`** (from `oracles\results\P1.md`
      P1-1 v1 run: `[Init] not started by the co-op launcher - inert`). No co-op file armed/edited/launched.
- [ ] **Prior recorded results (context only; never assumed PASS):** **P1-2 PASS**, **P1-3 PASS**
      (`oracles\results\P1.md`); **P5-1 PASS** (v2, CORE-V2B), **P6-1 PASS** (v2, CORE-V2B); **P4-v4 FAIL**
      (notoriety fields never change; Manhunt not enabled in this card); **P2-v2 FAIL** on CORE-V2B (pad-hook
      ordering, fixed in CORE-V2C/V3; P2-v3/P2-v5 pending); **O2-v2, O3-v2, P2-v3/v5, P3-v3/v5, P5-v3, P6-v3
      pending** — this card is self-contained: its own journal events (observer hooks, `contracts_*`,
      schema-2 sidecar, `feature_panel`/`feature_notice`) are the live evidence. Overlay panel/notice rendering
      was P5-1 PASS only for notices on v2; feature panel APIs are live-unverified — panel checks must be
      recorded from the actual `feature_panel` events + screenshot, and if overlay init fails the card's panel/
      notice checks FAIL as designed (do not silently pass).
- [ ] **Feature-off regression expectation:** with no `[Features]` flag set, `featureAny=0` and probe behavior/
      journal/schema-v1 sidecar bytes are unchanged (offline feature selftest 158/0, legacy selftest 91/0,
      `verify_features.py` 345 checks fail=0). No separate feature-off live run is part of this card.
- [ ] **Backup + hash manifest:** save folder backed up; pre-run sha256 manifest of save folder and game-dir
      baseline (`dinput8.dll`, `AC4Coop.*`, `known_builds.txt`, `*.forge`, `ZZ_AC4Mods*`, `coop_ui\`) in
      `work\phase2\runs\<run-id>\manifest-pre\`; run dir created (e.g. `work\phase2\runs\O4-v2-1\` and a
      second fresh run dir `work\phase2\runs\O4-v2-2\` for the determinism check), outside the game dir/saves.
- [ ] **Exe sha gate:** `AC4BFSP.exe` sha256 `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150`
      (45,056,040 B); journal `exe_gate` verdict `MATCH`; `AC4BFMP.exe` not involved.
- [ ] **Build under test (CORE-V3C):** `AC4LivingCaribbean.asi` **714,240 bytes**, sha256
      **`14cc8830d28ae4233c538353032261551d3aff07c6c1e349a049b56424dada94`** (cached at
      `work\phase2\build-cache\AC4LivingCaribbean-CORE-V3C-14cc8830.asi`). Journal header/`asi_sha256` and
      `[Build] asi=<sha>` must show this sha; any other build = BLOCKED.
- [ ] **Run root / paths / state gate:** `[Core] LogDir` absolute under `work\phase2\runs\<run-id>\`;
      `[Core] StatePath` absolute under the same run dir (rendered from `STATE_PLACEHOLDER`, e.g.
      `...\state\living-caribbean-state.json`); `P6_Enable=1`; `sidecar_path_check` `inside_saves:0
      inside_game_dir:0 sidecar_is_forge:0`; `AllFeatureSubsystems=0`; default `<asi dir>\state\...` never used.
- [ ] **Config / template:** copy `work\phase3\templates\v6\O4.ini` next to the `.asi` as
      `AC4LivingCaribbean.ini`, replace `LOGDIR_PLACEHOLDER` and `STATE_PLACEHOLDER`, keep every other key
      exactly; copy rendered ini + sha256 into each run dir. `[Features]` enables Contracts only
      (`Manhunt_Enable`/`Nemesis_Enable`/`Empire_Enable` absent = off).
- [ ] **Active world:** after boot the user loads the Havana land save; journal shows `world_transition` →
      `active_world_enter{...}` and the plain log `[Hotkeys] armed after first in-world poll`. Feature hotkeys
      are ignored until that arming line (keys held before arming yield no edge). Features tick only in the
      active world.
- [ ] **Frozen check:** sha256 of this card equals the `oracles/O4-contracts-v2.md` entry in
      `oracles\FREEZE-v6.json`; template sha256 equals `work/phase3/templates/v6/O4.ini`. Never edit this card;
      copy the result table to `oracles\results\O4-v2.md`.

## Config / template (authoritative copy: `work\phase3\templates\v6\O4.ini`)
`LOGDIR_PLACEHOLDER` → absolute run LogDir; `STATE_PLACEHOLDER` → absolute run StatePath. `[Display]` omitted
(build default `Fullscreen=0 Borderless=1`). `[Features]` absent keys default off.
```ini
[Core]
ExpectedExeSha256=bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150
GateTestMismatch=0
LogDir=LOGDIR_PLACEHOLDER
StatePath=STATE_PLACEHOLDER
[Probe]
Card=O4
P1_1_Enable=1
P1_2_GateMismatch=0
P1_3_Candidate=none
P1_4_Enable=0
AllFeatureSubsystems=0
ActionKeyVK=120
P6_Enable=1
P6_AutoSave=0
P6_Note=O4-contracts
[Features]
Feature_Seed=7331
Feature_PanelKeyVK=0x75
Feature_NoticeDurationMs=4000
Feature_NoticeFadeMs=500
Feature_PanelLines=64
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
```
Key/tuning notes (every key parsed by CORE-V3C `log.cpp` with hex VK support; deviations from default
documented):
- `Card=O4`: legacy probe label; feature events carry `card:"O4"` and checks `O4-1`..`O4-7`.
  `P1_1_Enable=1` attach-only/informational; `ActionKeyVK=120` (F9) only emits an optional `scenario_action`
  marker; `P6_Enable=1` + `P6_AutoSave=0` (feature dirty state saves ≤1/5 s while active and on exit).
- `Contracts_Enable=1` auto-wires `Observe_Enable=1` + `Snapshot_Enable=1` (+`P4_Enable=1` when absent; P4 not
  used by contracts). `Contracts_Seed=4`, `Contracts_Offers=1`: **verified by static generator math**
  (`CtHash32(seed*2654435761 ^ seq*0x9E3779B1 ^ i*0x85EBCA6B ^ 0x42A5F00D)`, `tplIdx = roll % 3`, 0 =
  `assassinate`, 1 = `hunt`, 2 = `survive`): for seed 4, `seq=1,i=0` → `roll=1241529677`, `roll%3=2` →
  **`survive`** (offer `ct-0001`); `seq=2,i=0` → `roll=118663511`, `roll%3=2` → **`survive`** (`ct-0002`);
  `seq=3,i=0` → `roll=2227946657`, `roll%3=2` → **`survive`** (`ct-0003`). Default seed 4242 gives `hunt`
  for seq 1, so seed 4 is chosen so the first offered contract (accepted by the hotkey) is a `survive`
  contract needing only staying alive; the same math is used by `CtGenerateOffers` and covered by the
  feature selftest determinism checks (seed 4242/9999). Roll determinism is logged (`seed`, `next_seq`,
  `offers[].roll`).
- `Contracts_SurviveSeconds=20` (default 90) → survive contract completes 20 s after accept
  (`deadline_utc = accepted_utc + 20 s`); `Contracts_ExpireSeconds=300` (default 600) → offered expiry 300 s
  (also the accepted target-template deadline); `Contracts_RewardSurvive=80` (default), `RewardAssassinate=100`,
  `RewardHunt=150` (defaults); `Contracts_TargetMaxDistM=60.0`, `TargetLostSeconds=15` (defaults; unused by
  survive contracts).
- Hotkeys (worker `Features_LoopTick` polls 50 ms; edge = key down with Ctrl+Alt held, armed only after first
  successful in-world poll): `Feature_PanelKeyVK=0x75` (**U**; also passed as overlay `panel_toggle_vk` plain VK
  poll in Present when a feature is enabled; worker fallback Ctrl+Alt+U only before Present/Present-init);
  `Contracts_AcceptKeyVK=0x76` (**Ctrl+Alt+V**), `Contracts_AbandonKeyVK=0x77` (**Ctrl+Alt+W**). Release keys
  between presses. Note: pressing plain U toggles the overlay panel; avoid typing in-game while hotkeys are
  armed, or record any stray edge in notes.
- `[Display]` omitted: borderless default via build (`[Display] windowed=1 borderless=1 ...` plain line).

## Source facts used (CORE-V3C static; `src\AC4LivingCaribbean\feature_contracts.cpp`, `features.cpp`, `log.cpp`,
`state_features.h`)
- Offer generation when `active_id=="" && offer_count==0`: `count = Contracts_Offers` (clamped 1..16); for
  `i=0..count-1` `seq = next_seq++`, `roll = CtHash32(seed*2654435761 ^ seq*0x9E3779B1 ^ i*0x85EBCA6B ^
  0x42A5F00D)`, `tplIdx = roll % 3`; offer fields `id:"ct-<seq:04d>"`, `template:"assassinate"|"hunt"|"survive"`,
  `status:"offered"`, `title` (`Assassinate target`|`Hunt the aggressor`|`Lie low`), `desc`, `reward`
  (`RewardAssassinate`|`RewardHunt`|`RewardSurvive`), `expires_utc = now + Contracts_ExpireSeconds`,
  `duration_s` (`SurviveSeconds` for survive, else 0), `target.spec` (`soldier` or `survive`), target pointers
  zeroed. Emits `contracts_generated{seed,next_seq,count,offers:[{id,template,reward,roll,expires_utc}]}`,
  notice `check:"O4-1"`, `code:"offers_<next_seq>"`, `text:"New contract offers available"`, color
  `0x5AD8FF`; marks dirty/panel dirty.
- Accept edge: if active exists → `contracts_error{code:"active_exists"}`; else first `status:"offered"` &&
  not-expired offer: survive → `active_id=o.id`, `active_accepted_utc=now`, `active_deadline_utc=now+
  Contracts_SurviveSeconds`, target pointers 0; target template → nearest eligible snapshot soldier within
  `Contracts_TargetMaxDistM` (else `contracts_error{code:"no_target"}` and offer remains offered); emits
  `contracts_accept{id,template,target{entity_ptr,health_ptr,kind,role},active_id,deadline_utc}`; notice
  `check:"O4-2"`, `code:"accept_<id>"`, `text:"Contract accepted: <title>"`.
- Abandon edge (only when an active contract exists): `contracts_fail{id,template,reason:"abandoned",
  active_cleared:1,target_cleared:1}`, `failed_count++`, `last_result:"abandoned"`, removes offer, clears
  `active_id`/accepted/deadline, notice `check:"O4-4"`, `code:"fail_<id>_abandoned"`, `text:"Contract failed:
  abandoned"`; next tick with `offer_count==0 && active_id==""` regenerates offers.
- Survive active progress each 1 Hz tick: player death → `ctFailActive("player_died")`; `now >= deadline` →
  `CtCompleteActive`; else `contracts_progress{id,template,progress:<elapsed s>,target_hp_before:"0",
  target_hp_after:"0",player_hp:<n|null>,retaliated:<0|1>,event:"timer"}`.
- Complete: `reward_mult = 1.0` unless Empire enabled (not in this card's template); `applied = (int)(reward *
  reward_mult + 0.5)`; `credits += applied`; `credits_lifetime += applied`; `completed_count++`; `last_result:
  "completed"`; `contracts_complete{id,template,reward_base,reward_mult,credits_before,credits_after,
  duration_ms,engine_reward_written:0}`; notice `check:"O4-3"`, `code:"complete_<id>"`, `text:"Contract
  complete: +<delta> credits"`, color `0x5AD8FF`; removes offer; clears active; queues
  `FEV_CONTRACT_COMPLETED`.
- `contracts_restore{offers_count,active_id,credits,seed,completed_count,failed_count}` emitted on load of a
  valid file (in `Contracts_Init`); accepted target templates re-acquire a soldier on next tick or fail
  `target_lost`; survive continues against `active_deadline_utc`.
- Sidecar schema 2 `contracts` keys: `version,seed,next_seq,offers[{id,template,status,title,desc,reward,
  expires_utc,duration_s,target{spec,entity_ptr,health_ptr,kind,role}}],active_id,active_accepted_utc,
  active_deadline_utc,offers_refresh_utc,completed_count,failed_count,credits,credits_lifetime,last_result,
  last_result_utc` (offers ≤16; target pointers zeroed on load; `last_result` enum includes `none|completed|
  expired|target_lost|player_died|timeout|abandoned`).
- Panel: rebuilt when dirty (`feature_panel{feature:"panel",visible,line_count,title:"Living Caribbean -
  Director",reason:"rebuild"}`); lines include `Manhunt: ...`, `Nemesis: ...`, `Contracts: <n> offers / active
  ... progress <p>`, `Empire: ...` + 4 territory rows, each offer `Offer <id> [<template>] <title> reward <r>
  exp <utc>`, and `Active: <id> [<template>] <title>` or `Active: none`; toggle emits `feature_panel{...,
  reason:"toggle"}` on visibility change; overlay init failure → `feature_notice{shown:0,
  reason:"overlay_unavailable"}` and no panel.
- No engine wallet/inventory/economy/progression/ship/Domino/operator VM/objective injection writes exist.

## Procedure (numbered; deterministic; executor steps)
1. **Setup (run A, fresh state).** Verify card/template sha256 vs `oracles\FREEZE-v6.json`; back up saves;
   write `manifest-pre\`; create fresh run dir `work\phase2\runs\O4-v2-1\` with an empty/absent
   `state\living-caribbean-state.json`; render `work\phase3\templates\v6\O4.ini`; copy rendered ini + sha into
   run dir; record tools/run ID/UTC start. Install only user-approved `AC4LivingCaribbean.asi` (CORE-V3C sha
   `14cc8830…dada94`, 714,240 B) + rendered ini. Launch `AC4BFSP.exe` offline SP; record PID/UTC; confirm
   `exe_gate` `MATCH` with `asi_sha256` = CORE-V3C sha; plain `[Display] windowed=1 borderless=1 ...`.
2. **Init evidence.** Confirm `sidecar_path_check` `inside_saves:0 inside_game_dir:0 sidecar_is_forge:0`;
   `feature_config{feature:"contracts",enabled:1,keys_ok:1,deps_ok:1}`; no `feature_error`; no
   `contracts_restore` (fresh state); `hook_verify`/`hook_installed` for `health_setter` `0x019FB4C0`
   `match:1` and `observer_hooks_installed` shows `npc_health_hook:1` (record exact
   `hooks_installed_total`; expected 2 for this config); no `feature_notice{shown:0,reason:
   "overlay_unavailable"}` and no `overlay_exception` (otherwise panel/notice checks FAIL as designed).
3. **Enter active world → offers generated.** User loads the Havana land save; confirm `world_transition` →
   `active_world_enter{...}` and plain `[Hotkeys] armed after first in-world poll`. On the first 1 Hz feature
   tick with an active world expect `contracts_generated{seed:4,next_seq:2,count:1,offers:[{id:"ct-0001",
   template:"survive",reward:80,roll:1241529677,expires_utc:"<now+300s>"}]}` and
   `feature_notice{feature:"contracts",check:"O4-1",code:"offers_2",text:"New contract offers available",
   shown:1,color_rgb:"0x5AD8FF"}`. Record the exact `offers[]` JSON (id/template/reward/roll) and
   `expires_utc`; screenshot notice within 4 s (`screenshots\O4-1-offers.png`, optional).
4. **Panel open/screenshot.** Press **U** (plain VK `0x75`, overlay `panel_toggle_vk`) once; if no
   `feature_panel{visible:1,...,reason:"toggle"}` appears within 3 s, press **Ctrl+Alt+U** once. Expect
   `feature_panel{feature:"panel",visible:1,line_count:<n>,title:"Living Caribbean - Director",
   reason:"toggle"}` and preceding/subsequent `reason:"rebuild"` panel events with `line_count` ≥ 8 (base lines
   + offers + active). Take screenshot `screenshots\O4-3-panel.png` showing the panel with `Offer ct-0001
   [survive] Lie low reward 80 ...` and `Active: none`. Record `line_count` and `visible=1`. Leave panel open
   or close with U (record `reason:"toggle"` `visible:0` if closed).
5. **Accept first offer.** Press **Ctrl+Alt+V** (`Contracts_AcceptKeyVK=0x76`) once after arming, panel/overlay
   focused on the game. Within ≤2 s expect `contracts_accept{id:"ct-0001",template:"survive",target:
   {entity_ptr:"0x00000000",health_ptr:"0x00000000",kind:0,role:0},active_id:"ct-0001",deadline_utc:
   "<accept+20s>"}` and notice `feature_notice{feature:"contracts",check:"O4-2",code:"accept_ct-0001",
   text:"Contract accepted: Lie low",shown:1,color_rgb:"0x5AD8FF"}`. If `contracts_error{code:"active_exists"|
   "no_offer"}` appears, record the error and FAIL this check (hotkey may have fired twice — do not retry
   blindly).
6. **Progress + completion (survive path).** Stay alive in the active world (do not load another save, do not
   let the player die). Expect one `contracts_progress{id:"ct-0001",template:"survive",progress:<elapsed s>,
   target_hp_before:"0",target_hp_after:"0",player_hp:<n|null>,retaliated:0,event:"timer"}` per 1 Hz tick
   with `progress` increasing 0..19 and `retaliated:0`. At `deadline_utc` (~20 s after accept) expect
   `contracts_complete{id:"ct-0001",template:"survive",reward_base:80,reward_mult:1.000,credits_before:0,
   credits_after:80,duration_ms:<≈20000>,engine_reward_written:0}` and notice
   `feature_notice{feature:"contracts",check:"O4-3",code:"complete_ct-0001",text:"Contract complete: +80
   credits",shown:1,color_rgb:"0x5AD8FF"}`; screenshot within 4 s (`screenshots\O4-3-complete.png`). On the
   next tick (offer_count=0, active cleared) expect `contracts_generated{seed:4,next_seq:3,count:1,
   offers:[{id:"ct-0002",template:"survive",reward:80,roll:118663511,...}]}` (roll for `seq=2,i=0`).
7. **Fail path (abandon hotkey).** Press **Ctrl+Alt+V** once to accept `ct-0002` (expect
   `contracts_accept{id:"ct-0002",template:"survive",target zeroed,active_id:"ct-0002",deadline_utc}` +
   notice), then within ≤5 s press **Ctrl+Alt+W** (`Contracts_AbandonKeyVK=0x77`) once. Within ≤2 s expect
   `contracts_fail{id:"ct-0002",template:"survive",reason:"abandoned",active_cleared:1,target_cleared:1}` and
   notice `feature_notice{feature:"contracts",check:"O4-4",code:"fail_ct-0002_abandoned",text:"Contract
   failed: abandoned",shown:1}`; no `contracts_complete` for `ct-0002`. Next tick expect
   `contracts_generated{seed:4,next_seq:4,count:1,offers:[{id:"ct-0003",template:"survive",reward:80,
   roll:2227946657,...}]}`.
8. **Panel refreshed + persistence + clean exit.** Press **U** once to toggle the panel; if visible already
   open, first close then open and take `screenshots\O4-3-panel-refresh.png` showing `Offer ct-0003 [survive]
   ...` and `Active: none` (record `feature_panel` lines; no `overlay_exception`). Wait ≥6 s after the last
   generation (periodic save ≤1/5 s), then close the game window normally (WM_CLOSE; do not kill by name).
   Record close UTC/exit ≤20 s, no crash dump; expect `clean_exit{...,ring_dropped:0,...}` (check `"P1"`; if
   absent accept normal close + last journal timestamp in notes). Write `manifest-post\`; verify exe/
   prior-art/co-op/`coop_ui`/`*.forge` identical to `manifest-pre\` (only our `.asi`+`.ini` added); list
   save-folder changes (game-owned). Parse `StatePath` JSON with Python: valid JSON, `schema:2`,
   `contracts` fields: `version:1`, `seed:4`, `next_seq:4`, `offer_count:1`, `offers:[{id:"ct-0003",template:
   "survive",status:"offered",title:"Lie low",reward:80,duration_s:20,target.spec:"survive",target.entity_ptr:
   "0x00000000"|0,...}]`, `active_id:"",active_accepted_utc:"",active_deadline_utc:"",
   completed_count:1,failed_count:1,credits:80,credits_lifetime:80,last_result:"abandoned",
   last_result_utc:<utcf>`, `offers_refresh_utc` non-empty.
9. **Reload check + fresh determinism run B.** (a) Relaunch `AC4BFSP.exe` with the same ini/run dir; confirm
   `exe_gate` `MATCH`, `state_load` schema 2 valid, `contracts_restore{offers_count:1,active_id:"",credits:80,
   seed:4,completed_count:1,failed_count:1}` and `feature_config` contracts `enabled:1,keys_ok:1,deps_ok:1`;
   wait ≥3 s (no new `contracts_generated` while offers exist and active is empty); close normally (record
   second `clean_exit` if emitted). (b) Create a second **fresh** run dir `work\phase2\runs\O4-v2-2\` (empty
   state, own rendered ini pointing at it; same `.asi` sha; optionally continue the same install), launch
   `AC4BFSP.exe` offline SP, load the same save, confirm the first `contracts_generated` line has `seed:4`,
   `count:1`, and an `offers[]` array with identical `id`/`template`/`reward`/`roll` to run A's first
   generation (only `expires_utc` timestamp differs); close normally. If the second run is skipped, O4-2 is
   BLOCKED/FAIL (determinism unproven).

## PASS criteria (numbered binary statements; all required for O4-v2 PASS)
1. **O4-1 Prerequisites, gate, config:** gate `MATCH` with journal `asi_sha256` =
   `14cc8830d28ae4233c538353032261551d3aff07c6c1e349a049b56424dada94` (714,240 B); card sha = `FREEZE-v6.json`;
   run dir under `work\phase2\runs\<run-id>\` with rendered `O4.ini` keys (LogDir+StatePath under run dir;
   fresh state file absent before launch for run A); `sidecar_path_check` `inside_saves:0 inside_game_dir:0
   sidecar_is_forge:0`; `AllFeatureSubsystems=0`; user approval + backup + `manifest-pre\` recorded; co-op
   baseline `inert_unarmed` recorded; `feature_config{feature:"contracts",enabled:1,keys_ok:1,deps_ok:1}`; no
   `feature_error`; `hook_verify`/`hook_installed` for `health_setter` `0x019FB4C0` `match:1`;
   `observer_hooks_installed` `npc_health_hook:1`; `world_transition` → `active_world_enter`; plain
   `[Hotkeys] armed after first in-world poll` present before hotkey presses.
2. **O4-2 Deterministic seeded offers (same seed, second fresh run):** run A first `contracts_generated` has
   `seed:4,next_seq:2,count:1` and `offers==[{"id":"ct-0001","template":"survive","reward":80,
   "roll":1241529677,"expires_utc":"<valid future UTC>"}]`; fresh run B (new empty state, same `O4.ini` keys,
   same build) first `contracts_generated` has `seed:4,next_seq:2,count:1` and an `offers[]` list identical
   to run A in `id`,`template`,`reward`,`roll` (only `expires_utc` may differ); matching notice
   `feature_notice{feature:"contracts",check:"O4-1",code:"offers_2",text:"New contract offers available",
   shown:1}` present in run A; no invalid/duplicate offer ids.
3. **O4-3 Panel + notices shown:** in run A, after pressing U (or Ctrl+Alt+U fallback) journal has
   `feature_panel{feature:"panel",visible:1,line_count:<n>≥8,title:"Living Caribbean - Director",
   reason:"toggle"}` plus `reason:"rebuild"` panel events, no `overlay_exception`, no
   `feature_notice{shown:0}`; screenshot `screenshots\O4-3-panel.png` shows the panel with the offered
   contract text (`Offer ct-0001 [survive] ... reward 80 ...`) and `Active: none` (executor notes `visible=1`);
   offer/accept/complete notices have `shown:1`, `color_rgb:"0x5AD8FF"` and single-line `text`.
4. **O4-4 Accept + timer progress:** after Ctrl+Alt+V, `contracts_accept{id:"ct-0001",template:"survive",
   target:{entity_ptr:"0x00000000",health_ptr:"0x00000000",kind:0,role:0},active_id:"ct-0001",
   deadline_utc:"<accept+20s ±1s>"}` within ≤2 s and matching notice `feature_notice{check:"O4-2",
   code:"accept_ct-0001",text:"Contract accepted: Lie low",shown:1}`; ≥10 `contracts_progress` events with
   `template:"survive"`, `event:"timer"`, non-decreasing `progress` from 0 up to 19, `retaliated:0`, and no
   `contracts_error`.
5. **O4-5 Completion ledger + notice:** at the deadline (~20 s after accept) `contracts_complete{id:"ct-0001",
   template:"survive",reward_base:80,reward_mult:1.000,credits_before:0,credits_after:80,duration_ms in
   [19000,23000],engine_reward_written:0}` and notice `feature_notice{feature:"contracts",check:"O4-3",
   code:"complete_ct-0001",text:"Contract complete: +80 credits",shown:1}`; screenshot
   `screenshots\O4-3-complete.png` shows the notice (executor notes `visible=1`); sidecar later shows
   `credits:80,credits_lifetime:80,completed_count:1`; **no claim of vanilla wallet/inventory change**
   (`engine_reward_written:0`; recorded as known deferred gap).
6. **O4-6 Abandon fail path + offer refresh:** after accepting `ct-0002` (matching `contracts_accept{id:
   "ct-0002",template:"survive",target zeroed,active_id:"ct-0002"}`) and pressing Ctrl+Alt+W, `contracts_fail
   {id:"ct-0002",template:"survive",reason:"abandoned",active_cleared:1,target_cleared:1}` within ≤2 s +
   notice `feature_notice{feature:"contracts",check:"O4-4",code:"fail_ct-0002_abandoned",text:"Contract
   failed: abandoned",shown:1}`; no `contracts_complete` for `ct-0002`; `failed_count` becomes 1; next tick
   emits `contracts_generated{seed:4,next_seq:4,count:1,offers:[{id:"ct-0003",template:"survive",reward:80,
   roll:2227946657,...}]}`; refreshed panel screenshot `screenshots\O4-3-panel-refresh.png` shows `Offer
   ct-0003` and `Active: none` (or `contracts_error` absent).
7. **O4-7 Schema-2 persistence + restore + clean exit:** on-disk `StatePath` valid JSON with `schema:2`,
   `contracts` `version:1,seed:4,next_seq:4,offer_count:1,offers[0]` = offered `ct-0003` `survive` `reward:80`
   `duration_s:20` `target.spec:"survive"` with zero `target.entity_ptr/health_ptr`, `active_id:""`,
   `completed_count:1,failed_count:1,credits:80,credits_lifetime:80,last_result:"abandoned"`,
   `last_result_utc` non-empty; reload launch shows `state_load` schema 2 valid and `contracts_restore
   {offers_count:1,active_id:"",credits:80,seed:4,completed_count:1,failed_count:1}`; first launch closes via
   WM_CLOSE and exits ≤20 s with `clean_exit` `ring_dropped:0` (or accepted normal-close evidence recorded
   honestly if absent), no crash/`overlay_exception`; `manifest-post\` shows exe/prior-art/co-op/`coop_ui`/
   `*.forge` identical to `manifest-pre\` and only our `.asi`+`.ini` added; save changes listed as game-owned;
   evidence saved and result copied to `oracles\results\O4-v2.md`; deferred gaps recorded (no wallet change,
   no collect/ship_sink templates, no objective injection).

## FAIL / stop criteria & rollback
- Any crash/hang/abnormal exit, or process not exiting within 20 s of WM_CLOSE → stop, capture logs, restore
  saves from backup, write **FAIL** with reason in `oracles\results\O4-v2.md`; do not retune the card.
- Any PASS criterion not met → record FAIL for that check with the measured value; do not relax criteria.
- `feature_error{code:"state_path_required"|"dep_conflict"}` → stop/record FAIL for affected check.
- `feature_notice{shown:0,reason:"overlay_unavailable"}` or `overlay_exception` → panel/notice checks FAIL as
  designed (features keep running headless in journal only).
- `contracts_error{code:"active_exists"|"no_offer"|"no_target"|"no_active"}` → record the error and the failed
  dependent check (for survive offers `no_target` must not occur; a stray double-press must be recorded, not
  hidden).
- `hook_verify` `match:0` for `0x019FB4C0` → do not patch/guess addresses; O4-1 hook criterion FAIL (though
  survive contracts do not need health records, the prereq gate records it honestly).
- Rollback: restore saves if changed/corrupted or on user request; remove only our `.asi`/`.ini` if asked
  (record post-run hash manifest); prior-art untouched. Never edit this card after results.

## Fallback card if FAIL
- No fallback result is implied. Any change (e.g. target templates `assassinate`/`hunt`, different seed/offers,
  notice-only board without panel) requires a newly frozen card version (`O4-contracts-v3.md` + new
  `FREEZE-vN.json`) approved before it is run. If the overlay panel itself fails live while journal/notices are
  unavailable too, record FAIL/BLOCKED — do not claim panel/notice PASS.

## Deferred / UNPROVEN (NOT part of O4-v2 PASS; do not claim)
- **Engine wallet/inventory/economy payout:** `engine_reward_written:0` on every completion; credits are a
  sidecar ledger + notice only (economy/inventory add/MoneyComponent/PlayerProgressionManager NEEDS RE/
  UNPROVEN). The vanilla wallet is NOT expected to change; change is not claimed.
- Offer templates `collect` and `ship_sink` — not implemented/deferred (templates only `assassinate`, `hunt`,
  `survive`); ship hooks/identity UNPROVEN.
- Target templates (`assassinate`/`hunt`) live health-record progress (target kill, `retaliated`, `player_died`,
  `target_lost`, `timeout` fail paths) — not exercised in this card (survive offers chosen for determinism);
  covered by offline selftest only; freeze a dedicated card if live proof is needed.
- `Contracts_Offers` > 1 / multi-offer panel scrolling; offer refresh after expiry (`Contracts_ExpireSeconds`
  300 s not waited); long 30 min multi-contract soak — not part of this short card.
- Domino/operator VM/objective injection, economy/progression/ship writes, co-op/MP — out of scope.

## Evidence artifacts (paths + must-contain fields in JSONL)
- `work\phase2\runs\<run-id>\oracle-journal.jsonl`: base header `ts_utc,pid,module,asi_sha256,exe_sha256,card,
  check,event,outcome`; lines with `event=exe_gate|sidecar_path_check|feature_config|feature_error|hook_verify|
  hook_installed|observer_hooks_installed|world_transition|active_world_enter|contracts_generated|
  contracts_accept|contracts_progress|contracts_complete|contracts_fail|contracts_restore|contracts_error|
  feature_panel|feature_notice|state_load|state_save|clean_exit` and fields above.
- `work\phase2\runs\<run-id>\AC4LivingCaribbean_<pid>.log` (plain `[Contracts]`, `[Features]`, `[Notify]`,
  `[Display]`, `[Hook]`, `[Hotkeys]` lines), `state\living-caribbean-state.json` (+ `.bak`),
  `screenshots\O4-3-panel.png`, `screenshots\O4-3-complete.png`, `screenshots\O4-3-panel-refresh.png`,
  optional `O4-1-offers.png`, `manifest-pre\`, `manifest-post\`, `notes.md`, rendered
  `AC4LivingCaribbean.ini` + sha256; second fresh run dir `work\phase2\runs\O4-v2-2\` with its own journal.
- `oracles\results\O4-v2.md`: copied result table + verdict + evidence paths + deviations + measured values.

## Result table (to be copied to `oracles\results\O4-v2.md`; do NOT edit here)
| Check | Verdict (PENDING/PASS/FAIL/BLOCKED) | Evidence (journal lines/files/screenshot) | Measured value / reason |
|---|---|---|---|
| O4-1 Prerequisites, gate, config, hook | PENDING | | |
| O4-2 Deterministic seeded offers (fresh run A = run B) | PENDING | | |
| O4-3 Panel + notices shown (screenshot) | PENDING | | |
| O4-4 Accept hotkey + survive timer progress | PENDING | | |
| O4-5 Survive completion: credits ledger, `engine_reward_written:0`, notice | PENDING | | |
| O4-6 Abandon fail path + offer refresh | PENDING | | |
| O4-7 Schema-2 persistence + `contracts_restore` + clean exit | PENDING | | |
| Vanilla wallet/inventory change | BLOCKED (deferred; not claimed - `engine_reward_written:0`, economy payout NEEDS RE/UNPROVEN) | | |
| Target templates (`assassinate`/`hunt`) live progress/fail paths | BLOCKED (deferred; not exercised in this card - UNPROVEN live, selftest only) | | |
