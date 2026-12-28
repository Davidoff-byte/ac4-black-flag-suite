# AC4 Black Flag combat survey (AC4BFSP.exe Steam 1.08, static only)

2026-12-13. IDB: private copy `D:\AC4-RE\ida-combat\AC4BFSP.exe.i64` (copy of the co-op IDB at 02:56). Tags: **[V]** verified
in IDA or by reading the exe's reflection tables, **[T]** from existing notes, not re-checked, **[U]** unverified lead.
Property names come from the engine's own class-info tables (classinfo+0 = 32-byte descriptors, +0x54 = count; offset =
desc+0x10 >> 18, bit index = (desc+0x10 >> 5) & 31), resolved with the AC4Tweaker 820k dictionary. MP binary not checked.

## 0. Key finding: combat is data-driven
- **`FightSettings`** (classinfo 0x2937268, size 0x808, **334 properties**) holds nearly every melee/ranged tuning value.
  Runtime pointer: **`FS = *(*(u32*)0x4DE6D48 + 0x834)`** [V]: readers 0x15C7140, 0x15D0F20, 0x15DA300 load +0x498/+0x49C/+0x4A0,
  0x15C5280/0x15DA270 load +0x208 (LowHealthPacingRatio), 0x15463E0 +0x98/+0x9C, 0x15E4750 +0x694/+0x698/+0x7FE: all match
  the reflection offsets. Values are loaded from forge data; the exe has the layout, not the numbers.
- Per-NPC fight data: **`FightDataItem`** (0x28C0678, 62 props): FighterType, DecisionTree, FightRank, FightCourage, Rank,
  PreferredWeapon, ArmorType, CanDodge, CanPerformGrab, CanAttackFromOuterRing, IsBerserk, InitialMorale, RangeWeaponDelay,
  ImmuneToMoraleBreak... [V layout].
- Full dump of 45 combat classes: `bf-combat/data/class-dump.txt` (FightSettings, FightManager, FightPacingSetting, ...).

## 1. Damage / health [V unless noted]
| item | where |
|---|---|
| `CSrvHealth` LifePoints s16 **+0x5C**, MaxLifePoints s16 +0x5E, IncapacitatedLimitPoints +0x60, bits +0x62 GodMode/IsPoisoned/IsKO/IsIncapacitated | reflection; GetLife 0x1BFF520, GetMax 0x1BFF530 |
| NPC SetLife 0x19FB4C0 (vt 0x2712F60 +0x40): writes +0x5C; negative = dead, fires event dword_4E1CC40 | decompile |
| Player SetLife **0x115ACC0** (vt 0x269BBF8 +0x40): clamps to max, low-health/death events | decompile |
| `CSrvPlayerHealth` +0x68 HealthRegenDelay, +0x6C Frequency, +0x70 Amount, +0x78 CriticalHealthThreshold, +0x84 ImmunityTime | reflection |
| DamageEvent: +0x08 AttackType, **+0x0C DamageLife**, +0x10 AttackWeapon, +0x18 HitLocation, +0x1C bits: NonLethal 0x1, Spectacular 0x2, Drowning 0x4, FriendlyFire 0x8, DangerEvent 0x10, **IsRanged 0x20** | reflection |
| Reaction 0x173E190 (vt slot 0x26EE20C) handles exact DamageEvent (0x67F2E868) and ExplosionDamageEvent | decompile |
| **Compute 0x173E7C0** (vt slot 0x26EE204): dmg = event+0x0C, or `sub_199A160(attackType, target, attacker, flags)` damage lookup; NPC: `newLife = life - dmg`, else `-1` + killed flag; player: 0x1482400/0x1482210 | decompile |
| Damage tables (data): `DamageData` per CharacterType (QuickAtk, StrongAtk, CounterQuick/Strong, ComboKill, ...), `WeaponStats` {Speed, Damage, MaxCombo, EnableParry, MoraleHit}, FightSettings +0x3FC **DamageMultiplierByTargetArchtype** (read 0x1A65AF7), `HealthSettings` (PlayerDamageModifier, ArmorSettings), `ScriptedDamageData`, `VolleyDamage` | reflection |

