# anim-action.md — the action state machine

**Question:** where does an entity's current action live, who sets it, and what vocabulary names the
contexts/evaluators — so a puppet can be driven by *actions* rather than by teleported transforms.

**Answer so far:** `ActionComponent` is a data class (`"::Data::Entity::ActionComponent"`,
`0x670D80`). The runtime is a small set of accessors around a component at `entity+0xE0` (ctor
`0x681720`). `GetCurrentAction` (`0x666C80`) and `GetCurrentEvaluator` (`0x666BB0`) are 1-line
accessors; `SetCurrentActionRatio` (`0x652640`) has **1339 callers** and is the engine's most-used
action API — i.e. per-frame ratio setting, not one-shot action changes.

## Key evidence (verbatim)

```c
// 0x00666C80 GetCurrentAction   part_00028.c:8500
undefined... FUN_00666c80(...)
  -> FUN_00666bb0();   // GetCurrentEvaluator
  -> FUN_00e10e50();

// 0x006625D0 SetTargetAction    part_00028.c:5285
  -> FUN_0065dcb0();   // the actual assign

// 0x00681720 ctor of the node at entity+0xE0   part_00029.c:10978
  -> FUN_0052e5e0();
  -> FUN_0055dc10();
```

Caller profile of `0x652640` (SetCurrentActionRatio) — a representative slice; **every one of these
is a per-frame anim/AI update**, which is why the count is 1339:

```
FUN_01ddda50, FUN_01d97090, FUN_01d8fe10, FUN_01d8dcb0, FUN_01d88370, FUN_01d0a510,
FUN_01b817d0, FUN_01b81490, FUN_019d1d10, FUN_019d1a60, FUN_0194fc90, FUN_01940070,
FUN_0193fd90, FUN_0193f9f0, FUN_0193f6a0, FUN_0193f1f0, FUN_0193ee30, FUN_0193ec20,
FUN_0193e820, FUN_0193e470, ...
```

String vocabulary for the action/context ids (all owned by two frame-graph nodes, `0x470B00` and
`0x5863D0` — these are *step names*, not action ids, but they pin the order of operations):

```
Engine::PreActionStep / Engine::PreActionWorldStep / Anim::ActionManagerUpdate      (0x470B00)
Ai::UpdatePreActionGather / Ai::ActionGatherComponents / Ai::UpdateCharacterActionSet
Anim::ActionUpdateEvents / Anim::UpdateActionBones / Anim::ActionPostUpdate          (0x5863D0)
ActionUpdateBeginAnimate / ActionUpdateDisplacement / ActionAdjustTime
UpdateActionWorldIsPausedBranch / Physic::UpdateAfterAnimUpdate / PhysicForRagdollUpdate
```

## Candidates

