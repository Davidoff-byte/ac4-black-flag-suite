# Live ship-field probe — first real values (2026-11-16)

**Build:** `feat/ship-fields` `84ff8a5`, ASI `753,152 B` sha256 `dc4049e1…723f75b`, stamp verified
`[Build] asi=dc4049e1… commit=84ff8a5 tree=clean` — the bill of materials is exact for this run.
**Rig:** two copies on one machine, `Mode=host` (pid 31636) / `Mode=join` (pid 22988), host launched
top-right after taking the teleport shortcut described in §2.

---

## 1. What was read

```
[ShpF] who=local ent=3C53EF20 gcl=3CDA8D70 sail=0(Up) mask=00000007 drivable=1 captain=0 solo=0
       boardable=1 abort=1 aiDet=2C71AB88 aiOvr=04DD5F8C hp=00000000 hull=00000000
[ShpF] who=local cone=120.0 range=350.0 maxTime=30.0 aggro=30.0
```

| field | offset | value | note |
|---|---|---|---|
| `SailState` | `GcLShip+0xCC` | `0 (Up)` | reads cleanly; enum matches the reflected table |
| `BoardingDecisionMenuMask` | `+0x13C` | `0x00000007` | three low bits set |
| `IsPlayerDrivable` | `+0x399` | `1` | **already 1 without any flag of ours** |
| `CaptainAtWheel` | `+0x39A` | `0` | on deck, not at the wheel |
| `IsPlayerSoloBoarding` | `+0x39E` | `0` | |
| `IsBoardable` | `+0x3A9` | `1` | the byte the engine setter writes |
| `IsAbortBoardingAllowed` | `+0x3AB` | `1` | |
| `CachedShipAIDectionSettings` | `+0x148` | `0x2C71AB88` | readable, per-ship |
| `OverriddenShipAIDectionSettings` | `+0x14C` | `0x04DD5F8C` | resolves to an **image address** — looks like a shared default object, not per-ship `[UNPROVEN]` |
| `HealthOverride` | `+0x68` | `0x00000000` | **null on the player's ship** |

Per-ship detection numbers, read through `ShipAIDetectionSettings` → Day block:

```
DetectionConeAngle 120.0°   DetectionConeRange 350.0 m   DetectionMaxTime 30.0 s   AggroTime 30.0 s
```

## 2. How the ship was reached, and why that matters

Walking did not work: `pilot.py goto` moved the host 34 m east and stopped **8 m short** at the dock
edge (`STUCK: (106.30,-73.62,2.45) d=8.00 m`). Tapping A/B/Y/X produced no boarding. The body was
placed on the hull with `pilot.py teleport 114.3 -73.7 2.0`, after which the game associated the body
with the ship and `GetLocalShip()` returned the entity.

**So this run used a shortcut.** It proves the offsets and deref forms; it does **not** prove that
normal boarding works from the dock in this save, and the sailing values below are from a stationary
ship. Any claim about sailing must come from a run where the player boarded normally.

## 3. What this settles

- `SailState`, `BoardingDecisionMenuMask`, the three helm bools, `IsBoardable`,
  `IsAbortBoardingAllowed` and the AI-detection pair are all **at the offsets reflection names, on the
  live object, readable**. Five offsets that existed only as table entries are now measured.
- `IsPlayerDrivable` is already `1` on the Jackdaw. So a "make it drivable" write is unnecessary for
  the player's own ship — the interesting field is `CaptainAtWheel`.
- The AI-detection settings are real per-ship numbers (120°/350 m/30 s), not placeholders.
- `HealthOverride` is **null** on the player's ship, so the `ShipHealthData` tuning path is not
  available here. Hull authoring must stay on `GcLShip+0xD0 / +0xB4`, which is what the mod already
  does.

## 4. Perception control — the negative is dead

Same run, same matcher, two entities:

```
[Perc] puppet=3D93FE10 handler=00000000 percVals=00000000 detVals=00000000 stacks=0/0 comps=32 vtHit=0
[Perc] player=3A5DB2E0 handler=00000000 percVals=00000000 detVals=00000000 stacks=0/0 comps=32 vtHit=0
```

**Identical.** The local player — the body guards demonstrably *do* see — has no `PerceptionHandler`
component either, and no component with vtable `0x026C0830`. Therefore "the puppet has no
PerceptionHandler" explains nothing about stealth, and the earlier `handler=null` reading must not be
cited as a cause. Perception in this build is not carried on the character entity; it is elsewhere
(consistent with the 2026-11-10 finding that detection is posted per player to an event `Channel`).

This is exactly what a positive control is for: without the player line, the puppet line would have
looked like a finding.

## 5. Still unproven / next

- **Write paths untested.** `HelmBoth`, `BoardingForce`, `ShipTuning` were left at 0, and the flags are
  read once per process, so changing the ini needs a relaunch.
- `CaptainAtWheel` on a *moving* ship, and whether the engine resets the three bools each frame, needs
  the `HelmBoth` readback.
- Sail comparison host vs guest needs **both** players aboard; the guest was on foot this run.
- Normal boarding from the dock is unsolved (8 m water gap) — the `[Nav]` line gives the position, but
  the interaction itself is unscripted. `pilot.py goto` refuses the water.
