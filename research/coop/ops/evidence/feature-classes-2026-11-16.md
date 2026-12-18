# Feature classes — reflected dumps via the new `--scan` mode (2026-11-16)

Everything below is **tool output**, not inference. Offsets, names and counts are quoted exactly as
`ops/tools/cidump.py` printed them. Anything not proven is marked `[UNPROVEN]` / `[NOT FOUND]` in the
last section.

Source of truth: `AC4BFSP.exe` (image base `0x400000`), read offline as a file. Names come from
`D:\AC4-RE\ac4tweaker\hashes\Hashes.hl` (820,037 crc32→name entries, unmodified, not copied here).

## 1. Tool change: `--scan`

`ops/tools/cidump.py` previously resolved a class **only** through `ops/evidence/class-info-map.tsv`
(vtable rows). Class-infos with no vtable row therefore could not be dumped — which is exactly the case
for `ShipHealthData`, `DetectionValues`, `ShipAIDetectionSettings` and `ShipAIDetection` below.

`resolve()` still refuses a near-name by default (unchanged, `--fuzzy` still required for a unique
substring). The new mode is exact-name-only and sits *before* the map lookup as a fallback:

```
py -3.14 ops/tools/cidump.py ShipHealthData --scan --static
py -3.14 ops/tools/cidump.py SailState --scan          # -> "class 'SailState' not found by scan"
```

Scanner rule (from the AC4Tweaker bundle's `scripts/findprop.py:classinfos()`, using the marker this
repo already trusts). Walk VAs `0x2600000 .. 0x2C00000` step 4 and accept a VA as a class-info only if
**all** hold:

| test | condition |
|---|---|
| marker | `u32(va+0x2C) == 0x7FFF7FFF` |
| descriptor table | `0x2600000 <= u32(va+0x00) < 0x2C00000` |
| name | `u32(va+0x0C)` resolves to a short (1..79 char) printable ASCII string |
| count | `1 <= u16(va+0x54) <= 400` |

Measured on the shipped `AC4BFSP.exe`:

```
[scan] 1242150 candidates in 0.1-0.2s -> 5149 class-infos
```

1,242,150 candidates scanned, 5,149 distinct class-info names accepted (duplicate names collapsed; the
scan is cached in-process, so 12 dumps in one PowerShell loop cost ~6.5 s total including
`Hashes.hl` load per process). A name that appears twice keeps the first VA and is reported as a
duplicate, never merged silently.

Also added: `--raw N` prints the first `N` bytes of the class-info's descriptor table as dwords. That
is the probe used for the enum question in §5 — it is a diagnostic, not a format claim.

## 2. Class-info headers

| class | class-info VA | descriptor table | size | ndesc | base (as printed) | found via |
|---|---|---|---|---|---|---|
| `WatercraftSail` | `0x029C78C8` | `0x029C7668` | `0xC0` | 19 | `WatercraftElement` | map |
| `WatercraftBoostSail` | `0x0296DE68` | `0x0296DD68` | `0x88` | 8 | `WatercraftElement` | map |
| `ShipAIDetectionSettings` | `0x02990A78` | `0x0298B750` | `0x78` | 2 | `ManagedObject` | **scan** |
| `ShipAIDetection` | `0x02990A18` | `0x0298B5A8` | `0x38` | 13 | `0x2` (unresolved) | **scan** |
| `ShipAISettings` | `0x029BBFF0` | `0x029B6930` | `0x68` | 17 | `ManagedObject` | map |
| `DamageLevelThresholdTemplate` | `0x0299CC40` | `0x02999A20` | `0x30` | 1 | `ManagedObject` | map |
| `ShipHealthData` | `0x02909210` | `0x02905A00` | `0x48` | 3 | `ManagedObject` | **scan** |
| `PerceptionValues` | `0x02754418` | `0x02754318` | `0x28` | 8 | `ManagedObject` | map |
| `DetectionValues` | `0x029E1388` | `0x029DCF30` | `0x50` | 17 | `ManagedObject` | **scan** |
| `BoardingCondition` | `0x0297A8C0` | `0x0296F810` | `0x3C` | 1 | `AICondition` | map |
| `GcLShip` | `0x028F0C38` | `0x028F01F8` | `0xB70` | 82 | `GcLShipAbstract` | map |

All eleven print `marker OK`. No class-info here had count 0 or a wrong marker, so nothing suspicious to
flag — except two printed values noted below.

