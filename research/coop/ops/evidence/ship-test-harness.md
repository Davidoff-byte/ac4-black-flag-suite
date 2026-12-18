# Ship-test harness (F9 / F10) — 2026-11-08

Live debug cheat for naval testing, so a sync feature can be exercised without firing a broadside and
reading a log for ten minutes.

| key | mode | effect |
|---|---|---|
| **F9** | 1 | damage every ship within `Coop:ShipTestRadiusM` by `Coop:ShipTestFracPct` **of its own max** |
| **F10** | 2 | drive each hull to −1 → the engine's zero-health event → sink |

Both are edge-triggered in the 20 Hz poll thread (`dllmain.cpp`), which latches a request; `CaptureShips`
consumes it on the next frame. The latch is why a slow frame cannot lose the keypress.

## Why it goes through the engine's setter

The write path is the **real** one, not a field poke:

```
GcLShip = sub_1038330(shipEntity, 0)                  // verified in ops/evidence/hull-hp-found.md
hp      = ((float (__thiscall*)(void*))vt[0x1B4/4])() // current, +0xD0
max     = *(float*)(GcLShip + 0xB4)                   // +0xB4
new     = (mode == 2) ? -1.0f : hp - max * frac
((void (__thiscall*)(void*, float))vt[0x12C/4])(GcLShip, new)   // sub_1225A10
```

Writing `+0xD0` directly would look correct in the log and wrong on screen: the setter is what clamps,
honours the invulnerability bit at `+0x352`, republishes the HUD fraction to `+0x32C`, mirrors to
`+0x520`, and fires the zero-health event `dword_4DEAD5C`.

## Two bugs this tool caught, and one it caused

1. **Calling convention.** The first version called slot `0x12C` as `__stdcall`. The slot holds thunk
   `0x12279B0`: `movss xmm0,[ebp+8]; push ecx; movss [esp],xmm0; call sub_1225A10; retn 4` — `this`
   arrives in **ECX**, so it is `__thiscall`. `__stdcall` would have pushed `this` as an argument and
   left ECX garbage: a crash on the first write, not a wrong value.
2. **Negative HP was rejected.** `WriteShipHullHP` refused `hp < 0`, which made mode 2 impossible — and
   the engine legitimately leaves hulls below zero (observed `−40.000` on the player's ship).
3. **It sank the user.** The naval manager list contains the player's own ship, and it sits at distance
   0, so a radius test cannot exclude it. Fixed with `if (se == localShip) continue;` — exclusion by
   pointer identity. Verified working by the user.

## Settings (live ini)

```
[Coop]
ShipTest=1
ShipTestFracPct=45
ShipTestRadiusM=250
```

`ShipTest=0` disables the request handling entirely; the keys then do nothing.

## What it does NOT do

- **It does not force boarding.** AC4's boarding prompt is a state machine gated on a crippled ship
  plus proximity; F9 at 45 % twice leaves a ship at ~10 %, which is the condition that makes the prompt
  available. Forcing the prompt itself is unexamined.
- **It cannot measure the engine's damage quantisation (P3).** The harness writes a value we computed,
  so the resulting delta is deterministic by construction. P3 needs two *cannonball* hits with the same
  weapon; this tool is for exercising the sync, not for measuring the damage formula.

## Log lines

```
[ShipTest] mode=1 ship=3 obj=3F8BFFF0 max=900.0 hp=900.0 -> 495.0
[ShipTest] mode=1 ships_hit=4 radius=250m frac=45%
```
