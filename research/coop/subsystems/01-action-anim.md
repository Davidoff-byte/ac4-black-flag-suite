# Action / Anim

`bucket: Action/Anim` | `status: co-op critical - open crash`

| metric | value |
|---|---:|
| vtable records | 180 |
| distinct class names | 180 |
| vtable slots | 19830 (12.6% of all classified slots) |
| named functions | 2884 of 25,266 |
| duplicate-name records | 0 |

## What it is

The `Action*` runtime ops: statechart actions, AI actions, weather/conflict/mission actions (`CODE-MAP.md:10`).

## Co-op relevance (verified only)

- **Bucket membership of the co-op hook sites is UNKNOWN.** `sub_679220`, `sub_679750` and `sub_681980` are `sub_` functions and appear in no bucket. This file is the most likely home - confirm by decompiling before treating it as established.
- The co-op patch sites on the action lane: `sub_679220` (state gate) and the six guarded target dereferences (`HOOK-TABLE.md:10-16`).
- Six guarded dereferences of `[node+0x114]` / `[node+0x118]` - two target pointers on an action node - at `0x6797D6`, `0x6797E4`, `0x681AE7`, `0x681B61`, `0x681B23`, `0x681B49` (`HOOK-TABLE.md:10-15`).
- The plugin replicates remote player actions by calling `SetTargetAction(alias, 0, 0, channel, layer)` on the puppet's `CharacterActionSet` (`ref/AC4Coop/src/phase1.cpp:1367`).
- Known gap (reported by the co-op agent, NOT yet verified against the binary): a destroyed target can leave `+0x114` non-null with a poisoned vtable (`0xFFFFFFFF`), which the current null-only guards do not catch. Verifying that is this file's first task.

## Ground truth

| address | what | source |
|---|---|---|
| `0x00679220` | state gate detoured by action_guard.cpp | HOOK-TABLE.md:16 |
| `0x00679750` | host of deref sites #1-#2 | offline oracle, subagent report |
| `0x00681980` | host of deref sites #3-#6 | offline oracle, subagent report |
| `node+0x114` | action target pointer (slot 1) | deref_guard.cpp expected patterns |
| `node+0x118` | action target pointer (slot 2) | deref_guard.cpp expected patterns |

## Largest classes in this bucket

| class | slots | vtable |
|---|---:|---|
| `ActionExitReplay` | 1301 | `0x26aaeb0` |
| `ActionTriggerFocus` | 1202 | `0x26fb880` |
| `ActionSpawnDebugEvent` | 1121 | `0x26f2630` |
| `ActionChangeBigScreensLibrary` | 969 | `0x26b4138` |
| `ActionUIMemoryContext` | 927 | `0x26a10e8` |
| `ActionTriggerLightning` | 853 | `0x26c5f78` |
| `ActionEnableCommunityChallenges` | 849 | `0x26d2938` |
| `ActionSetPlayerCubicleInteractionMode` | 783 | `0x2723c88` |
| `ActionSetBeaufortLevel` | 765 | `0x26fe928` |
| `ActionShowMissionCompleteAFS` | 709 | `0x2682580` |

## Open questions

- Who frees the target, and what writes 0xFFFFFFFF into its vtable?
- Is `+0x114` a raw pointer, a Handle, or a SmartPtr? A handle would make liveness checkable without a vtable read.
- What is the earliest safe point to validate liveness - at apply time, or at the engine's own action enter?
- Name `sub_679750`, `sub_681980`, `sub_679220` themselves. None of the three is in the 25,266-name corpus.

## Sources in this repo

- `RE-AC4/00-targets/anim-action.md`
- `RE-AC4/00-targets/hot-functions.md`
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
