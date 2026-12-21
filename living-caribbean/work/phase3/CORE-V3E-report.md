# CORE-V3E - Manhunt resolution order/values + no same-tick re-dispatch (O2-v3-1 live defects)

Status: **DONE** (code + offline verification only; no game launch, no install, no screen input,
no edits to `oracles\*`, `work\phase1\*`, `work\phase2\runs\*`, `work\phase2\build-cache\*`,
`work\phase2\templates\*`, docs, `src\overlay\*`).

## Final build (pinned; no rebuild after verification)

- Output: `build\AC4LivingCaribbean.asi`
- Size: **717,824 bytes** (CORE-V3D was 717,312 B; +512 B)
- SHA-256: **`fd28d87a28e96c3925592ba8a22b95bcabf75caef41cd0ff785a6835e66687ea`**
- `src\AC4LivingCaribbean\build.cmd Release` -> exit 0, **0 warnings** at /W4
  (`work\phase3\build_core_v3e.log`)
- PE check (`py -3 work\phase1\plugin\pe_check.py build\AC4LivingCaribbean.asi`,
  `work\phase3\pe_check_v3e.log`): size=717824, sha256 matches, machine=0x014C, nsec=6,
  magic=0x010B, chars=0x2102 (DLL/32-bit), imports unchanged (`bcrypt.dll, USER32.dll,
  D3DCOMPILER_47.dll, KERNEL32.dll, SHELL32.dll, IMM32.dll`), commit_marker=True, tree_marker=True.

## Defects fixed (`src\AC4LivingCaribbean\feature_manhunt.cpp`)

### Defect 1 - wrong order/values at timeout resolution

Root causes found in `MhResolveOne` / `MhEmitResolution` / `Manhunt_OnWorldLeave`:
1. `manhunt_heat_update` (reason `timeout|kill|death`) was emitted **before** `manhunt_resolution`;
   the card (O2-5 / procedure step 7) requires a **following** `manhunt_heat_update` with the same
   heat value as resolution `heat_after`.
2. `MhEmitResolution` took `int heatBefore, heatAfter`, so the `%.3f` fields printed truncated
   values: live state 5.290 -> 0.290 was emitted as `heat_before:5.000, heat_after:0.000` while
   `tier_after` was computed from 0.290 (= 1), i.e. `heat_after 0.000` with `tier_after 1` (stale).

Fixes:
- New `MhApplyHeatDelta(heat, delta)`: clamps to [0,100] and collapses residuals `< 0.0005` to 0
  (same threshold as calm decay) so the printed `%.3f` heat and `MhCalcTier(printed heat)` always
  agree (0.000 -> tier 0).
- `MhEmitResolution` now takes `double heatBefore, double heatAfter` (format string/field order/
  field names unchanged; values are real state as `%.3f`).
- `MhResolveOne`: `tierBefore = MhCalcTier(heatBefore)`; applies the reduction
  (`killed_by_player` -10, `player_died` unchanged, `timeout`/`lost` -5); `st.tier =
  MhCalcTier(heat_after)`; emits **`manhunt_resolution` first** (`heat_before` = pre-reduction heat
  of the tick, `heat_after` = post-reduction, `tier_before = MhCalcTier(heat_before)`,
  `tier_after = MhCalcTier(heat_after)`), then the following `manhunt_heat_update` reason
  `kill|death|timeout` (existing `MhEmitHeatUpdate`, unchanged fields/types) carrying
  `heat == resolution.heat_after` and `tier == resolution.tier_after == MhCalcTier(heat_after)`.
  Notice emission stays after both events.
- `Manhunt_OnWorldLeave` ("lost"): same order/values (resolution then heat_update with the double
  state values and `tier = MhCalcTier(heat_after)`).

### Defect 2 - immediate re-dispatch in the same tick after resolution

Root cause: after `MhResolveOne` in step 5, step 6 of `Manhunt_Tick` still saw residual heat 0.290
with tier 1 (and the old `cooldown_until_utc`/`next_spawn_utc` empty for a timeout), so in the
same tick it dispatched `mh-0002` 0.13 s after the `mh-0001` timeout resolution; `mh-0002` then ran
30 s and resolved too (spawn_count 2, survived_count 2).

