# Other (residue)

`bucket: Other` | `status: NOT a subsystem - 57% of all classified slots`

| metric | value |
|---|---:|
| vtable records | 1519 |
| distinct class names | 1483 |
| vtable slots | 89922 (57.2% of all classified slots) |
| named functions | 15559 of 25,266 |
| duplicate-name records | 36 |

## What it is

Everything the name-prefix classifier did not claim. It is the engine's real majority, not a bucket.

## Co-op relevance (verified only)

- Do not hand this file to an agent as a task. Split it first (see the measured sub-clusters below).
- It contains the engine's root taxonomy (`GcL*`, `CL*`, `IPM*`, `ICSrv*`, `AO*`, `OLAbstract`), the Operator/Clip/Settings/Params vocabulary that the script graph is built from, and whole families the classifier has no rule for: `Crowd*`, `Nav*`, `Quest*`, `Contract*`, `Acting*`, `Camera*`, `Save*`, `Stat*`.

## Ground truth

| address | what | source |
|---|---|---|
| - | _none recorded_ | - |

## Largest classes in this bucket

| class | slots | vtable |
|---|---:|---|
| `FleetMetagameFireComponent` | 1401 | `0x2687f90` |
| `GcLAbstract` | 1318 | `0x1e4c510` |
| `ActivityPauseCoordinator` | 1295 | `0x26bddf0` |
| `GcLGMActionMercenary` | 1117 | `0x26babc0` |
| `CameraTipComponent` | 932 | `0x26a4a50` |
| `ActivityHarpooningAmbiance` | 890 | `0x26df8d8` |
| `ICannonFirePattern` | 875 | `0x2681700` |
| `EagleVisionOperator` | 713 | `0x2702418` |
| `ActivityThrow` | 687 | `0x27272d8` |
| `AccomplishmentAdditionalDataCounterMonitor` | 662 | `0x2687110` |

## Open questions

- Re-bucket this using a rule set that keys on the engine's own base classes, not on English prefixes.

## Measured sub-clusters (alternate rule set)

These numbers come from a **different** rule set applied to `classes_v2.jsonl` (19 buckets, first-match-wins,
case-insensitive substring). They are order-sensitive and over-capture (`*Stat*` pulls in `StateCondition`,
`*Online*` pulls in `PointOnLines`). Use them to split this file into real work items - not as taxonomy.

| cluster | classes | slots | rule |
|---|---:|---:|---|
| AI | 110 | 19155 | `AI*`, `*AIReaction*`, `*Behavior*`, `*Statechart*`, `*Goal*`, `*Target*` |
| Combat | 42 | 3351 | `Fight*`, `Combat*`, `Weapon*`, `*Attack*`, `*Hit*`, `*Damage*`, `*Projectile*` |
| Naval/Ship | 132 | 13132 | `*Ship*`, `Naval*`, `*Cannon*`, `*Sail*`, `*Boat*`, `*Water*` |
| Animation | 57 | 2837 | `Anim*`, `*Motion*`, `*Blend*`, `*Pose*`, `Skeleton*`, `*Bone*`, `*Physique*` |
| Entity/Object | 206 | 19061 | `Entity*`, `ManagedObject*`, `*Component*`, `*Handle*`, `*Descriptor*` |
| World/Streaming | 63 | 2650 | `World*`, `*Stream*`, `*Cell*`, `*Zone*`, `*LOD*`, `*Cluster*` |
| Mission/Gameplay | 122 | 14285 | `Mission*`, `*Objective*`, `*Activity*`, `*Trigger*`, `*Challenge*` |
| Input | 5 | 319 | `Input*`, `*Pad*`, `*Keyboard*`, `*Mouse*`, `*Controller*` |
| Camera | 20 | 899 | `Camera*`, `*View*`, `*Frustum*` |
| Render/Graphics | 108 | 3683 | `Render*`, `*Mesh*`, `*Texture*`, `*Material*`, `*Shader*`, `*FX*`, `*Light*` |
| UI | 131 | 7183 | `UI*`, `*Hud*`, `*Menu*`, `*Widget*`, `*MiniMap*`, `*Overlay*`, `*Screen*` |
| Audio | 35 | 1806 | `Sound*`, `*Audio*`, `*Speech*`, `*Music*` |
| Net/MP | 6 | 202 | `Net*`, `*Online*`, `*Session*`, `*Replication*`, `*Peer*`, `*Lobby*` |
| Save/Profile | 26 | 1916 | `Save*`, `*Profile*`, `*Achievement*`, `*Stat*` |
| Physics | 12 | 341 | `Phys*`, `*Collision*`, `*Rigid*`, `*Constraint*`, `*Ragdoll*` |
| Scripting/Events | 360 | 28639 | `*Event*`, `*Action*`, `*Script*`, `*Condition*` |
| Meta/Fleet | 13 | 667 | `Fleet*`, `*Meta*`, `*Economy*`, `*Shop*`, `*Upgrade*` |
| Debug | 3 | 85 | `Debug*`, `*Dev*`, `*Test*` |

Left after all 19 buckets: **821 class names / 852 records / 37,113 slots** with no match at all.

## Sources in this repo

- _none_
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
