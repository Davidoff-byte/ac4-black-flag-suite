# Roadmap: open up the engine, then sync the world on top of it (2026-11-22)

Aim: both players see the same guards in the same places doing the same things, with native animation, native hit
timing and counters you can time. Rules for every phase: new behaviour behind an ini flag defaulting to 0; a PASS/FAIL
check written before building; static first, live runs only for what static cannot answer; one decider, the engine plays
the moves, the defending player decides their own counters.

Design: `ops/evidence/guard-ai/brain-design-2026-11-22.md`. Owner's plan of 2026-11-22, amended below.

## Where things stand (verified today)
- Guard copies on the guest keep a running Ground state machine (R1 part 1).
- Enter fight works on behaviour-disabled copies once CanEnterFight (slot 75) runs before DoEnterFight (slot 76):
  node 107 is a Can→Do token (`sub_1D02DF0` pushes it at `0x1D02E2C`, slot 76 consumes it). 2 of 2 copies, plus the AI-on
  control (`ref/AC4Coop-sail/docs/evidence/ground-tick-r1-2026-11-22.md` part 3). The "behaviour must be on" branch is
  no longer indicated.
- Open: an attack (state 173) has not been observed after PerformCombo on either side; it is not yet known what the
  active-path reader shows during a fight.
- Property-level reflection already works offline (`ops/tools/cidump.py`, `ops/evidence/reflection-dump-2026-11-16.md`):
  class-info → descriptor table (crc32 name, type, offset). It matched the hand-found hull offsets independently.

## Viability: reflection and "change the data"
- **Runtime reflection bridge: viable, low risk.** The table layout is decoded and validated. In-process it is the
  same reads `cidump.py` does on the file: class-info from the object's vtable (class map), then descriptor lookup by
  crc32(name). Limits: it names reflected fields only; scratch blocks such as the 0xA80 Ground helper have no vtable
  and no descriptors, so receipts stay necessary there.
- **Changing loaded data in memory (decision trees, patrol paths, spawner and AI settings): viable** where the
  data is a reflected object. Precedent: the ship detection settings are plain data fields (`ShipAIDetection`, cone /
  range / time floats). Caution from that work: a resolved settings block can be shared by many objects (a per-ship
  write retuned every ship), so every edit must check ownership first.
- **The Ground chart is not data.** Its transitions and conditions are generated C++ with constants compiled in
  (107 at `0x1D02E2C`, the 3.0 height gate in `sub_1CEDC90`). Changing it means hooks, not data.
- **Editing archives on disk: unproven and probably unnecessary.** Runtime edits of loaded objects get the same
  effect without repacking. Keep a read-only unpack/repack round trip as a later option.

## Phases
| # | phase | check (written before) | status |
|---|---|---|---|
| 3.1 | node 107 producer | name the function and condition with a VA | **done** (`sub_1D02DF0` / `sub_1CEDC90`) |
| 3.1b | what a fight looks like in the path reader | puppet path logged during a FightIntents fight | next |
| 3.2 | command on a copy vs a hostile target | state 173 within 2 s of slot 160 on ≥ 4 of 5 copies, AI-on control passes | needs Havana save or boarding |
| 1 | runtime reflection bridge (port `cidump.py` to C++) | 20 of 20 hand-verified offsets resolve identically | ready to start |
| 0 | `core/` library, incremental: new code there now, features move when touched | per moved feature: identical events on the solo replay rig (`peer9.py`), spine gate + signatures pass | start with entity access + own-update dispatcher + typed IHumanGround calls (enforces 75→76) |
| 2 | Lua + console over the pilot section | script CopyCmdTest = C++ CopyCmdTest log lines | after 0 and 1 |
| 3.3 | decision suppression at the ~11 choke points | pass-through count 0 at every hook for 5 min, commands still execute | after 3.2 |
| 3.4 | streaming around the second player | guards within 60 m of the non-local player alive 10 min, local player 300 m away | static trace now (removal queue `sub_5A8AC0`, `mgr+0x48`) |
| 4 | shared brain S0-S7 | per stage, design §5 | S0 (clock + tick-stamped lane) can start any time |
| 5 | data edits in memory via reflection; archive tooling only if needed | read-only round trip before any edit | after 4 shows where hooks are ugly |
| 6 | ships / forts / boarding, time of day, weather, notoriety, missions | per item | AC4BFMP.exe read in parallel |
| 7 | two-machine 30-min soak, interest management, packaging | 0 crashes, every stage check passes again | last |

Order: 3.1b now; 1 and 0 next (1 is small and makes 0 safer); 3.2 as soon as a Havana save exists; S0 in parallel.

## Needs the owner
A Havana save (or a boarding) for 3.2; counter timing in S3; the visual "same on both" check; two-machine runs.

## Biggest risks
Decision suppression may be incomplete (mission/script sources untraced); streaming may be hard-wired to one local
player; shared settings blocks make data edits global unless ownership is checked.