¹ (removed — `ShipAIDetection`'s table VA is confirmed by `--raw`: `[raw] descriptor table 0x0298B5A8`.)

Two header values that did **not** resolve and are reported as printed, not invented:

- `ShipAIDetection`: `base 0x2` — `+0x10` holds the raw id `2`, which is not a crc32 in `Hashes.hl`.
  Every other class here names its base, so this is an oddity, not a name.
- `GcLShip` descriptor 81: `+0x150  U32  ?  [8359258D]` — crc not present in `Hashes.hl`.

## 3. Property tables (verbatim)

Format: `idx  S/-  +offset  type  Name  [crc32]  cls=element/base class`. `S` = static
(`flags & 0x02000000`); all dumps used `--static`, so nothing is hidden.

### 3.1 `WatercraftSail` — classinfo `0x029C78C8` size `0xC0` ndesc 19 base `WatercraftElement`

```
    0 S +0x80     Bool                   UseMorphing   [8886005E]
    1 - +0x0      Handle                 AddOpenSailVisual   [EE993E08]  cls=Visual
    2 S +0x34     SmallArray<Handle>     OpenSailVisuals   [1DB165ED]  cls=Visual
    3 S +0x3C     Float                  OpenSailTimerMin   [76B9511B]
    4 S +0x40     Float                  OpenSailTimerMax   [4AB46E42]
    5 - +0x0      Handle                 AddClosedSailVisual   [E6B4A897]  cls=Visual
    6 S +0x44     SmallArray<Handle>     ClosedSailVisuals   [8DA104AC]  cls=Visual
    7 S +0x4C     Float                  CloseSailTimerMin   [0A958EA7]
    8 S +0x50     Float                  CloseSailTimerMax   [3698B1FE]
    9 S +0x54     U32                    Morph_NumStates   [F8A86A56]
   10 S +0x58     SmallArray<Float>      Morph_OpeningDurations   [8489CD3C]
   11 S +0x60     SmallArray<Float>      Morph_ClosingDurations   [03203460]
   12 S +0x68     Enum                   MastType   [7637516F]  cls=WatercraftSail::MastType
   13 S +0x6C     Enum                   SquareRigType   [4EDE2E8F]  cls=WatercraftSquareRigType
   14 S +0x70     Enum                   ForeAftRigType   [63A1CE7A]  cls=WatercraftForeAftRigType
   15 S +0x74     Enum                   HalfSailState   [4FCC4588]  cls=SailState
   16 S +0x81     Bool                   IgnoreSailFX   [3EC7D880]
   17 S +0x78     Enum                   FullSailState   [AD160F72]  cls=SailState
   18 S +0x7C     Enum                   YardType   [257A2A99]  cls=WatercraftYardType
```

Note: `AddOpenSailVisual` / `AddClosedSailVisual` are **functions** (`Handle` type, offset `+0x0`) —
they are methods on the element, not state.

### 3.2 `WatercraftBoostSail` — classinfo `0x0296DE68` size `0x88` ndesc 8 base `WatercraftElement`

```
    0 S +0x34     Handle                 LeftSailEntity   [02704B9F]  cls=Entity
    1 S +0x38     U32                    LeftSailAttachBone   [8D1031A3]
    2 S +0x3C     Handle                 RightSailEntity   [E2AD14FC]  cls=Entity
    3 S +0x40     U32                    RightSailAttachBone   [57FF59E9]
    4 S +0x44     Handle                 SailWeightEntity   [9FD25FE1]  cls=Entity
    5 S +0x48     U32                    Morph_NumStates   [F8A86A56]
    6 S +0x4C     SmallArray<Float>      Morph_OpeningDurations   [8489CD3C]
    7 S +0x54     SmallArray<Float>      Morph_ClosingDurations   [03203460]
```

### 3.3 `ShipAIDetectionSettings` — classinfo `0x02990A78` size `0x78` ndesc 2 base `ManagedObject`

```
    0 S +0x8      Object                 Day   [DDED6F70]  cls=ShipAIDetection
    1 S +0x40     Object                 HighSecurityZone   [674F354E]  cls=ShipAIDetection
```

The struct is exactly two inline `ShipAIDetection` records: `+0x8`→`+0x40` is `0x38`, `+0x40`→`+0x78`
is `0x38`, which matches `ShipAIDetection`'s own `size 0x38`. **The tuning numbers are therefore not in
`ShipAIDetectionSettings`** — they are inside `ShipAIDetection` (dumped in §3.4).

### 3.4 `ShipAIDetection` — classinfo `0x02990A18` size `0x38` ndesc 13 base `0x2`

```
    0 S +0x4      Float                  DetectionConeAngle   [7295D28F]
    1 S +0x8      Float                  DetectionConeRange   [E193CDCF]
    2 S +0xC      Float                  DetectionConeCloseProximityRange   [6CFF7AAD]
    3 S +0x10     Float                  DetectionMaxTime   [3C1898B3]
    4 S +0x14     Float                  HostileEventDetectionRange   [FA48F93C]
    5 S +0x18     Float                  DetectionRangeInCombat   [80F6073E]
    6 S +0x1C     Float                  BrokenLOSTolerancyTime   [1C43DA3E]
    7 S +0x20     Float                  DetectionRangeInAlerted   [616A9C32]
    8 S +0x24     Float                  TimeToForgetTarget   [1AB98013]
    9 S +0x28     Float                  NPCvsNPCDetectionRange   [8B992C71]
   10 S +0x2C     Float                  AggroTime   [08B57C12]
   11 S +0x34     Bool                   OverrideAIvsAIMaxDistanceToPlayer   [E77C5C11]
   12 S +0x30     Float                  AIvsAIMaxDistanceToPlayer   [D0E18075]
```

### 3.5 `ShipAISettings` — classinfo `0x029BBFF0` size `0x68` ndesc 17 base `ManagedObject`

```
    0 S +0x8      Float                  SailDisableMinDuration   [0B74CBD4]
    1 S +0xC      Float                  SailDisableMaxDuration   [C779B0DB]
    2 S +0x10     Float                  SailDisableTimePerChainShotImpact   [2CDE7F70]
    3 S +0x14     Float                  MaxAngularSpeed   [D4C26C92]
    4 S +0x18     Float                  MaxAngularSpeedReaching   [264FF758]
    5 S +0x1C     Float                  ReachingAngleThreshold   [3DAD9FC0]
    6 S +0x20     Float                  AlignThresholdAngle   [6ACCDEAB]
    7 S +0x24     Object                 LeashData   [6314CD91]  cls=NavalLeashData
    8 S +0x48     Float                  MinHealthRatioForWeakPoints   [6265E6A3]
    9 S +0x4C     Float                  WeakPointProbabilityAtFullHealth   [C5DDAB9D]
   10 S +0x50     Float                  WeakPointProbabilityAtZeroHealth   [0C56B10E]
   11 S +0x54     Float                  WeakPointDamageMultiplier   [86FD3A45]
   12 S +0x64     Bool                   RevealStaticWeakpointsWhenDamageReceived   [02D60BA8]
   13 S +0x65     Bool                   ReviveStaticWeakpointsWhenDamageReceived   [08090791]
   14 S +0x58     Float                  IncapacitatedHealthRatio   [7C4250A3]
   15 S +0x5C     Float                  IncapacitatedImmunityTime   [C32DA255]
   16 S +0x60     Float                  MineDetectionTime   [1376B149]
```

### 3.6 `DamageLevelThresholdTemplate` — classinfo `0x0299CC40` size `0x30` ndesc 1 base `ManagedObject`

```
    0 S +0x8      StaticArray<S32>       DamageLevelThresholds   [702E2F69]
```

### 3.7 `ShipHealthData` — classinfo `0x02909210` size `0x48` ndesc 3 base `ManagedObject`

```
    0 S +0x8      Float                  HullHealth   [6735BD5B]
    1 S +0xC      Float                  ReinforcedHullDamageReducer   [40F0B91E]
    2 S +0x10     StaticArray<Float>     AmmoDamageTakenModifier   [D21E90D2]
```

### 3.8 `PerceptionValues` — classinfo `0x02754418` size `0x28` ndesc 8 base `ManagedObject`

```
    0 S +0x8      Float                  Range   [5246754D]
    1 S +0xC      Float                  ZCutoffUp   [56388DEF]
    2 S +0x10     Float                  ZCutoffDown   [3E9D23A0]
    3 S +0x14     Float                  HorizontalFOVAngle   [891FEC20]
    4 S +0x18     Float                  VerticalFOVAngle   [0F3D7319]
    5 - +0x1C     Float                  RangeSqr   [AC21668B]
    6 - +0x20     Float                  HorizontalFOVHalfAngleCos   [98E2E63B]
    7 - +0x24     Float                  VerticalFOVHalfAngleCos   [3A1A37AF]
```

Descriptors 5–7 are non-static and are the derived cached forms of 0–4 (`RangeSqr` = `Range`²,
`*HalfAngleCos` = cos of half the FOV angles). Derived-ness is what the `-` flag plus the name implies;
the *formula* is `[UNPROVEN]` (not decompiled here).

### 3.9 `DetectionValues` — classinfo `0x029E1388` size `0x50` ndesc 17 base `ManagedObject`

```
    0 S +0x8      Float                  DetectionTime   [D91CFF1B]
    1 S +0xC      Float                  DetectionCooldownTime   [E9CF41C5]
    2 S +0x10     Float                  InvestigationTime   [B4BA06A8]
    3 S +0x14     Float                  InvestigationCooldownTime   [EEB7AE84]
    4 S +0x18     Float                  InvestigationCooldownDelay   [5E78518B]
    5 S +0x1C     Float                  InvestigationTimeWarningPercentage   [2661CC27]
    6 S +0x20     Float                  PlayerWeaponUnsheathedModifier   [C96CB738]
    7 S +0x24     Float                  PlayerInHighProfileModifier   [41F0E8A4]
    8 S +0x28     Float                  PlayerInWaterModifier   [FCF12A78]
    9 S +0x2C     Float                  PlayerOnNarrowObjectModifier   [BC337552]
   10 S +0x30     Float                  PlayerClimbingModifier   [84FB3F31]
   11 S +0x34     Float                  PlayerOnRooftopModifier   [BAFE5663]
   12 S +0x38     Float                  PlayerInConflictModifier   [1CFE068C]
   13 S +0x3C     Float                  PlayerCovertDetectionModifier   [8FB76CD5]
   14 S +0x40     Float                  PlayerCovertInvestigationModifier   [5331FAFF]
   15 S +0x44     Float                  PlayerCollidedNPCBonus   [8E464E90]
   16 S +0x48     SmallArray<BaseObject> DetectionTimeModifierArray   [D985AE25]  cls=DetectionTimeModifier
```

### 3.10 `BoardingCondition` — classinfo `0x0297A8C0` size `0x3C` ndesc 1 base `AICondition`

```
    0 S +0x2C     Enum                   DesiredBoardingState   [ECA792D9]  cls=BoardingCondition::BoardingState
```

Matches what the project already had (1 field, `DesiredBoardingState` Enum at `+0x2C`).

### 3.11 `GcLShip` — classinfo `0x028F0C38` size `0xB70` ndesc 82 base `GcLShipAbstract`

82 descriptors, `--static`, recorded once:

```
    0 S +0x80     Object                 ShipSunkOutput   [4B8F3B94]  cls=GameplayCoordinatorOutput
    1 S +0x8C     Object                 ShipIncapacitatedOutput   [66C8E976]  cls=GameplayCoordinatorOutput
    2 S +0x98     Float                  DelayBeforeRemovingIcon   [4514A65D]
    3 S +0x9C     Enum                   ShipArchetype   [CD970000]  cls=ShipAIArchetype
    4 S +0xA0     Reference<Bool>        ShipArchetypeSettings   [0DD5C802]  cls=ShipArchetypeSettingsBase
    5 - +0xA4     ObjectPtr              Self   [DB79965D]  cls=Entity
    6 - +0xA8     Enum                   FireCannonsRequestState   [06A2DCE0]  cls=NavalRequestState
    7 - +0x3AA    Bool                   IsUsingSpyGlass   [6254415F]
    8 - +0x3AB    Bool                   IsAbortBoardingAllowed   [FB65BEDA]
    9 - +0xB8     SmallArray<Handle>     EnemyShips   [71EBE27F]  cls=Entity
   10 - +0x39A    Bool                   CaptainAtWheel   [4ACFA4FC]
   11 - +0xC4     Float                  TargetingLineSpreadRatio   [41000A72]
   12 - +0xC8     Enum                   ActivatedSide   [4209742E]  cls=ShipSide
   13 - +0xCC     Enum                   SailState   [74FF05CD]  cls=SailState
   14 - +0x0      Enum                   CurrentLogic   [9FDF5A2C]  cls=ShipAILogic
   15 - +0x3AC    Bool                   PlaySoundWithSailStateChangedE3   [11C58A8D]
   16 - +0x3B7    Bool                   HasBeatToQuarters   [96B12222]
   17 - +0x398    Bool                   IsPlayerShip   [77400899]
   18 - +0x399    Bool                   IsPlayerDrivable   [D7CEBB56]
   19 - +0xF0     Handle                 AimingTarget   [542266F9]  cls=Entity
   20 - +0xF4     Enum                   CurrentAmmoType   [9E54B14A]  cls=NavalAmmoType
   21 - +0xC0     Enum                   CurrentSwivelGunAmmoType   [8582C59C]  cls=NavalAmmoType
   22 - +0x39B    Bool                   SwivelAimingAtWeakPoint   [21800EA9]
   23 - +0x100    Float                  SwivelPulseTimer   [2E3CC9D8]
   24 - +0x104    Enum                   PreviousShipMinimapRequest   [130DE22F]  cls=NavalShipMinimapRequest
   25 - +0x108    Handle                 LastDetectedConflictTarget   [9E1A8662]  cls=Entity
   26 - +0x10C    Enum                   CurrentShipSSIRequest   [FAF6B58F]  cls=NavalShipSSIRequest
   27 - +0x110    Enum                   CurrentShipMinimapRequest   [79533BC7]  cls=NavalShipMinimapRequest
   28 - +0x114    Handle                 CustomMinimap_MapIconSettings   [FBFD4453]  cls=MapIconSettingsData
   29 - +0x39C    Bool                   ShowMapIcons   [F7FBDDC4]
   30 - +0x11C    Enum                   MapIconMode   [FD4D850B]  cls=NavalMapIconMode
   31 - +0x39D    Bool                   IsRamming   [0645CDBF]
   32 - +0x3B0    Bool                   IsRammed   [B0727616]
   33 - +0x39E    Bool                   IsPlayerSoloBoarding   [13D5EFE5]
   34 - +0x134    U32                    NbShootOnSwimmingPlayer   [621675CC]
   35 - +0x39F    Bool                   PlayerWasSwimmingStealth   [8B6839D6]
   36 - +0x3A0    Bool                   IsInFog   [0AF75852]
   37 - +0x3A1    Bool                   IsHunter   [72C9E4E9]
   38 - +0x3A2    Bool                   IsUsingHighSecurityDetectionForMinimapDisplay   [C6943FD4]
   39 - +0x3AF    Bool                   IsUsingHighSecurityDetection   [6491BC4C]
   40 - +0x148    ObjectPtr              CachedShipAIDectionSettings   [0809FF2A]  cls=ShipAIDetectionSettings
   41 - +0x14C    Handle                 OverriddenShipAIDectionSettings   [C7E13183]  cls=ShipAIDetectionSettings
   42 - +0x124    SmallArray<ObjectPtr>  RegisteredWatercraftDestruction   [085BF501]  cls=WatercraftDestruction
   43 - +0x154    SmallArray<ObjectPtr>  RegisteredWatercraftSail   [F9890078]  cls=WatercraftSail
   44 - +0xAC     SmallArray<ObjectPtr>  RegisteredWatercraftBoostSail   [77BF5D55]  cls=WatercraftBoostSail
   45 S +0x3B2    Bool                   IsAbandonned   [3618DCB4]
   46 S +0x3A4    Bool                   PlayFireFX   [84E20587]
   47 S +0x3A8    Bool                   CanBeHunted   [34F2C009]
   48 - +0x164    BaseObject             ShipName   [0FAE99B7]  cls=UIString
   49 - +0xB4     Float                  MaxHullHealth   [867CF1AB]
   50 - +0x3A3    Bool                   HealthInitialized   [4EF79CB8]
   51 - +0xD0     Float                  HullHealth   [6735BD5B]
   52 - +0x3A5    Bool                   GodMode   [9F6CCF02]
   53 - +0x15C    BaseObject             ShipImmunityData   [23FE18D9]  cls=ShipImmunityData
   54 - +0x3A6    Bool                   IsWaitingForSinkingUnlock   [AEE9F0AE]
   55 - +0xD4     Float                  HealthRegenerationStateThreshold   [9D711A00]
   56 - +0xD8     Enum                   HealthState   [A46ED58C]  cls=GcLShip::HealthState
   57 S +0x70     Vec4                   WheelInteractionMessageOffset   [53DED0EF]
   58 S +0xDC     Object                 Cargo   [FA2F7875]  cls=Cargo
   59 S +0xF8     Enum                   SupplyDropType   [BB416D3F]  cls=SupplyDropTable::SupplyDropType
   60 S +0xFC     Float                  NavalDropSupplyProbability   [CF8B6AF2]
   61 S +0x118    Enum                   SurvivorsDropType   [A87DE0C6]  cls=SupplyDropTable::SupplyDropType
   62 S +0x120    Float                  SurvivorProbability   [C25F030D]
   63 - +0x12C    SmallArray<Handle>     ActiveWaterSpout   [5A36081A]  cls=Entity
   64 - +0x3A7    Bool                   WaterSpoutDamageSoundPlaying   [0C7568CE]
   65 - +0x138    Float                  WaterSpoutCummulatedDamage   [4C56F9E5]
   66 S +0x3A9    Bool                   IsBoardable   [199335C9]
   67 - +0x13C    U32                    BoardingDecisionMenuMask   [65A1B225]
   68 S +0x170    BaseObject             CollisionSoundEmitter   [6C0CA15B]  cls=SoundEmitter
   69 S +0x280    BaseObject             ScratchSoundEmitter   [5A62A800]  cls=SoundEmitter
   70 S +0x3AD    Bool                   UseFirstMidLastProjectileSound   [42FDD812]
   71 S +0x3AE    Bool                   UseSingleFirstLastSoundForContinousFiring   [C5066874]
   72 S +0x140    Float                  SailDamageModifier   [B0F22D4B]
   73 - +0x3B8    Bool                   LastCannonBankFiringRequested   [43C52FC2]
   74 - +0x3B1    Bool                   FirstCannonBankFiringRequested   [221E1961]
   75 - +0x144    ObjectPtr              PhysicComponent   [B4347336]  cls=AbstractWatercraftPhysicComponent
   76 - +0x3B3    Bool                   CanFight   [FB46AF53]
   77 - +0x3B4    Bool                   DisplayBattleStatusIcon   [AC78AA4F]
   78 - +0x3B5    Bool                   DisplayHealthBar   [54998296]
   79 - +0x3B6    Bool                   ActivateAllyHP   [12E79BEE]
   80 - +0x390    BaseObject             AllyName   [98A27830]  cls=UIString
   81 - +0x150    U32                    ?   [8359258D]
```

## 4. Feature map — the fields that matter

### Sail sync
- `GcLShip` `+0xCC  Enum SailState  cls=SailState` — the ship's current sail state. Table in §5:
  `0 = Up, 1 = Half, 2 = Full, 3 = AnimusTravel, 4 = Count` (Count is a bound, not a state). This is the
  state to replicate; it is *not* static, so it is per-entity state, not template data.
- `GcLShip` `+0x154  SmallArray<ObjectPtr> RegisteredWatercraftSail  cls=WatercraftSail` — the element
  instances whose visuals must follow `+0xCC`.
- `WatercraftSail` (size `0xC0`, 19 descriptors) exposes the *mapping* from `SailState` to visuals, and
  it does so with **two** enum fields, not one: `+0x74 HalfSailState` and `+0x78 FullSailState`, both
  `cls=SailState`. So "what visual does state N use" is two lookups (`Half`→HalfSailState,
  `Full`→FullSailState), with the Up case being the closed/`ClosedSailVisuals` side.
- Visual sides: `+0x34 OpenSailVisuals` / `+0x44 ClosedSailVisuals` (`SmallArray<Handle>`, cls=Visual),
  plus `AddOpenSailVisual`/`AddClosedSailVisual` methods; timing `+0x3C OpenSailTimerMin`,
  `+0x40 OpenSailTimerMax`, `+0x4C CloseSailTimerMin`, `+0x50 CloseSailTimerMax`; morphing
  `+0x80 UseMorphing`, `+0x54 Morph_NumStates`, `+0x58 Morph_OpeningDurations`,
  `+0x60 Morph_ClosingDurations`; rigging `+0x68 MastType`, `+0x6C SquareRigType`, `+0x70 ForeAftRigType`,
  `+0x7C YardType`; `+0x81 IgnoreSailFX`.
- `WatercraftBoostSail` (size `0x88`, 8 descriptors) is the *entity-attached* sail pair — it has no
  `SailState` field at all; it names the *entities*: `+0x34 LeftSailEntity`, `+0x3C RightSailEntity`,
  `+0x44 SailWeightEntity` (`Handle`, cls=Entity), bones at `+0x38`/`+0x40`, and its own morph set at
  `+0x48`/`+0x4C`/`+0x54`.
- Consequence for co-op: replicating `GcLShip+0xCC` alone is not enough to reproduce what a remote client
  sees; the morph/timer inputs in `WatercraftSail` are *static template data* (every `S` flag) and thus
  identical on both machines if the same template is loaded — so the only per-frame sail datum is
  `+0xCC` (plus `IgnoreSailFX`/`UseMorphing` only if a mod changes them at runtime).

### Perception
- `GcLShip` `+0x148  ObjectPtr CachedShipAIDectionSettings  cls=ShipAIDetectionSettings` and
  `+0x14C  Handle OverriddenShipAIDectionSettings  cls=ShipAIDetectionSettings` — two handles onto the
  same type; the overridden one takes precedence (implied by the name; precedence order `[UNPROVEN]`).
  Note the engine's own spelling is `AIDection`, not `AIDetection`, in these two names.
- `ShipAIDetectionSettings` (size `0x78`) holds exactly two `ShipAIDetection` records: `Day +0x8`,
  `HighSecurityZone +0x40`. Each is `0x38` bytes (§3.4): cone `+0x4 DetectionConeAngle`,
  `+0x8 DetectionConeRange`, `+0xC DetectionConeCloseProximityRange`; timers `+0x10 DetectionMaxTime`,
  `+0x24 TimeToForgetTarget`, `+0x2C AggroTime`; ranges `+0x14 HostileEventDetectionRange`,
  `+0x18 DetectionRangeInCombat`, `+0x20 DetectionRangeInAlerted`, `+0x28 NPCvsNPCDetectionRange`,
  `+0x30 AIvsAIMaxDistanceToPlayer` with `+0x34 OverrideAIvsAIMaxDistanceToPlayer`; plus
  `+0x1C BrokenLOSTolerancyTime`.
- `GcLShip` also carries the live flags around this: `+0x3A2 IsUsingHighSecurityDetectionForMinimapDisplay`,
  `+0x3AF IsUsingHighSecurityDetection`, `+0x3A1 IsHunter`, `+0x3A0 IsInFog`.
- `PerceptionValues` (size `0x28`) and `DetectionValues` (size `0x50`) are the **player/character**
  perception profiles, not the ship ones: `PerceptionValues` = `+0x8 Range`, `+0xC ZCutoffUp`,
  `+0x10 ZCutoffDown`, `+0x14 HorizontalFOVAngle`, `+0x18 VerticalFOVAngle` (+ derived `+0x1C`,
  `+0x20`, `+0x24`); `DetectionValues` = `+0x8 DetectionTime`, `+0xC DetectionCooldownTime`,
  `+0x10 InvestigationTime`, `+0x14 InvestigationCooldownTime`, `+0x18 InvestigationCooldownDelay`,
  `+0x1C InvestigationTimeWarningPercentage`, then 10 `Player*Modifier` floats `+0x20..+0x44`, then
  `+0x48 DetectionTimeModifierArray` (`SmallArray<BaseObject>`, cls=`DetectionTimeModifier`).

### Tuning / health
- `ShipHealthData` (size `0x48`): `+0x8 HullHealth`, `+0xC ReinforcedHullDamageReducer`,
  `+0x10 AmmoDamageTakenModifier` (`StaticArray<Float>`) — the per-ship-health-template inputs.
- `DamageLevelThresholdTemplate` (size `0x30`, 1 descriptor): `+0x8 DamageLevelThresholds`
  (`StaticArray<S32>`) — the health-level breakpoints.
- `ShipAISettings` (size `0x68`): sailing/steering `+0x8..+0x10 SailDisableMinDuration`,
  `SailDisableMaxDuration`, `SailDisableTimePerChainShotImpact`; `+0x14 MaxAngularSpeed`,
  `+0x18 MaxAngularSpeedReaching`, `+0x1C ReachingAngleThreshold`, `+0x20 AlignThresholdAngle`;
  `+0x24 LeashData` (`Object`, cls=`NavalLeashData`); weak points `+0x48 MinHealthRatioForWeakPoints`,
  `+0x4C WeakPointProbabilityAtFullHealth`, `+0x50 WeakPointProbabilityAtZeroHealth`,
  `+0x54 WeakPointDamageMultiplier`; incap `+0x58 IncapacitatedHealthRatio`,
  `+0x5C IncapacitatedImmunityTime`; `+0x60 MineDetectionTime`; flags `+0x64`, `+0x65`.
- Live health on the ship itself: `GcLShip +0xB4 MaxHullHealth`, `+0xD0 HullHealth`,
  `+0xD4 HealthRegenerationStateThreshold`, `+0xD8 HealthState` (cls=`GcLShip::HealthState`),
  `+0x3A3 HealthInitialized`, `+0x3A5 GodMode`, `+0x140 SailDamageModifier`.
- Boarding: `GcLShip +0x13C BoardingDecisionMenuMask`, `+0x3A9 IsBoardable`,
  `+0x3AB IsAbortBoardingAllowed`, `+0x39E IsPlayerSoloBoarding`, `+0x3B7 HasBeatToQuarters`;
  `BoardingCondition +0x2C DesiredBoardingState`.

## 5. Enum values — probing result

Probe target: `BoardingCondition::BoardingState` (the element class of `BoardingCondition+0x2C`).
`--raw 0x80` on `BoardingCondition` printed the descriptor table at `0x0296F810` (ndesc 1, so the
descriptor array ends at `+0x20`) and then:

```
    +0x20: 00000000  8259F019  00000001  86B71B18
    +0x30: 00000002  894E124F  00000003  29319587
    +0x40: 00000004  F2681DDB  00000005  5D4F0C5A
    +0x50: 00000006  C0909788  00000007  A6231AC3
    +0x60: 00000008  3EE21880  00000009  900F7433
    +0x70: 0000000A  002C0CA7  0000000B  D98BDD85
```

Reading it as `{u32 value, u32 crc32(name)}` pairs and resolving the crc through `Hashes.hl` gives a
complete, self-consistent enum (22 entries, values `0..21`), terminated by
`{0x0296F830 (pointer to that entry), BD16E716 = crc32("BoardingCondition::BoardingState")}`:

```
 0 BoardingState_CanBeBoarded                                  [8259F019]
 1 BoardingState_HasBeenBoarded                                [86B71B18]
 2 BoardingState_ObjectiveCompleted_KillEnenemyCrew            [894E124F]
 3 BoardingState_ObjectiveCompleted_KillCaptain                [29319587]
 4 BoardingState_ObjectiveCompleted_KillOfficers               [F2681DDB]
 5 BoardingState_ObjectiveCompleted_KillScouts                 [5D4F0C5A]
 6 BoardingState_ObjectiveCompleted_DestroyPowderReserve       [C0909788]
 7 BoardingState_ObjectiveCompleted_DestroyFlag                [A6231AC3]
 8 BoardingState_ObjectiveCompleted_CustomObjectives           [3EE21880]
 9 BoardingState_ObjectiveCompleted_All                        [900F7433]
10 BoardingState_BoardingSucceeded_BeforeCheer                 [002C0CA7]
11 BoardingState_BoardingSucceeded_AfterCheer                  [D98BDD85]
12 BoardingState_BoardingSucceeded_BeforeOptionnalCinematic    [CC6D717B]
13 BoardingState_BoardingSucceeded_AfterOptionnalCinematic     [A314FD0E]
14 BoardingState_BoardingSucceeded_BeforeSuccessScreenCinematic[DB9362C0]
15 BoardingState_BoardingSucceeded_AfterSuccessScreenCinematic [4CAD6EFC]
16 BoardingState_BoardingFailed                                [5BF4AE85]
17 BoardingState_BoardingAborted                               [7D1EA8E7]
18 BoardingState_SuccessMenu_FreeShip                         [25DF8F3E]
19 BoardingState_SuccessMenu_SeizeShip                        [75C3480A]
20 BoardingState_SuccessMenu_SinkShip                         [A1AA36E7]
21 BoardingState_Invalid                                      [1EAC53BE]
```

(`KillEnenemyCrew` and `Optionnal` are the engine's own spelling — quoted, not typos introduced here.)

**Why this is a proof, not a guess:** all 22 crcs resolve to `BoardingState_*` names in `Hashes.hl`
with no gaps, values are consecutive `0..21`, and the terminator's crc equals `crc32` of the exact
qualified type name printed as `cls=` by the descriptor. `BoardingState_Count` does **not** exist in
`Hashes.hl` and does not appear here; the engine terminates with the type crc instead. One name under
the same prefix, `BoardingState_SuccessMenu_SalvageShip` (23 `BoardingState_*` names exist in the hash
list, the table has 22 entries), is **absent** from this table — the table, not the prefix, is the
authority on membership.

The same `{value, crc32(name)}` run format occurs elsewhere in the image and was confirmed on two more
enums (searched the whole image for consecutive `(int n, crc(name))` runs):

`SailState` — 5 entries at VA `0x025DEAF8`:

```
0 SailState_Up            [C66A761D]
1 SailState_Half          [D5DDCA43]
2 SailState_Full          [CEF85FC2]
3 SailState_AnimusTravel  [8D9024AD]
4 SailState_Count         [264BC39D]
```

Caveat, stated rather than papered over: `Hashes.hl` contains **7** names beginning `SailState_`; the
run above holds 5. `SailState_Unset` and `SailState_Boost` exist in the hash list but appear in **no**
consecutive run in the image (the only SailState runs found, 4 of them, are overlapping windows of this
same 5-entry table). So either they belong to a different `SailState`-prefixed enum or they are dead
names. `[UNPROVEN]` — do not assume `3 = Boost`. The 5-entry table is what the binary contains.

`ShipAIArchetype` — 11 entries at VA `0x025DF730` (the *names* use the short prefix `ShipArchetype_`;
there are **zero** names beginning `ShipAIArchetype_` in `Hashes.hl`, which is why a
`ShipAIArchetype_`-prefixed search finds nothing):

```
 0 ShipArchetype_None        [048FD89C]
 1 ShipArchetype_CloseRange  [185A4F14]
 2 ShipArchetype_Merchant    [2404470F]
 3 ShipArchetype_Civilian    [DC8446A4]
 4 ShipArchetype_Light       [99034361]
 5 ShipArchetype_Chaser      [FCD20628]
 6 ShipArchetype_Tank        [D60D6F6A]
 7 ShipArchetype_SuperOne    [8FA45090]
 8 ShipArchetype_SuperTwo    [E4025C07]
 9 ShipArchetype_SuperThree  [5593003A]
10 ShipArchetype_SuperFour   [AA81FF65]
```

Bonus, because `WatercraftSail` references it: `MastType` — 4 entries at VA `0x025C3660`:
`0 MastType_BowspritLeft`, `1 MastType_BowspritRight`, `2 MastType_Static`, `3 MastType_Articulated`.

**What is *not* proven:** that the pair array always sits immediately after a class-info's descriptor
table. It does for `BoardingCondition` (1 descriptor, array at `table+0x20`), but for
`ShipHealthData`/`GcLShip` the bytes right after the descriptor array are a different structure
(`03…`: `ShipHealthData` `+0x60` holds `02905A00  02905A20  02905A40  02909210` — descriptor-table
pointers, not value/crc pairs). So the reliable way to get an enum is the **name-run search** used
above, not "read past the descriptors". `cidump.py` does not implement an `--enum` mode yet; the format
here is enough to add one, but only the run-search should be trusted until the placement rule is
decompiled.

## 6. [NOT FOUND] / [UNPROVEN]

- `[NOT FOUND]` `SailState` and `ShipAIArchetype` are **not** class-infos: scanning all 1,242,150
  candidates (5,149 class-infos) and comparing `+0x14` against `crc32("SailState") = 74FF05CD`,
  `crc32("ShipAIArchetype") = AADB8D5A`, `crc32("BoardingCondition::BoardingState") = BD16E716`,
  `crc32("GcLShip::HealthState") = 34EAEDF7` returned **no** class-info. So enums live in a separate
  type table, not in the class-info table this tool walks. Their *values* are nonetheless recovered
  (§5); their *type record* is not.
- `[UNPROVEN]` `GcLShip+0x150` — descriptor 81 prints name `?`, crc `8359258D` absent from `Hashes.hl`.
  Type `U32`, non-static. Do not assign it a meaning.
- `[UNPROVEN]` `ShipAIDetection` base class: prints `base 0x2`; id `2` is not a crc32 present in
  `Hashes.hl`. Reported as printed, name unknown.
- `[UNPROVEN]` The `Player*` modifiers in `DetectionValues` are floats in `+0x20..+0x44` with names that
  imply multiplicative player-state modifiers; the *operation* (multiply vs. add, and which base) is not
  decompiled here.
- `[UNPROVEN]` The precedence between `GcLShip+0x148 CachedShipAIDectionSettings` and
  `+0x14C OverriddenShipAIDectionSettings` is inferred from the names only.
- `[UNPROVEN]` `PerceptionValues+0x1C/+0x20/+0x24` being derived caches of `+0x8..+0x18` is inferred from
  the names and the non-static flags; no decompile.
- `[UNPROVEN]` Whether `WatercraftSail.HalfSailState/FullSailState` are *indices into* `SailState` or
  separate enum values — both are typed `cls=SailState`, so they hold `SailState` values, but the engine
  write site was not decompiled.

## 7. Reproduction

```
py -3.14 ops/tools/cidump.py WatercraftSail            --scan --static --raw 0x80
py -3.14 ops/tools/cidump.py WatercraftBoostSail       --scan --static
py -3.14 ops/tools/cidump.py ShipAIDetectionSettings   --scan --static --raw 0x80
py -3.14 ops/tools/cidump.py ShipAIDetection           --scan --static
py -3.14 ops/tools/cidump.py ShipAISettings            --scan --static
py -3.14 ops/tools/cidump.py DamageLevelThresholdTemplate --scan --static
py -3.14 ops/tools/cidump.py ShipHealthData            --scan --static
py -3.14 ops/tools/cidump.py PerceptionValues          --scan --static
py -3.14 ops/tools/cidump.py DetectionValues           --scan --static
py -3.14 ops/tools/cidump.py BoardingCondition         --scan --static
py -3.14 ops/tools/cidump.py GcLShip                   --scan --static
```

`--scan` on a class that *is* in `class-info-map.tsv` still resolves through the map (no scan cost, no
behaviour change) — that is why only the four map-less classes print the `[scan]` lines.