Correction to `COMBAT-FIELDS.md` [V]: `0x18B9EA0` is not a per-attack damage table. `dword_4E20544` is an interface
descriptor with 24 method ids (built in 0x18A9860); 0x18B9EA0..0x18BA490 are messenger dispatchers (default return 3).

## 2. Melee fight system
- **FightManager** (WorldComponent, 0xA20) [V]: +0x10 ActivePacing, +0x14..+0x30 current Max/Min attack and decision
  delays (normal + kill-streak), +0x15C MoraleEnabled, +0x304 kill-streak object. Copies a `FightPacingSetting` in
  0x15C5280. **Next-attack delay 0x15D1080, next-decision delay 0x15D1150** (both return double).
- Ring caps (attack-ticket equivalent) [V]: FS +0x498 TotalMaxFightersInPlayerInnerANDOuterRing, +0x49C MaxFightersInPlayerInnerRing,
  +0x4A0 MaxFightersInNPCsInnerRing; copied into the fight state by 0x15C7140/0x15D0F20. `FightManagerDifficultyData`
  MaxFightersEasiest/Hardest, recycling, NbrGuardsToKillBeforeTargetDuel (instance not located) [V layout].
- FightPacingSetting (0xA0): Fight/Decision Min/Max delays, per-move decision offsets (CounterKill, CounterDisarm, Dodge,
  Stun, Pistol...) [V layout].
- Counter / windows (FS): AttackOpenWindowRatio 0x5E4, CounterOpenWindowRatio 0x5F8 (player move window, read 0x1815850),
  MaxWaitTimeForDefenceCounter 0x644 (hold threshold in 0x1ADBFF0), TimeButtonHeldForParry 0x648, TimeCounterInputIsValid 0x64C,
  CounterGrabWindow 0x48C, combo lengths per weapon class 0x7B7..0x7C9, EnableNPCCombos 0x7E1, KickStun, BreakDefenceIconTime 0x430.
- Kill streak [V]: `KillStreak::IsActive` **0x1529890** (`mov al,[ecx+230h]`), count +0x22C; used by FightManager delays and
  (via 0x15C6FF0/0x13DBBF0) 0x18057F0 double counter (FS EnableDoubleComboKills 0x7D3, NumKillStreaksFor(Initial)DoubleCounter 0x7D6/7).
- Input: 0x1ADBFF0 (BhvAssassin, button 3): tap vs hold by FS+0x644, anti-mash lockout after 3 presses inside 0.3 s windows.
- **Parry window: not located.** METHOD capstone scan of every `mov r,[r+834h]` + 40 insns for disp 0x64C, plus raw disp32
  scan near the global; COVERED SP .text; NAMES TimeCounterInputIsValid. 0 reads → UNPROVEN. Lead: FightDamageEvent
  +0x14B IsCounterPossible, +0x5C TimeOfImpact, `FightAttackIntentionUIEvent` consumer.

## 3. AI
- `FightStrategyManager` (0x2B0) [V]: decision-tree pattern lists per archetype: **Agile, Paranoid, Brute, Swiss, Militian,
  Leader**, AC3Militia, AC3RedCoat, Haytham, ElTiburon (Offensive/Defensive/Reactive each), AttackFightStrategies,
  MoraleSettings, score weights. `FightStrategy` {roles, IsSimultaneousAttackStrategy, DifficultyRating, Enabled}.
- Per-guard type = FightDataItem.FighterType / DecisionTree / FightRank (data). Perception: CSLineOfSight, CSFightPerception,
  CSDanger [T]. `CSrvAttackPacing` has no properties in PC reflection (the PS3 list belongs to FightManager) [V].