Fixes in `Manhunt_Tick`:
- `bool resolvedThisTick` set when `MhResolveOne` runs in step 5.
- After step 5: `st.tier = MhCalcTier(st.heat)` (recomputed from post-reduction `heat_after`).
- Step 6 gate: `dispatchTier = MhCalcTier(st.heat)`; dispatch only if
  `!resolvedThisTick && dispatchTier >= 1 && st.heat > 0.0 && activeCount <
  MhMaxActive(dispatchTier) && activeCount < kMhMaxSlots`. `MhDispatchHunter` emits `st.tier`
  (== `dispatchTier`), so no stale tier/active_count. `MhMirrorState` still clears
  `has_active_hunter`/`active_hunter` after the slot is freed.

### Optional bound-NPC `hp/hp_max 0/0`

Skipped as instructed: card v3 note allows recording the actual values; no quick safe read exists
(health values come from the health_setter hook record for the bound `health_ptr`).

## Exact event order/values now emitted on timeout (O2-v3-1 shape, from selftest journal)

Tick sequence: offense tick +1 s (`npc_damage` 24->5 -> heat 19.000 tier 1), dispatch at +4 s
(delay 3 s) `mh-0001` bound NPC (`template:"world_npc"`, `pool:"bound_npc"`, heat 19.000 tier 1,
active_count 1), 1 Hz status ticks, calm decay from offense+20 s, timeout tick at dispatch+30 s
(decay 6.000 -> 5.290 then resolution):

```
O2-3 manhunt_heat_update  reason:"decay"    heat:5.290  tier:1
O2-2 manhunt_hunter_status hunter_id:"mh-0001" ...
O2-2 manhunt_resolution   result:"timeout", hunter_id:"mh-0001", source:"conscript",
     heat_before:5.290, heat_after:0.290, tier_before:1, tier_after:1,
     cooldown_seconds:0, spawn_count:1, kill_count:0, player_death_count:0, survived_count:1
O2-3 manhunt_heat_update  reason:"timeout"  heat:0.290  tier:1  offense_count:1  decay_mult:1.000
O2-2 feature_notice       code:"resolution_timeout_mh-0001" (text "WANTED: Hunter lost contact")
   -- no manhunt_dispatch in this tick --
next tick:
O2-3 manhunt_heat_update  reason:"decay"    heat:0.000  tier:0
O2-3 manhunt_heat_update  reason:"calm_reset" heat:0.000 tier:0
O2-4 feature_notice       code:"tier_change_0"
   -- still no dispatch (tier 0) --
```

`heat_update.heat == resolution.heat_after` (0.290), `heat_update.tier ==
resolution.tier_after == MhCalcTier(0.290)` (1); after the next tick heat 0.000 -> tier 0; single
dispatch, single resolution, `spawn_count:1`, `kill_count:0`, `player_death_count:0`,
`survived_count:1`. Other branches (selftest journal): kill 22.500 -> 12.500 tier 2->1 then
`reason:"kill"` heat 12.500 tier 1; death 22.500 -> 22.500 tier 2->2 then `reason:"death"` heat
22.500 tier 2; lost 22.500 -> 17.500 tier 2->1 then `reason:"timeout"` heat 17.500 tier 1;
world-leave lost 40.000 -> 35.000 tier 2->2 then `reason:"timeout"` heat 35.000 tier 2.

## Tests / verification (all re-run on the final sources/build)

