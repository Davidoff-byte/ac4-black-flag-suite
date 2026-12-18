# Combat System — Full RE (AC4 Black Flag SP)

Rev 2026-10-14. Class ids are crc32(class-name); vtables are `.text` pointer tables; PS3 addresses are
the DWARF/pubnames references (PC equivalents resolvable via the runtime class resolver
`obj -> vt+0x14 -> desc+0x14`). This supersedes the earlier health-only note.

## Architecture

AC4 combat is a **counter-based, statechart-driven** system (the Anvil "statechart" pattern — every
behaviour is a state machine with `OnEnter`/`OnExit`/`Update` states). The layers:

1. **Perception/Danger** — guards detect the player (line-of-sight + fight-perception + danger).
2. **Targeting** — the player locks onto an entity; guards pick a target. Gated by `FocusFlags`.
3. **Fight** — the fight state machine (who attacks when, the "rematch" ring, the counters).
4. **Attack pacing** — per-attack cooldown timers (which ranged/gadget attack is available).
5. **Damage/Health/Death** — the damage event → health → death statechart.

## 1. Health / Damage / Death

| Class | id | vtable |
|-------|----|--------|
| `CSrvHealth` (base) | `0xC4A15D1C` | `0x02727088` |
| `CSrvNPCHealth` | `0x57EEEEC7` | `0x02712F60` |
| `CSrvPlayerHealth` | `0xFA21FFCF` | `0x0269BBF8` |
| `CSDamage` | `0x77AB19B4` | `0x026979F0` |
| `CSDeath` | `0x8231C7F4` | `0x0268BF78` |
| `CSrvNPCDeath` | `0xDADBBB2D` | `0x02722528` |
| `AbstractDeathHandler` | `0x1E168B54` | `0x01E46B5C` |
| `DamageEvent` | `0x67F2E868` | `0x027214B8` |
| `ExplosionDamageEvent` | `0x9B804F9C` | `0x026CA13C` |
| `FightDamageResponse(Event)` | `0xFA5340CC` / `0x9459F3E0` | `0x027005D0` / `0x026FF89C` |

- **Health field**: `Life = *(u16*)(svc+0x5C)`, `Max = *(u16*)(svc+0x5E)`, `flags = *(u32*)(svc+0x60)`
  (bit `0x01000000` = dead). GetService<CSrvNPCHealth> = `FUN_01371140` @ `0x01371140`.
- **SetLife** `FUN_019fb4c0` (vtable+0x40, clamps+notifies), **GetLife** `FUN_01bff520` (`+0x5C`).
- **Death signature** (verified): `Life := 0xFFFF` + `flags |= 0x01000000`. Two raw writes kill a
  guard visually; writing Life alone leaves a "zombie" (no death flag).
- **Damage amounts** (live): pistol −17, light/chip −1, counter/instant-kill → straight to death sig
  (no intermediate). Damage values are explicit ints per attack.
- **Damage pipeline**: `DamageEvent` Reaction handler `FUN_0173e190` @ `0x0173e190` (handles both
  `DamageEvent` + `ExplosionDamageEvent`) → filter `FUN_017106c0` (checks `[target+0x9C]` state +
  `[event+0x10]`/`[event+0x20]` kind) → virtual apply. Damage→AI notifications via the messenger
  `FUN_009f6210`/`FUN_009f6230` (obj+0x70, class id `0x43986147` = AbstractEntityAI).
- `CSrvNPCDeath` is a **statechart** (StatechartActivate @ PS3 `0x002353bb`).

## 2. Attack pacing (the cooldown state machine)

`CSrvAttackPacing` (`0x0D4ACA91`, vtable `0x026D6438`) is a statechart. Its `Active_*` sub-states are
one per gadget attack, each with a `CanUse`/`CantUse` pair + a `Check*Timer` method:

- `Active_SmokeBombPacing` (CanUseSmokeBomb / CantUseSmokeBomb / CheckSmokeBombTimer)
- `Active_ThrowingKnifePacing` (… CheckThrowingKnifeTimer)
- `Active_RangedWeaponPacing` (… CheckRangedWeaponTimer)
- `Active_GunBladePacing` (… CheckGunBladeTimer, + `Reaction_On_WitnessEvent_Action`)
- `Active_GrenadePacing` (… CheckGrenadeTimer)

→ This is the "which attack is off-cooldown" gate. To change attack availability/cooldown, this is
the statechart to edit. `ActionSetCurrentFightPacingSettings` (`0x0270C740`, `0xE7A514A2`-adjacent)
sets the pacing. `AttackPacingEvent` = `0x02724BEC`.

## 3. Fight (the fight state machine)

