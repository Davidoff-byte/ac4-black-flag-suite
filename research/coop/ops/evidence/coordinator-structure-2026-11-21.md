# Gameplay coordinator — structure (2026-11-21)

Verified offline from `ops/tools/cidump.py`. Written because `GcL*` turned out to be **the** container for
coordinated gameplay objects: 118 classes hang off it, including `GcLShip`, `GcLNavalFort`,
`GcLDefend`, `GcLBoardingBattle`, every `GcLCollectable*`, `GcLChase`, `GcLBoardgame`. Forts are one
member of a family, not a special case.

---

## 1. The chain

```
GameplayCoordinatorComponent   classinfo 0x027AFEF0  size 0x80   base Component
  +0x60 ObjectPtr Coordinator        -> AbstractGameplayCoordinator
  +0x64 Enum      PersistenceMode    (GameplayCoordinatorPersistenceMode)

AbstractGameplayCoordinator    classinfo 0x0276FE08  size 0x220  base ManagedObject
  +0x60 ObjectPtr RuntimeLogic       -> AbstractGameplayCoordinatorLogic
  +0x64 ObjectPtr GameplayLogic      -> GcLAbstract        <- THE concrete gameplay object
  +0x68 Object    Settings           -> GameplayCoordinatorSettings
  +0xD0 Object    DoneOutput            } nine GameplayCoordinatorOutput
  +0xDC Object    CompletedOutput       } slots: done, completed, aborted,
  +0xE8 Object    AbortedOutput         } success, failure, started, paused,
  +0xF4 Object    SuccessOutput         } unpaused, hard-paused/unpaused
  +0x100 Object   FailureOutput
  +0x10C Object   StartedOutput
  +0x118 Object   PausedOutput
  +0x124 Object   UnpausedOutput
  +0x130 Object   HardPausedOutput
  +0x13C Object   HardUnpausedOutput
  +0x148 Object   UnicastListener    -> EventListener
  +0x158 Object   BroadcastListener  -> EventListener
  +0x168 Bool     LogEnabled
  +0x169 Bool     ForceStart

GcLAbstract                    classinfo 0x02786E28  size 0x60   base Statechart, 0 descriptors
```

So `entity+0x60[ ] GameplayCoordinatorComponent +0x60 -> Coordinator +0x64 -> GcL*` is the general
path from an entity to its coordinated gameplay object. `GcLShip` is the ship's; `GcLNavalFort` is the
fort's.

## 2. Two ways to reach a `GcL*` object

| route | how | used today |
|---|---|---|
| **direct** | `ShipGcLObj(entity)` → the ship's `GcL` pointer | the mod reads `GcLShip+0xD0` hull through this |
| **generic** | component → coordinator → `+0x64` | the engine's fort predicate `0x11D9380(entity, flag)` |

The mod's ship path is a shortcut of the generic one; both end at the same object.

## 3. The engine's fort predicate, restated with the structure

```
0x11D9380(entity, flag):
  sub_525590(entity, GameplayCoordinatorComponent, &arr)      // equal_range over entity+0x60/+0x66
  v9   = (comp + 0xC)->vtbl[3](comp + 0xC)
  fort = *(v9 + 0x64)                                         // = Coordinator->GameplayLogic
  sub_11C15B0(fort)                                           // is that GcL object a fort?
```
`fort = *(v9+0x64)` **is** `GameplayLogic`. That is the whole predicate.

## 4. Why the live census found no fort, and what is still open

Measured 2026-11-20/21: 94 `GameplayCoordinatorComponent` instances among 4,096 entities, and the
predicate returned null for every one. So none of those 94 coordinators bound a `GcLNavalFort`.

Open, and the subject of `gameplay-coordinator-2026-11-21.md`:
- who writes `Coordinator+0x64` (`GameplayLogic`), and when — construction, archetype, or stream-in;
- which entity carries the coordinator for a fort (the fort's own entity, or a region/actor entity);
- what triggers instantiation of a `GcLNavalFort` (the clone ctor is reached only via vtable slot 3);
- whether a fort is absent simply because its region is not streamed at the census point.

## 5. Why this matters beyond forts

If the coordinator is the generic binding, then **every** coordinated object (ships included) can be
enumerated the same way: walk entities → coordinator → `GameplayLogic` → class. That is a single
enumeration mechanism for ships, forts, collectables, defences and boarding battles, and it is more
robust than the per-class shortcuts the mod currently uses.

It also means the class of a coordinated object is readable **without** `GetComponentByType`'s
descriptor-id test — which the static pass showed degenerates (every descriptor ships `(32767,32767)` at
`+0x2C/+0x2E`), so classification by that pair is never safe.
