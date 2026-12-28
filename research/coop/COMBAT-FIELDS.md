# Combat Field Map + Modding Guide (AC4 Black Flag SP)

Rev 2026-10-14. Extracted from the PS3 gold ELF DWARF (via `dwarf_query.py`, saved at
`logs/dwarf/combat_query.txt`). Each class's `*_IDEnum` lists its **properties** as
`PINDX_name` (index) + `PID_name` (crc32 of the property name). The PID is the lookup key in the
property system; the storage offset is the PINDX's slot in the object (see "Offsets" below).

## 1. Health — `CSrvHealth` (base; `CSrvNPCHealth`/`CSrvPlayerHealth` inherit)

| # | Property | PID | Offset (verified) |
|---|----------|-----|-------------------|
| 0 | Life | `0xB9FF91C0` | **`+0x5C` u16** |
| 1 | MaxLife | `0x2A01F2EA` | **`+0x5E` u16** |
| 2 | IncapacitatedLimit | `0x1F7938E5` | `+0x60` u32 (bits) |
| 3 | LifePoints | `0xC9125865` | |
| 4 | MaxLifePoints | `0x285B1495` | |
| 5 | IncapacitatedLimitPoints | `0xF683F932` | |
| 6 | GodMode | `0x9F6CCF02` | |
| 7 | IsPoisoned | `0x82038B97` | |
| 8 | IsKO | `0x6401D46D` | flags u32 bit |
| 9 | IsIncapacitated | `0x061E0515` | flags u32 bit |
| 10 | InfiniteBreathMode | `0x5FBAA5CB` | |
| 11 | IsGoingToDie | `0x1F1D70E1` | |

→ `Life`/`MaxLife` are already modifiable (raw write at `+0x5C/+0x5E`). `GodMode` = `0x9F6CCF02`.

## 2. Attack pacing / cooldowns — `CSrvAttackPacing` (`0x0D4ACA91`, vt `0x026D6438`)

The statechart that gates *when* a guard attacks and *which* gadget is off-cooldown.

| # | Property | PID |
|---|----------|-----|
| 0 | Data | `0x0DC0005D` |
| 1 | MoraleEnabled | `0x170C9B5B` |
| 2 | RecyclingSystemEnabled | `0xAED18A30` |
| 3 | AutoDisableRecyclingSystem | `0xC89F716E` |
| 4 | InitialFightActionsPacing | `0x6775CD03` |
| 5 | InitialFightDecisionsPacing | `0x09759D4A` |
| 6 | ActivePacing | `0x4B17D61B` |
| 7 | CurrentFightActionsPacing | `0x7ACB8FB6` |
| 8 | CurrentFightDecisionsPacing | `0x58658D4B` |
| 9 | CurrentKillStreakFightActionsPacing | `0xE1AE9A73` |
| 10 | CurrentKillStreakFightDecisionsPacing | `0x514CE356` |
| 11 | **CurrentMaxAttackDelay** | `0xCBC053FA` |
| 12 | **CurrentMinAttackDelay** | `0x72E5150B` |
| 13 | **CurrentKillStreakMaxAttackDelay** | `0x5195B936` |
| 14 | **CurrentKillStreakMinAttackDelay** | `0xE8C3B987` |
| 15 | **CurrentMaxDecisionDelay** | `0x044CCBBA` |
| 16 | **CurrentMinDecisionDelay** | `0x55B5B507` |
| 17 | CurrentKillStreakMaxDecisionDelay | `0x652FBBBD` |
| 18 | CurrentKillStreakMinDecisionDelay | `0x34D7D5E0` |
| 19 | CurrentSteeringOuterRingSeparationForceLength | `0x2E23E3A7` |
| 20 | PauseFight | `0x56C56BBD` |
| 21 | FireLineManager | `0x22FEA7FA` |
| 22 | GrenadeVolleyManager | `0xDE5A7AED` |

→ **Attack frequency = the `Min/MaxAttackDelay` pair.** Kill-streak variants govern post-kill pacing.
`PauseFight` freezes the ring. Statechart states (from pubnames): `Active_SmokeBombPacing`,
`Active_ThrowingKnifePacing`, `Active_RangedWeaponPacing`, `Active_GunBladePacing`,
`Active_GrenadePacing`, each with `CanUse`/`CantUse` + `Check*Timer`.

## 3. Difficulty / aggression — `FightManagerDifficultyData`

The "how many attack at once" + recycling (ring membership churn) tuning.

| # | Property | PID |
|---|----------|-----|
| 0 | UpbeatDuration | `0xA46CA836` |
| 1 | DownbeatDuration | `0x177EB0B8` |
| 2 | MinDownbeatDuration | `0x76E731B0` |
| 3 | MaxUpbeatDuration | `0xAD3CEC97` |
| 4 | UpDownBeatLinearModifierFactor | `0xC7406B38` |
| 5 | **MaxFightersEasiest** | `0x544178C2` |
| 6 | **MaxFightersHardest** | `0xFA9CE86F` |
| 7 | DesireToRecycleEasiest | `0x63765C6F` |
| 8 | DesireToRecycleHardest | `0xCDABCCC2` |
| 9 | RecycleTimerDurationEasiest | `0xF8912227` |
| 10 | RecycleTimerDurationHardest | `0x564CB28A` |
| 11 | EasiestToHardestProgressionTime | `0x3B7350C9` |
| 12 | MaxTimeForRecycling | `0x5617E53A` |
| 13 | KilledNPCBonusTime | `0x90B6B919` |
| 14 | MinRecyclePointDistance | `0x77574ECA` |
| 15 | MinRecyclePointDistanceSqr | `0x1E59A461` |
| 16 | MaxRecyclePointDistance | `0x73CD7FE0` |
| 17 | MaxRecyclePointDistanceSqr | `0xFD041ABB` |
| 18 | MinExcludeDistance | `0x5ACD9E4B` |
| 19 | MinExcludeDistanceSqr | `0x6F4C6ABE` |
| 20 | **NbrGuardsToKillBeforeTargetDuel** | `0x18ECC3DD` |
| 21 | PlayerArmedGrabNoAttackDuration | `0xD7C1EFDE` |
| 22 | PlayerArmedGrabAttackOnlyFromBehindDuration | `0x37B5E0FA` |