| Class | id | vtable |
|-------|----|--------|
| `FightManager` | `0x4249F2BE` | `0x026DB6E0` |
| `FightParams` | `0x620344C7` | `0x026B1BF0` |
| `FightTask` | `0xF1C9C7E7` | `0x026CB008` |
| `FightAction` | `0xAA01C6A6` | `0x026D8940` |
| `FightSimpleActionContainer` | `0x4FB3881A` | `0x026D9AD0` |
| `FightStrategyActionContainer` | `0x434B8AD9` | `0x026D9B28` |
| `RangeWeaponFightAction` | `0x1C1DC3C1` | `0x026DA940` |
| `CLFight` (logic) | `0xB65CE6C2` | `0x026F0A60` |
| `ActivityFight` | `0x0DF48B2E` | `0x0268C790` |
| `FightEvent` | `0x4E671E27` | `0x027254D0` |
| `FightCondition` | `0x71F7DC60` | `0x0270D25C` |
| `AIFightCondition` | `0x7068E58B` | `0x02699C98` |
| `ActionFightRematchingDelay` | `0xA1C5EF94` | `0x026824B0` |
| `ActionDesiredFightPosition` | `0x09313709` | `0x0268EAA0` |
| `ActionFightDataItem` | `0x7B400446` | `0x026EFB60` |
| `WatchFightParams` | `0x45FE805C` | `0x027053F8` |

- `FightParams` = the fight tuning (attack windows, rematch timings, damage) — the primary tuning
  surface for "change combat". Layout not yet mapped (next RE).
- The "rematch" ring (one attacker at a time, others wait) = `ActionFightRematchingDelay` +
  `ActionDesiredFightPosition` (the ring positioning) + `CSrvAttackPacing`.
- `CLFight` = the fight "logic" (the `CL*` = Combat-Logic family: `CLAttackInSmoke`, `CLTarget…`,
  `CLPushTarget`, `CLPlayerDeath`, `CLNPCDeath`, `CLAnimalAttack`).

## 4. Targeting (the lock-on)

| Class | id | vtable |
|-------|----|--------|
| `TargetingManager` | `0x4615DF4F` | `0x02706868` |
| `CSrvTargeting` | `0x9E17EEC2` | `0x026D3840` |
| `TargetingEvent` | `0x2AF79ED3` | `0x0270D074` |
| `VisualTargetingComponent` | `0x5153C455` | `0x02593FB0` |
| `MultiTargetTracker2` | `0x52C68A9B` | `0x01E40350` |
| `TargetLockingTargetTracker` | `0xF1AD71A5` | `0x01E64A10` |
| `SwitchableTargetTracker` | `0x849648F4` | `0x01E70AF0` |
| `MainBehaviorTargetTracker` | `0x07894C47` | `0x01E65780` |
| `ITargetTracker` | `0x11B96F01` | `0x01E68D58` |

- **`FocusFlags`** (in `VisualTargetingComponent`) is the gate that decides whether an entity is
  lockable/attackable. Bits (PS3 property order, `eFFMV_*`): `IsTargetable`, `IsLockTargetable`,
  `IsPrecisionTargetable`, `IsPushable`, **`IsFightable`**, `IsAssassinatable`,
  **`IsMeleeTargetable`**, `IsRangedFireArmTargetable`, `IsRangedToolTargetable`, `IsBreakable`,
  `IsLootable`, `IsSkinnable`, `IsPickPocketable`, `IsQuickShotTargetable`. (`eFFMV_DEFAULTFOCUSFLAG`
  / `DEFAULTLOCKEDFOCUSFLAG` = combined masks.) → The seam to make guards target *anything* (the
  co-op ghost): set `IsFightable`+`IsMeleeTargetable`+`IsTargetable`. Field offset + bit values still
  to be read live (TargetProbe).
- `TargetingManager` + `CSrvTargeting` = the lock-on manager + the per-NPC targeting service.

## 5. Perception / Danger

| Class | id | vtable |
|-------|----|--------|
| `CSFightPerception` | `0x4E198B7F` | `0x026F0AB0` |
| `CSDanger` | `0xD0762DAD` | `0x026DDD28` |
| `CSLineOfSight` | `0x5B7B0E0A` | `0x0268D130` |
| `ActionDangerEvent` | `0xF0DFF225` | `0x026FB760` |
| `CustomActionDangerEvent` | `0x769F485A` | `0x0269F2E4` |

- Detection flow: `CSLineOfSight` (can I see it) → `CSFightPerception` (is it a fight threat) →
  `CSDanger` (danger state) → guards alert + engage. `ActionDangerEvent` is the "commotion" trigger
  (`CLTargetReactToCommotion` @ `0x026DDCE0`, `CLTargetInvestigate` @ `0x02697590`).

