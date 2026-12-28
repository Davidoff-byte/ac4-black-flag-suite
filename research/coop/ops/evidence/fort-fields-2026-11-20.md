# Fort object model — reflection dump (2026-11-20)

Verified offline from `ops/tools/cidump.py` against `AC4BFSP.exe` 1.08. This is the model the fort
sync has to be built on; **the damage path is still unfound** (`fort-damage-path-2026-11-20.md` was
blocked, `fort-damage-path-2-2026-11-20.md` is the re-targeted pass).

---

## The correction that matters

The first pass swept `GcLNavalTower+0xC0` for the health writer and found none. The reason is that the
**runtime towers are `GcLNavalTowerACGA`**, a *sibling* of `GcLNavalTower` (both derive from
`GcLAbstract` — base hash `0x7FE3107E` on both descriptors), and the runtime class keeps health at a
different offset.

```
GcLNavalTower      desc 0x029A7C00  vt 0x026D7018  0x460  base GcLAbstract   +0xC0 CurrentHealth (NOT runtime)
GcLNavalTowerACGA  desc 0x02A020C8  vt 0x026F7AC0  0x4F0  base GcLAbstract   +0x16C CurrentHealth (runtime)
```

`FortTowerManager+0x2C RuntimeTowers` is a `SmallArray<ObjectPtr>` of **ACGA**, so that plus
`FortTowerManager+0x81 PlayerShipInFortRange` is how a mod finds the live towers.

## GcLNavalTowerACGA (0x4F0, 37 descriptors)

| offset | type | name |
|---|---|---|
| `+0x16C` | Float | **`CurrentHealth`** |
| `+0x2E3` | Bool | **`IsFortTowerDisabled`** |
| `+0x2E2` | Bool | `IsInHijackedSearchForTarget` |
| `+0xA8` | Float | `DamageAreaRadius` |
| `+0x70` | Vec4 | `DamageAreaCenter` |
| `+0x158` | Ref → `FortDamageModifiers` | `TowerDamageModifers` |
| `+0x154` | Ref → `FortCannonSettings` | `TowerSettings` |
| `+0x168` | Ref → `FortFXSet` | `FortFXSet` |
| `+0x80` | Enum `NavalFortArchetype` | `FortType` |

## GcLNavalFort (0x3D8, 62 descriptors) — the fort component

| offset | type | name |
|---|---|---|
| `+0x118` | SmallArray<Handle> | **`TowersAlive`** |
| `+0xC0` | SmallArray<Handle> | **`DestroyedFortEntities`** |
| `+0x74` | U32 | `FortPhaseCounter` |
| `+0x120` | BaseObject `NavalFortPhase` | `CurrentFortPhase` |
| `+0x1DC` | SmallArray<BaseObject> | `FortPhases` |
| `+0x64` / `+0xA4` | SmallArray<Handle> | `TowerSetup` / `NavalTowers` |
| `+0x2F8` / `+0x2F9` | Bool | `HasEnteredCombat` / `IsDisplayingUI` |
| `+0x70` / `+0x2FE` | S32 / Bool | `ProgressStringID` / `ProgressStringCountsDown` |
| `+0x2D8` / `+0x2F0` | BaseObject `UIString` | `CompleteMsg` / `ProgressMsg` |
| `+0x60` | ObjectPtr `Entity` | `Self` |
| `+0x6C` | Handle `Entity` | `TargetShip` |

## FortTowerManager (0xF0, 22 descriptors) — a **Component**

| offset | type | name |
|---|---|---|
| `+0x2C` | SmallArray<ObjectPtr> | **`RuntimeTowers`** (ACGA) |
| `+0x81` | Bool | **`PlayerShipInFortRange`** |
| `+0x34` | U32 | `NumAvailableSlots` |
| `+0x48` / `+0x60` | BaseObject `FortTowerTargetParams` | `InitialTargetParams` / `RuntimeTargetParams` |
| `+0x78` | SmallArray<BaseObject> | `SortedTowersRequestingSlots` |
| `+0xC` / `+0x10` | Float | `FortRange` / `DamageToPlayerMultiplier` |

## What this implies for the sync (not a design yet)

- **Health is per-tower** (`ACGA+0x16C`), so a "fort health bar" is N values.
- **Destroyed is not a bool on the fort**: `IsFortTowerDisabled (+0x2E3)` on the tower, and the tower
  entity moving from `Fort+0x118 TowersAlive` to `+0xC0 DestroyedFortEntities`. Setting a flag alone
  would desync the lists and the phase counter.
- **Victory is a phase advance** (`FortPhaseCounter +0x74`, `CurrentFortPhase +0x120`), with
  `CompleteMsg` waiting; there is no `Victory` class in the 5,627-row map.

## Still unknown, and blocking a recipe

No writer to the runtime health field has been located yet, `ActionFortTowerDamage`'s hash appears 0
times in the SP exe, and the `lea`-based store family has not been swept. A mod recipe written before
that is a guess — which is why none is written here.
