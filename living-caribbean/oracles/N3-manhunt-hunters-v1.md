# N3-v1 — Manhunt at sea: the wanted-level hunter-wave interval (read, then one write)

| | |
|---|---|
| **Frozen UTC** | `2026-12-21T19:35:30Z` |
| **Status** | PENDING (no run yet) |
| **Build** | CORE-V5-N3 `work/phase2/build-cache/AC4LivingCaribbean-CORE-V5-N3-eb6f9a8f.asi`, sha256 `eb6f9a8f98f14f431fa05b320ff53caeca322c750cca89b6c15415cb5eba3fbb` (contains N1 + N2 code; their keys off here) |
| **Checker** | `work/phase6/tools/check_n3.py <run> read|write` (exit 0 PASS, 1 FAIL, 2 PARTIAL) |
| **Install** | `D:\AC4-ALC\game`, only our .asi + .ini added |

## Static base (exe reads 2026-12-21, cited in `src/AC4LivingCaribbean/native_hunt.cpp`)

The game's own action ModifyNotorietyWantedHunterSpawningRateAction (vtable 0x02699C30) sets the hunter-wave interval
through sub_1238FB0(N = [0x04DECBE0], seconds): N+0x178 = 1, N+0x9C = s; its undo sub_1238FD0 clears both; the
spawner sub_13CE110 restarts its wave timer with sub_1238FF0(N) = flag ? N+0x9C : N+0x98 seconds. We only call those two
engine functions (no raw write), only when the flag is 0 (never over a mission's own override), and reset only our own.
Detour: 6 bytes at 0x013CE110 (53 8B DC 83 EC 08), naked, records `this` only.

## Runs (krys at the controller: get a wanted level at sea, e.g. attack a navy ship, then lose it)

- Run E (read): `[Native] Enable=1 HuntTelemetry=1 HuntRateSec=0`. Checker part `read`.
- Run F (write): `HuntTelemetry=1 HuntRateSec=20`. Checker part `write`. krys reports "wanted N" and how many hunter
  ships came; compare wave spacing to run E (observation, not a criterion).

## Criteria
T1 hook once, mode 1, bytes match · T2 ≥ 3 hunt_state, N readable · T3 N == [M+0x10C] once the spawner ran ·
T4 default > 0 s, ≥ 1 level · T5 (read) nothing written · T6 (write) hunt_rate_set pass while wanted ·
T7 (write) ours=1 lines show override on with our value · T8 (write) reset/yield after level 0 · T9 exit, no crash.
PARTIAL when no wanted level was reached. Never edit after results; publish v2 instead.
