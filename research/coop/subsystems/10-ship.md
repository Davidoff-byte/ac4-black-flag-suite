# Ship

`bucket: Ship` | `status: RE only - no implementation`

| metric | value |
|---|---:|
| vtable records | 25 |
| distinct class names | 25 |
| vtable slots | 1769 (1.1% of all classified slots) |
| named functions | 242 of 25,266 |
| duplicate-name records | 0 |

## What it is

`ShipAI`, `ShipPhysicComponent`, `ShipCannonBank`, `ShipHealthData`, `ShipProjectile` (`CODE-MAP.md:19`).

## Co-op relevance (verified only)

- Ship is resolved from the local Human via `m_IsOnShipEntity`; the planned passenger mode needs no new wire fields.
- Largest classes: `ShipQueryOperator` (465 slots), `ShipConflictLoopCondition` (225), `ShipPhysicComponent` (128).

## Ground truth

| address | what | source |
|---|---|---|
| `0x01E4A128` | ship entity vtable fingerprint | STATUS.md:48 |

## Largest classes in this bucket

| class | slots | vtable |
|---|---:|---|
| `ShipQueryOperator` | 465 | `0x272a610` |
| `ShipConflictLoopCondition` | 225 | `0x26a45f8` |
| `ShipPhysicComponent` | 128 | `0x272d378` |
| `ShipPhysicSettings` | 110 | `0x26d66b0` |
| `ShipSuperFourArchetype` | 102 | `0x26b5bd4` |
| `ShipBoardingEvent` | 93 | `0x26d3508` |
| `ShipDeathCondition` | 83 | `0x271f2c8` |
| `ShipCannonBankComponent` | 81 | `0x271cb60` |
| `ShipDamageCondition` | 71 | `0x26b8ae8` |
| `ShipUpgradeManager` | 49 | `0x271d008` |

## Open questions

- Confirm the `__thiscall` convention on `FUN_00fb3220` before touching ship HP.

## Sources in this repo

- `SHIP-RE.md`
- `SHIP-SYNC-RESEARCH.md`
## How to work this subsystem

1. Open the IDB and confirm the binary identity (size `45,056,040`, sha256 `bc11ad7924e1eca7363ee86aa3332c05386d0a05896c0b7370131daee9ab5150`, image base `0x400000`, x86).
2. Start from the largest tables in `classes_v2.jsonl` for this bucket (listed above) - each vtable gives you
   `slots` real function addresses for free, which is the cheapest way into a subsystem.
3. For each function: decompile, describe what it touches, then decide the name. Prefer names built from the
   engine's own vocabulary (class + verb) over invented terms.
4. Cross-check every name against a second artefact. One source is a hypothesis; two agreeing sources is a name.
5. Write findings to this file as you go, not at the end.

## Rules for the agent working this file

1. **No inference.** Every name you apply needs an evidence line: a decompiled body you read, a caller, a
   string it references, or a vtable registration that names it. A plausible guess is forbidden. If you cannot
   justify a name, write `Unk_<addr>_<observation>` instead and say what you saw.
2. **The binary is the ground truth, this file is only the map.** Re-verify every address. Docs in this repo
   have been wrong before (an RVA off by `0x2000000`, a hook VA that appeared nowhere in source).
3. **Do not guess an address you cannot resolve by pattern.** If a function moves, resolve it by signature and
   record the pattern alongside the name.
4. **Do not write to the forge, the exe, or the game directory.** Naming is read-only work on an IDB.
5. **Do not launch or drive the game.** Ask first, every time.
6. **Do not touch the co-op plugin's hook table** unless this file's task says so. `HOOK-TABLE.md` is the list
   of live patches; changing it invalidates every result recorded so far.
7. **Record what you rename** in the `Named so far` table at the bottom of this file, with the evidence.
   A rename that lives only in an IDB is lost the moment the DB is rebuilt.
8. **Stop at the boundary.** If the work needs another bucket, say so and stop; do not sprawl.

## Tooling

- IDA Pro 9.3 through the `ida` MCP server (headless idalib). There is **no `.i64` in this repo yet** - open the
  binary first and keep the database:
  `idb_open(input_path="<EXE>")` returns a session id; every later call needs `database=<session_id>`.
  `decompile(addr="0x...")`, `disasm`, `xrefs_to`, `list_funcs`, `lookup_funcs`, `rename`, `set_comments`.
- Symbol corpus (read-only, derived, not authoritative): `RE-AC4/symbols/functions_v2.jsonl` (36,232 addresses,
  25,266 with a name - all of the form `Class::vfunc_N`), `classes_v2.jsonl` (4,201 vtables, 2,380 with a class),
  and `logs/ai/vt_class_map.txt` (3,246 lines).
- Definitions: `HOOK-TABLE.md` (16 live patch points), `CODE-MAP.md` (subsystem table), `STATUS.md`.

## Named so far

| VA | name applied | evidence | date |
|---|---|---|---|
| - | _none yet_ | - | - |
