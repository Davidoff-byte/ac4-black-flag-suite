# Next live session — two decisive tests, ~20 min, one machine

Prepared 2026-11-10. Build `EXP-19788a1-livetests-C66CABB5.asi` (branch `feat/live-tests` = pin `cddbc41` + SkelAttach code
(off) + BoardableTest). Config `ops/deploy/next-live.ini` = `A.ini` + PeerIP=127.0.0.1, PeerPort=47802, StageLog=1,
**PuppetPhysics=1**, **BoardableTest=1**. Neither is the pin; restore both afterwards.

## Install (game closed)
```
copy AC4Coop.asi -> AC4Coop.asi.pin-cddbc41.bak ; copy AC4Coop.ini -> AC4Coop.ini.pin-A.bak
copy dist/builds/EXP-19788a1-livetests-C66CABB5.asi -> AC4Coop.asi ; copy ops/deploy/next-live.ini -> AC4Coop.ini
```

## Test A — X2 re-run with the puppet's collision ON (stealth hypothesis, `stealth-puppet-invisible-static-2026-11-10.md`)
Same rooftop protocol as `RUN-2026-11-10-X2/RESULT-round3.md`:
1. guardwatch (radius 45) running; control: player walks toward a rooftop guard until the bar fills (+0x7C 4->12, +0x7E 10).
2. Player hides below the roofline; peer9 `--pos <8 m in front of a second, unalerted rooftop guard> --walk`.
3. Expect `[Pup] mode=physics physics=1 collision=untouched` in the log (PuppetPhysics=1 is active).
- Guard flips 4->12 / pulse 10 with the player hidden => perception needs the puppet's collision presence: **stealth parity
  is achievable**; cost: the puppet can push/block (why position mode exists) - design a collision layer that perception
  sees but the player doesn't.
- No change => collision is not the cause; next is the event poster on the perception `Channel` (static).

## Test B — boardable flag (F8, `boarding-enable-2026-11-10.md`)
Automatic: as soon as the player is within 200 m of an AI ship, the mod calls the engine's `SetBoardable(obj, 1)` once.
1. Sail near an **undamaged** AI ship (do not shoot it).
2. Read the log: `[Board] BEFORE ... +0x3A9=? pred408=? pred368=?` then `[Board] AFTER ... +0x3A9=1 ...` and `[E] ev=boardable-set ok=1`.
3. Look in game: is the ship now boardable (prompt / boarding marker) without being damaged?
- Yes => boarding can be granted by a single engine call; co-op can mirror one byte per ship.
- No (flag set, predicates still 0) => the predicates (+408/+368) have more inputs; read those two virtuals next.

## Restore (game closed)
Put back `AC4Coop.asi.pin-cddbc41.bak` and `AC4Coop.ini.pin-A.bak`; `solo_gate.py preflight` must show P3/P6 PASS.
