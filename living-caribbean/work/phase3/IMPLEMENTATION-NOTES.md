# CORE-V3 Phase 3 Implementation Notes — AC4 Living Caribbean

Status: **implemented + offline verified only** (no install, no game launch, no screen input).
Final build (CORE-V3C): `build\AC4LivingCaribbean.asi` **714,240 bytes**, sha256
`14cc8830d28ae4233c538353032261551d3aff07c6c1e349a049b56424dada94` (previous CORE-V3B 712,704 B
sha256 `955cae07f08cc1cde22dafb2276d65a35a8b420a3b99492e53453be5ad79404f`; x86 PE32 DLL, imports
unchanged: `bcrypt.dll, USER32.dll, D3DCOMPILER_47.dll, KERNEL32.dll, SHELL32.dll, IMM32.dll`,
0 warnings at /W4 `/MT /EHa /O2`). Design source: `work\phase3\FEATURE-DESIGN.md`.
CORE-V3B note: Manhunt default heat source changed to `observer_hp` (see section 10) after P4-v4
live runs proved the read-only `world_state`/`notoriety_sample` fields never change.

## 1. Architecture / new files

All new code lives under `src\AC4LivingCaribbean\` (plus `.vcxproj` entries), no new libs/imports,
no edits to `src\overlay\*`.

| File | Role |
|---|---|
| `state_features.h` | POD schema-v2 structs (`FeatureState` = `manhunt`/`nemesis`/`contracts`/`empire`), caps (`FEAT_ROSTER_CAP 64`, `FEAT_OFFERS_CAP 16`, `FEAT_TERR_CAP 16`, strings 96/128 B), `FeatureState_ResetDefaults`, `FeatureState_ClearSessionPointers`. |
| `display.h` / `display.cpp` | Own minimal windowed/borderless enabler (`Display_OnAttach` at DLL attach, style detour at RVA `0x65A0`, `m_FullScreen` offset `0x1B13`, preloaded fullscreen byte RVA `0x26C07D3`, options instance RVA `0x26BECC0`, short `ForceWindowedLoop` thread, deferred `[Display]` plain log line). Only runs when host exe basename is `AC4BFSP.exe`; no file writes from DllMain. |
| `features.h` / `features.cpp` | Feature orchestrator: `Features_Init`, `Features_Tick` (1 Hz ordered Manhunt→Nemesis→Contracts→Empire), `Features_LoopTick` (50 ms hotkey/panel visibility), `Features_ProcessDeferred` (clone spawn deferral), world enter/leave hooks, world-view setters, health-record queue (`Feature_OnHookRecord`), `Feature_Notify` (sanitize ≤191 B, dedupe `(feature,code)` 2 s, overlay push + `feature_notice` + `[Notify]`), panel rebuild/toggle, feature event queue, dirty/periodic(5 s)/exit state persistence, config/deps validation (`feature_config`/`feature_error`), `Feature_HotkeyStep` Ctrl+Alt+VK edge helper. |
| `feature_empire.cpp` | O5: seeded 4 territories, cursor cycle, influence from resolved contract/hunter-kill events, flip at threshold, effects `heat_decay_mult` / `contract_reward_mult`, `empire_*` events, `empire_effect` consumer logging. |
| `feature_manhunt.cpp` | O2: heat source `Manhunt_HeatSource=observer_hp` (default): queued non-player health-setter observer records (life drop) → heat/tier, `npc_damage`/`npc_kill` events; `notoriety`: legacy P4 world_state delta path; calm decay (× territory multiplier), cooldown, conscript hunter selection window (default) / optional clone via probe wrapper, status/resolution counters + notices, `manhunt_*` events. |
| `feature_nemesis.cpp` | O3: deterministic name/title/trait/template from `Nemesis_Seed`+`next_seq`, promotion from Manhunt resolution events, ambush dispatch/reappearance (one active entity), encounter/resolution states, retire on kill, wins/escapes/stat ledger, `nemesis_*` events. |
| `feature_contracts.cpp` | O4: deterministic offer generator (`Contracts_Seed`, roll/id/template/reward), accept/abandon hotkeys, target binding from snapshot, health-record progress, complete/fail/expiry/target-lost/timeout/player-death/survive, credits ledger + `engine_reward_written:0`, `contracts_*` events. |
| `common.h` | `[Features]` config fields added to `Config` (existing fields/semantics untouched), `Journal_EmitCard` declaration, `State_*Features` APIs, `Feature_OnHookRecord`. |
| `log.cpp` | Parses `[Features]` with existing `IniIntW`/`IniFloatW`/`ReadIniW` (hex VK support, clamped ranges, defaults off); sets `featureAny`; auto-wires Observe/Snapshot/P4 (+P2 only for clone source) when key absent, never `Observe_EventSend`; `Journal_EmitCard` (card `O2`..`O5`; `Journal_Emit` keeps legacy card). |
| `state.cpp` | Schema v2 load/write: strict feature-section parser (wrong type / over-cap array or string / malformed → `corrupt` fallback preserving+quarantining file), deterministic growable JSON writer (stable key order), schema v1 legacy writer byte-identical; `State_LoadFeatures` (copy + clear session pointers), `State_PeekFeatures` (raw), `State_StoreFeatures`, `State_LoadedSchema`, `State_HadValidFile`, `State_WasSchema2`, `State_PathCheckFlags`. |
| `probe.cpp` | Publishes P4 notoriety sample / snapshot soldiers / player HP+pos into `FeatureWorldView`; calls `Features_Init` after P6 state load, `Features_OnActiveWorldEnter`/`OnLeave`, `Features_Tick` at 1 Hz after observer/P4, `Features_LoopTick` + `Features_ProcessDeferred` each 50 ms, `Features_OnExit` before the existing exit save; overlay init condition `p5Enable || featureAny` via the same early `Overlay_Init`; probe wrappers `Probe_FeatureSpawnClone/DespawnClone/RouteVerified/PadHookInstalled/CloneAlive`; emits deferred `[Display]` plain line; appends feature summary to `[Config]` only when `featureAny`. All new calls guarded by `if (g_cfg.featureAny)` so feature-off probe behavior/journal/schema v1 stay identical. |
| `hooks.cpp` | `Hooks_DrainRing` forwards decoded health records to `Feature_OnHookRecord` after existing journal emit (only when `featureAny`; detours still only `RingPush`, no new detour work). |
| `dllmain.cpp` | Calls `Display_OnAttach((HMODULE)instance)` first in `DLL_PROCESS_ATTACH` before the worker thread (windowed/borderless default). |

## 2. [Features] configuration

All keys live in `[Features]`; all default off/safe (existing configs without the section keep
`featureAny=0` and byte-identical probe behavior). Shared:

| Key | Default | Notes |
|---|---|---|
| `Feature_Seed` | `7331` | shared seed |
| `Feature_PanelKeyVK` | `0` | Ctrl+Alt+VK semantics in worker poll; also passed as overlay `panel_toggle_vk` in feature mode (0=off) |
| `Feature_NoticeDurationMs` / `Feature_NoticeFadeMs` | `4000` / `500` | overlay defaults + `feature_notice.duration_ms` |
| `Feature_PanelLines` | `64` | clamped 1..64 |

Manhunt: `Manhunt_Enable=0`, `Manhunt_HeatSource=observer_hp`
(`observer_hp|notoriety`; CORE-V3B default `observer_hp`), `Manhunt_HeatPerNpcDamage=1.0`
(clamped 0.0..10.0), `Manhunt_HeatPerKillBonus=0.0` (clamped 0.0..100.0),
`Manhunt_HeatPerNotoriety=10`, `Manhunt_NotorietyDeltaMin=1`,
`Manhunt_Tier2Heat=35`, `Manhunt_Tier3Heat=70`, `Manhunt_CalmSeconds=45`,
`Manhunt_CalmDecayPerSec=0.5`, `Manhunt_CooldownSeconds=90`,
`Manhunt_DispatchDelaySeconds=5`, `Manhunt_MaxActiveTier1=1`, `Manhunt_MaxActiveTier2=2`,
`Manhunt_MaxActiveTier3=3`, `Manhunt_HunterSource=conscript` (`conscript|clone`),
`Manhunt_ConscriptMinDistM=4.0`, `Manhunt_ConscriptMaxDistM=60.0`,
`Manhunt_HunterTimeoutSeconds=90`.

Nemesis: `Nemesis_Enable=0`, `Nemesis_Seed=7331`, `Nemesis_HunterSource=conscript`,
`Nemesis_PromoteOnPlayerDeath=1`, `Nemesis_PromoteOnEscape=1`,
`Nemesis_AmbushCooldownSeconds=120`, `Nemesis_AmbushMinDistM=4.0`,
`Nemesis_AmbushMaxDistM=60.0`, `Nemesis_MaxActive=1`, `Nemesis_RetireOnKill=1`,
`Nemesis_ShipVariant=0` (nonzero emits `feature_error{code:"ship_unproven"}`; land-only remains).

Contracts: `Contracts_Enable=0`, `Contracts_Seed=4242`, `Contracts_Offers=3` (1..16),
`Contracts_RewardAssassinate=100`, `Contracts_RewardHunt=150`, `Contracts_RewardSurvive=80`,
`Contracts_ExpireSeconds=600`, `Contracts_SurviveSeconds=90`, `Contracts_TargetMaxDistM=60.0`,
`Contracts_TargetLostSeconds=15`, `Contracts_AcceptKeyVK=0`, `Contracts_AbandonKeyVK=0`.

Empire: `Empire_Enable=0`, `Empire_CurrentTerritory=havana`,
`Empire_FlipThreshold=100`, `Empire_InfluencePerContract=40`,
`Empire_InfluencePerHunterKill=25`, `Empire_BrotherhoodHeatDecayMult=0.5`,
`Empire_BrotherhoodRewardMult=1.25`, `Empire_CycleKeyVK=0`, `Empire_ShowPanelOnFlip=1`.

Display (`[Display]`, read at DLL attach with `GetPrivateProfileIntW`; defaults apply to every
run, including existing probe configs with no `[Display]` section): `Fullscreen=0` (0 =
windowed/borderless per `Borderless`; nonzero = leave game normal fullscreen untouched),
`Borderless=1` (1 = `WS_POPUP` 0x80000000 desktop-sized borderless window; 0 = bordered
0x00CA0000), `ForceWindowedMs=5000` (clamped 1000..15000).

Auto-wire / validation (worker thread, never disables probe):
- `featureAny = Manhunt_Enable || Nemesis_Enable || Contracts_Enable || Empire_Enable`.
- When `featureAny` and the key is absent (not explicitly `0`): sets `Observe_Enable=1`,
  `Snapshot_Enable=1`, `P4_Enable=1`; sets `P2_Enable=1` only when a clone source is requested.
  `Observe_EventSend` is never auto-enabled. Explicit key=0 conflicts are reported as
  `feature_error{code:"dep_conflict"}` and disable that feature.
- CORE-V3B Manhunt deps: `observer_hp` requires `Observe_Enable && Snapshot_Enable` only (the
  observer hooks forward health records; `P4_Enable` is NOT required — explicit `P4_Enable=0`
  keeps Manhunt enabled); `notoriety` requires `Observe_Enable && Snapshot_Enable && P4_Enable`
  (explicit `P4_Enable=0` → `dep_conflict`). Invalid `Manhunt_HeatSource` →
  `feature_error{code:"invalid_heat_source"}` and Manhunt disabled.
- `Features_Init` requires `P6_Enable=1`, `[Core] LogDir`, explicit `[Core] StatePath` not inside
  game dir / saves / `.forge` (`State_PathCheckFlags`); otherwise `feature_error{code:
  "state_path_required"}` and feature disabled. Missing default `<asi dir>\state\...` is never
  used by features.
- Clone source requires `P2_Enable=1` + route verify + pad hook installed; if unavailable emits
  `feature_error{code:"clone_unavailable"}` and falls back to `conscript`.
- If overlay init fails, features keep running with journal/plain log; `feature_notice{shown:0,
  reason:"overlay_unavailable"}` is emitted (and each notify logs `shown:0`).

## 3. Schema v2 sidecar rules

- Feature-off runs: load/write **schema 1** with the exact legacy one-line format (byte-identical;
  `manhunt:{}`, `nemesis:{"roster":[]}`, `contracts:{}`, `empire:{}`). First feature-enabled save
  upgrades a loaded schema-1 file to schema 2.
- Schema-2 file loaded while features are off: accepted (`state_load.schema=2`), raw feature
  sections preserved on save (no downgrade/data loss; session pointers not cleared in this case).
- Loader accepts schema 1/2; any other schema → existing `schema_unsupported` fallback. Malformed
  feature JSON, wrong types, over-cap roster (>64)/offers (>16)/territories (>16)/strings (>95
  title, >127 long) → `corrupt` fallback (bad file preserved, `.corrupt-<pid>-<tick>` quarantine on
  first successful save). Missing optional section/keys → defaults.
- Deterministic writer: fixed key order per design, `.tmp` + `FlushFileBuffers` + `MoveFileExW`
  atomic replace, one `.bak`, unchanged quarantine. `state_load`/`state_save` report actual loaded/
  written schema; `sidecar_load`/`sidecar_write`/`sidecar_restore` use `schema_version` 1/2;
  `exact_roundtrip` stays 0 with an honest schema-2 note.
- Feature load clears session-local state: Manhunt `active_hunter` nulled/pointers zeroed; Nemesis
  `active_id` cleared; Contracts offer target `entity_ptr`/`health_ptr` zeroed (offers, active_id,
  credits, counters restore). Disabled features keep their raw loaded section (preserved on save).
- `state_*` APIs added: `State_LoadFeatures` (copy + clear session pointers), `State_PeekFeatures`
  (raw), `State_StoreFeatures`, `State_LoadedSchema`, `State_HadValidFile`, `State_WasSchema2`,
  `State_PathCheckFlags`.

## 4. [Display] borderless-windowed implementation (default for all runs)

Prior art read-only reference: `D:\AC4-RE\clone-final\repo\src\windowed.cpp`, `windowed.h`,
`scimitarCommandLineOptions.h`; re-implemented minimally in `display.cpp`/`display.h`.
- **m_FullScreen offset derivation:** `work\phase3\verify\offsetof_windowed.cpp` includes the
  reference header unmodified, compiles x86 (MSVC v143) and asserts
  `offsetof(scimitarCommandLineOptions, m_FullScreen) == 0x1B13` via `static_assert`; output:
  `sizeof=7120 align=16 offsetof_m_FullScreen=0x1B13 (6931)` (the only compiler warning is C4324
  from the reference header's `align(16)` member). Plugin constant:
  `ACLC_DISPLAY_M_FULLSCREEN_OFFSET 0x1B13u`; options instance RVA `0x26BECC0`; preloaded
  fullscreen byte RVA `0x26C07D3`; style site RVA `0x65A0`.
- **Attach path:** `DllMain(DLL_PROCESS_ATTACH)` calls `Display_OnAttach` before creating the
  worker thread. It checks host exe basename == `AC4BFSP.exe` (anything else, incl. `AC4BFMP.exe`,
  is untouched), derives our ini path from our own HMODULE (`GetModuleFileNameW` → extension
  replaced with `.ini`), reads `[Display]` defaults, then (windowed mode) verifies the 6 bytes at
  `base+0x65A0` equal `81 C6 00 00 CA 00` before patching; mismatch → no patch. The naked style
  detour replaces `esi` with `0x80000000` (`Borderless=1`) or `0x00CA0000` (`Borderless=0`) and
  jumps back to site+6. A short-lived thread re-asserts `m_FullScreen=false` at
  `base+0x26BECC0+0x1B13` and byte `base+0x26C07D3=0` every 15 ms for `ForceWindowedMs`
  (default 5000) while the engine parses its command line. No file writes from DllMain.
- **Deferred log:** worker emits one plain line after the normal log opens, e.g.
  `[Display] windowed=1 borderless=1 style_patch=1 force_ms=5000 host_ac4=1 style_site_match=1
  force_thread=1 base=0x... style_va=0x... m_FullScreen_offset=0x1B13 fsflag_before=... force_error=0x00000000 apply_exc=0x00000000`.
  `style_patch` reflects the actual byte match + patch result. No journal event/schema change.
- **Live status:** static/offline only; style-site match, window geometry and
  `ForceWindowedLoop` behavior are live-unverified in this task.

## 5. How to configure / run a feature session (templates)

Prerequisites: install only our `.asi` + matching `.ini` next to `AC4BFSP.exe`; create a run dir
outside the game dir/saves; set `[Core] LogDir` and explicit `[Core] StatePath` under it; launch
AC4BFSP.exe (the plugin forces borderless by default; `[Display] Fullscreen=1` restores normal
fullscreen); load a save to reach the active world (features tick only in the active world).
`AllFeatureSubsystems=0` must stay 0. For tests freeze versioned O2..O5 cards with the CORE-V3
sha256 before running.

Template (all features; replace `REPLACE-RUN-ID` with the absolute run directory):

```ini
[Core]
ExpectedExeSha256=bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150
GateTestMismatch=0
LogDir=D:\Default Project\projects\ac4-living-caribbean\work\phase2\runs\REPLACE-RUN-ID
StatePath=D:\Default Project\projects\ac4-living-caribbean\work\phase2\runs\REPLACE-RUN-ID\state\living-caribbean-state.json

