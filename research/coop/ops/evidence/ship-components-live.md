# A live ship's component list, named (2026-11-08, at sea)

Build `a3e84b06`, `[Coop] ShipDump=1`, host mode. `[ShipSync] ship list count=8 captured=7 withObjId=7`
and **105,208** `[ShipDump]` lines across 5,585 ship snapshots. 23 distinct component class ids; every one
resolved with `tools/crc_names.py` against the pinned image except one.

| CRC | class | note |
|---|---|---|
| 2036133539 | `ShipPhysicComponent` | the only id with a known *runtime* consumer (`sub_1229DD0`) |
| **91423769** | **`WatercraftAttributes`** | **prime hull-HP candidate — an attributes object on the ship itself** |
| 3118473014 | `WatercraftElement` | per-element data |
| 1804543191 | `SailManager` | |
| 3780995325 | `NavalTargetingComponent` | |
| 1364444245 | `VisualTargetingComponent` | the same class C20/C-§4 argued about |
| 2357895581 | `AnimComponent` | |
| 870870259 | `AIComponent` | |
| 3893575776 | `SoundComponent` | |
| 3669238175 | `SoundBankEntityComponent` | |
| 715225515 | `EventListenerComponent` | |
| 2918307302 | `TriggerComponent` | |
| 3683139299 | `TriggerEventSenderComponent` | |
| 1303865978 | `POIComponent` | |
| 476739111 | `DynamicActionBlockPusher` | |
| 1139133171 | `BulkFishAvoidanceComponent` | |
| 2299661283 | `CustomNavigationComponent` | |
| 3374079800 | `MovingNavMeshComponent` | |
| 3417066870 | `NavMeshLinkingComponent` | |
| 2455389939 | `VisualBowSplashComponent` | |
| 3195084550 | `DominoComponent` | |
| 492202595 | `GameplayCoordinatorComponent` | appears twice on most ships |
| 3144731556 | *(no string hashes to it)* | unresolved; 600 occurrences — likely an engine-internal or template id |

## What this settles and what it opens

- **No component is named `ShipHealth*`**, which matches the static result: hull HP is not a component of its
  own. The candidates are `WatercraftAttributes` (attributes = the natural home for max/current hull values)
  and `ShipPhysicComponent` (physics, where the disproved `+0x84` lives).
- The 8-ship list and per-ship component sets are stable across snapshots, so the ship entity is a normal
  entity with a component array at `+0x60` / count at `+0x66` — the same access the guard lane uses.
- Unresolved id `3144731556` is worth one lookup on a different build; it may be a class whose name string is
  built at runtime.

## Next probe (needs the game at sea, ~2 minutes)

1. Dump each ship component's **instance pointer + vtable** (extend `[ShipDump]`), not just the id.
2. Take a float snapshot of `WatercraftAttributes` before and after one cannonball hits that ship.
3. The field that steps down is the hull HP; confirm by reading it again at the sink threshold and comparing
   against `DamageLevelThresholdTemplate` (property id 1235051677) if that template is reachable.

This replaces the disproved `*(ship+0x5C)+0x84` with a measured field instead of another guess.
