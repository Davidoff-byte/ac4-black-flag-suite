# The CRC oracle: every class id is `zlib.crc32(class_name)`

Verified 2026-11-08 on the pinned `AC4BFSP.exe` (`bc11ad79…5150`):

```
crc32("CSrvNPCHealth") == 1475276487
```

which is the literal inside `sub_1371140` — a known ground truth. The image carries a null-separated ASCII
class-name table, so **any** class/component/property id the mod prints can be resolved back to a name with
`tools/crc_names.py` (it hashes every printable string in the image and reports only unambiguous matches).

## Resolved ids so far

| CRC | name |
|---|---|
| 1475276487 | `CSrvNPCHealth` |
| 772694365 | `CSrvBlending` |
| 767172036 | `CSrvLookAtHandler` |
| 1663621392 | `CSrvNavigation` |
| 1799048071 | `CSrvRooftop` |
| 140689636 | `CSrvSnitch` |
| 1534791178 | `CSLineOfSight` |
| 1271254080 | `ESVisual` |
| 1588608236 | `ImmunityDataItem` |
| 2035017382 | `AnimalDataItem` |
| 1673440085 | `BlendingDataItem` |
| 862711292 | `DriverDataItem` |
| 1415013698 | `InventoryDataItem` |
| 96291741 | `NavalNPCDataItem` |
| **1262645193** | **`ShipHealthData`** |
| 2036133539 | **`ShipPhysicComponent`** |
| **1961215795** | **`GcLShip`** — recomputed 2026-11-08, not carried over: `zlib.crc32(b"GcLShip") == 0x74E5C733 == 1961215795` |

The `GcLShip` row closes **U8** (`STATUS-TRUTH.md` row 1 asserts the value; this is the one-command
check). It does **not** close **U7** — the id says only *what name hashes to 1961215795*; that the
object reached through `sub_1038330` is that class needs the decompile, which has not been done.

## What the ship ids actually are

`ShipHealthData` is **not** a component or service — it is a **property of the naval ship archetype
descriptor**. The four functions that reference it are all serializers/deserializers:

| function | shape | ShipHealthData lands at |
|---|---|---|
| `0x10B5110` | `__thiscall(this, stream)` — reads 11 named properties | `this + 104` (`+0x68`) |
| `0x14414F0` | same pattern, different class | `this + 116` (`+0x74`) |
| `0x12D4CA0`, `0x1453950` | larger tables (2331 / 744 bytes) | inside their tables |

The sibling property ids in the same table read:

```
ShipSoundSet, NavalProjectileFXSet, NavalArchetypeDataPack, NavalCameraShipSettings,
NavalMineDeploymentSettings, ShipHealthData, DamageLevelThresholdTemplate, ShipCollisionData,
ShipAIDetectionSettings, ShipAISettings, NavalSwivelGunUpgradeSettings
```

So this is the **ship archetype template**, and `ShipHealthData` there is the *max HP / tuning*, while
`DamageLevelThresholdTemplate` next to it describes the damage bands. The **live** hull HP is therefore
runtime state initialised from this template, not the template field itself — which is exactly why
`*(ship+0x5C)+0x84` was wrong: it was never a health field at all.

**Next:** find the runtime instance that consumes `ShipHealthData` (the object whose field decrements under
cannon fire). With the name oracle, component ids from a live ship can now be read as names directly, so the
`[ShipDump]` output becomes self-describing.

Unproven: which runtime struct holds the current HP, and whether it is reachable from the ship entity or from
its naval component.
