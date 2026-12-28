# Property-level reflection: every class field, named offline (2026-11-16)

**Tool:** `ops/tools/cidump.py` — dumps a class's reflected property descriptors with the engine's own
names, reading `AC4BFSP.exe` and the AC4Tweaker `Hashes.hl` dictionary. No IDA, no game running.

```
py -3.14 ops/tools/cidump.py GcLShip
py -3.14 ops/tools/cidump.py GcLShip --grep 'Sail|Health' --static
py -3.14 ops/tools/cidump.py 0x028C14F8
```

**Layout** (from the bundle's `scripts/cidump.py`, re-verified against this project's class map):

```
class-info  +0x00 descriptor table ptr   +0x0C name ptr   +0x10 base class id
            +0x18 object size            +0x2C = 0x7FFF7FFF marker
            +0x54 u16 descriptor count
descriptor  0x20 bytes:  +0x00 flags (0x02000000 = static)
                         +0x04 crc32(property name)
                         +0x08 element/class id (0 if none)
                         +0x0C type word: class=(t>>16)&0x3F, element=(t>>23)&0x3F
                         +0x10 offset, packed >>18
```

---

## 1. The validation that matters

The mod's hull sync writes `GcLShip+0xD0` (current) and `+0xB4` (max). Those offsets were derived here by
reverse engineering, over several sessions, and recorded as `[VERIFIED]` from decompiled bodies.

The reflection table, independently:

```
GcLShip  classinfo 0x028F0C38  size 0xB70  base GcLShipAbstract  ndesc 82
   49 - +0xB4   Float   MaxHullHealth              [867CF1AB]
   51 - +0xD0   Float   HullHealth                 [6735BD5B]
   55 - +0xD4   Float   HealthRegenerationStateThreshold
   56 - +0xD8   Enum    HealthState                cls=GcLShip::HealthState
   50 - +0x3A3  Bool    HealthInitialized
```

Same offsets, same meaning, from a completely different source. That is the strongest confirmation this
project has ever had for those two numbers, and it is the standard the rest of the offsets should now meet.

## 2. What the ship actually exposes (GcLShip, 82 descriptors)

Selected, all `[VERIFIED]` by reflection:

| offset | type | name |
|---|---|---|
| `+0x9C` | Enum `ShipAIArchetype` | **`ShipArchetype`** — the field this project decoded by hand as `(f>>9)&0x3F` |
| `+0xCC` | Enum `SailState` | **`SailState`** — the sail sync target |
| `+0xD0` / `+0xB4` | Float | `HullHealth` / `MaxHullHealth` |
| `+0xD8` | Enum `GcLShip::HealthState` | `HealthState` |
| `+0x39A` | Bool | `CaptainAtWheel` |
| `+0x398` / `+0x399` | Bool | `IsPlayerShip` / `IsPlayerDrivable` |
| `+0x39E` / `+0x3AB` | Bool | `IsPlayerSoloBoarding` / `IsAbortBoardingAllowed` |
| `+0x13C` | U32 | `BoardingDecisionMenuMask` |
| `+0x154` | SmallArray<ObjectPtr> `WatercraftSail` | `RegisteredWatercraftSail` |
| `+0xAC` | SmallArray<ObjectPtr> `WatercraftBoostSail` | `RegisteredWatercraftBoostSail` |
| `+0x3B5` | Bool | `DisplayHealthBar` |

`WatercraftAttributes` (size 0xC4, **all 17 descriptors static**) points at the sub-objects:
`HealthOverride → ShipHealthData`, `DetectionSettings → ShipAIDetectionSettings`,
`AISettings → ShipAISettings`, `DamageLevelThresholds`, `ShipCollisionData`,
`CannonSwivelData → WatercraftCannonsAndSwivelsData`, `NavalCameraSettings`, `FactionSelector`,
`ShipGameplayRole`, `ShipPower`.

## 3. The two blockers this opens

**Boarding** — `BoardingCondition` has exactly **one** field:

```
BoardingCondition  size 0x3C  base AICondition  ndesc 1
    0 S +0x2C  Enum  DesiredBoardingState   cls=BoardingCondition::BoardingState
```

So the predicate is a single enum, not a hidden graph. That is the thing `boarding-trigger.md` could not
name for weeks, and it is directly settable — subject to §5.

**Stealth** — `PerceptionHandler` (size 0xB8, base `Statechart`):

```
    0 S +0x74  BaseObject          PerceptionPresetSelector
    1 - +0x5C  Handle              ActivePerceptionValues    cls=PerceptionValues
    2 - +0x60  Handle              ActiveDetectionValues     cls=DetectionValues
    3 - +0x64  SmallArray<Handle>  PerceptionValuesOverrideStack
    4 - +0x6C  SmallArray<Handle>  DetectionValuesOverrideStack
```

The puppet having no perception registration is now a concrete, addressable gap: a `PerceptionHandler`
whose `ActivePerceptionValues`/`ActiveDetectionValues` are null would explain a body that is never
perceived. That is a hypothesis with a test, not a wall.

## 4. What this tool does NOT give you

Stated as hard limits, because the temptation to over-read a name is exactly this project's failure mode:

1. **Names are not behaviour.** The table says `HullHealth` lives at `+0xD0`. It does not say who writes
   it, when, on which thread, or whether writing it is safe — and we already know the *setter* faults on
   a duplicated `GcLShip` while a raw write works. Every behavioural claim still needs a decompiled body
   or a captured log line.
2. **No control flow, no managers, no tick order, no replication, no streaming.** The dictionary is a set
   of names. The remaining hard problems (netcode semantics, guard-shaped spawn, population) are exactly
   the ones a name dictionary cannot address.
3. **Static is not instance.** `WatercraftAttributes` is entirely static: those are type-level descriptors,
   not per-ship state. Writing one is a global change. Reading a static as if it were per-instance state
   is a silent, project-wide bug.
4. **Coverage is partial in a specific way.** Only classes with a vtable row in `class-info-map.tsv` can be
   dumped. `ShipHealthData` is referenced by a descriptor but has no row; enum classes (`SailState`) have
   no vtable at all. So "the tool cannot dump it" ≠ "it does not exist".
5. **The type word is approximate.** Several reference properties decode as `Reference<Bool>`; `Bool` is
   element index 0, i.e. *no element type recorded*. Do not treat element types as authoritative.
6. **crc32 collides** — see `ac4tweaker-bundle-2026-11-16.md` §3. For class ids the class-info name
   pointer wins.

## 5. The gate this enables (recommended)

Every offset the mod reads or writes can now be checked against the reflection table: does a property with
a plausible name exist at that offset in that class (or its bases)? That is a machine-checkable gate, and
it would have caught the `+0x660 |= 0x51` corruption immediately — the offset was inside no class at all.

Proposed: `ops/tools/offsettrace.py` — extract every `+0xNNN` literal per class from `phase1.cpp`, resolve
it through reflection, and fail the build on any offset with no named field. Not built yet.

## 6. Provenance

The layout and the dictionary come from `AC4Tweaker_RE.zip` (rdev-rna / BF-RW, 2026-11-16). `Hashes.hl` is
AC4Tweaker's data file and is **not** committed. The tool reads it from `D:\AC4-RE\ac4tweaker\hashes\`.
