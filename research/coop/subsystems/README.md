# Engine subsystems - AC4 Black Flag SP (`AC4BFSP.exe`)

One file per subsystem, each written to be handed to a fresh agent as a self-contained brief.
Start at [`README.md`](README.md) (this file); pick a row; give that one file to one agent.

**Binary:** `D:\SteamLibrary\steamapps\common\Assassin's Creed IV Black Flag\AC4BFSP.exe`
`45,056,040` bytes | sha256 `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150` | PE32 x86 | image base `0x400000` | no ASLR | `.text` 27,494,912 B | 135,109 functions.

## The list

| # | file | subsystem | vtable records | distinct classes | slots | named fns | share | state |
|---:|---|---|---:|---:|---:|---:|---:|---|
| 01 | [`01-action-anim.md`](01-action-anim.md) | Action / Anim | 180 | 180 | 19830 | 2884 | 12.6% | co-op critical - open crash |
| 02 | [`02-ui-hud.md`](02-ui-hud.md) | UI / HUD | 138 | 138 | 7422 | 1167 | 4.7% | unstudied - no co-op dependency found |
| 03 | [`03-mission-domino.md`](03-mission-domino.md) | Mission / Domino | 89 | 89 | 4672 | 783 | 3.0% | studied - feasibility only, not implemented |
| 04 | [`04-gameplay-fsm.md`](04-gameplay-fsm.md) | Gameplay / FSM | 89 | 17 | 10407 | 877 | 6.6% | partly studied - the puppet is driven through it |
| 05 | [`05-ai-navigation.md`](05-ai-navigation.md) | AI / Navigation | 55 | 55 | 5097 | 830 | 3.2% | studied - targeting and perception dossiers exist |
| 06 | [`06-animation-skeleton.md`](06-animation-skeleton.md) | Animation / Skeleton | 52 | 52 | 2673 | 463 | 1.7% | deliberately untouched - action replication is the chosen route |
| 07 | [`07-naval.md`](07-naval.md) | Naval | 47 | 47 | 3983 | 569 | 2.5% | RE only - no implementation |
| 08 | [`08-graphics-render.md`](08-graphics-render.md) | Graphics / Render | 29 | 29 | 1216 | 235 | 0.8% | touched at exactly one setter |
| 09 | [`09-world.md`](09-world.md) | World | 26 | 26 | 802 | 181 | 0.5% | partly studied - relevance filtering |
| 10 | [`10-ship.md`](10-ship.md) | Ship | 25 | 25 | 1769 | 242 | 1.1% | RE only - no implementation |
| 11 | [`11-audio.md`](11-audio.md) | Audio | 24 | 24 | 1026 | 101 | 0.7% | unstudied - no co-op dependency found |
| 12 | [`12-crowd.md`](12-crowd.md) | Crowd | 17 | 17 | 1560 | 318 | 1.0% | closed - NPC sync was descoped |
| 13 | [`13-entity.md`](13-entity.md) | Entity | 15 | 15 | 1325 | 211 | 0.8% | co-op critical - spawn and identity |
| 14 | [`14-behavior-ai.md`](14-behavior-ai.md) | Behavior / AI | 15 | 15 | 863 | 137 | 0.5% | unstudied |
| 15 | [`15-fx-particles.md`](15-fx-particles.md) | FX / Particles | 14 | 14 | 635 | 112 | 0.4% | unstudied - no co-op dependency found |
| 16 | [`16-human.md`](16-human.md) | Human | 14 | 14 | 905 | 125 | 0.6% | co-op critical - the ghost driver writes these fields |
| 17 | [`17-physics-collision.md`](17-physics-collision.md) | Physics / Collision | 9 | 9 | 447 | 80 | 0.3% | partly studied - the controller is explicitly disabled |
| 18 | [`18-character.md`](18-character.md) | Character | 9 | 9 | 2078 | 285 | 1.3% | partly studied - controller lifecycle only |
| 19 | [`19-net-mp.md`](19-net-mp.md) | Net / MP | 8 | 8 | 360 | 53 | 0.2% | vestigial in the SP exe - design oracle only |
| 20 | [`20-forge-streaming.md`](20-forge-streaming.md) | Forge / Streaming | 5 | 5 | 278 | 41 | 0.2% | tooling only - never on the co-op critical path |
| 21 | [`21-component.md`](21-component.md) | Component | 1 | 1 | 54 | 13 | 0.0% | effectively empty - an artifact of the classifier |
| 22 | [`22-other.md`](22-other.md) | Other (residue) | 1519 | 1483 | 89922 | 15559 | 57.2% | NOT a subsystem - 57% of all classified slots |

