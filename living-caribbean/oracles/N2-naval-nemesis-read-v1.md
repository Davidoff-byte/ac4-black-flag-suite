# N2-v1 — Naval Nemesis v2, read-only slice (boarding outcome + ship census + generated captains)

| | |
|---|---|
| **Frozen UTC** | `2026-12-21T19:33:00Z` |
| **Status** | PENDING (no run yet) |
| **Build** | CORE-V5-N2 `work/phase2/build-cache/AC4LivingCaribbean-CORE-V5-N2-b22eed82.asi`, sha256 `b22eed82e8291e1ee360f1222b73a64ddd72ea6947fba8c0390e37760e47108b` |
| **Checker** | `work/phase6/tools/check_n2.py` (exit 0 PASS, 1 FAIL, 2 PARTIAL) |
| **Install** | `D:\AC4-ALC\game` (exe sha256 `bc11ad79…5150`), only our .asi + .ini added to plugins |
| **Prior cards** | CORE-V3E 4/4 PASS cards and N1-v1 untouched |

## What this slice writes into the game

Nothing. One 6-byte detour at `0x012EE300` (sub_12EE300, the NavalOrderEvent builder; prologue `55 8B EC 83 EC 08`,
no relative operands) that reads `[this+0x0C]` ctx, `[this+0x10]` token, `[ctx+0xD0]` / `[ctx+0xD4]` hull handles,
then calls the original with the same arguments. A worker thread every 2 s calls World::GetCurrentWorld `0x0054D4D0`,
World::GetPlayer `0x0070E810`, World::GetWorldComponentByType `0x00718B20` (naval descriptor `[0x028B168C]`) and reads
the naval list (`mgr+0x3E8`, u16 `mgr+0x3EE`, stride 0xD0). Captains live only in the plugin (journal + overlay notice).
Byte reads of every address above: `work/phase6/tools/disasm.py` on the install exe, 2026-12-21.

## Ini (all default 0 / off in shipped ini)

`[Native] Enable=1 Menu=1 PadLB=1 NavalOutcome=1 NavalCensus=1 NavalSeed=7331 NavalRangeM=400 NavalReturnPct=50`

## Run D (needs krys at the controller)

1. Save backup + game-dir manifest pre. Launch borderless, direct exe, offline SP.
2. Sail out (the census needs the player at sea near AI ships; idle 60 s near any port is enough for H2/H3).
3. Board at least one ship and finish with Free, Seize or Sink. krys reports each one in chat; the run script logs
   `board <Token>` to actions.txt. Best: one frigate or man o' war (captain sighting), any outcome.
4. Exit from the menu; manifest post.

## Criteria (all from check_n2.py)

- H1 outcome_hook once, mode 1, bytes `55 8B EC 83 EC 08`.
- H2 ≥ 3 naval_census lines, none failed.
- H3 ≥ 1 census with ships > 0, bad < ships.
- H4 each reported boarding has a boarding_outcome, flag 1, with its token.
- H5 each outcome names two classed hulls, one of them class 7 (Jackdaw). Which slot is ours is measured here.
- H6 every captain fate line follows a sighting and an outcome of the same hull.
- H7 captains only on classes 4, 6, 8–16, inside range.
- H8 run ended by exit, no crash.

PASS = all. PARTIAL = H1–H3, H6–H8 pass and no boarding was reported. Never edit after results; publish v2 instead.