## 6. Attacks / Moves

| Class | id | vtable |
|-------|----|--------|
| `ActionKill` | `0x98D77D3D` | `0x0270C670` |
| `AssassinateEvent` | `0x86A0B893` | `0x0270A5E4` |
| `ActivityAssassinate` | `0x840E06EE` | `0x027271F0` |
| `AssassinationCondition` | `0xAE6666E2` | `0x026908D8` |
| `CSHumanFightInteractions` | `0x90B104AD` | `0x026F8DF8` |
| `CSNPCFightInteractions` | `0x8F9486B3` | `0x0270AE78` |
| `CSrvPlayerWeaponSwitch` | `0x943BC031` | `0x026CF018` |
| `WeaponComponent` | `0x1C1EEAC3` | `0x027106A8` |
| `CSPlayerRangedWeaponReload` | `0xDC209F76` | `0x026F3E48` |

- `CSHumanFightInteractions` + `CSNPCFightInteractions` = the fight *moves* (the attack/counter/parry
  interaction handlers) — the surface for adding/removing moves.
- `AssassinationEvent` + `WhiteRoomManagerStatechart::Assassination` = the stealth-kill + its
  "white room" kill-camera moment (`WhiteRoomManager` @ `0x01E58B98`).
- `BulkAIPitchedBattle::KillAGuy` (PS3 `0x0013e451`) = a "kill a guy" helper in the pitched-battle AI.

## Key function addresses (PC)

| Purpose | Address |
|---------|---------|
| GetService<CSrvNPCHealth> | `FUN_01371140` @ `0x01371140` |
| SetLife (clamp+notify) | `FUN_019fb4c0` @ `0x019FB4C0` |
| GetLife | `FUN_01bff520` @ `0x01BFF520` |
| DamageEvent Reaction handler | `FUN_0173e190` @ `0x0173E190` |
| Damage filter | `FUN_017106c0` @ `0x017106C0` |
| Death state machine tick | `FUN_01a90920` @ `0x01A90920` |
| Damage→AI messenger | `FUN_009f6210` / `FUN_009f6230` |

## What "change combat" touches (summary)

- **Damage values**: `FightParams` (`0x026B1BF0`) + the per-attack int deltas in the damage pipeline.
- **Attack cooldowns/availability**: `CSrvAttackPacing` statechart (`0x026D6438`).
- **Who attacks when (the ring/rematch)**: `ActionFightRematchingDelay` + `ActionDesiredFightPosition`
  + `FightManager`.
- **Who is targetable**: `FocusFlags` in `VisualTargetingComponent` (`0x02593FB0`).
- **Moves (attacks/counters)**: `CSHumanFightInteractions` + `CSNPCFightInteractions`.
- **Health/Death**: `CSrvHealth` family + `CSrvNPCDeath` statechart + `DamageEvent` pipeline.

## Next RE (to fill in)

1. `FightParams` layout (the damage/attack-window tuning fields).
2. `FightManager` + `FightTask` flow (the ring/rematch/state transitions).
3. `CSrvAttackPacing` statechart field layout (the per-gadget cooldown timers).
4. `FocusFlags` field offset + bit values (run TargetProbe live) — **offset still unlocated; `+0x660` is not it** (see Corrections below).
5. `CSHumanFightInteractions` move table (the attack/counter actions).

## Corrections (2026-11-08)

- **`+0x660` is not `FocusFlags`, and nothing reads it.** A scan of `.text` for every `test`/`and`/`or`/`xor`
  form with displacement `0x660` returns **0**, and the decompiler never renders `+0x660` in any of the
  128,340 function bodies. C20 ("not a flags word") stands; the "it is a pointer" reading in
  `COOP-MASTER-PLAN.md` was also unsupported and has been corrected there (X-11). `FocusFlags`' actual
  offset is unlocated — targetability cannot be read from this dword.
- **`0x027106A8` is a component vtable, not an AI vtable.** `19E16E0.c` installs it in a destructor that
  releases handle refcounts at `+0x40..+0x50` and calls `sub_6F8E80(+0x60)`. The `phase1.cpp` use of this
  vtable as an "AI bearing" discriminator therefore measures *component attachment* (CLAIMS C9, updated).
  Whether the class is `WeaponComponent` remains unproven; do not cite the name as fact.
- **`SpawningRequest::Spawn` is not this function's proven name.** The hook site `0x79B8D0` is real (prologue
  `56 8B F1 8B 06`), but `0x5A8700` — the address SPAWN-RETHINK §11 calls `spawnreq` — is a different
  function (325-byte, 64-byte-record queue insert with a refcount). Both are real; neither name is earned
  (X-12).