Totals: **2380 vtable records | 2272 distinct class names
| 157324 slots | 25266 named functions**.

## What these numbers mean - read before using them

- The split is the project's own: `tools/classify_subsystems.py` over `logs/ai/vt_class_map.txt`
  (3,246 lines -> 2,380 named records, 866 `name=?` skipped). Rules are **name-prefix, first-match-wins**,
  so the bucket a class lands in is an accident of its spelling, not of its role.
- `CODE-MAP.md` lists **21** rows; the script returns **22**. The extra one is `Component` (one class), which the
  table folds into Other. Both facts are recorded here rather than silently reconciled.
- "2,380 named classes" is 2,380 **records**, not names: **2,272 distinct**. `Gameplay/FSM` is the extreme case -
  89 records, 17 names, because `StatechartState` alone owns 65 vtables.
- **A name here is not knowledge.** Every one of the 25,266 named functions is `ClassName::vfunc_<slot>`: it says
  which class's vtable contains the function, not what it does. **0** functions have a human-meaningful name.
- **10,966** of 36,232 catalogued function addresses have no name at all.
- **1,821** of 4,201 vtables have no class name, so they are absent from every bucket here. The taxonomy
  covers 2,380 of 4,201 vtable records (56.7%); the remaining 1,821 are anonymous and unbucketed.
- **`22-other.md` is 57% of all classified slots.** It is not a subsystem and must be split before it is assigned.

## Which file for which job

| job | files |
|---|---|
| the open combat/target crash | `01-action-anim.md` (+ `04-gameplay-fsm.md` for the context gate) |
| the puppet's animation and movement intention | `16-human.md` (+ `18-character.md`, `17-physics-collision.md`) |
| spawn and object identity | `13-entity.md` (+ `20-forge-streaming.md`) |
| ship co-op | `10-ship.md` + `07-naval.md` |
| NPC / crowd sync (currently closed) | `12-crowd.md` + `05-ai-navigation.md` |
| netcode and replication design | `19-net-mp.md` |
| splitting the residue | `22-other.md` |

## Contract for whoever picks one up

Each file ends with the same eight rules and the tooling. The short version: **no inference, the binary is the
ground truth, do not touch the forge or the game directory, do not launch the game, record every rename with its
evidence, and stop at the bucket boundary.**

Two hard prerequisites, true as of this writing:

1. **There is no `.i64`/`.idb` in this repo** and `idb_list` is empty. The first task of any subsystem is to open
   the exe and create the database you will rename in. Every rename that lives only in a discarded DB is lost work.
2. **The game directory still holds a process that cannot be terminated** (PID 24532 at the time of writing,
   holding an exclusive lock on `AC4Coop_build.log`). A reboot clears it. Do not diagnose co-op behaviour on a
   machine in that state.

## Provenance

- Generated by `subsystems/_generate.py` from `subsystems/_data.json`.
- `_data.json` was produced by re-running the logic of `tools/classify_subsystems.py` over
  `logs/ai/vt_class_map.txt` and joining `RE-AC4/symbols/functions_v2.jsonl` and `classes_v2.jsonl`.
- Re-run: `uv run --no-project python subsystems/_generate.py`. Never hand-edit a number in these files.