- Feature selftest (`work\phase3\verify\build_selftest_features.cmd` +
  `run_selftest_features.cmd`, logs `build_selftest_features.log`, `selftest_features_run.log`):
  **pass=186 fail=0** (was 174/0; +12 CORE-V3E checks). New section 4d:
  - (a) live O2-v3-1 shape: 24->5 -> heat 19 tier 1, no dispatch during delay; single dispatch
    `mh-0001` at +3 s from bound NPC 0x2F74A1B0 / health 0x2E116880 (kind 2 role 2, 3.436 m,
    `world_npc`/`bound_npc`, heat 19 tier 1, active_count 1); 29 s of 1 Hz tracking (calm decay
    19 -> 6, no resolution); timeout at dispatch+30 s (survived_count 1, active cleared,
    heat 0.290, tier == MhCalcTier(0.29) == 1, dispatch count still +1 = no same-tick re-dispatch);
    journal order: resolution `heat_before:5.290, heat_after:0.290, tier_before:1, tier_after:1`
    precedes heat_update timeout `heat:0.290, tier:1`; next tick decays 0.290 -> 0.000 tier 0
    (`calm_reset`, dispatch count unchanged = no mh-0002); two further ticks: final spawn_count 1,
    survived_count 1, dispatch count +1.
  - (b) kill branch non-integer heat 22.5 (notoriety 9 * 2.5): resolution 22.500->12.500 tier 2->1
    precedes heat_update `reason:"kill"` heat 12.500 tier 1; kill_count 1, cooldown 30.
  - (c) death branch: resolution 22.500 unchanged tier 2->2 precedes heat_update `reason:"death"`
    heat 22.500 tier 2; player_death_count 1, cooldown 30.
  - (d) lost branch (3 missing snapshot ticks): resolution 22.500->17.500 tier 2->1 precedes
    heat_update `reason:"timeout"` heat 17.500 tier 1; survived_count 1.
  - section 8 world-leave: resolution "lost" 40.000->35.000 tier 2->2 precedes heat_update
    `reason:"timeout"` heat 35.000 tier 2.
- Legacy selftest (`work\phase2\core\build_selftest.cmd` + `run_selftest.cmd`): **pass=91 fail=0**
  (`work\phase2\core\selftest_run.log`).
- `work\phase3\verify\verify_features.py`: **fail=0** (`work\phase3\verify_features.log`; prints
  `ASI size=717824 sha256=fd28d87a...66687ea`).
- `work\phase2\core\verify_source.py`: **fail=0** (`work\phase3\verify_source_legacy.log`).
- Existing format tests re-run: `work\phase3\verify\test_v3c_format.py` fail=0,
  `work\phase3\verify\test_v3d_format.py` fail=0.

## Files changed / created

- `src\AC4LivingCaribbean\feature_manhunt.cpp` (fixes + header comment)
- `work\phase3\verify\selftest_features_main.cpp` (`FileLastPos` helper, section 4d, world-leave
  order check)
- `work\phase3\verify\selftest_features.exe`, `selftest_features_main.obj` (rebuilt by the verify
  script) + logs `build_selftest_features.log`, `selftest_features_run.log`,
  `verify_features.log`, `test_v3c_format.log`, `test_v3d_format.log`
- `work\phase2\core\build_selftest.log`, `selftest_run.log` (refreshed)
- `work\phase3\build_core_v3e.log`, `work\phase3\pe_check_v3e.log`,
  `work\phase3\verify_source_legacy.log`
- `work\phase2\core\CORE-V2-NOTES.md` (appended `## CORE-V3E` only), `work\phase3\IMPLEMENTATION-NOTES.md`
  (appended section 13), this report.

## Risks / notes for the next frozen live card

- Order change is intentional and matches O2-5/step 7 ("following manhunt_heat_update"): the
  `manhunt_resolution` event now precedes the `manhunt_heat_update` with reason kill/death/timeout
  (previously reversed). Field names/types/order within each event are unchanged, except
  `heat_before`/`heat_after` now carry true `%.3f` state values (e.g. 5.290/0.290) instead of
  int-truncated ones (5.000/0.000).
- A timeout can still leave residual heat below `HunterTimeoutSeconds` (live 0.290) with tier 1;
  the resolution tick never dispatches, and the next calm tick decays it to 0/tier 0. If a new
  offense lands within 3 s of a resolution tick so calm never resumes, a later tick could dispatch
  again with that residual heat (tier 1) - this is the normal offense-driven path, not the same-tick
  regression.
- The optional bound-NPC `manhunt_hunter_status hp/hp_max 0/0` (until the first health_setter
  record for the bound `health_ptr` arrives) is unchanged; card v3 allows recording actual values.
- Live-unverified items from CORE-V3D remain (engine treating the kind:2 role:17 bound NPC as the
  wanted hunter; health_setter hook firing for it).
