# Class census from the engine descriptors (2026-11-08) — and a correction

`ops/tools/class_census.py` walks `.data` for the descriptor layout
`[name ptr][base id][class id][object size]` and validates each hit by recomputing `crc32(name)`.
**3,542 class descriptors** were recovered from the pinned image, each with its base class and object
size. This is now the authoritative name->id->size table for this build.

Filtered to `/(health|hull|damage|sink)/` — 46 classes:

| id | size | base | class |
|---|---|---|---|
| 1228932824 | 0x78 | HUDModuleComponent | `AbstractHealthBarComponent` |
| 1606960405 | 0x8C | AbstractHealthBarComponent | `NavalHealthBarComponent` |
| 3356504021 | 0x8C | NavalHealthBarComponent | `DrcNavalHealthBar` |
| 3907349943 | 0x90 | AbstractHealthBarComponent | `HealthBarComponent` |
| 950735786 | 0x90 | HealthBarComponent | `DrcHealthBar` |
| 4185998771 | 0x238 | (0x7FE3107E) | `GcLHealth` |
| 1658752733 | 0x1B0 | GcLHealth | `GcLNavalHealth` |
| 1078350312 | 0x248 | GcLHealth | `GclHealthCN` |
| 3298909468 | 0x64 | (0x4510152E) | `CSrvHealth` |
| 1475276487 | 0x74 | CSrvHealth | `CSrvNPCHealth` |
| 4196532175 | 0xF8 | CSrvHealth | `CSrvPlayerHealth` |
| 2007701940 | 0x98 | (0x34B94BF8) | `CSDamage` |
| 3165773309 | 0x4C | (0xA02405B7) | `ActionHealth` |
| 4090450881 | 0x3C | (0xA02405B7) | `ActionShipHealth` |
| 752690366 | 0x34 | (0xA02405B7) | `ActionShipDamage` |
| 1586871854 | 0x2C | (0xA02405B7) | `ActionShipDamageState` |
| 2703816044 | 0x24 | (0xA02405B7) | `ActionSink` |
| 1262645193 | 0x48 | (0xBB96607D) | `ShipHealthData` |
| 1235051677 | 0x30 | (0xBB96607D) | `DamageLevelThresholdTemplate` |
| 4189728177 | 0x40 | (0xBB96607D) | `FortDamageModifiers` |
| 3447275149 | 0x100 | (0x2) | `NavalDamageZone` |
| 301595892 | 0x18 | (0x1) | `NavalDamageZoneSettings` |
| 283652482 | 0x24 | (0x2) | `SinkingTemplate` |
| 2569252920 | 0x160 | (0xFA6F25A3) | `ShipDamageEvent` |
| 650716853 | 0x44 | DamageCondition | `ShipDamageCondition` |
| 3161428261 | 0x40 | DamageCondition | `ShipHealthCondition` |
| 1896287408 | 0x3C | AIS32ComparisonCondition | `HealthCondition` |
| 2157123782 | 0x40 | ExtraUpgradeAmountComponent | `HealthExtraUpgradeComponent` |
| 951502449 | 0x98 | (0xEED18A51) | `HealthSettings` |
| 1492822752 | 0x14 | (0x2) | `PlayerHealthSettings` |
| 1529536034 | 0x20 | (0xFA6F25A3) | `PlayerHealthChangeEvent` |
| 4037842581 | 0x174 | VolleyDamage | `NPCVolleyDamage` |
| 128116150 | 0x28 | VolleyDamage | `PlayerVolleyDamage` |
| 1550714605 | 0x28 | (0x2) | `VolleyDamage` |
| 245778000 | 0x2C | (0x2) | `BoatDamageFXSetting` |
| 826993902 | 0x14 | (0x2) | `DamageData` |
| 3953244960 | 0x48 | (0xC7C045E7) | `DamageCondition` |
| 1566416708 | 0xC0 | DamageCondition | `PlayerTakeDamageCondition` |
| 4063116555 | 0x110 | (0xF5BC70FF) | `MissionCharacterTakeDamageCondition` |
| 86544895 | 0x100 | (0xF5BC70FF) | `MissionPlayerNoDamageTakenCondition` |
| 2270148009 | 0x70 | (0xE9B071F0) | `MissionActionPlayerHealth` |
| 56475319 | 0x10 | (0x2) | `FallDamageSetting` |
| 2855478272 | 0x14 | (0x3AE012B2) | `FightDamageEventSeed` |
| 2240462949 | 0x14 | (0x1) | `AnimalDamageSettingsEntry` |
| 1196960070 | 0xAC | (0x2) | `ScriptedDamageData` |
| 4225358612 | 0x70 | (0x67F2E868) | `ShotgunDamageEvent` |

## Correction to the record

`ops/evidence/ship-runtime-hp.md` §"the useful negative" claims that `ActionShipHealth`,
`ActionSink`, `SinkingTemplate`, `ShipDamageEvent`, `ShipHealthCondition` and
`NavalHealthBarComponent` "do not appear as an id anywhere". **That negative is wrong and is withdrawn.**
Those names all exist in the image and all have descriptors (table above). What the earlier scan
actually established was weaker: their ids never appear as *code immediates*, because class ids are
materialised in `.data` descriptors at load time and referenced through the class registry, never as a
literal compare. Searching code for an id can therefore never find a class — the census does.

## What the census does and does not settle

- **Settles:** there is no component class whose name contains Health/Damage/Hull other than the HUD
  ones. Combined with the live component dump (23 components per ship, none health-named), hull HP is
  **not** its own ship component.
- **Settles:** `ShipHealthData` (0x48) and `DamageLevelThresholdTemplate` (0x30) are tiny data classes
  with a shared base (0xBB96607D), consistent with the earlier finding that they are archetype
  templates, not runtime state.
- **Opens:** `CSrvHealth` / `CSrvNPCHealth` / `CSrvPlayerHealth` are *server* health objects. A
  per-entity health service is exactly the shape that would explain "the value is not on the ship": the
  ship entity would only hold a handle into it.
- UNPROVEN: that ships use `CSrvHealth` at all; and that `entity+0x8F4 -> +0xC8 -> obj` (the naval
  health bar's verified read path) is the health object rather than a bar-settings object.