| # | Address | Name | File:line | Why | Conf |
|---|---|---|---|---|---|
| 1 | `0x006625D0` | FUN_006625d0 | part_00028.c:5285 | `SetTargetAction` — the one-shot "start this action" entry; callee `0x65DCB0` is the real assigner | 3 |
| 2 | `0x0065DCB0` | FUN_0065dcb0 | part_00028.c | Callee of `SetTargetAction` — writes the evaluator/action pair | 2 |
| 3 | `0x00666C80` | FUN_00666c80 | part_00028.c:8500 | `GetCurrentAction` — 2 calls, returns via `0x666BB0` | 3 |
| 4 | `0x00666BB0` | FUN_00666bb0 | part_00028.c:8447 | `GetCurrentEvaluator` — the layer/evaluator handle for the current action | 3 |
| 5 | `0x00E10E50` | FUN_00e10e50 | part_00099.c | Second callee of `GetCurrentAction` — action-state validity/evaluator check | 2 |
| 6 | `0x00652640` | FUN_00652640 | part_00027.c:7228 | `SetCurrentActionRatio` — **1339 callers**, the hottest action API; the normal way the engine advances an action | 3 |
| 7 | `0x006528B0` | FUN_006528b0 | part_00027.c:7367 | `SetTimeScale` — per-entity anim time scale; the cheap way to sync a puppet's playback | 3 |
| 8 | `0x00681720` | FUN_00681720 | part_00029.c:10978 | Ctor for the node at `entity+0xE0`; callees `0x52E5E0`, `0x55DC10` | 3 |
| 9 | `0x00670D80` | FUN_00670d80 | part_00028.c:16511 | `"::Data::Entity::ActionComponent"` — component class registration | 3 |
| 10 | `0x005863D0` | FUN_005863d0 | part_00017.c:19243 | The per-entity action/AI/anim/physics frame node (owns ~20 step-name strings) | 3 |
| 11 | `0x00470B00` | FUN_00470b00 | part_00005.c:12178 | `Engine::PreActionStep`/`PreActionWorldStep`/`Anim::ActionManagerUpdate` owner — outer frame step | 3 |
| 12 | `0x00666DC0` | FUN_00666dc0 | part_00028.c:8606 | 615 callers; immediate neighbour of `GetCurrentAction` — likely `SetCurrentAction`/evaluator set | 2 |
| 13 | `0x00650DF0` | FUN_00650df0 | part_00027.c:5740 | 1033 callers, 0 callees — leaf accessor in the action block | 1 |
| 14 | `0x00681570` | FUN_00681570 | part_00029.c:10875 | 998 callers, 1 callee — adjacent to the `+0xE0` ctor, likely the getter for that node | 2 |
| 15 | `0x0064D820` | FUN_0064d820 | part_00027.c:2514 | 449 callers, 2 callees in the action block | 1 |
| 16 | `0x0064D7D0` | FUN_0064d7d0 | part_00027.c:2498 | 400 callers, 3 callees; pairs with `0x64D820` | 1 |
| 17 | `0x00649FE0` | FUN_00649fe0 | part_00026.c:14644 | 799 callers, 1 callee; also a callee of the resource unloader `0x803E50` (anim resource release) | 2 |
| 18 | `0x0064A020` | FUN_0064a020 | part_00026.c:14668 | 476 callers; pairs with `0x649FE0` | 1 |
| 19 | `0x0066DC40`… — see note | — | — | the 0x66E–0x67F block is the action/evaluator type cluster; no strings, so enumerate by address | 0 |
| 20 | `0x006F5F70` | FUN_006f5f70 | part_00034.c:16731 | 1069 callers, 0 callees — leaf getter in the following anim block | 1 |
| 21 | `0x006F5FF0` | FUN_006f5ff0 | part_00034.c:16782 | 878 callers, 0 callees; pairs with `0x6F5F70` | 1 |
| 22 | `0x006BC3A0` | FUN_006bc3a0 | part_00031.c:18932 | 2714 callers, 3 callees — cross-cutting dispatcher adjacent to the anim block | 1 |
| 23 | `0x006FC9A0` | FUN_006fc9a0 | part_00035.c:4224 | 501 callers, 3 callees | 1 |
| 24 | `0x00702660` | FUN_00702660 | part_00035.c:8094 | 509 callers, 1 callee | 1 |
| 25 | `0x0070E810` | FUN_0070e810 | part_00035.c:18035 | 512 callers, 1 callee | 1 |
| 26 | `0x006C7ED0` | FUN_006c7ed0 | part_00032.c:7244 | 443 callers, 0 callees | 1 |
| 27 | `0x006C7EE0` | FUN_006c7ee0 | part_00032.c:7253 | 365 callers; pairs with `0x6C7ED0` | 1 |
| 28 | `0x006C80D0` | FUN_006c80d0 | part_00032.c:7399 | 375 callers; also binds `"Target Entity"` | 2 |
| 29 | `0x00663590` | FUN_00663590 | part_00028.c:5839 | `Ai::SpawningManagerUpdate` — action sets are assigned at spawn | 2 |
| 30 | `0x005883A0` | FUN_005883a0 | part_00017.c:19912 | `Ai::UpdateAfterPhysics` — post-physics action correction | 2 |
| 31 | `0x00588A10` | FUN_00588a10 | part_00017.c:20065 | `Ai::UpdatePreAI` — pre-AI gather where action sets are chosen | 2 |
| 32 | `0x006626C0` | FUN_006626c0 | part_00028.c:5327 | `Ai::UpdatePerceptionManager` — same file block as the action accessors; feeds action selection | 3 |

## Queries used

```powershell
gamedb sql -r . --json --sql "SELECT sd.name dst,sf.name src,count(*) c FROM edges e \
  JOIN symbols sd ON sd.id=e.dst_id JOIN symbols sf ON sf.id=e.src_id \
  WHERE sd.name IN ('FUN_006625d0','FUN_00666c80','FUN_00666bb0','FUN_00652640','FUN_006528b0','FUN_00681720') \
  GROUP BY e.dst_id,e.src_id ORDER BY sd.name,c DESC LIMIT 30"

gamedb sql -r . --json --sql "SELECT sd.name src,sd2.name dst FROM edges e \
  JOIN symbols sd ON sd.id=e.src_id JOIN symbols sd2 ON sd2.id=e.dst_id \
  WHERE sd.name IN ('FUN_00666c80','FUN_00666bb0','FUN_006625d0','FUN_00681720') LIMIT 25"
-- -> 0x6625D0 -> 0x65DCB0 ; 0x666C80 -> 0x666BB0, 0xE10E50 ; 0x681720 -> 0x52E5E0, 0x55DC10

gamedb sql -r . --json --sql "SELECT substr(s.text,1,58) t,f.name fn,f.start_line ln,p.path \
  FROM strings s JOIN functions f ON f.file_id=s.file_id AND s.line BETWEEN f.start_line AND f.end_line \
  JOIN files p ON p.id=s.file_id WHERE s.text LIKE '%Action%' AND f.start_line>1000 LIMIT 30"

gamedb sql -r . --json --sql "SELECT f.name,p.path,f.start_line FROM functions f JOIN files p ON p.id=f.file_id \
  WHERE f.name LIKE 'FUN_00a0%' AND f.start_line<100 LIMIT 8"   -- module boundary probe
```

## Notes / gaps

- The action *context id* vocabulary (e.g. `ActionContext_*`) **does not exist as strings** — the
  corpus's string table holds only 12,845 refs, concentrated in registration/debug sites. Context ids
  must be recovered from data (`::Data::Entity::ActionComponent`, `0x670D80` is the deserialiser to
  start from), not from string search.
- `entity+0xE0` node ctor `0x681720` is the only structural fact we have for that node; its vtable is
  reached through `0x681570` (998 callers).
