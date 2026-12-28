# Entity

`bucket: Entity` | `status: co-op critical - spawn and identity`

| metric | value |
|---|---:|
| vtable records | 15 |
| distinct class names | 15 |
| vtable slots | 1325 (0.8% of all classified slots) |
| named functions | 211 of 25,266 |
| duplicate-name records | 0 |

## What it is

`Entity`, `EntityGroup`, `EntitySpawnedActor`, `EntitySpecification` (`CODE-MAP.md:22`).

## Co-op relevance (verified only)

- Spawn path proven live: `World::GetPlayer` -> `EntityBuilder::BuildEntityWithSelector` (vtable slot 17) -> `World::AddEntity`.
- `GetUnusedPadID` (RVA `0x344CF0`, hook #9) must be detoured for the puppet to spawn.
- Object identity: the engine registry resolver and `GetObjectID` (`0x9F0B50`, returns 64-bit in EDX:EAX) back the `[Coop] IdResolver` path.

## Ground truth

| address | what | source |
|---|---|---|
| `VA 0x0070E810` | World::GetPlayer (RVA 0x30E810) | phase0_log.txt / AC4-CAPABILITY-MATRIX.md:51 |
| `VA 0x005FAC00` | EntityBuilder::BuildEntityWithSelector (RVA 0x1FAC00) | AC4-CAPABILITY-MATRIX.md:51 |
| `VA 0x0070E860` | World::AddEntity (RVA 0x30E860) | AC4-CAPABILITY-MATRIX.md:51 |
| `0x00744CF0` | PlayerPadManager::GetUnusedPadID | HOOK-TABLE.md:18 |
| `0x009F0B50` | GetObjectID | STATUS.md:39-40 |

## Largest classes in this bucket

| class | slots | vtable |
|---|---:|---|
| `EntityInShipFireRangeCondition` | 415 | `0x27235a0` |
| `EntityInPieSliceCondition` | 312 | `0x26ec970` |
| `EntityAIProcess` | 107 | `0x1e65540` |
| `EntityGroup` | 83 | `0x1e4a128` |
| `EntityPositionComponent` | 79 | `0x1e5c618` |
| `EntityAttributesComponent` | 77 | `0x1e55800` |
| `EntityLabelComponent` | 58 | `0x1e6de30` |
| `EntityActor` | 35 | `0x1e65bf8` |
| `EntitySpawnedActor` | 35 | `0x1e52df8` |
| `Entity` | 34 | `0x1e4ce90` |

## Open questions

- The spawn route always builds a player-shaped clone because it is fed the player's own cached selector.
- Whether a specific `.EntityBuilder` id can be pushed through that selector at runtime is UNPROVEN.

## Sources in this repo

- `RE-AC4/00-targets/entity-identity.md`
- `RE-AC4/40-entity/objectid-anatomy.md`
- `RE-AC4/40-entity/resolver-signatures.md`
- `RE-AC4/10-core/ground-truth-register.md`
- `RE-AC4/10-core/address-unit-audit.md`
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