[Probe]
Card=O2
P1_1_Enable=1
P1_2_GateMismatch=0
P1_3_Candidate=none
P1_4_Enable=0
AllFeatureSubsystems=0
ActionKeyVK=0
P6_Enable=1
P6_AutoSave=0
P6_Note=features

[Features]
Feature_Seed=7331
Feature_PanelKeyVK=0x75
Feature_NoticeDurationMs=4000
Feature_NoticeFadeMs=500
Feature_PanelLines=64
Manhunt_Enable=1
Manhunt_HunterSource=conscript
Nemesis_Enable=1
Nemesis_HunterSource=conscript
Nemesis_Seed=7331
Contracts_Enable=1
Contracts_Seed=4242
Contracts_Offers=3
Contracts_AcceptKeyVK=0x76
Contracts_AbandonKeyVK=0x77
Empire_Enable=1
Empire_CurrentTerritory=havana
Empire_CycleKeyVK=0x78

[Display]
Fullscreen=0
Borderless=1
ForceWindowedMs=5000
```

Notes: `Observe_Enable`, `Snapshot_Enable`, `P4_Enable` need not be listed (auto-wired when absent
and `featureAny=1`); `Observe_EventSend` stays 0. Hotkeys are Ctrl+Alt+VK (default 0 = disabled;
`P6_AutoSave=0` means feature dirty state saves periodically at most every 5 s while active and on
exit; set `P6_AutoSave=1` if you also want the probe's 5 s active-world autosave — no double write
is issued by features when the state is already clean). To force the optional clone hunter source
set `Manhunt_HunterSource=clone` / `Nemesis_HunterSource=clone` (requires P2 pad hook + route verify;
falls back to conscript with `feature_error{code:"clone_unavailable"}` otherwise).

## 6. Journal / plain log summary

Common feature events (cards `O2`..`O5`, checks `O2-1`..`O5-5`, plain lines `[Manhunt]`,
`[Nemesis]`, `[Contracts]`, `[Empire]`, `[Notify]`, `[Display]`):
- Shared: `feature_config`, `feature_error`, `feature_notice`, `feature_panel`.
- Manhunt: `manhunt_config`, `manhunt_restore`, `manhunt_heat_update`,
  `manhunt_dispatch`, `manhunt_hunter_status`, `manhunt_resolution`.
- Nemesis: `nemesis_promote`, `nemesis_restore`, `nemesis_dispatch`, `nemesis_encounter`,
  `nemesis_resolution`.
- Contracts: `contracts_generated`, `contracts_accept`, `contracts_progress`,
  `contracts_complete`, `contracts_fail`, `contracts_restore`, `contracts_error`.
- Empire: `empire_state`, `empire_restore`, `empire_select`, `empire_influence`, `empire_flip`,
  `empire_effect`.
All feature events use the v1 common header with `card` = `O2`/`O3`/`O4`/`O5` (via
`Journal_EmitCard`); probe events keep their legacy card/format. A feature session also emits the
existing `overlay_capture`/`overlay_init`/`imgui_ready`/`overlay_present_first_seen`/`overlay_exception`
events when the overlay is initialised for `featureAny`.

## 7. MVP fallbacks / known gaps (see FEATURE-DESIGN §8 for NEEDS-RE items intentionally not done)

- **Manhunt:** conscript default uses existing snapshot soldiers (no forced aggro/FightManager/
  StartFight/base/stat/economy/weapon/ship writes; hunter ships excluded). Clone source is
  optional via the existing worker `DoSpawn`/pad-hook route and is deferred to a non-enumerating
  50 ms loop iteration; never spawned during the entity snapshot tick. Heat rules not further
  specified by the design: kill drop `-10`, timeout/lost/despawned drop `-5` and `survived_count++`,
  `killed_by_player`/`player_died` start `Manhunt_CooldownSeconds` cooldown. Runtime supports up
  to `MaxActiveTierN` simultaneous hunters (max 8) but the sidecar schema is singular
  `active_hunter`, so save mirrors the first active hunter only (others clear on reload).
- **Nemesis:** land-only; `Nemesis_ShipVariant!=0` → `feature_error{code:"ship_unproven"}` and no
  ship path. One active captain entity runtime (`Nemesis_MaxActive` parsed/clamped but runtime
  uses one active entity). Ambush timeout reuses `Manhunt_HunterTimeoutSeconds` (no separate
  Nemesis timeout key in the design). Trait/director mods and `stat_delta` are ledger/display +
  behavior modifiers (`escort_bonus`, `cooldown_scale`, remembered rank growth on wins); engine
  HP/damage/weapon/template edits are NOT performed. Promotion currently comes from same-tick
  Manhunt resolution events (`player_died` → `player_defeated`; timeout/lost/despawned →
  `hunter_escaped`); a standalone "designated soldier" promotion without Manhunt events is not
  implemented.
- **Contracts:** templates `assassinate`/`hunt`/`survive` only; `collect`/`ship_sink` deferred.
  Target binding from snapshot soldiers; `hunt` records `retaliated` (player took damage while
  target bound) and completes on target kill; `survive` completes at `active_deadline_utc`.
  Reward is ledger `contracts.credits`/`credits_lifetime` + overlay notice; vanilla
  wallet/inventory is never written (`engine_reward_written:0`); credits delta uses
  `(int)(base*mult + 0.5)` rounding. Active target deadline equals offer expiry (timeout fail);
  target loss after `Contracts_TargetLostSeconds` absent from snapshot fails `target_lost`.
  No economy/progression/ship/Domino/operator VM/objective injection.
- **Empire:** sidecar/director layer only (`Empire_CurrentTerritory` cursor + cycle hotkey; no
  region detection, no engine faction/notoriety/fort/shop/fleet/economy/ModPackages/forge/save
  writes). Effects consumed by Manhunt calm decay and Contracts reward multiplication.
- **Overlay panel:** feature mode passes `Feature_PanelKeyVK` as overlay `panel_toggle_vk`
  (plain VK poll in Present, per design §1) and ALSO polls Ctrl+Alt+VK on the worker after
  `hotkeysArmed`; when Present is running the overlay handles the key toggle and the worker logs
  visibility changes (`feature_panel`), only calling `Overlay_TogglePanel()` as fallback before
  Present/init is seen (avoids double toggle). Panel is rebuilt only when dirty via
  `Overlay_PanelClear/SetTitle/AddLine`; lines capped to `Feature_PanelLines` (<=64) and 159 B via
  overlay API.
- **Feature panel key / overlay init:** if overlay init fails, features keep running with
  journal/plain log and emit `feature_notice{shown:0,reason:"overlay_unavailable"}`; notice/panel
  live oracle checks then FAIL as designed.
- **Notoriety signal (CORE-V3B):** P4-v4 live runs (4 attempts, incl. witnessed civilian kill +
  F9) showed `world_state.value_raw`/`notoriety_sample` fields never change (`value_raw` is a
  per-process heap pointer; `b377=0 b569=0 b572=1 ent_count=0`; HUD unchanged) → P4-v4 FAIL.
  Manhunt default heat source is therefore `observer_hp` (non-player health-setter observer hook
  life drops); `Manhunt_HeatSource=notoriety` keeps the old P4 `world_state` delta path for
  completeness/regression only. `notoriety_sig`/`notoriety_delta` fields remain in
  `manhunt_heat_update` for compatibility. Manhunt live checks no longer require P4-v3;
  clone source requires P2-v3 PASS; persistence checks require P6-v3 on this build;
  panel/notice stability requires P5-v3.

## 8. Offline verification (all run in this task)

| Check | Command | Result |
|---|---|---|
| Plugin build | `src\AC4LivingCaribbean\build.cmd Release` | exit 0, **0 warnings** at /W4, 712,704 B, sha256 `955cae07f08cc1cde22dafb2276d65a35a8b420a3b99492e53453be5ad79404f` (`work\phase3\build_core_v3b.log`; CORE-V3 was 709,632 B `d066e15e…`) |
| PE check | `py -3.14 work\phase1\plugin\pe_check.py` | x86 PE32 DLL `chars 0x2102`, imports unchanged (`bcrypt.dll, USER32.dll, D3DCOMPILER_47.dll, KERNEL32.dll, SHELL32.dll, IMM32.dll`), markers True |
| Legacy selftest | `work\phase2\core\build_selftest.cmd` + `run_selftest.cmd` | **pass=91 fail=0** (`work\phase2\core\selftest_run.log`; added inert `Feature_OnHookRecord` stub + wrong-schema fixture now schema 99 since schema 2 is valid) |
| Feature selftest | `work\phase3\verify\build_selftest_features.cmd` + `run_selftest_features.cmd` | **pass=158 fail=0** (`work\phase3\verify\selftest_features_run.log`; CORE-V3B added 15 observer_hp/auto-wire checks; 143 before) |
| Feature verify | `py -3.14 work\phase3\verify\verify_features.py` | **fail=0**, 345 checks (`work\phase3\verify\verify_features.log`; 326 before) |
| Legacy verify | `py -3.14 work\phase2\core\verify_source.py` | **fail=0** (`work\phase3\verify_source_legacy.log`) |
| Offset derivation | `offsetof_windowed.cpp` MSVC x86 + static_assert | exit 0, `sizeof=7120 align=16 offsetof_m_FullScreen=0x1B13 (6931)` (`work\phase3\verify\offsetof_windowed.log`) |

Selftest coverage: `[Features]` key parsing/defaults/hex/clamps/auto-wire + hotkey modifier helper,
schema v1 byte format, v1→v2 upgrade, v2 raw peek/session-clear, v2→off preservation byte-identical,
deterministic serialization/key order, corrupt/truncated/wrong-schema/over-cap type/roster/string
fallbacks + quarantine, path flags, feature init validation (dep conflict/missing/inside-game-dir
StatePath, clone fallback, ship_unprovable, cards O2..O5, panel lines), Manhunt heat/tier/decay/
cooldown/restore/conscripts/tier-3 active + empire heat-decay multiplier, Nemesis deterministic
generator/promote/dispatch/encounter/retire/escape/win/restore, Contracts deterministic offers
(same/different seed)/accept/progress/complete/fail abandon/target_lost/player_died/timeout/
survive/expiry refresh/reward mult 1.25/restore, Empire init/cycle/influence/flip/effects/notice/
panel show/no re-flip, Feature_Notify sanitize/dedupe/overlay-unavailable, orchestrator integration
tick chain + health queue + state save + world leave, feature-off journal regression, `[Display]`
constants.

## 9. Live-test prerequisites / open items (none live-tested here)

1. Freeze versioned cards `O2-manhunt-v1.md`, `O3-nemesis-v1.md`, `O4-contracts-v1.md`,
   `O5-empire-v1.md` (and updated P2/P3/P4/P5/P6 cards) pinned to this build sha256
   `955cae07f0...` / 712,704 B before any live run. No install or game launch was performed.
2. Pending probe gates remain prerequisites: P2-v3 (clone), P3-v3 (binding/HP/snapshot),
   P5-v3 (panel/notice stability), P6-v3 (schema round-trip / fallback on this feature build).
   P4-v4 already recorded FAIL for the read-only world_state notoriety fields; O2 heat no longer
   depends on P4 (`observer_hp`).
3. **Display borderless** is live-unverified: style-site bytes match/patch, actual WS_POPUP
   desktop-sized window, fullscreen flag clearing, and WM_CLOSE/clean_exit behavior need a live
   run (only our `.asi`+`.ini` installed; `[Display] Fullscreen=1` restores normal fullscreen).
4. **Feature suite** is live-unverified: HUD/overlay rendering of `feature_notice`/panel,
   hotkeys (Ctrl+Alt+VK; panel key also plain VK via overlay), real notoriety deltas, soldier
   selection/HP drop detection, engine wallet unchanged limitation, and 15–30 min soak/clean exit
   need frozen live cards. No engine writes/faction/economy/FightManager/ship paths exist in the
   feature code (verified by allowlist scan).
5. Known MVP limitations recorded above (singular persisted `active_hunter`, one active Nemesis
   entity, no standalone designated-soldier promotion, rounding, hunt kill semantics, Display
   fullscreen=1 leaving engine untouched).

## 10. CORE-V3B — Manhunt heat source change (observer_hp)

Why: P4-v4 live runs (4 attempts incl. a user-performed witnessed civilian kill + F9) proved the
read-only `world_state`/`notoriety_sample` fields at `dword_4DECBE0` never change (`value_raw`
is a per-process heap pointer e.g. 593659472/593725168/593725472, `b377=0 b569=0 b572=1
ent_count=0` over 100+ samples; HUD wanted icons unchanged; P4-v4 FAIL). Manhunt heat must not
depend on those fields.

Config (`[Features]`): `Manhunt_HeatSource=observer_hp` (default; accepted `observer_hp` |
`notoriety`), `Manhunt_HeatPerNpcDamage=1.0` (clamped 0.0..10.0),
`Manhunt_HeatPerKillBonus=0.0` (clamped 0.0..100.0). Other Manhunt keys unchanged.

`observer_hp` heat formula (`feature_manhunt.cpp`): every queued non-player health-setter
observer record (`cand == CAND_HEALTH_SETTER`, hook `health_setter` VA `0x019FB4C0`) with
`ok_before && ok_after && life_after < life_before` queues a pending drop; at the next 1 Hz
`Manhunt_Tick`:
`heat += clamp(life_before - life_after, 0, 100) * Manhunt_HeatPerNpcDamage` (+
`Manhunt_HeatPerKillBonus` when `life_after <= 0`); heat clamped `[0,100]`; `offense_count++`;
`last_offense_utc = tick now`; `tier = MhCalcTier(heat)` (`Manhunt_Tier2Heat`/`Tier3Heat`);
emits `manhunt_heat_update` reason `npc_damage` (or `npc_kill` when `life_after <= 0`) with
`source:"observer_hp"`, `life_before`, `life_after`, `hp_delta`, `health_this`, `bound_entity`,
`entity_ptr` (bound via copied `FeatureWorldView.soldiers[].health_ptr → entity_ptr`, else
`"0x00000000"`/0) plus all existing fields (`notoriety_sig`, `notoriety_delta`, `heat`, `tier`,
`offense_count`, `decay_mult`, `empire_territory`). Only an immediately repeated identical
`(self_ptr, life_before, life_after)` record is collapsed; distinct drops are all applied.
Heal records, player health-setter records and non-numeric records are ignored for heat. Calm
decay, tier-change notice, cooldown, dispatch delay, hunter resolution and all decay/cooldown
`manhunt_heat_update` reasons/fields are unchanged. `Manhunt_HeatSource=notoriety` keeps the old
P4 delta path byte-for-byte in logic.

Auto-wire / deps: `Manhunt_Enable=1` alone still auto-wires `Observe_Enable=1` (installer of
`health_setter`/`player_health_setter` hooks + `Feature_OnHookRecord` forwarding) and
`Snapshot_Enable=1` (+`P4_Enable=1` when absent). `observer_hp` requires only
`Observe_Enable && Snapshot_Enable`: explicit `P4_Enable=0` keeps Manhunt enabled. `notoriety`
still requires P4 (explicit `P4_Enable=0` → `feature_error dep_conflict`). Invalid heat source →
`feature_error invalid_heat_source` + Manhunt disabled. `manhunt_config` now includes
`heat_source`, `heat_per_npc_damage`, `heat_per_kill_bonus`.

Offline verification: build 712,704 B sha256
`955cae07f08cc1cde22dafb2276d65a35a8b420a3b99492e53453be5ad79404f` (0 warnings);
pe_check OK; legacy selftest 91/0; feature selftest 158/0 (15 new checks: default/config/clamp,
auto-wire with only Manhunt_Enable=1, observer_hp without P4, notoriety+P4-off guard, invalid
source, damage 40→+40/tier 2, bound/unbound entity fields, heal/player ignored, kill reason +
bonus + clamp 100, decay unchanged, duplicate dedupe + distinct drops + scaling); verify_features
fail=0 (345 checks); verify_source fail=0. Live-unverified: observer hook install for
`health_setter` on this build, NPC health records arriving for player-caused damage/kills,
soldier snapshot binding (bound_entity), clone spawn.

## 11. CORE-V3C — O2-v1 live defect fixes (observer binding/snapshot + Manhunt dispatch diagnostic)

- probe.cpp: fixed entity_snapshot format literal (\"%s\"soldiers\" -> ,%s\"soldiers\", valid
  JSON for both empty and non-empty errField); new kEntityWalkCap = 8192 used as dynamic bound
  min(entity_list_count, 8192) in TakeEntitySnapshot and BuildHealthBindings (was 1024, live
  world had 2002 entities); kMaxBindings 512 -> 2048; binding walk covers all entity kinds/types
  within cap with dedupe + explicit player fallback; snapshot keeps the 32 soldiers nearest the
  player (ascending distance, pos-valid preferred) and resolves AI/health for the selected list only.
  Static RE re-verified the chain (AC4BFSP.exe sha bc11ad79):  x006F5F70 = *(e+0xE8) ->
  +0x1C (AI component -> AbstractEntityAI/CharacterAI); AbstractEntityAI ctor  x007E30E0
  initialises the dynamic array at AI+0x70 (ptr) / +0x76 (u16 count); services CSrvNPCHealth
  vt  x02712F60 (setter  x019FB4C0), CSrvPlayerHealth vt  x0269BBF8 (setter  x0115ACC0).
- eature_manhunt.cpp: conscript dispatch emits rate-limited (3 s) diagnostic when the dispatch
  window is open and no eligible soldier exists: journal manhunt_dispatch_skip{reason:
  "no_eligible_soldier",soldiers,with_health,in_window,eligible:0,snapshot_valid,player_pos_valid,
  min_dist_m,max_dist_m,tier,heat} (card O2, check O2-4) + [Manhunt] dispatch_wait ... plain log.
  Existing dispatch/status/resolution/notice events unchanged.
- Build: uild\AC4LivingCaribbean.asi **714,240 B**, sha256
  14cc8830d28ae4233c538353032261551d3aff07c6c1e349a049b56424dada94; 0 warnings; PE check OK
  (pe_check_v3c.log). Offline verify: legacy selftest 91/0, feature selftest 158/0,
  verify_features fail=0, verify_source fail=0, new erify\test_v3c_format.py fail=0.
  Full detail: work\phase3\CORE-V3C-report.md.

## 12. CORE-V3D - bound-NPC conscript fallback pool (health-resolvable kind:2 role:17 entries)

- probe.cpp `TakeEntitySnapshot`: inside the full `kEntityWalkCap` walk every readable non-player
  entity resolves its health service (`ResolveEntityAI` -> `FindHealthServiceInAI`: entity+0xE8 ->
  +0x1C -> AI+0x70/+0x76, CSrvNPCHealth vt 0x02712F60; player-health vt 0x0269BBF8 / `hkind==1`
  excluded). Health-bound entities are kept in a nearest-32-by-distance list
  (`InsertNearestCandidate`, bounded O(32)); `npcTotal` counts all found in the walk (uncapped).
  `entity_snapshot` keeps every existing field through `clone_ptr`/`soldier_entries` unchanged and
  appends `"npc_entries":[{entity_ptr,kind,role,health_ptr,has_ai,pos_readable,pos_x,pos_y,pos_z}]`,
  `"npc_count":<total found>`, `"npc_with_health":<emitted entries>`; plain log adds
  `npc_count=.. npc_entries=..`. Worst case 32+32 entries = 10,594 B journal line (< 16,384 B cap).
- features.h/.cpp: `FEATURE_MAX_NPCS 32`; `FeatureWorldView` adds `npc_count`, `npc_total`,
  `FeatureSoldier npcs[FEATURE_MAX_NPCS]`; new `Features_SetEntitySnapshot(soldiers, soldierCount,
  npcs, npcCount, npcTotal, clonePtr, world, player)`; legacy `Features_SetSoldierSnapshot` kept
  (delegates with 0 npcs and clears the pool); `Features_OnLeave` resets npc counters.
- feature_manhunt.cpp: conscript dispatch tries `soldier_entries` first (unchanged filters:
  entity_ptr/health_ptr/has_ai, not player/clone/tracked, pos valid, distance in
  `Manhunt_ConscriptMinDistM..MaxDistM`, nearest). If no soldier is eligible it falls back to
  `npc_entries` with non-zero `health_ptr` in the same distance window (nearest; no kind-3
  requirement; same player/clone/tracked/pos filters). `source` stays `"conscript"`;
  `manhunt_dispatch` now emits `template:"world_soldier"` for kind-3 entries,
  `template:"world_npc"` for fallback kind-2/other entries, `template:"clone"` for clone, plus
  `pool:"soldier"|"bound_npc"|"clone"`. `manhunt_hunter_status` adds `pool`. Hunter liveness
  searches soldiers then `npcs` (so a bound-NPC hunter is not falsely `"lost"` after 3 missing
  ticks); hp/hp_max/hp_drop come from the existing health-hook match on `health_ptr` and
  distance_m from the npc entry pos. `manhunt_dispatch_skip` keeps `reason:"no_eligible_soldier"`
  and all existing fields/types and adds `npcs`, `npc_with_health`, `npc_in_window`,
  `eligible_soldiers:0`, `eligible_npcs:0`, `pool:"none"`, `pool_tried:"soldier,bound_npc"`;
  3 s rate limit unchanged.
- feature_nemesis.cpp: conscript ambush selection gets the same soldier-first / `bound_npc`
  fallback over `Nemesis_AmbushMinDistM..MaxDistM`; active captain liveness searches `npcs` too.
  `nemesis_dispatch` keeps the captain `template` (`"veteran"`, design O3-2) and adds
  `pool:"soldier"|"bound_npc"|"clone"` and `conscript_template:"world_soldier"|"world_npc"|"clone"`.
- Build: `build\AC4LivingCaribbean.asi` **717,312 B**, sha256
  `0765b00c96990d8ee8d3b785bbae5cdcf91ba96e37fafaf01a98d53221939e94`, 0 warnings at /W4, PE check
  OK (`work\phase3\pe_check_v3d.log`). Offline verify: legacy selftest 91/0; feature selftest
  174/0 (+16 CORE-V3D checks: fallback dispatch nearest kind:2 role:17, template world_npc/pool
  bound_npc, 4-tick tracking without lost, hp 45/60 then 30/60 + drop delta, kill via bound health
  pointer, extended skip fields + 3 s rate limit, soldier pool preferred, Nemesis fallback +
  tracking, Features_SetEntitySnapshot orchestrator integration); verify_features.py fail=0;
  verify_source.py fail=0; `verify\test_v3d_format.py` fail=0; `verify\test_v3c_format.py` fail=0.
  Full detail: `work\phase3\CORE-V3D-report.md`.

## 13. CORE-V3E - Manhunt resolution order/values + no same-tick re-dispatch (O2-v3-1 live defects)

- **feature_manhunt.cpp (Defect 1 - order/values):** `MhEmitResolution` now takes `double
  heatBefore, heatAfter` (was `int`, which truncated 5.290/0.290 to 5.000/0.000 in the `%.3f`
  fields while `tier_after` came from 0.290). `MhResolveOne` computes `tierBefore =
  MhCalcTier(heatBefore)`, applies the heat reduction through new `MhApplyHeatDelta(heat, delta)`
  (clamp [0,100]; residual < 0.0005 collapses to 0 so printed `%.3f` heat and `MhCalcTier(printed
  heat)` agree), sets `st.tier = MhCalcTier(heat_after)`, and emits **`manhunt_resolution` first**
  (`heat_before` = pre-reduction heat of the tick, `heat_after` = post-reduction, `tier_before =
  MhCalcTier(heat_before)`, `tier_after = MhCalcTier(heat_after)`), then the following
  `manhunt_heat_update` reason `kill|death|timeout` (unchanged emitted field names/types) carrying
  the same `heat == heat_after` and `tier == tier_after`. `Manhunt_OnWorldLeave` ("lost") uses the
  same order/values. All result branches (killed_by_player / player_died / timeout / lost) verified
  in selftests with non-integer heat.
- **feature_manhunt.cpp (Defect 2 - re-dispatch):** `Manhunt_Tick` tracks `resolvedThisTick`; when
  any hunter resolves in step 5 it recomputes `st.tier = MhCalcTier(st.heat)` and skips the dispatch
  block for the rest of the tick. Dispatch gate now uses `dispatchTier = MhCalcTier(st.heat)` with
  `!resolvedThisTick && dispatchTier >= 1 && st.heat > 0.0 && activeCount <
  MhMaxActive(dispatchTier)` so no stale tier/active_count is used. O2-v3-1 shape: heat 19 ->
  dispatch mh-0001 at +3 s -> timeout at +30 s -> resolution (5.290->0.290, tier 1->1) ->
  heat_update timeout (heat 0.290, tier 1) -> next tick decay 0.000 tier 0 + calm_reset -> no
  mh-0002, spawn_count 1, survived_count 1.
- **Build (offline only; no launch/install):** `build\AC4LivingCaribbean.asi` **717,824 B**, sha256
  `fd28d87a28e96c3925592ba8a22b95bcabf75caef41cd0ff785a6835e66687ea` (CORE-V3D 717,312 B
  0765b00c...3939e94), 0 warnings at /W4 (`work\phase3\build_core_v3e.log`); PE check OK
  (`work\phase3\pe_check_v3e.log`: machine 0x014C, magic 0x010B, chars 0x2102, nsec 6, imports
  unchanged, commit/tree markers True).
- **Offline verify (on final sources/build):** legacy selftest 91/0; feature selftest **186/0**
  (+12 CORE-V3E checks: live-shape single dispatch/timeout sequence with residual 0.290 and no
  same-tick/next-tick re-dispatch, resolution-before-heat_update journal order + exact values,
  kill/death/lost/world-leave branches with non-integer heat); verify_features.py fail=0;
  verify_source.py fail=0; test_v3c_format.py fail=0; test_v3d_format.py fail=0. Report:
  `work\phase3\CORE-V3E-report.md`.

## 14. CORE-V4-P5C - P5c native-HUD probe mode (default off; code + offline verify only)

- **Task/design:** implemented per `work\phase4\hud-re\P5C-PROBE-DESIGN.md` + `P5C-CARD-DRAFT.md`; no live probe run in this task. Full detail: `work\phase3\CORE-V4-P5C-report.md`, `work\phase4\hud-re\IMPLEMENTATION-NOTES.md`.
- **Config (`[Probe]`, default off):** `P5c_Enable=0`; `P5c_Text=WANTED: Tier 1 heat 19` (UTF-16LE raw text, max 120 wchar_t); `P5c_DurationSec=4.0` (clamp 0.5..30.0, NaN->4.0); `P5c_DelayAfterWorldSec=3` (clamp 0..120); `P5c_ReadyTimeoutSec=120` (clamp 10..600); `P5c_ScreenshotNote=P5c native HUD notice shot at notice+~1.5s` (executor metadata); `P5c_HookSite=0x45C130` (only value allowed). `P5c_Enable=1` with P5/overlay/features/P2/P4/P6/observer/P1 keys enabled or non-`0x45C130` hook site derives `p5cConfigConflict` -> early `p5c_config` fail + `p5c_result` fail `config_conflict` before overlay init/hook/engine call.
- **Hook (`hooks.cpp`/`probe.cpp`):** `HT_P5C_EVENT_PUMP` at `0x0045C130`; expected 6 bytes `8B 0D C4 EA AB 02` (`mov ecx, dword_2ABEAC4`); stolenLen **6**; trampoline copies 6 bytes + E9 to `0x0045C136` (original 5-byte `jmp loc_455AC0` untouched); E9 patch target = probe-local naked `P5c_EventPumpStub` (`pushfd; pushad; call P5c_OnStepDispatch; popad; popfd; jmp [g_p5cPumpTrampoline]`), preserving all regs/flags. Hook installed only when `gateMatch && P5c_Enable=1`; reset in failure path/Hooks_Restore.
- **P5c-only no-overlay:** valid P5c config requires `P5_Enable=0`, `Overlay_Enable=0`, `P5_Adapter=none`, features/P2/P4/P6/observer off; overlay init condition false; `Overlay_PollStatus()` skipped when P5c enabled; `g_overlayOk` false; no ImGui notice/panel draw; no overlay events.
- **Worker/hook behavior:** worker 50 ms loop calls `P5c_WorkerTick` (when P5c enabled): reads hook-published seqlock snapshot only (no engine/Flash calls from worker), emits `p5c_readiness` at 1 Hz/transition with `manager, slot29, vtbl, vtbl_ok, listener_vtbl, listener_vtbl_ok, wrapper_ptr, state, queue_count, hook_hits, hook_tid, worker_tid, ready, in_world, active_world, delay_ms, elapsed_ms`; after active world + `P5c_DelayAfterWorldSec` + ready, sets atomic `g_p5cFire=1` once; timeout -> `p5c_result` fail `readiness_timeout`/`hook_no_claim_timeout` with no call if unclaimed. Hook thread `P5c_OnStepDispatch` (SEH) samples readiness (`mgr=*(u32*)0x04DE3788`, `inst=sub_1311470(mgr,29)`, vtable `0x026A95E8`, listener vtable `0x026A9108`, wrapper `inst+0x1C != 0`, state `inst+8 in {2,3}`, queue `inst+0x6A == 0`); on ready+fire claim builds zeroed 0x1C stack `P5cHudMessageEvent` (`+0x08` wide text, `+0x0C` float duration, `+0x10=-1`, `+0x14=0`, `+0x18=0`), calls `sub_12AD960(inst,&ev)`, emits `p5c_call`, then loops `sub_12AD750(inst)` while queue count >0 up to 8 updates; emits `p5c_result` pass iff no fault + queue_final==0 (else fail `queue_not_drained`/`queue_after_zero`/`engine_exception`); SEH fault disables + sets FAULT terminal; state machine IDLE->DRIVING->DONE, terminal states never repeat.
- **Events (check `P5c`):** `p5c_config`, `p5c_bytes_check` (16-entry `kP5cExpected` table, hook row `hook_expected:"8B0DC4EAAB02"`, `hook_stolen_len:6`, `hook_installed`, `entries:16`, `failed`, `failed_names`, `exe_sha256`), existing `hook_verify`/`hook_installed` for candidate `p5c_event_pump`, `p5c_readiness`, `p5c_call` (`va:"0x0012AD960", update_va:"0x0012AD750", thread:"event_pump_step", tid, worker_tid, tid_is_worker, text, duration_ms, loc_id:-1, interrupt:0, ok, queue_before, queue_after, state_before, wrapper_ptr, hook_hits, fault_code`), `p5c_result` (`status, outcome, reason, hook_installed, hook_hits, call_ok, updates, queue_final, queue_drained, elapsed_ms, duration_ms, overlay_used:0, screenshot_note, fault_code, call_started`), existing `clean_exit`. Plain log `[P5c]` lines; `[Config]` appends P5c summary only when enabled.
- **Offline verify (final sources):** plugin build exit 0, 0 warnings /W4 (`work\phase3\build_core_v4_p5c.log`); PE check OK (`work\phase3\pe_check_v4_p5c.log`); legacy selftest 91/0 (`work\phase2\core\selftest_run.log`; inert P5c stub/trampoline defs added to `selftest_main.cpp`); feature selftest **202/0** (`work\phase3\verify\selftest_features_run.log`; +16 P5c config/default-off/conflict/state-machine checks); `verify_features.py` fail=0; `verify_source.py` fail=0; `test_v3c_format.py` fail=0; `test_v3d_format.py` fail=0. No rebuild after verification.
- **Final binary:** `build\AC4LivingCaribbean.asi` **729,600 B**, sha256 `4e114198c498b87bc69fb992c0d1003857cbc6cc7cb73633d88fc6950052f011` (CORE-V3E 717,824 B `fd28d87a...66687ea`; cached copy untouched).
- **Live-unverified / risks:** no game launch/live probe; runtime slot-29 readiness/wrapper, `Engine::StepDispatchEvents` thread/TID/cadence, actual native HUD text display, fade/queue cleanup and engine self-driving overlap are unverified until frozen P5c card. SEH cannot catch hangs. Fallback `0x455AC0` not auto-switched; event queue, localization-id path, multi-line panel, `CriticalMessageComponent`, `MenuManager` slots, `FireData` decode remain unproven/deferred.