→ **"How many attack at once" = `MaxFightersEasiest`/`MaxFightersHardest`.** `NbrGuardsToKillBeforeTargetDuel`
is the guards-before-duel threshold.

## 4. Moves — `FightAction` family

| Class | Properties (PID) |
|-------|------------------|
| `FightAction` | CurrentActionState `0x2EBC3807`, DelayBeforeAction `0xEB60E3DC`, SoundCategory `0x3A3E5060`, FightActionContainer `0x70D4E252` |
| `StepFightAction` | Direction `0xBCBB5310` |
| `AttackFightAction` | AllowAttackOnGround `0xB97587F9` |
| `ComboAttackFightAction` | **NbHits** `0xFC9BF29B`, EndCondition `0xD09501F5`, **AllowComboKill** `0xBF111905` |
| `SpecialAttackFightAction` | FightSignatureAttack `0x8E938F26` |
| `RangeWeaponFightAction` | UseExternalTriggerToShoot `0xBBCC0521`, AllowExternalTriggerToShoot `0xF9D967CB`, **AimingDuration** `0xF4289FFC`, IsQuickShot `0x0EB8A8DB`, DisableHitNearByNPCs `0xF9341435`, ForceHitTarget `0x35028F53`, IsPistolSpecialAttack `0x78A3864B`, AllowTurnOnSpot `0xC41210E3`, IgnoreTeamMemberCheck `0x04A255E8` |
| `CounterToolFightAction` | ToolWeaponType `0xA98ABFD0` |

## 5. Targeting / perception / danger / death

| Class | Properties (PID) |
|-------|------------------|
| `CSLineOfSight` | IsSearchingStalkingZone `0xCEACE44B`, InLOSRangeModifier `0x91B6DB8F`, AlwaysCheckPlayer `0x0D9A01F2`, NPCCheckType `0xFF01382B`, IgnorePlayerVanished `0x98D3BD09`, PlayerEntry `0x93431D8B`, EntityEntries `0x6CC598A2` |
| `CSDanger` | PerDanger `0x77DCFEE5` |
| `CSFightPerception` | PerFight `0x89297F68` |
| `CSrvNPCDeath` | BroadcastDeathEventIntervalTime `0xD1BDF9D7`, **WasStealthAssassinated** `0x5366B27B`, DeadBodyEventDisabled `0x71A893EA` |

## 6. FightManager events (the ring signalling)

- `FightManagerMoraleEvent`: MoraleEventType `0x2B80A119`, Entities `0xA99A06B3`, MoraleAdjustment `0x2CA805F8`
- `FightManagerArmedEntityEvent`: ArmedEntity `0x7C656241`
- `FightManagerEnemiesOverFlowEvent`: FighterEntity `0xEACD84AB`
- `FightManagerPlayerFacingNewThreatEvent`: ThreateningEntity `0xC5741243`
- `FightManagerEntityEvent`: Type `0x82F8EEF5`, Entity `0x0984415E`
- `FightManagerData`: Pad `0xA5C40805`, NormalSettings `0xDC48108D`

## What's directly modifiable NOW vs. next

- **NOW** (offset known): `Life`/`MaxLife` (`+0x5C/+0x5E`), the death signature.
- **NEXT** (name+PID known, offset to resolve): everything above — the attack delays, the
  difficulty, the move params. Each `PID` is a property-system lookup key; the storage offset is the
  property slot in the owning service object (resolve via a live probe: dump the service object,
  find the slot whose value matches the live behaviour).

## Damage source (the per-hit number)

The `DamageEvent` Reaction handler `FUN_0173e190` computes the damage as:

```
FUN_018b9ea0(&amount)                      // amount = damage value
amount = local_14
handler->vt[0](event, target, &flag, &amount, ...)   // "compute/modify" (may clamp/kill)
handler->vt[4](event, target, &flag, &amount)        // "apply" (decrements health)
```

`FUN_018b9ea0` @ `0x018B9EA0` reads the damage from a **global config table `DAT_04e20544`**, indexed
by the attack type byte `[DAT_04e20544 + 0x35]`, then a weapon-data vtable call. So the damage
number is data-driven from `DAT_04e20544` (the per-attack damage table), not hard-coded per attack.

→ **To scale/change damage**: hook `FUN_018b9ea0` and scale the returned amount (the cleanest global
seam), or patch `DAT_04e20544` (the per-attack-type damage values — layout still to map).

## Offsets still to pin (next RE)

1. `CSrvAttackPacing` service object layout → which slot holds `CurrentMin/MaxAttackDelay`.
2. `FightManagerDifficultyData` → `MaxFightersEasiest/Hardest` slots.
3. `DAT_04e20544` (the damage table) layout → which `[+0x35]`-indexed entry = which attack's damage.