- Moves: FightAction family (Attack, Combo NbHits/AllowComboKill, Dodge, Deflect, CounterKill/Hurt/Throw/Tool, GrabFromBehind,
  ThrowGrenade, RangeWeapon AimingDuration/IsQuickShot) [V layout].

## 4. Animation
- Move→animation is data: ~90 `Fight*ActionMap` classes (`FightCounterKillActionMap`, `FightComboKillStartActionMap`,
  `FightDoubleCounterKillActionMap`...) whose entries key on WeaponType, HitDirection, FightFoot, VariationID, FightStyle,
  WeaponDesc → **ActionAlias** [V layout]. FightSettings.HackFightStyle/HackedFightStyle 0x7EA/0x148 force one style [V].
- Death: `CSrvNPCDeath` (BroadcastDeathEventIntervalTime, WasStealthAssassinated, DeadBodyEventDisabled), NPC death =
  negative life through SetLife or the compute path's killed flag. Co-op "dead guard keeps idling": a raw write of Life
  without the compute kill path is the known zombie route [T: co-op notes]; the compute path above is the clean seam.

## 5. Weapons
`WeaponComponent` (+0x30 WeaponType, +0x34 WeaponDesc, +0x58 WeaponStats, +0x50 RangedWeaponProperties) [V];
RangedWeaponProperties: Close/FarRange, LoadedAmmoCount/Capacity, **DamageLifeCloseFocus/FarFocus**, IsSilent [V];
FS: RangedWeaponShotFrequency 0x80, Min/MaxRangeWeaponPacingDelay 0x98/0x9C, hit percentages 0xD0..0x158, FireLine/GrenadeVolley
settings, OneOnOne*Damage, BerserkParams.ForceDeathOnBerserk, AttackInSmokeParams, CLDazedBySmoke. All values in forge data.

## 6. Naval (brief)
ShipDamageEvent: OverriddenDamageToHull/Mast/Crew, DamageModifier, AmmoType; NavalDamageZone; ship archetypes (Chaser,
CloseRange, Tank, Light, SuperOne..Four, Merchant); FortDamageModifiers; NPCBoardingFightData; GcLNavalHealth [V layout].
Co-op `SHIP-*.md` notes cover physics [T].

## 7. Slow motion [V static]
Counter slow-mo: 0x1859830 → 0x184D460(1) sends FS+0x638 CounterSlowMotionIntensity; final kill: 0x1805CC0 sends FS+0x4C0.
Both write property 0xBDE19B23 into the per-entity sub-object returned by `0x1260540(out, entity, x, accessor 0x17FCCB0)`.
Kill cam: FS MinTargetsForKillCam 0x7AB, DisableSpecialCameras 0x7CA (10 readers).

## 8. Hook points used by AC4Combat (details: bf-combat/HOOKS.md)
compute slot 0x26EE204, lookup 0x199A160, player SetLife slot 0x269BC38, delays 0x15D1080/0x15D1150, slow-mo 0x1260540,
streak 0x1529890, FightSettings writes.

## 9. Layered plan (recommended order)
1. **Setup** (done): own IDB, hard-linked copy, loader, AC4Combat.asi, hot-reload ini, log with originals.
2. **Tuning knobs** (done, needs live check): damage multipliers, no regen, attack/decision delay scale, ring caps, no chain
   kills, no slow-mo/kill cam.
3. **Parry gate**: locate the counter-acceptance test, gate on attacker time-to-impact; ini window.
4. **AI/tickets**: enumerate FightStrategy objects (IsSimultaneousAttackStrategy, Enabled), FightManagerDifficultyData,
   per-archetype FightDataItem edits (CanDodge, CanPerformGrab, FightCourage).
5. **Moves/animation**: edit ActionMap entries (ActionAlias) and FightAction lists; HackFightStyle experiments.
6. **Deeper rewrites**: replace decision-tree patterns, custom FightStrategy, new damage model in the compute seam.
